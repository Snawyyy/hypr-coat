#pragma once
#include "element.hpp"
#include <functional>
#include <string>
#include <hyprland/src/helpers/Color.hpp>

class Button : public Element {
public:
    using Callback = std::function<void()>;

    Button(
        const Vector2D& pos,
        const Vector2D& size,
        const CHyprColor& color,
        const std::string& label,
        Callback onClick,
        float borderRadius = 8.0f);

    void draw(cairo_t* cr) override;
    bool onMouseDown(const Vector2D& pos) override;
    bool onMouseUp(const Vector2D& pos) override;
    void onMouseEnter() override;
    void onMouseLeave() override;

    void setIcons(const std::string& normal, const std::string& active) {
        m_iconPath = normal;
        m_activeIconPath = active;
    }

private:
    void drawRoundedRect(cairo_t* cr, double x, double y, double w, double h, double r);

    CHyprColor m_color;
    std::string m_label;
    Callback m_onClick;
    float m_borderRadius;
    bool m_pressed = false;
    std::string m_iconPath = "";
    std::string m_activeIconPath = "";
};

