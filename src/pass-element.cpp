#include "pass-element.hpp"
#include "ui-manager.hpp"
#include <hyprland/src/render/OpenGL.hpp>

CoatPassElement::CoatPassElement(const SCoatData& data)
    : m_data(data) {}

void CoatPassElement::draw(const CRegion& /*damage*/) {
  if (m_data.manager && m_data.pMonitor) {
    m_data.manager->renderPass(m_data.pMonitor, m_data.a);
  }
}

bool CoatPassElement::needsLiveBlur() {
  return false;
}

bool CoatPassElement::needsPrecomputeBlur() {
  return false;
}

std::optional<CBox> CoatPassElement::boundingBox() {
  if (m_data.manager && m_data.pMonitor) {
    CBox bounds = m_data.manager->getFullBounds(m_data.pMonitor);
    // Add margin to prevent clipping when windows overlap the edges
    bounds.x -= 4;
    bounds.y -= 4;
    bounds.width += 8;
    bounds.height += 8;
    return bounds;
  }
  return std::nullopt;
}
