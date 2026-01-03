#include "preset-picker.hpp"
#include "../widgets/box.hpp"
#include "../widgets/button.hpp"
#include "../widgets/label.hpp"
#include <hyprland/src/Compositor.hpp>
#include <hyprland/src/helpers/Monitor.hpp>
#include <hyprland/src/plugins/PluginAPI.hpp>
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
    if (pipe(m_eventFd) != 0) {
        Debug::log(ERR, "[HYPR-COAT] Failed to create preset-picker pipe");
    } else {
        // Set read end to non-blocking
        fcntl(m_eventFd[0], F_SETFL, O_NONBLOCK);
        
        if (!g_pCompositor || !g_pCompositor->m_wlDisplay) {
            Debug::log(ERR, "[HYPR-COAT] Compositor or wlDisplay not available for event loop setup.");
            // Handle error or defer setup if possible
        } else {
            wl_event_loop* loop = wl_display_get_event_loop(g_pCompositor->m_wlDisplay);
            m_eventSource = wl_event_loop_add_fd(
                loop, m_eventFd[0], WL_EVENT_READABLE, handlePresetEvent, this);
        }
    }
    
    refreshPresets();
}

PresetPicker::~PresetPicker() {
    if (m_fetchThread.joinable()) {
        m_fetchThread.join();
    }
    if (m_eventSource) {
        wl_event_source_remove(m_eventSource);
    }
    close(m_eventFd[0]);
    close(m_eventFd[1]);
}

void PresetPicker::fetchPresetsAsync() {
    if (m_isFetching) return;
    m_isFetching = true;

    if (m_fetchThread.joinable()) m_fetchThread.join();

    m_fetchThread = std::thread([this]() {
        std::vector<std::string> presets;
        std::string cmd = "easyeffects -p";
        FILE* pipe = popen(cmd.c_str(), "r");
        
        if (pipe) {
            char buffer[128];
            bool inOutputPresets = false;
            while (fgets(buffer, sizeof(buffer), pipe) != nullptr) {
                std::string line(buffer);
                while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) line.pop_back();
                if (line.find("Output presets:") != std::string::npos) { inOutputPresets = true; continue; }
                if (line.empty()) continue;
                if (line.find("Input presets:") != std::string::npos) break;
                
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
            pclose(pipe);
        }

        // Signal completion to main thread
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
        while (read(fd, buf, sizeof(buf)) > 0); // Drain pipe
        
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
    
    if (presets.empty()) {
        presets.push_back("Loading...");
    }
    
    // Default screen center
    Vector2D screenSize = {1920, 1080}; 
    if (!g_pCompositor->m_monitors.empty() && g_pCompositor->m_monitors[0]) {
        screenSize = g_pCompositor->m_monitors[0]->m_size;
    }
    
    float buttonHeight = 40.0f;
    float buttonWidth = 200.0f;
    float padding = 10.0f;
    float headerHeight = 40.0f;
    
    float totalHeight = headerHeight + (presets.size() * (buttonHeight + padding)) + padding;
    float totalWidth = buttonWidth + (padding * 2);
    
    Vector2D centerPos = {
        std::round((screenSize.x - totalWidth) / 2.0),
        std::round((screenSize.y - totalHeight) / 2.0)
    };
    
    m_pos = centerPos;
    m_size = {totalWidth, totalHeight};

    m_children.push_back(std::make_shared<Box>(
        centerPos, Vector2D(totalWidth, totalHeight),
        CHyprColor(0.1, 0.1, 0.15, 0.95), 16.0f
    ));
    
    m_children.push_back(std::make_shared<Label>(
        Vector2D(centerPos.x + padding, centerPos.y + 10),
        "Audio Profiles", CHyprColor(0.9, 0.9, 0.9, 1.0), 16
    ));
    
    float currentY = centerPos.y + headerHeight;
    for (const auto& preset : presets) {
        m_children.push_back(std::make_shared<Button>(
            Vector2D(centerPos.x + padding, currentY),
            Vector2D(buttonWidth, buttonHeight),
            CHyprColor(0.2, 0.2, 0.25, 1.0),
            preset,
            [preset]() {
                if (preset == "Loading...") return;
                std::string cmd = "exec easyeffects -l \"" + preset + "\"";
                HyprlandAPI::invokeHyprctlCommand("dispatch", cmd);
            },
            8.0f
        ));
        currentY += buttonHeight + padding;
    }
}

void PresetPicker::refreshPresets() {
    fetchPresetsAsync();
    buildUI(); // Show "Loading..." or old content while fetching
}

void PresetPicker::draw(cairo_t* cr) {
    for (auto& child : m_children) {
        child->draw(cr);
    }
}

bool PresetPicker::onMouseDown(const Vector2D& pos) {
    // If click is outside our bounds, maybe close? 
    // For now just handle children
    if (!contains(pos)) return false;

    bool handled = false;
    for (auto& child : m_children) {
        if (child->contains(pos)) {
            if (child->onMouseDown(pos)) handled = true;
        }
    }
    return handled;
}

bool PresetPicker::onMouseUp(const Vector2D& pos) {
    bool handled = false;
    for (auto& child : m_children) {
        if (child->contains(pos)) {
            if (child->onMouseUp(pos)) handled = true;
        }
    }
    return handled;
}

void PresetPicker::onMouseEnter() {
    m_hovered = true;
}

void PresetPicker::onMouseLeave() {
    m_hovered = false;
    for (auto& child : m_children) {
        if (child->isHovered()) {
           child->onMouseLeave();
        }
    }
}

void PresetPicker::onMouseMove(const Vector2D& pos) {
    if (!contains(pos)) return;
    
    for (auto& child : m_children) {
        bool childWasHovered = child->isHovered();
        bool childContains = child->contains(pos);
        
        if (childContains) {
            if (!childWasHovered) {
                child->onMouseEnter();
            }
            child->onMouseMove(pos);
        } else {
            if (childWasHovered) {
                child->onMouseLeave();
            }
        }
    }
}
