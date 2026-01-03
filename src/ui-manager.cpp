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
    if (g_pUIManager) {
        g_pUIManager->render();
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
    m_renderHook = HyprlandAPI::registerCallbackDynamic(
        PHANDLE, "render", onRender);
    m_mouseButtonHook = HyprlandAPI::registerCallbackDynamic(
        PHANDLE, "mouseButton", onMouseButtonHook);
    m_mouseMoveHook = HyprlandAPI::registerCallbackDynamic(
        PHANDLE, "mouseMove", onMouseMoveHook);
}

void UIManager::render() {
    // Request damage for UI area if needed
    if (m_needsDamage) {
        CBox uiBox = {500, 10, 260, 50};
        g_pHyprRenderer->damageBox(uiBox);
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

void UIManager::onMouseMove(const Vector2D& pos) {
    bool needsDamage = false;
    
    for (auto& el : m_elements) {
        bool wasHovered = el->isHovered(); 
        if (el->contains(pos)) {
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
    for (auto& el : m_elements) {
        if (el->contains(pos)) {
            if (press) el->onMouseDown(pos);
            else el->onMouseUp(pos);
            return;
        }
    }
}
