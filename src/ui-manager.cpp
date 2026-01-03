#include "ui-manager.hpp"
#include "pass-element.hpp"
#include <hyprland/src/Compositor.hpp>
#include <hyprland/src/render/Renderer.hpp>
#include <hyprland/src/plugins/PluginAPI.hpp>
#include <hyprland/src/managers/input/InputManager.hpp>
#include <hyprland/src/helpers/Monitor.hpp>
#include "renderer.hpp"
#include "widgets/box.hpp"
#include "widgets/button.hpp"
#include <hyprland/src/debug/Log.hpp>
#include <cairo/cairo.h>

std::unique_ptr<UIManager> g_pUIManager;

UIManager::UIManager() {
    // Panel background with rounded corners
    auto panel = std::make_shared<Box>(
        Vector2D(500, 10),
        Vector2D(260, 50),
        CHyprColor(0.1, 0.1, 0.15, 0.9),
        12.0f);
    addElement(panel);
    
    // Music Button
    addElement(std::make_shared<Button>(
        Vector2D(510, 15),
        Vector2D(115, 40),
        CHyprColor(0.2, 0.5, 0.3, 1.0),
        "Music",
        [](){
            HyprlandAPI::invokeHyprctlCommand(
                "dispatch", "exec easyeffects -l Music");
        },
        8.0f));
    
    // Gaming Button
    addElement(std::make_shared<Button>(
        Vector2D(635, 15),
        Vector2D(115, 40),
        CHyprColor(0.5, 0.2, 0.3, 1.0),
        "Gaming",
        [](){
            HyprlandAPI::invokeHyprctlCommand(
                "dispatch", "exec easyeffects -l Gaming");
        },
        8.0f));
}

UIManager::~UIManager() {}

static void onRender(void* self, SCallbackInfo& info, std::any data) {
    if (!g_pUIManager) return;
    
    try {
        // Check render stage - render at RENDER_POST_WINDOWS (before cursor)
        // Cursor is rendered AFTER RENDER_POST_WINDOWS and BEFORE RENDER_LAST_MOMENT
        auto stage = std::any_cast<eRenderStage>(data);
        if (stage != RENDER_POST_WINDOWS) return;
        
        // Check if we should render on this monitor (set by preRender)
        if (!g_pUIManager->shouldRenderOnCurrentMonitor()) return;
        
        g_pUIManager->render();
    } catch (const std::bad_any_cast& e) {
        // Type mismatch - silently ignore
    }
}

static void onPreRender(void* self, SCallbackInfo& info, std::any data) {
    if (!g_pUIManager) return;
    
    try {
        // preRender passes PHLMONITOR
        auto pMonitor = std::any_cast<PHLMONITOR>(data);
        if (pMonitor) {
            g_pUIManager->setCurrentMonitor(pMonitor);
        }
    } catch (const std::bad_any_cast& e) {
        // Type mismatch - silently ignore
    }
}

static void onMouseButtonHook(void* self, SCallbackInfo& info, std::any data) {
    if (!g_pUIManager) return;
    
    // Get mouse position
    Vector2D mousePos = g_pInputManager->getMouseCoordsInternal();
    
    // Treat any click as a press then release
    g_pUIManager->onMouseClick(mousePos, 0, true);
    g_pUIManager->onMouseClick(mousePos, 0, false);
}

static void onMouseMoveHook(void* self, SCallbackInfo& info, std::any data) {
    if (!g_pUIManager) return;
    Vector2D mousePos = g_pInputManager->getMouseCoordsInternal();
    g_pUIManager->onMouseMove(mousePos);
}

void UIManager::init() {
    Debug::log(LOG, "[HYPR-COAT] UIManager::init() called");
    m_preRenderHook = HyprlandAPI::registerCallbackDynamic(
        PHANDLE, "preRender", onPreRender);
    m_renderHook = HyprlandAPI::registerCallbackDynamic(
        PHANDLE, "render", onRender);
    m_mouseButtonHook = HyprlandAPI::registerCallbackDynamic(
        PHANDLE, "mouseButton", onMouseButtonHook);
    m_mouseMoveHook = HyprlandAPI::registerCallbackDynamic(
        PHANDLE, "mouseMove", onMouseMoveHook);
}

