#pragma once
#include "element.hpp"
#include <hyprland/src/helpers/Color.hpp>

class Box : public Element {
public:
    Box(
        const Vector2D& pos,
        const Vector2D& size,
        const CHyprColor& color,
        float borderRadius = 12.0f);

    void draw(cairo_t* cr) override;

private:
    void drawRoundedRect(
        cairo_t* cr, double x, double y, double w, double h, double r);

    CHyprColor m_color;
    float m_borderRadius;
};
