#include <hyprland/src/plugins/PluginAPI.hpp>
#include <hyprland/src/layout/algorithm/tiled/scrolling/ScrollTapeController.hpp>
#include <hyprland/src/layout/algorithm/tiled/scrolling/ScrollingAlgorithm.hpp>
#include <hyprland/src/layout/algorithm/Algorithm.hpp>
#include <hyprland/src/managers/fullscreen/FullscreenController.hpp>
#include <hyprland/src/desktop/view/window/Window.hpp>

#include <stdexcept>
#include <type_traits>
#include <unordered_map>
#include "bounds.hpp"

using Controller = Layout::Tiled::CScrollTapeController;
using CameraOffset = double (*)(Controller*, const CBox&, bool);
static_assert(std::is_same_v<decltype(&Controller::calculateCameraOffset), double (Controller::*)(const CBox&, bool)>);

static CFunctionHook* cameraHook = nullptr;
static CFunctionHook* fullscreenHook = nullptr;

using FullscreenController = Fullscreen::CFullscreenController;
using Mode = Fullscreen::eFullscreenMode;
using Context = Fullscreen::eFullscreenMutationContext;
using SetFullscreen = void (*)(FullscreenController*, const PHLWINDOW, std::optional<Mode>, std::optional<Mode>, std::optional<bool>, Context);
static_assert(std::is_same_v<decltype(&FullscreenController::setFullscreenMode),
                            void (FullscreenController::*)(const PHLWINDOW, std::optional<Mode>, std::optional<Mode>, std::optional<bool>, Context)>);

struct SavedViewport {
    WP<Layout::Tiled::SScrollingData> data;
    double offset;
};
static std::unordered_map<PHLWINDOWREF, SavedViewport> savedViewports;

static SP<Layout::Tiled::SScrollingData> scrollingData(const PHLWINDOW& window) {
    if (!window || window->isFloating())
        return {};
    const auto target = window->layoutTarget();
    if (!target || !target->space() || !target->space()->algorithm())
        return {};
    const auto algorithm = dynamic_cast<Layout::Tiled::CScrollingAlgorithm*>(target->space()->algorithm()->tiledAlgo().get());
    if (!algorithm)
        return {};
    const auto data = algorithm->dataFor(target, true);
    return data && data->column ? data->column->scrollingData.lock() : nullptr;
}

static void preservingFullscreen(FullscreenController* controller, const PHLWINDOW window, std::optional<Mode> internal,
                                 std::optional<Mode> client, std::optional<bool> layoutAware, Context context) {
    const auto data = scrollingData(window);
    if (!data) {
        reinterpret_cast<SetFullscreen>(fullscreenHook->m_original)(controller, window, internal, client, layoutAware, context);
        return;
    }

    std::erase_if(savedViewports, [](const auto& entry) { return !entry.first || !entry.second.data; });
    const auto before = controller->getFullscreenModes(window).internal;
    const double offset = data->controller->getOffset();
    reinterpret_cast<SetFullscreen>(fullscreenHook->m_original)(controller, window, internal, client, layoutAware, context);
    const auto after = controller->getFullscreenModes(window).internal;

    if (before == Fullscreen::FSMODE_NONE && after != Fullscreen::FSMODE_NONE) {
        savedViewports[window] = {data, offset};
    } else if (before != Fullscreen::FSMODE_NONE && after == Fullscreen::FSMODE_NONE) {
        const auto saved = savedViewports.find(window);
        if (saved == savedViewports.end())
            return;
        const auto viewport = saved->second;
        savedViewports.erase(saved);
        // Restore after fullscreen rules and widths settle, without refocusing or resizing.
        if (viewport.data.lock() == scrollingData(window)) {
            data->controller->setOffset(viewport.offset);
            window->layoutTarget()->space()->recalculate();
        }
    }
}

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

    const auto fullscreenMatches = HyprlandAPI::findFunctionsByName(handle, "setFullscreenMode");
    const SFunctionMatch* fullscreenTarget = nullptr;
    for (const auto& match : fullscreenMatches) {
        if (match.demangled.starts_with("Fullscreen::CFullscreenController::setFullscreenMode(")) {
            if (fullscreenTarget)
                throw std::runtime_error("scroll-limiter: ambiguous fullscreen function");
            fullscreenTarget = &match;
        }
    }
    if (!fullscreenTarget)
        throw std::runtime_error("scroll-limiter: fullscreen function not found");
    fullscreenHook = HyprlandAPI::createFunctionHook(handle, fullscreenTarget->address, reinterpret_cast<void*>(preservingFullscreen));
    if (!fullscreenHook || !fullscreenHook->hook())
        throw std::runtime_error("scroll-limiter: could not install fullscreen viewport hook");

    return {"scroll-limiter", "Bound scrolling layouts and restore their viewport after fullscreen", "local", "1.2"};
}

APICALL EXPORT void PLUGIN_EXIT() {
    if (fullscreenHook)
        fullscreenHook->unhook();
    if (cameraHook)
        cameraHook->unhook();
    fullscreenHook = nullptr;
    cameraHook = nullptr;
    savedViewports.clear();
}
