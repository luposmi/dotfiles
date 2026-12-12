#include <hyprland/src/plugins/PluginAPI.hpp>
#include <hyprland/src/layout/algorithm/tiled/scrolling/ScrollTapeController.hpp>

#include <stdexcept>
#include <type_traits>
#include "bounds.hpp"

using Controller = Layout::Tiled::CScrollTapeController;
using CameraOffset = double (*)(Controller*, const CBox&, bool);
static_assert(std::is_same_v<decltype(&Controller::calculateCameraOffset), double (Controller::*)(const CBox&, bool)>);

static CFunctionHook* cameraHook = nullptr;

static double limitedCameraOffset(Controller* controller, const CBox& area, bool fullscreenOnOne) {
    const double offset = reinterpret_cast<CameraOffset>(cameraHook->m_original)(controller, area, fullscreenOnOne);
    const double viewport = controller->isPrimaryHorizontal() ? area.w : area.h;
    const double extent = controller->calculateMaxExtent(area, fullscreenOnOne);
    const double limited = boundedOffset(controller->stripCount(), extent, viewport, offset);
    if (limited != offset) {
        auto& inhibitor = controller->getScrollInhibitor();
        if (inhibitor.isInhibited)
            inhibitor.offsetWhenInhibited = limited;
        controller->setOffset(limited);
    }
    return limited;
}

APICALL EXPORT std::string PLUGIN_API_VERSION() {
    return HYPRLAND_API_VERSION;
}

APICALL EXPORT PLUGIN_DESCRIPTION_INFO PLUGIN_INIT(HANDLE handle) {
    if (std::string(__hyprland_api_get_hash()) != __hyprland_api_get_client_hash())
        throw std::runtime_error("scroll-limiter: rebuild against this Hyprland version");

    const auto matches = HyprlandAPI::findFunctionsByName(handle, "calculateCameraOffset");
    const SFunctionMatch* target = nullptr;
    for (const auto& match : matches) {
        if (match.demangled.starts_with("Layout::Tiled::CScrollTapeController::calculateCameraOffset(")) {
            if (target)
                throw std::runtime_error("scroll-limiter: ambiguous camera function");
            target = &match;
        }
    }
    if (!target)
        throw std::runtime_error("scroll-limiter: scrolling camera function not found");
    cameraHook = HyprlandAPI::createFunctionHook(handle, target->address, reinterpret_cast<void*>(limitedCameraOffset));
    if (!cameraHook || !cameraHook->hook())
        throw std::runtime_error("scroll-limiter: could not install camera boundary hook");

    return {"scroll-limiter", "Keep scrolling layouts inside their window strip", "local", "1.1"};
}

APICALL EXPORT void PLUGIN_EXIT() {
    if (cameraHook)
        cameraHook->unhook();
    cameraHook = nullptr;
}
