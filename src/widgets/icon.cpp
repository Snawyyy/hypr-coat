#include "element.hpp"

class Icon : public Element {
public:
    Icon(const Vector2D& pos, const std::string& path) : m_path(path) {
        setPos(pos);
    }

    void draw(cairo_t* /*cr*/) override {
        // Load image using Cairo/GDK or stb_image and draw
    }
private:
    std::string m_path;
};
