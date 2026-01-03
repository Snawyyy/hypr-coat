#pragma once

#include <hyprland/src/render/pass/PassElement.hpp>
#include <hyprland/src/helpers/Monitor.hpp>

class UIManager;

/**
 * Custom render pass element for HyprCoat UI overlay.
 * Ensures rendering happens at the correct point in the pipeline.
 */
class CoatPassElement : public IPassElement {
 public:
  struct SCoatData {
    UIManager* manager = nullptr;
    PHLMONITOR pMonitor = nullptr;
    float a = 1.0f;
  };

  explicit CoatPassElement(const SCoatData& data);
  virtual ~CoatPassElement() = default;

  virtual void draw(const CRegion& damage) override;
  virtual bool needsLiveBlur() override;
  virtual bool needsPrecomputeBlur() override;
  virtual std::optional<CBox> boundingBox() override;

  virtual const char* passName() override {
    return "CoatPassElement";
  }

 private:
  SCoatData m_data;
};
