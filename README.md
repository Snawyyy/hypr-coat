# HyprCoat
A modular overlay shell for Hyprland that provides interactive widgets and radial menus.

## Overview
HyprCoat (Hyprland Coating) is a plugin that renders interactive C++ widgets directly onto the Hyprland compositor. Unlike simple static overlays, HyprCoat elements are fully interactive, supporting mouse hover, clicks, and gestures.

The current implementation features a **Radial Preset Picker** for **EasyEffects**, allowing you to quickly switch audio profiles on the fly.

## Features
- **Radial Menus**: A robust engine for creating circular, gesture-based menus.
- **EasyEffects Integration**: Automatically fetches and displays your EasyEffects presets.
- **Gesture Control**: Supports "fling" gestures—move your mouse quickly past a threshold to trigger an action without clicking.
- **Visuals**: Smooth animations, dynamic gradients, and tether lines that react to cursor proximity.

## Usage
The plugin registers a new dispatcher command to open the menu.

### Configuration
Bind a key to toggle the picker:
```ini
bind = SUPERALT, E, hyprcoat:toggle, presets
```

### EasyEffects Picker
1.  Press your bind to open the menu at your cursor location.
2.  Your available EasyEffects presets will appear in a circle.
3.  **To Select**:
    *   **Click**: Left-click on any preset icon.
    *   **Fling**: Quickly move your mouse outwards towards a preset to trigger it automatically.

## Installation

### Prerequisites
- Hyprland headers
- Cairo (for 2D rendering)
- CMake

### Building
```bash
mkdir build && cd build
cmake ..
make
```

### Loading
Add the plugin path to `hyprland.conf`:
```bash
plugin = /absolute/path/to/hypr-coat.so
```

## Architecture
- **Core**: Handles the Hyprland API hooks, rendering loop, and input event routing.
- **Widgets**: A mini-library of C++ UI elements (Buttons, Labels, Radial Menus).
- **Modules**: Specialized features (like the Preset Picker) built on top of the widget system.
