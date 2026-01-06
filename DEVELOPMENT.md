# Hyprland Plugin Development Guide

> Internal documentation for developing Hyprland plugins based on our experience with HyprCoat, Superglue, and InputForge.

## Table of Contents
1. [Render System](#render-system)
2. [Coordinate Spaces](#coordinate-spaces)
3. [Damage Tracking](#damage-tracking)
4. [Hook System](#hook-system)
5. [Pass Element System](#pass-element-system)
6. [Multi-Monitor Considerations](#multi-monitor-considerations)
7. [Common Patterns](#common-patterns)

---

## Render System

### Render Stages (eRenderStage)

The `render` hook is emitted multiple times per frame with different stages. Order in `Renderer.cpp`:

| Stage | Line | Description | Use Case |
|-------|------|-------------|----------|
| `RENDER_PRE` | 1344 | Before GL context | Pre-render setup |
| `RENDER_BEGIN` | 1397 | GL context ready, nothing rendered | Background overlays |
| `RENDER_POST_WALLPAPER` | 943 | After background layer | Wallpaper effects |
| `RENDER_PRE_WINDOWS` | 292 | Before windows render | Under-window overlays |
| `RENDER_PRE_WINDOW` | 547 | Before each window | Per-window processing |
| `RENDER_POST_WINDOW` | 731 | After each window | Per-window effects |
| `RENDER_POST_WINDOWS` | 1032 | After all windows | **UI overlays (before cursor)** |
| **Cursor renders** | 1451 | `renderSoftwareCursorsFor()` | - |
| `RENDER_LAST_MOMENT` | 1462 | Last GL access | Debug overlays |
| `RENDER_POST` | 1484 | After `endRender()` | Post-processing |

> **Critical**: For overlays to appear UNDER the cursor, use `RENDER_POST_WINDOWS`.
> Using `RENDER_LAST_MOMENT` renders AFTER the cursor!

### Hook Registration Pattern

```cpp
static void onRender(void* self, SCallbackInfo& info, std::any data) {
    try {
        auto stage = std::any_cast<eRenderStage>(data);
        if (stage != RENDER_POST_WINDOWS) return;
        // ... render logic
    } catch (const std::bad_any_cast& e) {
        // Silently ignore type mismatch
    }
}

void init() {
    m_renderHook = HyprlandAPI::registerCallbackDynamic(
        PHANDLE, "render", onRender);
}
```

---

## Coordinate Spaces

### Two Coordinate Systems

| Type | Origin | Used By |
|------|--------|---------|
| **Global** | Top-left of combined monitor layout | Mouse position, `damageBox()` |
| **Monitor-Local** | Top-left of current monitor | Cairo drawing, pass element |

### Converting Between Spaces

```cpp
// Global to Local (for input handling)
Vector2D globalToLocal(const Vector2D& globalPos) {
    auto pMon = g_pCompositor->m_monitors[0];
    return {
        globalPos.x - pMon->m_position.x,
        globalPos.y - pMon->m_position.y
    };
}

// Local to Global (for damage requests)
CBox localToGlobal(double x, double y, double w, double h) {
    auto pMon = g_pCompositor->m_monitors[0];
    return {
        pMon->m_position.x + x,
        pMon->m_position.y + y,
        w, h
    };
}
```

> **Rule**: Always use GLOBAL coordinates for `g_pHyprRenderer->damageBox()`.

---

## Damage Tracking

### How Damage Works

Hyprland uses damage tracking to only redraw changed regions. You must explicitly tell it what areas need redrawing.

### damageBox Pattern

From `Renderer.cpp:1994`:
```cpp
void CHyprRenderer::damageBox(const CBox& box, bool skipFrameSchedule) {
    for (auto const& m : g_pCompositor->m_monitors) {
        CBox damageBox = box.copy()
            .translate(-m->m_position)  // Convert global to monitor-local
            .scale(m->m_scale)
            .round();
        m->addDamage(damageBox);
    }
}
```

### Correct Damage Pattern

```cpp
void damageUI() {
    if (!g_pCompositor->m_monitors.empty()) {
        auto pMon = g_pCompositor->m_monitors[0];
        // GLOBAL coordinates!
        CBox uiBox = {
            pMon->m_position.x + localX,
            pMon->m_position.y + localY,
            width, height
        };
        g_pHyprRenderer->damageBox(uiBox);
    }
}
```

### When to Damage

- Call on hover state changes → immediate visual update
- Call when UI content changes
- Set a `m_needsDamage` flag and process in render callback

---

## Hook System

### Available Hooks

| Hook | Data Type | Cancellable | Description |
|------|-----------|-------------|-------------|
| `render` | `eRenderStage` | ✕ | Render stages |
| `preRender` | `PHLMONITOR` | ✕ | Per-monitor, before render |
| `mouseMove` | `const Vector2D` | ✓ | Mouse movement |
| `mouseButton` | `IPointer::SButtonEvent` | ✓ | Mouse click |

### Safe any_cast Pattern

```cpp
static void onPreRender(void* self, SCallbackInfo& info, std::any data) {
    try {
        auto pMonitor = std::any_cast<PHLMONITOR>(data);
        if (pMonitor) {
            // Process monitor
        }
    } catch (const std::bad_any_cast& e) {
        // Type mismatch - silently ignore
    }
}
```

---

## Pass Element System

### IPassElement Interface

Custom rendering should use pass elements added to `g_pHyprRenderer->m_renderPass`:

```cpp
class MyPassElement : public IPassElement {
public:
    void draw(const CRegion& damage) override;
    bool needsLiveBlur() override { return false; }
    bool needsPrecomputeBlur() override { return false; }
    const char* passName() override { return "MyElement"; }
    std::optional<CBox> boundingBox() override;
};

// In render callback:
g_pHyprRenderer->m_renderPass.add(makeUnique<MyPassElement>(data));
```

### Why Pass Elements?

Direct OpenGL calls during hooks can crash. Pass elements:
- Are processed safely in the render loop
- Support damage tracking
- Properly integrate with layer ordering

---

## Multi-Monitor Considerations

### Monitor Identification

```cpp
// preRender provides current monitor
static void onPreRender(void* self, SCallbackInfo& info, std::any data) {
    auto pMonitor = std::any_cast<PHLMONITOR>(data);
    // pMonitor->m_id is the monitor ID (0 = primary)
    // pMonitor->m_position is global position
}
```

### Restricting to One Monitor

```cpp
bool shouldRenderOnCurrentMonitor() const {
    if (!m_currentFrameMonitor) return false;
    return m_currentFrameMonitor->m_id == 0;  // Primary only
}
```

---

## Common Patterns

### Superglue Pattern (Window Decorations)

Uses `IHyprWindowDecoration` interface for per-window overlays:
- Automatic damage via `damageEntire()` 
- Window-relative positioning
- Proper layer ordering

### HyprCoat Pattern (Global UI)

Uses render hooks with pass elements:
- Manual coordinate management
- Manual damage tracking
- More control, more complexity

---

## Crash Prevention & Debugging

Based on historical failures in `HyprCoat`, `Superglue`, and `InputForge`, follow these rules to maintain compositor stability.

### 1. The "Dangling Thread" Trap (Unload Crash)

**Symptom**: Compositor crashes instantly when you run `hyprctl plugin unload`.
**Cause**: You have a background thread (e.g., `std::thread` or `std::async`) that is still running or "detached". When the plugin unloads, the code segment (shared library) is unmapped from memory. If the thread then tries to execute a single instruction or access a class member (`this->`), it hits unmapped memory.

**Prevention**:
- Never use `detach()` for plugin threads.
- Use an `std::atomic<bool> m_stop` flag.
- **Always `join()`** your threads in the plugin's deconstructor or elements' destructors.

```cpp
PresetPicker::~PresetPicker() {
    m_stopFetch = true;
    if (m_fetchThread.joinable()) m_fetchThread.join(); 
}
```

### 2. UI Thread Deadlocks (Screen Freeze)

**Symptom**: The mouse moves, but the screen is completely frozen. Toggling the UI causes a hard lock.
**Cause**: You used a `std::mutex` in the UI thread (inside `draw()`, `onMouseMove()`, or `renderPass()`) and it was either locked twice (re-entrancy) or blocked by a background thread that is itself waiting on a UI resource.

**Prevention**:
- Avoid holding locks during long loops or complex drawing.
- **Pattern**: Copy the data under a quick lock, then iterate over the copy.
- If you must lock during drawing, ensures children don't call back into the parent attempting to lock again.

```cpp
std::vector<std::shared_ptr<Element>> childrenCopy;
{
    std::lock_guard<std::mutex> lock(m_mutex);
    childrenCopy = m_children;
}
for (auto& child : childrenCopy) child->draw(cr); // Safe
```

### 3. IPassElement Bounding Box Oversights

**Symptom**: UI elements are "cut off" or flicker when moving windows.
**Cause**: The `boundingBox()` method in your `IPassElement` returns a box smaller than what you are actually drawing. Hyprland will only redraw the region inside the bounding box.

**Prevention**:
- If you draw dynamic elements like "tether lines" to the mouse, your bounding box must encompass the entire possible range of that line.

```cpp
std::optional<CBox> CoatPassElement::boundingBox() {
    // If drawing a tether to mouse, return the full monitor size
    return CBox{0, 0, (double)m_pMonitor->m_size.x, (double)m_pMonitor->m_size.y};
}
```

### 4. Math Type Conflicts (`std::clamp`)

**Symptom**: Compilation fails with cryptic template errors or unexpected behavior.
**Cause**: `std::clamp` is extremely strict about types. Passing a `double` and a `float` constant will fail to deduce types.

**Prevention**:
- Always cast to the target type explicitly.

```cpp
float intensity = std::clamp((float)(mouseDist / radius), 0.0f, 1.0f);
```

### 5. Wayland Event Loop Integration

**Symptom**: Fetching data in a background thread works, but updating the UI is delayed or doesn't trigger.
**Cause**: You are updating state in a background thread, but the main thread (Wayland loop) doesn't know it needs to redraw.

**Prevention**:
- Use a `pipe` and `wl_event_loop_add_fd`.
- Write a byte to the pipe from the background thread.
- Use the callback on the main thread to call `buildUI()` and `damageUI()`. This is the only thread-safe way to trigger UI updates from background work.

### 6. Plugin Hot-Reload Doesn't Work

**Symptom**: After `hyprctl plugin unload` + `load`, your changes don't take effect, or the plugin behaves inconsistently.
**Cause**: Hyprland's plugin system doesn't cleanly unload shared libraries from memory. The old `.so` may remain cached, and global state can persist.

**Prevention**:
- **Always restart Hyprland** to test plugin changes reliably.
- For iterative development, use a **nested Hyprland instance** (see below).
- If you must hot-reload, change the plugin name (e.g., `superglue_v2.so`) to force a fresh load.

### 7. Multi-Plugin State Desync (IPC)

**Symptom**: Plugin A sends data to Plugin B via IPC (file, socket), but Plugin B doesn't react or uses wrong data.
**Cause**: If plugins are reloaded at different times, they may have different window pointer addresses. Plugin A sends `0x12345` but Plugin B has the window registered as `0x67890`.

**Prevention**:
- Use **window identifiers that survive reloads** (e.g., window class + title hash, or Hyprland's internal address from `hyprctl clients`).
- If using pointer addresses, ensure both plugins are loaded/reloaded together.
- For file-based IPC, have the receiver log what it receives to debug mismatches.

```cpp
// Good: Use stable identifier
std::string windowId = pWindow->m_initialClass + ":" + pWindow->m_initialTitle;

// Risky: Pointer changes on reload
std::string windowId = std::format("0x{:x}", (uintptr_t)pWindow.get());
```

---

## Nested Testing Environment

For rapid plugin development without crashing your main session, use a nested Hyprland instance.

### Setup Script (`~/hypr_test/test_plugins.sh`)

```bash
#!/bin/bash
set -e

BASE_DIR="/home/snawy/hypr_test"
PLUGINS_DIR="$BASE_DIR/plugins"

# Auto-detect the actual Wayland socket (don't trust $WAYLAND_DISPLAY)
find_wayland_display() {
    local runtime_dir="${XDG_RUNTIME_DIR:-/run/user/$(id -u)}"
    for sock in "$runtime_dir"/wayland-*; do
        if [ -S "$sock" ] && [[ ! "$sock" == *.lock ]]; then
            basename "$sock"
            return 0
        fi
    done
    return 1
}

export WAYLAND_DISPLAY=$(find_wayland_display)
export AQ_BACKEND=wayland
export WLR_NO_HARDWARE_CURSORS=1
export HYPRLAND_INSTANCE_SIGNATURE="nested_test_$(date +%s)"

# Build plugins, generate config, launch
# ... (see ~/hypr_test/test_plugins.sh for full implementation)

Hyprland -c "$RUNTIME_CONFIG"
```

### Key Environment Variables

| Variable | Value | Purpose |
|----------|-------|---------|
| `AQ_BACKEND` | `wayland` | Force Aquamarine to use Wayland backend |
| `WLR_NO_HARDWARE_CURSORS` | `1` | Fix cursor issues on Nvidia |
| `HYPRLAND_INSTANCE_SIGNATURE` | unique string | Isolate nested instance |

### Common Pitfalls

1. **Stale `WAYLAND_DISPLAY`**: The socket name can change. Always auto-detect it.
2. **Parent plugins intercept input**: Unload plugins from parent before testing:
   ```bash
   hyprctl plugin unload /path/to/plugin.so
   ```
3. **Apps launch in parent**: They inherit `WAYLAND_DISPLAY`. Use `exec-once = sleep 1 && app` to let nested Hyprland set its own socket first.
