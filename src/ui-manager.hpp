#pragma once

#include <memory>
#include <vector>
#include <mutex>
#include <cairo/cairo.h>
#include <hyprland/src/includes.hpp>
#include <hyprland/src/SharedDefs.hpp>
#include <hyprland/src/helpers/memory/Memory.hpp>
#include <hyprland/src/helpers/Monitor.hpp>
#include "widgets/element.hpp"
#include "renderer.hpp"
#include "helpers/cairo-wrappers.hpp" // NEW

extern void* PHANDLE;

class UIManager {
public:
    UIManager();
    ~UIManager();

    void init();
    void render(PHLMONITOR pMonitor); 
    void renderPass(PHLMONITOR pMonitor, float alpha);  // Actual rendering
    void damageUI(PHLMONITOR pMonitor = nullptr);  // Request redraw of UI area
    void onMonitorLayoutChanged();
    
    // Input handling
    void onMouseMove(const Vector2D& pos);
    void onMouseClick(const Vector2D& pos, int button, bool press);
    Vector2D globalToLocal(const Vector2D& globalPos, PHLMONITOR pMonitor) const;

    void addElement(std::shared_ptr<Element> element);
    CBox getFullBounds(PHLMONITOR pMonitor) const;
    
    void setClickThrough(bool ct);
    bool isClickThrough() const;
    void toggleElement(const std::string& name);

private:
    std::vector<std::shared_ptr<Element>> m_elements;
    mutable std::mutex m_mutex;
    
    // Hooks
    SP<HOOK_CALLBACK_FN> m_renderHook;
    SP<HOOK_CALLBACK_FN> m_preRenderHook;
    SP<HOOK_CALLBACK_FN> m_mouseMoveHook;
    SP<HOOK_CALLBACK_FN> m_mouseButtonHook;
    
    std::unique_ptr<Renderer> m_renderer;
    bool m_needsDamage = true;
    bool m_textureDirty = true;
    bool m_clickThrough = true;
    
    UniqueCairoSurface m_pCairoSurface;
    UniqueCairoContext m_pCairoContext;
    
    // Monitor tracking for per-frame rendering
    PHLMONITOR m_currentFrameMonitor = nullptr;
};

extern std::unique_ptr<UIManager> g_pUIManager;
