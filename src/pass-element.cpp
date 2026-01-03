#include "pass-element.hpp"
#include "ui-manager.hpp"
#include <hyprland/src/render/OpenGL.hpp>

CoatPassElement::CoatPassElement(const SCoatData& data)
    : m_data(data) {}

void CoatPassElement::draw(const CRegion& damage) {
  if (m_data.manager) {
    auto pMonitor = g_pHyprOpenGL->m_renderData.pMonitor.lock();
    if (pMonitor) {
      m_data.manager->renderPass(pMonitor, m_data.a);
    }
  }
}

bool CoatPassElement::needsLiveBlur() {
  return false;
}

bool CoatPassElement::needsPrecomputeBlur() {
  return false;
}

std::optional<CBox> CoatPassElement::boundingBox() {
  if (m_data.manager) {
    return m_data.manager->getFullBounds();
  }
  return std::nullopt;
}
