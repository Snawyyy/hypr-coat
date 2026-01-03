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

#include "ui-manager.hpp"
#include <unistd.h>
#include <fcntl.h>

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
    m_isFetching = false;
    if (m_fetchThread.joinable()) m_fetchThread.detach(); 
    if (m_eventSource) wl_event_source_remove(m_eventSource);
    close(m_eventFd[0]);
    close(m_eventFd[1]);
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
            m_center = { mousePos.x - mon->m_position.x, mousePos.y - mon->m_position.y };
        } else {
            m_center = { 1920/2.0, 1080/2.0 };
        }
        buildUI();
    }
    
    if (g_pUIManager) g_pUIManager->damageUI();
}

void PresetPicker::fetchPresetsAsync() {
    if (m_isFetching) return;
    m_isFetching = true;

    if (m_fetchThread.joinable()) m_fetchThread.detach();

    m_fetchThread = std::thread([this]() {
        std::vector<std::string> presets;
        FILE* p = popen("easyeffects -p", "r");
        if (p) {
            char buffer[128];
            bool inOutputPresets = false;
            while (fgets(buffer, sizeof(buffer), p) != nullptr) {
                std::string line(buffer);
                while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) line.pop_back();
                
                if (line.find("Output presets:") != std::string::npos) { 
                    inOutputPresets = true; 
                    continue; 
                }
                
                // Stop when encountering Input presets (exactly as they appear in easyeffects -p)
                if (line.find("Input presets:") != std::string::npos || line.find("input presets") != std::string::npos) {
                    break;
                }
                
                if (inOutputPresets && !line.empty()) {
                    std::stringstream ss(line);
                    int id;
                    if (ss >> id) {
                        size_t idPos = line.find(std::to_string(id));
                        size_t nameStart = line.find_first_not_of(" \t", idPos + std::to_string(id).length());
                        if (nameStart != std::string::npos) {
                            std::string pName = line.substr(nameStart);
                            if (pName != "No presets available") presets.push_back(pName);
                        }
                    }
                }
            }
            pclose(p);
        }
        
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_fetchedPresets = presets;
        }
        
        char c = 1;
        write(m_eventFd[1], &c, 1);
        m_isFetching = false;
    });
}

int PresetPicker::onEvent(int fd, uint32_t mask) {
    if (mask & WL_EVENT_READABLE) {
        char buf[16];
        while (read(fd, buf, sizeof(buf)) > 0);
        buildUI();
        if (g_pUIManager) g_pUIManager->damageUI();
    }
    return 0;
}

void PresetPicker::buildUI() {
    std::vector<std::string> currentPresets;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        currentPresets = m_fetchedPresets;
    }
    
    bool loading = currentPresets.empty();
    if (loading) currentPresets.push_back("Loading...");
    
    Vector2D center = m_center;
    float radius = 100.0f;
    float cubeSize = 70.0f;
    
    // Create new children list locally first
    std::vector<std::shared_ptr<Element>> newChildren;
    newChildren.push_back(std::make_shared<Label>(
        Vector2D(center.x - 45, center.y - 7),
        "Profiles", CHyprColor(1.0, 1.0, 1.0, 0.5), 12
    ));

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
    
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_children = newChildren;
    }
    
    m_pos = { center.x - radius - cubeSize - 100, center.y - radius - cubeSize - 100 };
    m_size = { (radius + cubeSize + 100) * 2, (radius + cubeSize + 100) * 2 };
}

void PresetPicker::refreshPresets() {
    fetchPresetsAsync();
    buildUI();
}

void PresetPicker::refresh() {
    buildUI();
}

void PresetPicker::draw(cairo_t* cr) {
    PHLMONITOR mon = this->getMonitor();
    if (!mon) return;

    Vector2D center = m_center;
    float radius = 100.0f;

    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.05);
    cairo_set_line_width(cr, 1.0);
    cairo_new_path(cr);
    cairo_arc(cr, center.x, center.y, radius, 0, 2 * M_PI);
    cairo_stroke(cr);

    std::vector<std::shared_ptr<Element>> childrenCopy;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        childrenCopy = m_children;
    }
    for (auto& child : childrenCopy) if (child) child->draw(cr);
}

