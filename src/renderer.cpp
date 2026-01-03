#include "renderer.hpp"
#include <hyprland/src/debug/Log.hpp>
#include <hyprland/src/render/OpenGL.hpp>
#include <libdrm/drm_fourcc.h>

void Renderer::updateTexture(unsigned char* data, int w, int h) {
    if (!data) {
        Debug::log(ERR, "[HYPR-COAT] updateTexture called with null data!");
        return;
    }

    if (!m_texture) {
        m_texture = makeShared<CTexture>();
        m_texture->allocate();
    }

    glBindTexture(GL_TEXTURE_2D, m_texture->m_texID);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);

#ifndef GLES2
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_R, GL_BLUE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_B, GL_RED);
#endif

    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
}

void Renderer::render(int w, int h) {
    if (!m_texture) {
        Debug::log(WARN, "[HYPR-COAT] render: no texture to render");
        return;
    }

    CBox box = {0, 0, (double)w, (double)h};
    CHyprOpenGLImpl::STextureRenderData texData;
    texData.a = 1.0f; // float 0-1
    
    if (g_pHyprOpenGL)
        g_pHyprOpenGL->renderTexture(m_texture, box, texData);
    else
        Debug::log(ERR, "[HYPR-COAT] g_pHyprOpenGL is null!");
}
