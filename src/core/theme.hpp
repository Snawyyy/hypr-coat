#pragma once

#include <hyprland/src/helpers/Color.hpp>
#include <string>

/**
 * Centralized theming system for hypr-coat widgets.
 * Meyer's singleton - thread-safe, no raw new/delete.
 */
class Theme {
 public:
  static Theme& get() {
    static Theme instance;
    return instance;
  }

  // Delete copy/move
  Theme(const Theme&) = delete;
  Theme& operator=(const Theme&) = delete;
  Theme(Theme&&) = delete;
  Theme& operator=(Theme&&) = delete;

  // Colors
  CHyprColor primary{1.0f, 0.7f, 0.0f, 1.0f};      // Gold
  CHyprColor secondary{0.3f, 0.3f, 0.3f, 0.95f};   // Dark gray
  CHyprColor background{0.1f, 0.1f, 0.1f, 0.9f};   // Near black
  CHyprColor text{1.0f, 1.0f, 1.0f, 1.0f};         // White
  CHyprColor accent{1.0f, 0.5f, 0.0f, 1.0f};       // Orange
  CHyprColor success{0.3f, 0.8f, 0.3f, 1.0f};      // Green
  CHyprColor error{0.9f, 0.2f, 0.2f, 1.0f};        // Red

  // Geometry
  float borderRadius = 8.0f;
  float padding = 8.0f;
  float margin = 4.0f;
  float borderWidth = 1.0f;

  // Typography
  std::string fontFamily = "Sans Bold";
  int fontSize = 10;

  // Animation
  int animationDurationMs = 200;
  float animationEasing = 0.4f;  // Ease-out factor

 private:
  Theme() = default;
};