bool PresetPicker::onMouseDown(const Vector2D& pos) {
    if (!contains(pos)) return false;
    std::vector<std::shared_ptr<Element>> childrenCopy;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        childrenCopy = m_children;
    }
    for (auto& child : childrenCopy) if (child && child->contains(pos) && child->onMouseDown(pos)) return true;
    return false;
}

bool PresetPicker::onMouseUp(const Vector2D& pos) {
    std::vector<std::shared_ptr<Element>> childrenCopy;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        childrenCopy = m_children;
    }
    for (auto& child : childrenCopy) if (child && child->contains(pos) && child->onMouseUp(pos)) return true;
    return false;
}

void PresetPicker::onMouseEnter() { m_hovered = true; }

void PresetPicker::onMouseLeave() {
    m_hovered = false;
    std::vector<std::shared_ptr<Element>> childrenCopy;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        childrenCopy = m_children;
    }
    for (auto& child : childrenCopy) if (child && child->isHovered()) child->onMouseLeave();
}

void PresetPicker::onMouseMove(const Vector2D& pos) {
    if (!contains(pos)) return;
    
    Vector2D delta = { pos.x - m_center.x, pos.y - m_center.y };
    float mouseDist = std::sqrt(delta.x * delta.x + delta.y * delta.y);
    float mouseAngle = std::atan2(delta.y, delta.x);
    
    float baseRadius = 100.0f;
    float triggerRadius = baseRadius + 60.0f; 
    
    std::vector<std::string> presets;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        presets = m_fetchedPresets;
    }
    
    bool isLoading = presets.empty();
    if (!isLoading) {
        if (mouseDist > triggerRadius) {
            float relAngle = mouseAngle + M_PI/2.0;
            if (relAngle < 0) relAngle += 2 * M_PI;
            int n = presets.size();
            float step = (2.0 * M_PI) / n;
            int closestIdx = (int)std::round(relAngle / step) % n;
            std::string cmd = "exec easyeffects -l \"" + presets[closestIdx] + "\"";
            HyprlandAPI::invokeHyprctlCommand("dispatch", cmd);
            this->setVisible(false);
            if (g_pUIManager) g_pUIManager->damageUI();
            return;
        }
    } else {
        presets.push_back("Loading...");
    }

    float maxShorten = 0.5f;
    float intensity = std::clamp(mouseDist / baseRadius, 0.0f, 1.0f);
    float cubeSize = 70.0f;

    std::lock_guard<std::mutex> lock(m_mutex);
    for (size_t i = 0; i < presets.size(); ++i) {
        if (i + 1 >= m_children.size()) break;
        auto& child = m_children[i+1];
        if (!child) continue;

        float baseAngle = (i * 2.0 * M_PI / presets.size()) - M_PI / 2.0;
        float angleDiff = mouseAngle - baseAngle;
        while (angleDiff > M_PI) angleDiff -= 2 * M_PI;
        while (angleDiff < -M_PI) angleDiff += 2 * M_PI;
        
        float absDiff = std::abs(angleDiff);
        float normDiff = absDiff / M_PI;
        float currentRadius = baseRadius * (1.0f - (normDiff * maxShorten * intensity));
        
        Vector2D newPos = {
            m_center.x + currentRadius * std::cos(baseAngle) - (cubeSize / 2.0),
            m_center.y + currentRadius * std::sin(baseAngle) - (cubeSize / 2.0)
        };
        child->setPos(newPos);
        
        bool was = child->isHovered(), it = child->contains(pos);
        if (it && !was) child->onMouseEnter();
        else if (!it && was) child->onMouseLeave();
        if (it) child->onMouseMove(pos);
    }
    
    if (g_pUIManager) g_pUIManager->damageUI();
}
