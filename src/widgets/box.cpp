#include "box.hpp"
#include <cmath>

Box::Box(
    const Vector2D& pos,
    const Vector2D& size,
    const CHyprColor& color,
    float borderRadius)
    : m_color(color), m_borderRadius(borderRadius) {
    setPos(pos);
    setSize(size);
}

void Box::drawRoundedRect(
    cairo_t* cr, double x, double y, double w, double h, double r) {
    r = std::min(r, std::min(w / 2.0, h / 2.0));
    
    cairo_new_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -M_PI / 2, 0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, M_PI / 2);
    cairo_arc(cr, x + r, y + h - r, r, M_PI / 2, M_PI);
    cairo_arc(cr, x + r, y + r, r, M_PI, 3 * M_PI / 2);
    cairo_close_path(cr);
}

void Box::draw(cairo_t* cr) {
    cairo_set_source_rgba(cr, m_color.r, m_color.g, m_color.b, m_color.a);
    drawRoundedRect(cr, m_pos.x, m_pos.y, m_size.x, m_size.y, m_borderRadius);
    cairo_fill(cr);
}
