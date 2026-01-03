#pragma once

#include <string>
#include <unordered_map>
#include <mutex>
#include <cairo/cairo.h>

/**
 * Thread-safe asset manager for caching Cairo surfaces.
 */
class AssetManager {
 public:
  static AssetManager* get();

  cairo_surface_t* getAsset(const std::string& path);
  void clear();

 private:
  AssetManager() = default;
  ~AssetManager();

  std::unordered_map<std::string, cairo_surface_t*> m_surfaces;
  std::mutex m_mutex;
};
