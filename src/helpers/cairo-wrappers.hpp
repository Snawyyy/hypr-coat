#pragma once
#include <memory>
#include <cairo/cairo.h>

// Custom deleter for cairo_surface_t
struct CairoSurfaceDeleter {
    void operator()(cairo_surface_t* surface) const {
        if (surface) cairo_surface_destroy(surface);
    }
};

// Custom deleter for cairo_t
struct CairoContextDeleter {
    void operator()(cairo_t* cr) const {
        if (cr) cairo_destroy(cr);
    }
};

using UniqueCairoSurface = std::unique_ptr<cairo_surface_t, CairoSurfaceDeleter>;
using UniqueCairoContext = std::unique_ptr<cairo_t, CairoContextDeleter>;

// Helper to create a unique surface (e.g. from image)
inline UniqueCairoSurface makeUniqueCairoImageSurface(const char* filename) {
    return UniqueCairoSurface(cairo_image_surface_create_from_png(filename));
}

// Helper to create a unique surface (empty/blank)
inline UniqueCairoSurface makeUniqueCairoSurface(cairo_format_t format, int width, int height) {
    return UniqueCairoSurface(cairo_image_surface_create(format, width, height));
}

// Helper to create a unique context
inline UniqueCairoContext makeUniqueCairoContext(cairo_surface_t* surface) {
    return UniqueCairoContext(cairo_create(surface));
}
