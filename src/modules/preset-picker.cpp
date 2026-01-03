#include "preset-picker.hpp"
#include "../widgets/element.hpp"
#include "../widgets/box.hpp"
#include "../widgets/button.hpp"
#include "../widgets/label.hpp"
#include <hyprland/src/Compositor.hpp>
#include <hyprland/src/helpers/Monitor.hpp>
#include <hyprland/src/plugins/PluginAPI.hpp>
#include <hyprland/src/managers/input/InputManager.hpp>
#include <cstdio>
#include <iostream>
#include <sstream>
#include <cmath>
#include <pango/pangocairo.h>

#include "helpers/draw_utils.hpp"
#include "ui-manager.hpp"
#include "ui-manager.hpp"
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>

static int handlePresetEvent(int fd, uint32_t mask, void* data) {
    if (data) return ((PresetPicker*)data)->onEvent(fd, mask);
    return 0;
}


PresetPicker::PresetPicker() {
    this->setVisible(false);
    this->setName("presets");
    
    if (pipe(m_eventFd) != 0) {
        Debug::log(ERR, "[HYPR-COAT] Failed to create preset-picker pipe");
    } else {
        fcntl(m_eventFd[0], F_SETFL, O_NONBLOCK);
        if (g_pCompositor && g_pCompositor->m_wlDisplay) {
            wl_event_loop* loop = wl_display_get_event_loop(g_pCompositor->m_wlDisplay);
            m_eventSource = wl_event_loop_add_fd(
                loop, m_eventFd[0], WL_EVENT_READABLE, handlePresetEvent, this);
        }
    }
    
    refreshPresets();
}

PresetPicker::~PresetPicker() {
    m_stopFetch = true;
    
    // Close write-end first to unblock any poll() in the thread
    if (m_eventFd[1] >= 0) {
        close(m_eventFd[1]);
        m_eventFd[1] = -1;
    }
    
    // Now safe to join the thread
    if (m_fetchThread.joinable()) m_fetchThread.join(); 
    
    // Remove event source after thread is done
    if (m_eventSource) {
        wl_event_source_remove(m_eventSource);
        m_eventSource = nullptr;
    }
    
    // Close read-end last
    if (m_eventFd[0] >= 0) {
        close(m_eventFd[0]);
        m_eventFd[0] = -1;
    }
}

void PresetPicker::toggle() {
    this->setVisible(!this->isVisible());
    
    if (this->isVisible()) {
        Vector2D mousePos = g_pInputManager->getMouseCoordsInternal();
        PHLMONITOR mon = g_pCompositor->getMonitorFromVector(mousePos);
        if (!mon) mon = g_pCompositor->m_lastMonitor.lock();
        if (!mon && !g_pCompositor->m_monitors.empty()) mon = g_pCompositor->m_monitors[0];
        
        this->setMonitor(mon);
        if (mon) {
            m_center = { (float)(mousePos.x - mon->m_position.x), (float)(mousePos.y - mon->m_position.y) };
        } else {
            m_center = { 1920.0f / 2.0f, 1080.0f / 2.0f };
        }
        buildUI();
    }
    
    if (g_pUIManager) g_pUIManager->damageUI();
}

void PresetPicker::fetchPresetsAsync() {
    if (m_isFetching) return;
    
    if (m_fetchThread.joinable()) m_fetchThread.join();

    m_isFetching = true;
    m_stopFetch = false;
    
    m_fetchThread = std::thread([this]() {
        std::vector<std::string> presets;
        FILE* p = popen("easyeffects -p", "r");
        if (p) {
            int fd = fileno(p);
            struct pollfd pfd = { fd, POLLIN, 0 };
            std::string lineBuffer;
            char readBuf[512];
            bool inOutputPresets = false;
            
            while (!m_stopFetch) {
                int ret = poll(&pfd, 1, 100); // 100ms non-blocking check
                
                if (ret < 0) break; // Error
                
                if (ret > 0) {
                    if (pfd.revents & POLLIN) {
                        ssize_t bytes = read(fd, readBuf, sizeof(readBuf) - 1);
                        if (bytes > 0) {
                            readBuf[bytes] = 0;
                            lineBuffer += readBuf;
                            
                            size_t pos;
                            while ((pos = lineBuffer.find('\n')) != std::string::npos) {
                                std::string line = lineBuffer.substr(0, pos);
                                lineBuffer.erase(0, pos + 1);
                                
                                // Parse Logic
                                while (!line.empty() && (line.back() == '\r')) line.pop_back();
                                if (line.find("Output presets:") != std::string::npos) { inOutputPresets = true; continue; }
                                if (line.find("Input presets:") != std::string::npos || line.find("input presets") != std::string::npos) {
                                    inOutputPresets = false; // Stop if we hit next section
                                }
                                
                                if (inOutputPresets && !line.empty()) {
                                    std::stringstream ss(line);
                                    int id;
                                    if (ss >> id) {
                                        size_t idPos = line.find(std::to_string(id));
                                        if (idPos != std::string::npos) {
                                            size_t nameStart = line.find_first_not_of(" \t", idPos + std::to_string(id).length());
                                            if (nameStart != std::string::npos) {
                                                std::string pName = line.substr(nameStart);
                                                if (pName != "No presets available") presets.push_back(pName);
                                            }
                                        }
                                    }
                                }
                            }
                        } else {
                            break; // EOF
                        }
                    } else if (pfd.revents & (POLLHUP | POLLERR | POLLNVAL)) {
                        break; // Stream closed
                    }
                }
            }
            pclose(p);
        }
        if (!m_stopFetch) {
            { std::lock_guard<std::mutex> lock(m_mutex); m_fetchedPresets = presets; }
            char c = 1; write(m_eventFd[1], &c, 1);
        }
        m_isFetching = false;
    });
}

