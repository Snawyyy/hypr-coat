cmake_minimum_required(VERSION 3.19)
project(hypr-coat)

set(CMAKE_CXX_STANDARD 23)

# Enable compiler warnings for better code quality
add_compile_options(-Wall -Wextra -Wpedantic)
include_directories(
  /usr/include/hyprland
  /usr/include/pixman-1
  /usr/include/libdrm
  /usr/include/hyprland/protocols
  /usr/include/cairo
  /usr/include/pango-1.0
  /usr/include/glib-2.0
  /usr/lib/glib-2.0/include
  /usr/include/harfbuzz
  /usr/include/freetype2
  src
)

set(SOURCES
  src/main.cpp
  src/renderer.cpp
  src/ui-manager.cpp
  src/pass-element.cpp
  src/core/layout.cpp
  src/widgets/element.cpp
  src/widgets/box.cpp
  src/widgets/button.cpp
  src/widgets/label.cpp
  src/widgets/icon.cpp
  src/widgets/panel.cpp
  src/widgets/radial-menu.cpp
  src/widgets/slider.cpp
  src/widgets/toggle.cpp
  src/helpers/draw_utils.cpp
  src/modules/preset-picker.cpp
  src/managers/asset-manager.cpp
)

add_library(hypr-coat SHARED ${SOURCES})

target_link_libraries(hypr-coat
  stdc++
  pixman-1
  drm
  GLESv2
  cairo
  pangocairo-1.0
  pango-1.0
  gobject-2.0
  glib-2.0
  wayland-server
)

set_target_properties(hypr-coat PROPERTIES PREFIX "")
