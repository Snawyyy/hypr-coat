#include "asset-manager.hpp"
#include <filesystem>

static AssetManager* INSTANCE = nullptr;

AssetManager* AssetManager::get() {
  if (!INSTANCE) INSTANCE = new AssetManager();
  return INSTANCE;
}

AssetManager::~AssetManager() {
  clear();
}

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

void AssetManager::clear() {
  std::lock_guard<std::mutex> lock(m_mutex);
  for (auto& pair : m_surfaces) {
    if (pair.second) {
      cairo_surface_destroy(pair.second);
    }
  }
  m_surfaces.clear();
}
