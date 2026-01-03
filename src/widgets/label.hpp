#pragma once
#include "element.hpp"
#include <hyprland/src/helpers/Color.hpp>
#include <string>

class Label : public Element {
public:
    Label(
        const Vector2D& pos,
        const std::string& text,
        const CHyprColor& color = CHyprColor(1, 1, 1, 1),
        int fontSize = 14);

    void draw(cairo_t* cr) override;
    void setText(const std::string& text);
    void setColor(const CHyprColor& color);

private:
    std::string m_text;
    CHyprColor m_color;
    int m_fontSize;
};