int PresetPicker::onEvent(int fd, uint32_t mask) {
    if (mask & WL_EVENT_READABLE) {
        char buf[16]; while (read(fd, buf, sizeof(buf)) > 0);
        buildUI();
        if (g_pUIManager) g_pUIManager->damageUI();
    }
    return 0;
}

void PresetPicker::buildUI() {
    std::vector<std::string> currentPresets;
    { std::lock_guard<std::mutex> lock(m_mutex); currentPresets = m_fetchedPresets; }
    
    bool loading = currentPresets.empty();
    if (loading) currentPresets.push_back("Loading...");
    
    Vector2D center = m_center;
    float radius = 100.0f;
    float cubeSize = 70.0f;
    
    std::vector<std::shared_ptr<Element>> newChildren;

    for (size_t i = 0; i < currentPresets.size(); ++i) {
        float angle = (i * 2.0 * M_PI / currentPresets.size()) - M_PI / 2.0;
        float x = center.x + radius * std::cos(angle) - (cubeSize / 2.0);
        float y = center.y + radius * std::sin(angle) - (cubeSize / 2.0);
        
        const auto& preset = currentPresets[i];
        auto btn = std::make_shared<Button>(
            Vector2D(x, y), Vector2D(cubeSize, cubeSize),
            CHyprColor(0, 0, 0, 0), preset,
            [this, preset]() {
                if (preset == "Loading...") return;
                std::string cmd = "exec easyeffects -l \"" + preset + "\"";
                HyprlandAPI::invokeHyprctlCommand("dispatch", cmd);
                this->setVisible(false);
                if (g_pUIManager) g_pUIManager->damageUI();
            }, 0.0f);
        
        btn->setIcons("/home/snawy/.icons/ui_button.png", "/home/snawy/.icons/ui_button_active.png");
        newChildren.push_back(btn);
    }
    
    { std::lock_guard<std::mutex> lock(m_mutex); m_children = newChildren; }
    m_pos = { center.x - 500, center.y - 500 };
    m_size = { 1000, 1000 };
}

void PresetPicker::refreshPresets() { fetchPresetsAsync(); buildUI(); }
void PresetPicker::refresh() { buildUI(); }

