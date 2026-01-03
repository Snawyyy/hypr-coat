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

## Debugging Tips

1. Enable debug logs: `debug:disable_logs false`
2. Enable damage logging: `debug:log_damage true`
3. Check `journalctl --user -f` for crash logs
4. Use `hyprctl plugins list` to verify loading
