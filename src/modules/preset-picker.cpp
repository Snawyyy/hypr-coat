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

PresetPicker::PresetPicker() {
    refreshPresets();
}

std::vector<std::string> PresetPicker::fetchPresets() {
    std::vector<std::string> presets;
    // FIXME: popen on main thread freezes Hyprland if execution is slow.
    // Making this hardcoded for now to restore stability.
    presets.push_back("Normal");
    presets.push_back("Movie");
    presets.push_back("Music");
    return presets;
}

void PresetPicker::buildUI() {
    m_children.clear();
    auto presets = fetchPresets();
    
    // Default screen center (fallback)
    Vector2D screenSize = {1920, 1080}; 
    if (!g_pCompositor->m_monitors.empty() && g_pCompositor->m_monitors[0]) {
        screenSize = g_pCompositor->m_monitors[0]->m_size;
    }
    
    // Layout constants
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
    
    // Update self dimensions to match content (composite element)
    m_pos = centerPos;
    m_size = {totalWidth, totalHeight};

    // Background Window
    m_children.push_back(std::make_shared<Box>(
        centerPos,
        Vector2D(totalWidth, totalHeight),
        CHyprColor(0.1, 0.1, 0.15, 0.95), // Dark background
        16.0f
    ));
    
    // Title
    // Center title text approximately
    // Label doesn't support auto-centering easily without width, but let's try
    m_children.push_back(std::make_shared<Label>(
        Vector2D(centerPos.x + padding, centerPos.y + 10),
        "Audio Profiles",
        CHyprColor(0.9, 0.9, 0.9, 1.0),
        16
    ));
    
    float currentY = centerPos.y + headerHeight;
    
    for (const auto& preset : presets) {
        m_children.push_back(std::make_shared<Button>(
            Vector2D(centerPos.x + padding, currentY),
            Vector2D(buttonWidth, buttonHeight),
            CHyprColor(0.2, 0.2, 0.25, 1.0), // Button color
            preset,
            [preset]() {
                std::string cmd = "exec easyeffects -l \"" + preset + "\"";
                HyprlandAPI::invokeHyprctlCommand("dispatch", cmd);
            },
            8.0f
        ));
        currentY += buttonHeight + padding;
    }
}

void PresetPicker::refreshPresets() {
    buildUI();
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