void PresetPicker::draw(cairo_t* cr) {
    PHLMONITOR mon = this->getMonitor();
    if (!mon) return;

    Vector2D center = m_center;
    float radius = 100.0f;
    float innerRadius = 35.0f;

    std::vector<std::shared_ptr<Element>> childrenCopy;
    { std::lock_guard<std::mutex> lock(m_mutex); childrenCopy = m_children; }

    Vector2D mouseGlobal = g_pInputManager->getMouseCoordsInternal();
    Vector2D mouseLocal = { (float)(mouseGlobal.x - mon->m_position.x), (float)(mouseGlobal.y - mon->m_position.y) };
    Vector2D delta = { (float)(mouseLocal.x - center.x), (float)(mouseLocal.y - center.y) };
    float mouseDist = (float)std::sqrt(delta.x * delta.x + delta.y * delta.y);
    float mouseAngle = (float)std::atan2(delta.y, delta.x);
    float intensity = std::clamp((mouseDist - innerRadius) / (radius - innerRadius), 0.0f, 1.2f);

    // 1. Draw Curved "Profiles" in Gaps
    if (!childrenCopy.empty()) {
        cairo_set_source_rgba(cr, 0.8, 0.6, 0.6, 0.45); // Light tint
        size_t n = childrenCopy.size();
        for (size_t i = 0; i < n; ++i) {
            float angle1 = (i * 2.0f * (float)M_PI / n) - (float)M_PI / 2.0f;
            float angle2 = ((i + 1) * 2.0f * (float)M_PI / n) - (float)M_PI / 2.0f;
            float midAngle = (angle1 + angle2) / 2.0f;
            
            // Only draw if there's enough angular space (e.g. fewer than 8 buttons)
            if (n < 8) {
                DrawUtils::renderCurvedText(cr, "Profiles", center, radius - 20.0f, midAngle);
            }
        }
    }

    // 2. Draw Dynamic Connector Lines to Buttons
    for (size_t i = 0; i < childrenCopy.size(); ++i) {
        if (!childrenCopy[i]) continue;
        Vector2D btnPos = childrenCopy[i]->getPos();
        Vector2D btnSize = childrenCopy[i]->getSize();
        Vector2D btnCenter = { btnPos.x + btnSize.x / 2.0f, btnPos.y + btnSize.y / 2.0f };
        
        float btnAngle = (float)std::atan2(btnCenter.y - center.y, btnCenter.x - center.x);
        float angleDiff = mouseAngle - btnAngle;
        while (angleDiff > (float)M_PI) angleDiff -= 2.0f * (float)M_PI;
        while (angleDiff < -(float)M_PI) angleDiff += 2.0f * (float)M_PI;
        
        float absDiff = std::abs(angleDiff);
        float proximity = 1.0f - (absDiff / ((float)M_PI / 2.0f));
        if (proximity < 0.0f) proximity = 0.0f;
        if (proximity > 1.0f) proximity = 1.0f;
        
        float weight = 1.0f + (proximity * intensity * 4.0f);
        float alpha = 0.15f + (proximity * intensity * 0.45f);
        
        cairo_set_source_rgba(cr, 1.0, 0.7, 0.0, alpha); // Gold/Orange for connectors
        cairo_set_line_width(cr, weight);
        cairo_move_to(cr, center.x, center.y);
        cairo_line_to(cr, btnCenter.x, btnCenter.y);
        cairo_stroke(cr);
    }

    // 3. Draw Subtle Circles & Dynamic Center Gradient
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.1);
    cairo_set_line_width(cr, 1.0);
    cairo_new_path(cr);
    cairo_arc(cr, center.x, center.y, radius, 0, 2.0 * M_PI);
    cairo_stroke(cr);

    // Dynamic Gradient Logic
    float gradientGrow = intensity * 40.0f; // Grows up to +48px (1.2 * 40)
    float currentGradRadius = innerRadius + gradientGrow;
    
    cairo_pattern_t* pat = cairo_pattern_create_radial(
        center.x, center.y, 0,
        center.x, center.y, currentGradRadius
    );
    // Core: White/Gold glow
    cairo_pattern_add_color_stop_rgba(pat, 0.0, 1.0, 0.8, 0.4, 0.4 + (intensity * 0.3)); 
    // Mid: Orange/Red
    cairo_pattern_add_color_stop_rgba(pat, 0.4, 1.0, 0.4, 0.0, 0.2 + (intensity * 0.2));
    // Edge: Dark Red transparent
    cairo_pattern_add_color_stop_rgba(pat, 1.0, 0.3, 0.0, 0.0, 0.0);
    
    cairo_set_source(cr, pat);
    cairo_new_path(cr);
    cairo_arc(cr, center.x, center.y, currentGradRadius, 0, 2.0 * M_PI);
    cairo_fill(cr);
    cairo_pattern_destroy(pat);

    // Dark red fill for the hub
    cairo_set_source_rgba(cr, 0.25, 0.05, 0.05, 0.95); 
    cairo_new_path(cr);
    cairo_arc(cr, center.x, center.y, innerRadius, 0, 2.0 * M_PI);
    cairo_fill(cr);

    // Static inner outline (Gold accent)
    cairo_set_source_rgba(cr, 1.0, 0.7, 0.0, 0.3 + (intensity * 0.4)); 
    cairo_new_path(cr);
    cairo_arc(cr, center.x, center.y, innerRadius, 0, 2.0 * M_PI);
    cairo_stroke(cr);

    // 4. Draw Tether Line
    Vector2D diff = { (float)(mouseLocal.x - center.x), (float)(mouseLocal.y - center.y) };
    float len = (float)std::sqrt(diff.x * diff.x + diff.y * diff.y);
    if (len > 5.0f) {
        Vector2D dir = { (float)(diff.x / len), (float)(diff.y / len) };
        float step = 12.0f;
        float dotSize = 3.5f - (len / 400.0f);
        if (dotSize < 1.5f) dotSize = 1.5f;
        cairo_set_source_rgba(cr, 1.0, 0.5, 0.0, 0.8); // Gold/Orange dots
        for (float d = step; d < len; d += step) {
            Vector2D dotPos = { center.x + dir.x * d, center.y + dir.y * d };
            cairo_new_path(cr);
            cairo_arc(cr, dotPos.x, dotPos.y, dotSize / 2.0f, 0, 2.0 * M_PI);
            cairo_fill(cr);
        }
    }

    // 5. Draw Buttons
    for (auto& child : childrenCopy) if (child) child->draw(cr);
}

