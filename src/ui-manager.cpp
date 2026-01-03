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
    setClickThrough(false);
    // Add the dynamic Preset Picker module
    auto presets = std::make_shared<PresetPicker>();
    presets->setName("presets");
    addElement(presets);
}

UIManager::~UIManager() {
    // Unregister hooks first to prevent callbacks during destruction
    m_renderHook.reset();
    m_preRenderHook.reset();
    m_mouseMoveHook.reset();
    m_mouseButtonHook.reset();
    
    // Clear elements (triggers PresetPicker destructor which stops threads)
    m_elements.clear();
    
    // Now safe to destroy Cairo resources
    m_pCairoContext.reset();
    m_pCairoSurface.reset();
    m_renderer.reset();
}

static void onRender(void* /*self*/, SCallbackInfo& /*info*/, std::any data) {
    if (!g_pUIManager) return;
    
    try {
        auto stage = std::any_cast<eRenderStage>(data);
        if (stage != RENDER_POST_WINDOWS) return;
        
        auto pMonitor = g_pHyprOpenGL->m_renderData.pMonitor.lock();
        if (pMonitor) {
            g_pUIManager->render(pMonitor);
        }
    } catch (const std::bad_any_cast& e) {}
}

static void onMouseButtonHook(void* /*self*/, SCallbackInfo& info, std::any /*data*/) {
    if (!g_pUIManager) return;
    
    Vector2D mousePos = g_pInputManager->getMouseCoordsInternal();
    auto pMonitor = g_pCompositor->getMonitorFromVector(mousePos);
    
    if (!g_pUIManager->isClickThrough()) {
        CBox bounds = g_pUIManager->getFullBounds(pMonitor);
        if (bounds.containsPoint(g_pUIManager->globalToLocal(mousePos, pMonitor))) {
            info.cancelled = true;
        }
    }
    
    g_pUIManager->onMouseClick(mousePos, 0, true);
    g_pUIManager->onMouseClick(mousePos, 0, false);
}

static void onMouseMoveHook(void* /*self*/, SCallbackInfo& /*info*/, std::any /*data*/) {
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

void UIManager::render(PHLMONITOR pMonitor) {
    if (!pMonitor) return;

    bool anyVisible = false;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        for (auto& el : m_elements) {
            if (el && el->isVisible() && el->getMonitor() == pMonitor) {
                anyVisible = true;
                break;
            }
        }
    }

    if (!anyVisible) return;

    if (m_needsDamage) {
        if (m_textureDirty) {
            g_pHyprRenderer->damageMonitor(pMonitor);
        } else {
            std::lock_guard<std::mutex> lock(m_mutex);
            for (auto& el : m_elements) {
                if (el && el->isVisible() && el->getMonitor() == pMonitor) {
                    Vector2D pos = el->getPos();
                    Vector2D size = el->getSize();
                    CBox uiBox = {pMonitor->m_position.x + pos.x - 2, pMonitor->m_position.y + pos.y - 2, size.x + 4, size.y + 4};
                    g_pHyprRenderer->damageBox(uiBox);
                }
            }
        }
        m_needsDamage = false;
    }
    
    CoatPassElement::SCoatData data;
    data.manager = this;
    data.pMonitor = pMonitor;
    data.a = 1.0f;
    g_pHyprRenderer->m_renderPass.add(makeUnique<CoatPassElement>(data));
}

void UIManager::renderPass(PHLMONITOR pMonitor, float /*alpha*/) {
    if (!pMonitor) return;

    int w = pMonitor->m_size.x;
    int h = pMonitor->m_size.y;
    
    if (m_textureDirty) {
        if (!m_pCairoSurface || cairo_image_surface_get_width(m_pCairoSurface.get()) != w || cairo_image_surface_get_height(m_pCairoSurface.get()) != h) {
            // Unique pointers automatically destroy old objects when assigned new ones
            m_pCairoSurface = makeUniqueCairoSurface(CAIRO_FORMAT_ARGB32, w, h);
            m_pCairoContext = makeUniqueCairoContext(m_pCairoSurface.get());
        }

        cairo_t* cr = m_pCairoContext.get();
        cairo_set_source_rgba(cr, 0, 0, 0, 0); 
        cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
        cairo_paint(cr);
        cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
        
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            for (auto& el : m_elements) {
                if (el && el->isVisible() && el->getMonitor() == pMonitor) el->draw(cr);
            }
        }
        
        cairo_surface_flush(m_pCairoSurface.get());
        unsigned char* data = cairo_image_surface_get_data(m_pCairoSurface.get());
        if (!m_renderer) m_renderer = std::make_unique<Renderer>();
        m_renderer->updateTexture(data, w, h);
        m_textureDirty = false;
    }
    
    if (m_renderer) m_renderer->render(w, h);
}

void UIManager::addElement(std::shared_ptr<Element> element) {
    m_elements.push_back(element);
}

CBox UIManager::getFullBounds(PHLMONITOR pMonitor) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_elements.empty()) return {0, 0, 0, 0};
    
    double minX = 1e9, minY = 1e9, maxX = -1e9, maxY = -1e9;
    bool found = false;
    for (auto& el : m_elements) {
        if (!el || !el->isVisible() || el->getMonitor() != pMonitor) continue;
        Vector2D pos = el->getPos();
        Vector2D size = el->getSize();
        minX = std::min(minX, pos.x);
        minY = std::min(minY, pos.y);
        maxX = std::max(maxX, pos.x + size.x);
        maxY = std::max(maxY, pos.y + size.y);
        found = true;
    }
    
    if (!found) return {0, 0, 0, 0};
    return {minX, minY, maxX - minX, maxY - minY};
}

void UIManager::setClickThrough(bool ct) {
    m_clickThrough = ct;
}

bool UIManager::isClickThrough() const {
    return m_clickThrough;
}

void UIManager::damageUI(PHLMONITOR pMonitor) {
    m_needsDamage = true;
    m_textureDirty = true;
    if (pMonitor) g_pHyprRenderer->damageMonitor(pMonitor);
    else {
        for (auto& m : g_pCompositor->m_monitors) if (m) g_pHyprRenderer->damageMonitor(m);
    }
}

Vector2D UIManager::globalToLocal(const Vector2D& globalPos, PHLMONITOR pMonitor) const {
    if (!pMonitor) return globalPos;
    return { globalPos.x - pMonitor->m_position.x, globalPos.y - pMonitor->m_position.y };
}

void UIManager::onMouseMove(const Vector2D& pos) {
    auto pMonitor = g_pCompositor->getMonitorFromVector(pos);
    if (!pMonitor) return;

    Vector2D localPos = globalToLocal(pos, pMonitor);
    bool needsDamage = false;
    
    for (auto& el : m_elements) {
        if (!el || !el->isVisible() || el->getMonitor() != pMonitor) continue;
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
    
    if (needsDamage) damageUI(pMonitor);
}

void UIManager::onMouseClick(const Vector2D& pos, int /*button*/, bool press) {
    auto pMonitor = g_pCompositor->getMonitorFromVector(pos);
    if (!pMonitor) return;

    Vector2D localPos = globalToLocal(pos, pMonitor);
    for (auto& el : m_elements) {
        if (el && el->isVisible() && el->getMonitor() == pMonitor && el->contains(localPos)) {
            if (press) el->onMouseDown(localPos);
            else el->onMouseUp(localPos);
            return;
        }
    }
}

void UIManager::toggleElement(const std::string& name) {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto& el : m_elements) {
        if (el && el->getName() == name) {
            el->toggle();
            break;
        }
    }
    m_needsDamage = true;
    m_textureDirty = true;
}
