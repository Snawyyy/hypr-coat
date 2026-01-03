#include "button.hpp"
#include "../ui-manager.hpp"
#include <pango/pangocairo.h>
#include <cmath>

Button::Button(
    const Vector2D& pos,
    const Vector2D& size,
    const CHyprColor& color,
    const std::string& label,
    Callback onClick,
    float borderRadius)
    : m_color(color),
      m_label(label),
      m_onClick(onClick),
      m_borderRadius(borderRadius) {
    setPos(pos);
    setSize(size);
}

void Button::drawRoundedRect(
    cairo_t* cr, double x, double y, double w, double h, double r) {
    // Clamp radius to half the smallest dimension
    r = std::min(r, std::min(w / 2.0, h / 2.0));
    
    cairo_new_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -M_PI / 2, 0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, M_PI / 2);
    cairo_arc(cr, x + r, y + h - r, r, M_PI / 2, M_PI);
    cairo_arc(cr, x + r, y + r, r, M_PI, 3 * M_PI / 2);
    cairo_close_path(cr);
}

void Button::draw(cairo_t* cr) {
    // Determine color based on state
    float brightnessMultiplier = 1.0f;
    if (m_pressed) {
        brightnessMultiplier = 0.7f;  // Darker when pressed
    } else if (m_hovered) {
        brightnessMultiplier = 1.2f;  // Brighter when hovered
    }
    
    cairo_set_source_rgba(
        cr,
        m_color.r * brightnessMultiplier,
        m_color.g * brightnessMultiplier,
        m_color.b * brightnessMultiplier,
        m_color.a);
    
    // Draw rounded rectangle
    drawRoundedRect(cr, m_pos.x, m_pos.y, m_size.x, m_size.y, m_borderRadius);
    cairo_fill(cr);
    
    // Draw text label centered
    if (!m_label.empty()) {
        cairo_set_source_rgba(cr, 1, 1, 1, 1);  // White text
        
        PangoLayout* layout = pango_cairo_create_layout(cr);
        PangoFontDescription* desc = pango_font_description_from_string("Sans Bold 12");
        pango_layout_set_font_description(layout, desc);
        pango_font_description_free(desc);
        
        pango_layout_set_text(layout, m_label.c_str(), -1);
        
        // Get text dimensions for centering
        int textWidth, textHeight;
        pango_layout_get_pixel_size(layout, &textWidth, &textHeight);
        
        double textX = m_pos.x + (m_size.x - textWidth) / 2.0;
        double textY = m_pos.y + (m_size.y - textHeight) / 2.0;
        
        cairo_move_to(cr, textX, textY);
        pango_cairo_show_layout(cr, layout);
        g_object_unref(layout);
    }
}

bool Button::onMouseDown(const Vector2D& pos) {
    m_pressed = true;
    if (g_pUIManager) g_pUIManager->damageUI();
    return true;
}

bool Button::onMouseUp(const Vector2D& pos) {
    if (m_pressed && contains(pos) && m_onClick) {
        m_onClick();
    }
    m_pressed = false;
    if (g_pUIManager) g_pUIManager->damageUI();
    return true;
}

void Button::onMouseEnter() {
    m_hovered = true;
    if (g_pUIManager) g_pUIManager->damageUI();
}

void Button::onMouseLeave() {
    m_hovered = false;
    m_pressed = false;
    if (g_pUIManager) g_pUIManager->damageUI();
}
