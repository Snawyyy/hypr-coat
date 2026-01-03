#pragma once
#include <hyprland/src/includes.hpp>
#include <hyprland/src/render/Texture.hpp>

class Renderer {
public:
    Renderer() = default;
    ~Renderer() = default;

    void updateTexture(unsigned char* data, int w, int h);
    void render(int w, int h);

private:
    SP<CTexture> m_texture;
};
