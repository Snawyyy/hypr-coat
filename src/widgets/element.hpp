#pragma once

#include <hyprland/src/includes.hpp>
#include <vector>
#include <memory>
#include <functional>
#include <cairo/cairo.h>

class Element {
public:
    virtual ~Element() = default;

    virtual void draw(cairo_t* cr) = 0;
    
    bool isHovered() const { return m_hovered; }
    virtual bool onMouseDown(const Vector2D& pos) { return false; }
    virtual bool onMouseUp(const Vector2D& pos) { return false; }
    virtual void onMouseMove(const Vector2D& pos) {}
    virtual void onMouseEnter() {}
    virtual void onMouseLeave() {}

    bool contains(const Vector2D& pos) {
        return pos.x >= m_pos.x && pos.x <= m_pos.x + m_size.x &&
               pos.y >= m_pos.y && pos.y <= m_pos.y + m_size.y;
    }

    void setPos(const Vector2D& pos) { m_pos = pos; }
    void setSize(const Vector2D& size) { m_size = size; }
    
    Vector2D getPos() const { return m_pos; }
    Vector2D getSize() const { return m_size; }

protected:
    Vector2D m_pos = {0, 0};
    Vector2D m_size = {0, 0};
    bool m_hovered = false;
};
