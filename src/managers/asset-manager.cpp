#include "asset-manager.hpp"
#include <filesystem>

cairo_surface_t* AssetManager::getAsset(const std::string& path) {
  std::lock_guard<std::mutex> lock(m_mutex);

  auto it = m_surfaces.find(path);
  if (it != m_surfaces.end()) {
    return it->second;
  }

  if (!std::filesystem::exists(path)) {
    return nullptr;
  }

  cairo_surface_t* surface = cairo_image_surface_create_from_png(path.c_str());
  if (cairo_surface_status(surface) != CAIRO_STATUS_SUCCESS) {
    cairo_surface_destroy(surface);
    return nullptr;
  }

  m_surfaces[path] = surface;
  return surface;
}

AssetManager::~AssetManager() {
  clear();
}

void AssetManager::clear() {
  std::lock_guard<std::mutex> lock(m_mutex);
  for (auto& [key, surface] : m_surfaces) {
    if (surface) {
      cairo_surface_destroy(surface);
    }
  }
  m_surfaces.clear();
}
