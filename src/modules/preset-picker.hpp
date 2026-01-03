#pragma once
#include "../widgets/element.hpp"
#include <vector>
#include <memory>
#include <string>

class PresetPicker : public Element {
public:
    PresetPicker();
    
    // Element overrides
    void draw(cairo_t* cr) override;
    bool onMouseDown(const Vector2D& pos) override;
    bool onMouseUp(const Vector2D& pos) override;
    void onMouseEnter() override;
    void onMouseLeave() override;
    void onMouseMove(const Vector2D& pos) override;

    void refreshPresets();

private:
    std::vector<std::shared_ptr<Element>> m_children;
    std::vector<std::string> fetchPresets();
    void buildUI();
};
