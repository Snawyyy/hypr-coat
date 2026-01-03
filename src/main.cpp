#define WLR_USE_UNSTABLE

#include <hyprland/src/plugins/PluginAPI.hpp>
#include <hyprland/src/Compositor.hpp>
#include <hyprland/src/render/Renderer.hpp>
#include <hyprland/src/managers/input/InputManager.hpp>
#include <hyprland/src/config/ConfigManager.hpp>
#include <hyprland/src/config/ConfigValue.hpp>
#include <hyprland/src/debug/Log.hpp>
#include "ui-manager.hpp"

// Global pointer for the plugin handle
HANDLE PHANDLE = nullptr;

// Initialize the plugin
APICALL EXPORT std::string PLUGIN_API_VERSION() {
    return HYPRLAND_API_VERSION;
}

APICALL EXPORT PLUGIN_DESCRIPTION_INFO PLUGIN_INIT(HANDLE handle) {
    PHANDLE = handle;

    Debug::log(LOG, "[HYPR-COAT] Initializing");

    const std::string NAME = "HyprCoat";
    const std::string DESCRIPTION = "UI Manager for Hyprland";
    const std::string AUTHOR = "Snawy";
    const std::string VERSION = "1.0";

    HyprlandAPI::addConfigValue(PHANDLE, "plugin:hypr-coat:enabled", Hyprlang::CConfigValue((Hyprlang::INT)1));

    // Register hooks
    g_pUIManager = std::make_unique<UIManager>();
    g_pUIManager->init();

    // Register dispatcher
    HyprlandAPI::addDispatcherV2(PHANDLE, "coat:toggle", [](std::string args) {
        if (g_pUIManager) {
            std::string target = args.empty() ? "presets" : args;
            g_pUIManager->toggleElement(target);
        }
        return SDispatchResult{};
    });

    Debug::log(LOG, "[HYPR-COAT] Initialized successfully");

    return {NAME, DESCRIPTION, AUTHOR, VERSION};
}

APICALL EXPORT void PLUGIN_EXIT() {
    Debug::log(LOG, "[HYPR-COAT] Unloading plugin...");
    
    // IMPORTANT: Destroy UIManager first - this clears hooks 
    // and stops threads BEFORE we touch the render pass
    g_pUIManager.reset();
    
    // Remove our pass elements from the render queue after UIManager is gone
    if (g_pHyprRenderer) {
        g_pHyprRenderer->m_renderPass.removeAllOfType("CoatPassElement");
    }
    
    HyprlandAPI::removeDispatcher(PHANDLE, "coat:toggle");
    Debug::log(LOG, "[HYPR-COAT] Plugin unloaded");
}