bool PresetPicker::onMouseDown(const Vector2D& pos) {
    if (!contains(pos)) return false;
    std::vector<std::shared_ptr<Element>> childrenCopy;
    { std::lock_guard<std::mutex> lock(m_mutex); childrenCopy = m_children; }
    for (auto& child : childrenCopy) if (child && child->contains(pos) && child->onMouseDown(pos)) return true;
    return false;
}

bool PresetPicker::onMouseUp(const Vector2D& pos) {
    std::vector<std::shared_ptr<Element>> childrenCopy;
    { std::lock_guard<std::mutex> lock(m_mutex); childrenCopy = m_children; }
    for (auto& child : childrenCopy) if (child && child->contains(pos) && child->onMouseUp(pos)) return true;
    return false;
}

void PresetPicker::onMouseEnter() { m_hovered = true; }
void PresetPicker::onMouseLeave() {
    m_hovered = false;
    std::vector<std::shared_ptr<Element>> childrenCopy;
    { std::lock_guard<std::mutex> lock(m_mutex); childrenCopy = m_children; }
    for (auto& child : childrenCopy) if (child && child->isHovered()) child->onMouseLeave();
}

void PresetPicker::onMouseMove(const Vector2D& pos) {
    Vector2D delta = { pos.x - m_center.x, pos.y - m_center.y };
    float mouseDist = std::sqrt(delta.x * delta.x + delta.y * delta.y);
    float mouseAngle = std::atan2(delta.y, delta.x);
    float baseRadius = 100.0f;
    float innerRadius = 35.0f;
    float triggerRadius = baseRadius + 60.0f; 
    std::vector<std::string> presets;
    { std::lock_guard<std::mutex> lock(m_mutex); presets = m_fetchedPresets; }
    std::vector<std::string> displayPresets = presets;
    bool isLoading = displayPresets.empty();
    if (isLoading) displayPresets.push_back("Loading...");
    int closestIdx = -1;
    if (!isLoading && mouseDist > innerRadius) {
        float relAngle = mouseAngle + (float)M_PI / 2.0f;
        while (relAngle < 0) relAngle += 2.0f * (float)M_PI;
        while (relAngle > 2.0f * (float)M_PI) relAngle -= 2.0f * (float)M_PI;
        int n = displayPresets.size();
        float step = (2.0f * (float)M_PI) / n;
        closestIdx = (int)std::round(relAngle / step) % n;
    }
    if (!isLoading && mouseDist > triggerRadius) {
        const auto& preset = presets[closestIdx % presets.size()];
        std::string cmd = "exec easyeffects -l \"" + preset + "\"";
        { std::lock_guard<std::mutex> lock(m_mutex); if (closestIdx >= 0 && closestIdx < (int)m_children.size()) m_children[closestIdx]->onMouseEnter(); }
        HyprlandAPI::invokeHyprctlCommand("dispatch", cmd);
        this->setVisible(false);
        if (g_pUIManager) g_pUIManager->damageUI();
        return;
    }
    float maxShorten = 0.5f;
    float intensity = std::clamp((mouseDist - innerRadius) / (baseRadius - innerRadius), 0.0f, 1.0f);
    float cubeSize = 70.0f;
    std::lock_guard<std::mutex> lock(m_mutex);
    for (size_t i = 0; i < displayPresets.size(); ++i) {
        if (i >= m_children.size()) break;
        auto& child = m_children[i]; if (!child) continue;
        float baseAngle = (i * 2.0 * M_PI / displayPresets.size()) - M_PI / 2.0;
        float angleDiff = mouseAngle - (float)baseAngle;
        while (angleDiff > (float)M_PI) angleDiff -= 2.0f * (float)M_PI;
        while (angleDiff < -(float)M_PI) angleDiff += 2.0f * (float)M_PI;
        float absDiff = std::abs(angleDiff);
        float normDiff = absDiff / (float)M_PI;
        float currentRadius = baseRadius * (1.0f - (normDiff * maxShorten * intensity));
        Vector2D newPos = { m_center.x + currentRadius * std::cos(baseAngle) - (cubeSize / 2.0f), m_center.y + currentRadius * std::sin(baseAngle) - (cubeSize / 2.0f) };
        child->setPos(newPos);
        bool it = child->contains(pos) || (int)i == closestIdx;
        bool was = child->isHovered();
        if (it && !was) child->onMouseEnter(); else if (!it && was) child->onMouseLeave();
        if (it) child->onMouseMove(pos);
    }
    if (g_pUIManager) g_pUIManager->damageUI();
}