void UIManager::setCurrentMonitor(PHLMONITOR pMonitor) {
    m_currentFrameMonitor = pMonitor;
}

bool UIManager::shouldRenderOnCurrentMonitor() const {
    // Only render on primary monitor (ID 0)
    if (!m_currentFrameMonitor) return false;
    return m_currentFrameMonitor->m_id == 0;
}

void UIManager::render() {
    // Request damage for UI area if needed
    if (m_needsDamage) {
        // damageBox expects GLOBAL coordinates
        // Get monitor 0's position and add to local UI coords
        if (!g_pCompositor->m_monitors.empty()) {
            auto pMon = g_pCompositor->m_monitors[0];
            if (pMon) {
                double globalX = pMon->m_position.x + 500;
                double globalY = pMon->m_position.y + 10;
                CBox uiBox = {globalX, globalY, 260, 50};
                g_pHyprRenderer->damageBox(uiBox);
            }
        }
        m_needsDamage = false;
    }
    
    // Add pass element to render queue
    CoatPassElement::SCoatData data;
    data.manager = this;
    data.a = 1.0f;
    g_pHyprRenderer->m_renderPass.add(makeUnique<CoatPassElement>(data));
}

void UIManager::renderPass(PHLMONITOR pMonitor, float alpha) {
    if (!pMonitor) return;

    int w = pMonitor->m_size.x;
    int h = pMonitor->m_size.y;
    
    // Create Cairo Surface
    cairo_surface_t* surface = cairo_image_surface_create(
        CAIRO_FORMAT_ARGB32, w, h);
    if (cairo_surface_status(surface) != CAIRO_STATUS_SUCCESS) {
        Debug::log(ERR, "[HYPR-COAT] Failed to create cairo surface");
        cairo_surface_destroy(surface);
        return;
    }

    cairo_t* cr = cairo_create(surface);
    
    // Clear background (transparent)
    cairo_set_source_rgba(cr, 0, 0, 0, 0); 
    cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
    cairo_paint(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
    
    // Draw elements
    for (auto& el : m_elements) {
        el->draw(cr);
    }
    
    cairo_destroy(cr);
    cairo_surface_flush(surface);
    
    unsigned char* data = cairo_image_surface_get_data(surface);
    
    if (!m_renderer) {
        m_renderer = std::make_unique<Renderer>();
    }
    
    m_renderer->updateTexture(data, w, h);
    m_renderer->render(w, h);
    
    cairo_surface_destroy(surface);
}

void UIManager::addElement(std::shared_ptr<Element> element) {
    m_elements.push_back(element);
}

void UIManager::damageUI() {
    // Set flag to request damage on next render
    m_needsDamage = true;
}

Vector2D UIManager::globalToLocal(const Vector2D& globalPos) const {
    // Convert global mouse position to monitor-local coordinates
    // Get the target monitor (ID 0)
    if (g_pCompositor->m_monitors.empty()) return globalPos;
    
    auto pMonitor = g_pCompositor->m_monitors[0];
    if (!pMonitor) return globalPos;
    
    // Subtract monitor's global position
    return {
        globalPos.x - pMonitor->m_position.x,
        globalPos.y - pMonitor->m_position.y
    };
}

void UIManager::onMouseMove(const Vector2D& pos) {
    // Convert global to local coordinates
    Vector2D localPos = globalToLocal(pos);
    
    bool needsDamage = false;
    
    for (auto& el : m_elements) {
        bool wasHovered = el->isHovered(); 
        if (el->contains(localPos)) {
            if (!wasHovered) {
                el->onMouseEnter();
                needsDamage = true;
            }
        } else {
            if (wasHovered) {
                el->onMouseLeave();
                needsDamage = true;
            }
        }
    }
    
    // Request redraw of UI area when hover state changes
    if (needsDamage) {
        damageUI();
    }
}

void UIManager::onMouseClick(
    const Vector2D& pos, int button, bool press) {
    // Convert global to local coordinates
    Vector2D localPos = globalToLocal(pos);
    
    for (auto& el : m_elements) {
        if (el->contains(localPos)) {
            if (press) el->onMouseDown(localPos);
            else el->onMouseUp(localPos);
            return;
        }
    }
}

