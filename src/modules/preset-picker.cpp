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
    return ((PresetPicker*)data)->onEvent(fd, mask);
}

PresetPicker::PresetPicker() {
    this->setVisible(false);
    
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
    if (m_fetchThread.joinable()) m_fetchThread.join();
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

    if (m_fetchThread.joinable()) m_fetchThread.join();

    m_fetchThread = std::thread([this]() {
        std::vector<std::string> presets;
        FILE* p = popen("easyeffects -p", "r");
        if (p) {
            char buffer[128];
            bool inOutputPresets = false;
            while (fgets(buffer, sizeof(buffer), p) != nullptr) {
                std::string line(buffer);
                while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) line.pop_back();
                if (line.find("Output presets:") != std::string::npos) { inOutputPresets = true; continue; }
                if (line.empty() || line.find("Input presets:") != std::string::npos) {
                    if (inOutputPresets && line.find("Input presets:") != std::string::npos) break;
                    continue;
                }
                if (inOutputPresets) {
                    std::stringstream ss(line);
                    int id;
                    if (ss >> id) {
                        size_t idPos = line.find(std::to_string(id));
                        size_t nameStart = line.find_first_not_of(" \t", idPos + std::to_string(id).length());
                        if (nameStart != std::string::npos) presets.push_back(line.substr(nameStart));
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
        char buf[8];
        while (read(fd, buf, sizeof(buf)) > 0);
        buildUI();
        if (g_pUIManager) g_pUIManager->damageUI();
    }
    return 0;
}

void PresetPicker::buildUI() {
    m_children.clear();
    
    std::vector<std::string> presets;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        presets = m_fetchedPresets;
    }

    if (presets.empty()) presets.push_back("Loading...");
    
    Vector2D center = m_center;
    float radius = 120.0f; // Smaller radius
    float buttonWidth = 140.0f;
    float buttonHeight = 35.0f;
    
    m_children.push_back(std::make_shared<Label>(
        Vector2D(center.x - 50, center.y - 8),
        "Audio Profiles", CHyprColor(1.0, 1.0, 1.0, 0.7), 14
    ));

    for (size_t i = 0; i < presets.size(); ++i) {
        float angle = (i * 2.0 * M_PI / presets.size()) - M_PI / 2.0;
        float x = center.x + radius * std::cos(angle) - (buttonWidth / 2.0);
        float y = center.y + radius * std::sin(angle) - (buttonHeight / 2.0);
        
        const auto& preset = presets[i];
        m_children.push_back(std::make_shared<Button>(
            Vector2D(x, y), Vector2D(buttonWidth, buttonHeight),
            CHyprColor(0.12, 0.12, 0.18, 0.95), preset,
            [this, preset]() {
                if (preset == "Loading...") return;
                std::string cmd = "exec easyeffects -l \"" + preset + "\"";
                HyprlandAPI::invokeHyprctlCommand("dispatch", cmd);
                this->setVisible(false);
                if (g_pUIManager) g_pUIManager->damageUI();
            }, 10.0f));
    }
    
    m_pos = { center.x - radius - buttonWidth, center.y - radius - buttonHeight };
    m_size = { (radius + buttonWidth) * 2, (radius + buttonHeight) * 2 };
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
    float radius = 120.0f;

    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.15);
    cairo_set_line_width(cr, 1.5);
    cairo_new_path(cr);
    cairo_arc(cr, center.x, center.y, radius, 0, 2 * M_PI);
    cairo_stroke(cr);

    for (auto& child : m_children) if (child) child->draw(cr);
}

bool PresetPicker::onMouseDown(const Vector2D& pos) {
    if (!contains(pos)) return false;
    for (auto& child : m_children) if (child && child->contains(pos) && child->onMouseDown(pos)) return true;
    return false;
}

bool PresetPicker::onMouseUp(const Vector2D& pos) {
    for (auto& child : m_children) if (child && child->contains(pos) && child->onMouseUp(pos)) return true;
    return false;
}

void PresetPicker::onMouseEnter() { m_hovered = true; }

void PresetPicker::onMouseLeave() {
    m_hovered = false;
    for (auto& child : m_children) if (child && child->isHovered()) child->onMouseLeave();
}

void PresetPicker::onMouseMove(const Vector2D& pos) {
    if (!contains(pos)) return;
    for (auto& child : m_children) {
        if (!child) continue;
        bool was = child->isHovered(), it = child->contains(pos);
        if (it && !was) child->onMouseEnter();
        else if (!it && was) child->onMouseLeave();
        if (it) child->onMouseMove(pos);
    }
}
