#pragma once

#include <memory>
#include <vector>
#include <hyprland/src/includes.hpp>
#include <hyprland/src/helpers/memory/Memory.hpp>
#include "widgets/element.hpp"
#include "renderer.hpp"

extern void* PHANDLE;

class UIManager {
public:
    UIManager();
    ~UIManager();

    void init();
    void render();  // Adds pass element to render queue
    void renderPass(PHLMONITOR pMonitor, float alpha);  // Actual rendering
    void damageUI();  // Request redraw of UI area
    void onMonitorLayoutChanged();
    
    // Input handling
    void onMouseMove(const Vector2D& pos);
    void onMouseClick(const Vector2D& pos, int button, bool press);

    void addElement(std::shared_ptr<Element> element);

private:
    std::vector<std::shared_ptr<Element>> m_elements;
    
    // Hooks
    SP<HOOK_CALLBACK_FN> m_renderHook;
    SP<HOOK_CALLBACK_FN> m_mouseMoveHook;
    SP<HOOK_CALLBACK_FN> m_mouseButtonHook;
    
    std::unique_ptr<Renderer> m_renderer;
    bool m_needsDamage = true;  // Start with damage needed
};

extern std::unique_ptr<UIManager> g_pUIManager;
