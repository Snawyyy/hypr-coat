#include "draw_utils.hpp"
#include <pango/pangocairo.h>
#include <memory>
#include <cmath>

namespace DrawUtils {
    void renderCurvedText(cairo_t* cr, const std::string& text, Vector2D center, float radius, float midAngle) {
        cairo_save(cr);
        
        // RAII wrapper for PangoLayout
        std::unique_ptr<PangoLayout, decltype(&g_object_unref)> layout(
            pango_cairo_create_layout(cr), g_object_unref
        );
        
        // RAII wrapper for PangoFontDescription
        std::unique_ptr<PangoFontDescription, decltype(&pango_font_description_free)> desc(
            pango_font_description_from_string("Sans Bold 10"), pango_font_description_free
        );
        
        pango_layout_set_font_description(layout.get(), desc.get());

        // Calculate total width
        float totalWidth = 0;
        for (char c : text) {
            char buf[2] = {c, 0};
            pango_layout_set_text(layout.get(), buf, -1);
            int w, h;
            pango_layout_get_pixel_size(layout.get(), &w, &h);
            totalWidth += w;
        }

        float currentAngle = midAngle - (totalWidth / radius) / 2.0f;

        for (size_t i = 0; i < text.length(); ++i) {
            char buf[2] = {text[i], 0};
            pango_layout_set_text(layout.get(), buf, -1);
            
            int w, h;
            pango_layout_get_pixel_size(layout.get(), &w, &h);
            
            float charAngle = (float)w / radius;
            float drawAngle = currentAngle + charAngle / 2.0f;
            
            cairo_save(cr);
            cairo_translate(cr, center.x, center.y);
            cairo_rotate(cr, drawAngle);
            cairo_translate(cr, radius, 0); // Move out to radius using standard X-axis
            cairo_rotate(cr, M_PI / 2.0);   // Rotate 90deg to be tangent to circle
            
            cairo_move_to(cr, -w / 2.0f, -h / 2.0f);
            pango_cairo_show_layout(cr, layout.get());
            cairo_restore(cr);
            
            currentAngle += charAngle;
        }

        cairo_restore(cr);
    }
}
