#include "plugin.hpp"

#include <hyprland/src/desktop/view/window/Window.hpp>
#include <hyprland/src/layout/algorithm/Algorithm.hpp>
#include <hyprland/src/layout/algorithm/tiled/scrolling/ScrollTapeController.hpp>
#include <hyprland/src/layout/algorithm/tiled/scrolling/ScrollingAlgorithm.hpp>
#include <hyprland/src/managers/fullscreen/FullscreenController.hpp>

#include <optional>
#include <type_traits>
#include <unordered_map>

namespace ScrollLimiter {

namespace {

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

CFunctionHook* fullscreenHook = nullptr;
std::unordered_map<PHLWINDOWREF, SavedViewport> savedViewports;

SP<Layout::Tiled::SScrollingData> scrollingData(const PHLWINDOW& window) {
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

void preservingFullscreen(FullscreenController* controller, const PHLWINDOW window, std::optional<Mode> internal,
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

} // namespace

void initFullscreenViewport(HANDLE handle) {
    fullscreenHook = hookUniqueFunction(handle, "setFullscreenMode",
                                        "Fullscreen::CFullscreenController::setFullscreenMode(",
                                        reinterpret_cast<void*>(preservingFullscreen), "fullscreen viewport");
}

void exitFullscreenViewport() {
    if (fullscreenHook)
        fullscreenHook->unhook();
    fullscreenHook = nullptr;
    savedViewports.clear();
}

} // namespace ScrollLimiter
