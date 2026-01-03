#include "label.hpp"
#include <pango/pangocairo.h>

Label::Label(
    const Vector2D& pos,
    const std::string& text,
    const CHyprColor& color,
    int fontSize)
    : m_text(text), m_color(color), m_fontSize(fontSize) {
    setPos(pos);
    // Calculate approximate size based on text length
    m_size = Vector2D(text.length() * fontSize * 0.6, fontSize * 1.2);
}

void Label::draw(cairo_t* cr) {
    cairo_set_source_rgba(cr, m_color.r, m_color.g, m_color.b, m_color.a);
    cairo_move_to(cr, m_pos.x, m_pos.y);
    
    PangoLayout* layout = pango_cairo_create_layout(cr);
    
    // Set font
    PangoFontDescription* desc = pango_font_description_from_string(
        ("Sans " + std::to_string(m_fontSize)).c_str());
    pango_layout_set_font_description(layout, desc);
    pango_font_description_free(desc);
    
    pango_layout_set_text(layout, m_text.c_str(), -1);
    pango_cairo_show_layout(cr, layout);
    g_object_unref(layout);
}

void Label::setText(const std::string& text) {
    m_text = text;
}

void Label::setColor(const CHyprColor& color) {
    m_color = color;
}
