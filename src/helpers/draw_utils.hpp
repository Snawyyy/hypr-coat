#pragma once
#include <cairo/cairo.h>
#include <string>
#include <hyprutils/math/Vector2D.hpp>
#include <vector>

namespace DrawUtils {
    using namespace Hyprutils::Math;
    
    // RAII for cairo_pattern_t
    struct CairoPatternDeleter {
        void operator()(cairo_pattern_t* p) { cairo_pattern_destroy(p); }
    };
    
    // Renders text curved along a radius logic
    void renderCurvedText(cairo_t* cr, const std::string& text, Vector2D center, float radius, float midAngle);
}
