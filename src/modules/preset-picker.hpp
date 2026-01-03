#pragma once
#include "../widgets/element.hpp"
#include <vector>
#include <memory>
#include <string>
#include <thread>
#include <mutex>
#include <atomic>
#include <wayland-server-core.h>

class PresetPicker : public Element {
public:
    PresetPicker();
    ~PresetPicker();
    
    // Element overrides
    void draw(cairo_t* cr) override;
    bool onMouseDown(const Vector2D& pos) override;
    bool onMouseUp(const Vector2D& pos) override;
    void onMouseEnter() override;
    void onMouseLeave() override;
    void onMouseMove(const Vector2D& pos) override;
    void refresh() override;
    void toggle() override;

    void refreshPresets();
    int onEvent(int fd, uint32_t mask);

private:
    std::vector<std::shared_ptr<Element>> m_children;
    std::vector<std::string> m_fetchedPresets;
    std::mutex m_mutex;
    std::thread m_fetchThread;
    
    int m_eventFd[2];
    wl_event_source* m_eventSource = nullptr;
    std::atomic<bool> m_isFetching{false};
    std::atomic<bool> m_stopFetch{false};

    void fetchPresetsAsync();
    void buildUI();

    Vector2D m_center = {0, 0};
};
