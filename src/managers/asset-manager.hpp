#pragma once

#include <string>
#include <unordered_map>
#include <mutex>
#include <cairo/cairo.h>

/**
 * Thread-safe asset manager for caching Cairo surfaces.
 * Uses Meyer's singleton pattern for safe initialization.
 */
class AssetManager {
 public:
  // Meyer's singleton - thread-safe, no raw new/delete
  static AssetManager& get() {
    static AssetManager instance;
    return instance;
  }

  // Delete copy/move to prevent copies
  AssetManager(const AssetManager&) = delete;
  AssetManager& operator=(const AssetManager&) = delete;
  AssetManager(AssetManager&&) = delete;
  AssetManager& operator=(AssetManager&&) = delete;

  cairo_surface_t* getAsset(const std::string& path);
  void clear();

 private:
  AssetManager() = default;
  ~AssetManager();

  std::unordered_map<std::string, cairo_surface_t*> m_surfaces;
  std::mutex m_mutex;
};
