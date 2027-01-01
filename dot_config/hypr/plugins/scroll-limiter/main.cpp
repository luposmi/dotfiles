#include "plugin.hpp"

#include <hyprland/src/event/EventBus.hpp>
#include <hyprland/src/ipc/s2/S2.hpp>

#include <format>
#include <stdexcept>

namespace ScrollLimiter {

namespace {

bool swiping = false;
CHyprSignalListener swipeBeginListener;
CHyprSignalListener swipeEndListener;
CHyprSignalListener frameListener;

} // namespace

bool isSwiping() {
    return swiping;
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
    ScrollLimiter::initBarRenderer(handle);
    ScrollLimiter::initWorkspaceSlide(handle);

    // The end is announced before the layout snaps
    ScrollLimiter::swipeBeginListener = Event::bus()->m_events.gesture.swipe.begin.listen([] { ScrollLimiter::swiping = true; });
    ScrollLimiter::swipeEndListener = Event::bus()->m_events.gesture.swipe.end.listen([] { ScrollLimiter::swiping = false; });
    // Cover keyboard switches, the snap after release, and frames drawn before swipe idle.
    ScrollLimiter::frameListener = Event::bus()->m_events.render.pre.listen([](PHLMONITOR monitor) {
        ScrollLimiter::followBarSlide(monitor);
        ScrollLimiter::announceWorkspaceSlide(monitor);
    });
    // A shell that already runs sends the colors again
    IPC::Socket2::sock()->postEvent({"barcolors", ""});

    return {"scroll-limiter",
            "Bound scrolling layouts, keep columns out from under the bar and restore the viewport after fullscreen; draw the bar's background during workspace slides",
            "local", "1.7"};
}

APICALL EXPORT void PLUGIN_EXIT() {
    ScrollLimiter::frameListener.reset();
    ScrollLimiter::swipeBeginListener.reset();
    ScrollLimiter::swipeEndListener.reset();
    ScrollLimiter::swiping = false;

    ScrollLimiter::exitBarRenderer();
    ScrollLimiter::exitWorkspaceSlide();
    ScrollLimiter::exitFullscreenViewport();
    ScrollLimiter::exitBarClearance();
    ScrollLimiter::exitScrollBounds();
}
