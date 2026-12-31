#include <hyprland/src/plugins/PluginAPI.hpp>
#include <hyprland/src/layout/algorithm/tiled/scrolling/ScrollTapeController.hpp>
#include <hyprland/src/layout/algorithm/tiled/scrolling/ScrollingAlgorithm.hpp>
#include <hyprland/src/layout/algorithm/Algorithm.hpp>
#include <hyprland/src/managers/fullscreen/FullscreenController.hpp>
#include <hyprland/src/desktop/view/window/Window.hpp>
#include <hyprland/src/event/EventBus.hpp>
#include <hyprland/src/ipc/s2/S2.hpp>
#include <hyprland/src/output/Monitor.hpp>
#include <hyprland/src/state/workspace/State.hpp>
#include <hyprland/src/workspace/HLWorkspace.hpp>

#include <cmath>
#include <format>
#include <stdexcept>
#include <type_traits>
#include <unordered_map>
#include "bounds.hpp"

using Controller = Layout::Tiled::CScrollTapeController;
using CameraOffset = double (*)(Controller*, const CBox&, bool);
static_assert(std::is_same_v<decltype(&Controller::calculateCameraOffset), double (Controller::*)(const CBox&, bool)>);

using StripBox = CBox (*)(Controller*, size_t, const CBox&, const Vector2D&, bool);
static_assert(std::is_same_v<decltype(&Controller::calculateStripBox), CBox (Controller::*)(size_t, const CBox&, const Vector2D&, bool)>);

static CFunctionHook* cameraHook = nullptr;
static CFunctionHook* stripHook = nullptr;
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

static bool swiping = false;
static CHyprSignalListener swipeBeginListener;
static CHyprSignalListener swipeEndListener;

static PHLWORKSPACE workspaceOf(const Controller* controller, size_t index) {
    if (index >= controller->stripCount())
        return {};
    const auto column = controller->getStrip(index).userData.lock();
    if (!column || column->targetDatas.empty())
        return {};
    const auto target = column->targetDatas.front()->target.lock();
    return target ? target->workspace() : nullptr;
}

// Hyprland announces no scrolling. The bar looks different while it cuts off a window, so tell it when that changes.
static std::unordered_map<std::string, bool> cutWorkspaces;
static void announceCut(Controller* controller, const CBox& area, double bar, bool fullscreenOnOne, const std::string& workspace) {
    bool& before = cutWorkspaces[workspace];
    bool now = false;
    for (size_t i = 0; i < controller->stripCount() && !now; ++i) {
        const double start = controller->calculateStripStart(i, area, fullscreenOnOne) - controller->getOffset();
        const double visible = start + controller->calculateStripSize(i, area, fullscreenOnOne);
        now = cutsColumn(start, visible - shiftBelowBar(visible, bar, swiping), before);
    }
    if (now == before)
        return;
    before = now;
    IPC::Socket2::sock()->postEvent({"scrollcut", std::format("{},{}", workspace, now ? 1 : 0)});
}

// A column that ends beside the bar would still reach below it, and show through a translucent bar as if it went on.
static CBox clearedStripBox(Controller* controller, size_t index, const CBox& area, const Vector2D& origin, bool fullscreenOnOne) {
    CBox box = reinterpret_cast<StripBox>(stripHook->m_original)(controller, index, area, origin, fullscreenOnOne);
    if (!controller->isPrimaryHorizontal() || controller->isReversed())
        return box;
    const auto workspace = workspaceOf(controller, index);
    const auto monitor = workspace ? workspace->m_monitor.lock() : nullptr;
    if (!monitor)
        return box;
    const double bar = origin.x - monitor->logicalBox().x;
    if (index == 0)
        announceCut(controller, area, bar, fullscreenOnOne, workspace->addressableName());
    box.x -= shiftBelowBar(box.x + box.w - origin.x, bar, swiping);
    return box;
}

// While two workspaces slide past each other, by a swipe or an animation, tell the bar where they meet, with every
// frame: "MONITOR,Y,ACTIVE,OTHER", with the active workspace Y px below its place. Y is 0 once, when it has arrived.
static CHyprSignalListener frameListener;
static std::unordered_map<std::string, std::string> slides;
static void announceSlide(PHLMONITOR monitor) {
    const auto active = monitor ? monitor->m_activeWorkspace : nullptr;
    if (!active)
        return;
    const double y = std::round(active->m_renderOffset->value().y);
    auto& before = slides[monitor->m_name];
    if (y == 0 && before.empty())
        return;

    PHLWORKSPACE other;
    double nearest = monitor->logicalBox().h; // It is in place itself when the active one is a whole screen away
    for (const auto& ref : State::Workspace::state()->workspaceRefs()) {
        const auto workspace = ref.lock();
        if (y == 0 || !workspace || workspace == active || workspace->m_monitor != monitor || (!workspace->m_forceRendering && !workspace->m_renderOffset->isBeingAnimated()))
            continue;
        const double distance = std::abs(workspace->m_renderOffset->value().y);
        if (distance < nearest) {
            nearest = distance;
            other = workspace;
        }
    }
    auto now = std::format("{},{:.0f},{},{}", monitor->m_name, y + 0.0, active->addressableName(), other ? other->addressableName() : "");
    if (now == before)
        return;
    IPC::Socket2::sock()->postEvent({"workspaceslide", now});
    before = y == 0 ? "" : std::move(now);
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

    const auto stripMatches = HyprlandAPI::findFunctionsByName(handle, "calculateStripBox");
    const SFunctionMatch* stripTarget = nullptr;
    for (const auto& match : stripMatches) {
        if (match.demangled.starts_with("Layout::Tiled::CScrollTapeController::calculateStripBox(")) {
            if (stripTarget)
                throw std::runtime_error("scroll-limiter: ambiguous column function");
            stripTarget = &match;
        }
    }
    if (!stripTarget)
        throw std::runtime_error("scroll-limiter: column function not found");
    stripHook = HyprlandAPI::createFunctionHook(handle, stripTarget->address, reinterpret_cast<void*>(clearedStripBox));
    if (!stripHook || !stripHook->hook())
        throw std::runtime_error("scroll-limiter: could not install column hook");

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

    // The end is announced before the layout snaps
    swipeBeginListener = Event::bus()->m_events.gesture.swipe.begin.listen([] { swiping = true; });
    swipeEndListener = Event::bus()->m_events.gesture.swipe.end.listen([] { swiping = false; });
    frameListener = Event::bus()->m_events.render.pre.listen([](PHLMONITOR monitor) { announceSlide(monitor); });

    return {"scroll-limiter", "Bound scrolling layouts, keep columns out from under the bar and restore the viewport after fullscreen", "local", "1.5"};
}

APICALL EXPORT void PLUGIN_EXIT() {
    frameListener.reset();
    swipeBeginListener.reset();
    swipeEndListener.reset();
    if (fullscreenHook)
        fullscreenHook->unhook();
    if (stripHook)
        stripHook->unhook();
    if (cameraHook)
        cameraHook->unhook();
    stripHook = nullptr;
    fullscreenHook = nullptr;
    cameraHook = nullptr;
    savedViewports.clear();
}
