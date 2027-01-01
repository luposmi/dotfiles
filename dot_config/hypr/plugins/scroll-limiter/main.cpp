#include "bounds.hpp"
#include "plugin.hpp"

#include <hyprland/src/desktop/state/FocusState.hpp>
#include <hyprland/src/event/EventBus.hpp>
#include <hyprland/src/ipc/s2/S2.hpp>

#include <format>
#include <stdexcept>

namespace ScrollLimiter {

namespace {

Vector2D swiped; // By the fingers that are on the touchpad
bool swipeHasDirection = false;
PHLWORKSPACEREF scrolling;
CHyprSignalListener swipeBeginListener;
CHyprSignalListener swipeUpdateListener;
CHyprSignalListener swipeEndListener;
CHyprSignalListener frameListener;

// The same workspace whose columns Hyprland then moves
PHLWORKSPACE swipedWorkspace() {
    const auto monitor = Desktop::focusState()->monitor();
    return !monitor ? nullptr : monitor->m_activeSpecialWorkspace ? monitor->m_activeSpecialWorkspace : monitor->m_activeWorkspace;
}

void endSwipe() {
    swiped = {};
    swipeHasDirection = false;
    scrolling.reset();
}

} // namespace

bool isScrolling(const PHLWORKSPACE& workspace) {
    return workspace && scrolling == workspace;
}

CFunctionHook* hookUniqueFunction(HANDLE handle, const char* symbol, std::string_view demangledPrefix,
                                  void* detour, const char* label) {
    const auto matches = HyprlandAPI::findFunctionsByName(handle, symbol);
    const SFunctionMatch* target = nullptr;
    for (const auto& match : matches) {
        if (match.demangled.starts_with(demangledPrefix)) {
            if (target)
                throw std::runtime_error(std::format("scroll-limiter: ambiguous {} function", label));
            target = &match;
        }
    }
    if (!target)
        throw std::runtime_error(std::format("scroll-limiter: {} function not found", label));
    auto* hook = HyprlandAPI::createFunctionHook(handle, target->address, detour);
    if (!hook || !hook->hook())
        throw std::runtime_error(std::format("scroll-limiter: could not install {} hook", label));
    return hook;
}

} // namespace ScrollLimiter

APICALL EXPORT std::string PLUGIN_API_VERSION() {
    return HYPRLAND_API_VERSION;
}

APICALL EXPORT PLUGIN_DESCRIPTION_INFO PLUGIN_INIT(HANDLE handle) {
    if (std::string(__hyprland_api_get_hash()) != __hyprland_api_get_client_hash())
        throw std::runtime_error("scroll-limiter: rebuild against this Hyprland version");

    ScrollLimiter::initScrollBounds(handle);
    ScrollLimiter::initBarClearance(handle);
    ScrollLimiter::initFullscreenViewport(handle);
    ScrollLimiter::initEdgeStrips();
    ScrollLimiter::initBarRenderer(handle);
    ScrollLimiter::initWorkspaceSlide(handle);
    ScrollLimiter::initMenuStack(handle);

    ScrollLimiter::swipeBeginListener = Event::bus()->m_events.gesture.swipe.begin.listen([] { ScrollLimiter::endSwipe(); });
    // Up and down is for workspaces, whose columns have to stay as they are. Announced before Hyprland moves anything.
    ScrollLimiter::swipeUpdateListener = Event::bus()->m_events.gesture.swipe.update.listen([](const IPointer::SSwipeUpdateEvent& event, auto&) {
        using namespace ScrollLimiter;
        swiped = swiped + event.delta;
        if (swipeHasDirection || !hasSwipeDirection(swiped.x, swiped.y))
            return;
        swipeHasDirection = true;
        if (isSwipeSideways(swiped.x, swiped.y))
            scrolling = swipedWorkspace();
    });
    // The end is announced before the layout snaps
    ScrollLimiter::swipeEndListener = Event::bus()->m_events.gesture.swipe.end.listen([] { ScrollLimiter::endSwipe(); });
    // Cover keyboard switches, the snap after release, and frames drawn before swipe idle.
    ScrollLimiter::frameListener = Event::bus()->m_events.render.pre.listen([](PHLMONITOR monitor) {
        ScrollLimiter::followBar(monitor);
        ScrollLimiter::announceWorkspaceSlide(monitor);
    });
    // A shell that already runs sends the colors again
    IPC::Socket2::sock()->postEvent({"barcolors", ""});

    return {"scroll-limiter",
            "Bound scrolling layouts, keep columns out from under the bar and restore the viewport after fullscreen; draw the bar's background along with the windows; keep the shell's menus in the order they were opened",
            "local", "1.10"};
}

APICALL EXPORT void PLUGIN_EXIT() {
    ScrollLimiter::frameListener.reset();
    ScrollLimiter::swipeBeginListener.reset();
    ScrollLimiter::swipeUpdateListener.reset();
    ScrollLimiter::swipeEndListener.reset();
    ScrollLimiter::endSwipe();

    ScrollLimiter::exitMenuStack();
    ScrollLimiter::exitBarRenderer();
    ScrollLimiter::exitEdgeStrips();
    ScrollLimiter::exitWorkspaceSlide();
    ScrollLimiter::exitFullscreenViewport();
    ScrollLimiter::exitBarClearance();
    ScrollLimiter::exitScrollBounds();
    // The shell asks again who draws the bar, and finds that it does
    IPC::Socket2::sock()->postEvent({"barcolors", ""});
}
