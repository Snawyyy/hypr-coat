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

#include "modules/preset-picker.hpp"

UIManager::UIManager() {
    // Add the dynamic Preset Picker module
    addElement(std::make_shared<PresetPicker>());
}

UIManager::~UIManager() {
    if (m_pCairoContext) cairo_destroy(m_pCairoContext);
    if (m_pCairoSurface) cairo_surface_destroy(m_pCairoSurface);
}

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
                std::lock_guard<std::mutex> lock(m_mutex);
                for (auto& el : m_elements) {
                    if (!el) continue;
                    Vector2D pos = el->getPos();
                    Vector2D size = el->getSize();
                    CBox uiBox = {pMon->m_position.x + pos.x, pMon->m_position.y + pos.y, size.x, size.y};
                    g_pHyprRenderer->damageBox(uiBox);
                }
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
    
    if (m_textureDirty) {
        if (!m_pCairoSurface || cairo_image_surface_get_width(m_pCairoSurface) != w || cairo_image_surface_get_height(m_pCairoSurface) != h) {
            if (m_pCairoContext) cairo_destroy(m_pCairoContext);
            if (m_pCairoSurface) cairo_surface_destroy(m_pCairoSurface);
            
            m_pCairoSurface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
            m_pCairoContext = cairo_create(m_pCairoSurface);
        }

        // Clear background (transparent)
        cairo_set_source_rgba(m_pCairoContext, 0, 0, 0, 0); 
        cairo_set_operator(m_pCairoContext, CAIRO_OPERATOR_CLEAR);
        cairo_paint(m_pCairoContext);
        cairo_set_operator(m_pCairoContext, CAIRO_OPERATOR_OVER);
        
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            // Draw elements
            for (auto& el : m_elements) {
                if (el) el->draw(m_pCairoContext);
            }
        }
        
        cairo_surface_flush(m_pCairoSurface);
        unsigned char* data = cairo_image_surface_get_data(m_pCairoSurface);
        
        if (!m_renderer) {
            m_renderer = std::make_unique<Renderer>();
        }
        
        m_renderer->updateTexture(data, w, h);
        m_textureDirty = false;
    }
    
    if (m_renderer) {
        m_renderer->render(w, h);
    }
}

void UIManager::addElement(std::shared_ptr<Element> element) {
    m_elements.push_back(element);
}

CBox UIManager::getFullBounds() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_elements.empty()) return {0, 0, 0, 0};
    
    double minX = 1e9, minY = 1e9, maxX = -1e9, maxY = -1e9;
    for (auto& el : m_elements) {
        if (!el) continue;
        Vector2D pos = el->getPos();
        Vector2D size = el->getSize();
        minX = std::min(minX, pos.x);
        minY = std::min(minY, pos.y);
        maxX = std::max(maxX, pos.x + size.x);
        maxY = std::max(maxY, pos.y + size.y);
    }
    
    return {minX, minY, maxX - minX, maxY - minY};
}

void UIManager::damageUI() {
    // Set flag to request damage on next render
    m_needsDamage = true;
    m_textureDirty = true;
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
            el->onMouseMove(localPos);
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

