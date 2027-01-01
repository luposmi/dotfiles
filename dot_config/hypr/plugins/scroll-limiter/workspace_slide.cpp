#include "plugin.hpp"

#include <hyprland/src/Compositor.hpp>
#include <hyprland/src/event/EventBus.hpp>
#include <hyprland/src/ipc/s2/S2.hpp>
#include <hyprland/src/render/Renderer.hpp>
#include <hyprland/src/state/MonitorState.hpp>
#include <hyprland/src/state/workspace/State.hpp>

#include <cmath>
#include <format>
#include <string>
#include <unordered_map>

namespace ScrollLimiter {

namespace {

CHyprSignalListener swipeUpdateListener;
wl_event_source* pendingSlide = nullptr;
std::unordered_map<std::string, std::string> slides;

} // namespace

double slideOffset(const PHLMONITOR& monitor) {
    return monitor && monitor->m_activeWorkspace ? monitor->m_activeWorkspace->m_renderOffset->value().y : 0.0;
}

bool slidesAlong(const PHLWORKSPACE& workspace, const PHLMONITOR& monitor) {
    return workspace && workspace != monitor->m_activeWorkspace && workspace->m_monitor == monitor
        && workspace->type() != Workspace::eWorkspaceType::SPECIAL
        && (workspace->m_forceRendering || workspace->m_renderOffset->isBeingAnimated());
}

// While two workspaces slide past each other, by a swipe or an animation, tell the bar where they meet, with every
// change: "MONITOR,Y,ACTIVE,OTHER,DRAWN", with the active workspace Y px below its place, and whether the bar's
// background is drawn here. Y is 0 once, when it has arrived.
void announceWorkspaceSlide(const PHLMONITOR& monitor) {
    const auto active = monitor ? monitor->m_activeWorkspace : nullptr;
    if (!active)
        return;
    const double y = std::round(slideOffset(monitor));
    auto& before = slides[monitor->m_name];
    if (y == 0 && before.empty())
        return;

    PHLWORKSPACE other;
    double nearest = monitor->logicalBox().h; // It is in place itself when the active one is a whole screen away
    for (const auto& ref : State::Workspace::state()->workspaceRefs()) {
        const auto workspace = ref.lock();
        if (y == 0 || !slidesAlong(workspace, monitor))
            continue;
        // A previous workspace can still be leaving on the wrong side after a reversal.
        const double otherY = workspace->m_renderOffset->value().y;
        if (y * otherY > 0)
            continue;
        const double distance = std::abs(otherY);
        if (distance < nearest) {
            nearest = distance;
            other = workspace;
        }
    }
    const bool drawn = drawnBar(monitor).has_value();
    auto now = std::format("{},{:.0f},{},{},{}", monitor->m_name, y + 0.0, active->addressableName(),
                           other ? other->addressableName() : "", drawn ? 1 : 0);
    if (now == before)
        return;
    IPC::Socket2::sock()->postEvent({"workspaceslide", now});
    before = y == 0 ? "" : std::move(now);
}

void initWorkspaceSlide(HANDLE) {
    // The input signal precedes the gesture handler. Read its final offsets once after
    // the input batch, giving the shell a chance to draw before the next monitor frame.
    swipeUpdateListener = Event::bus()->m_events.gesture.swipe.update.listen([](const IPointer::SSwipeUpdateEvent& event, auto&) {
        if (pendingSlide || !event.delta.y)
            return;
        pendingSlide = wl_event_loop_add_idle(g_pCompositor->m_wlEventLoop, [](void*) {
            pendingSlide = nullptr;
            for (const auto& monitor : State::monitorState()->monitors())
                announceWorkspaceSlide(monitor);
        }, nullptr);
    });
}

void exitWorkspaceSlide() {
    swipeUpdateListener.reset();
    if (pendingSlide) {
        wl_event_source_remove(pendingSlide);
        pendingSlide = nullptr;
    }
    // Nothing would tell the shell where a slide ends that goes on now
    for (const auto& monitor : State::monitorState()->monitors()) {
        const auto slide = slides.find(monitor->m_name);
        if (slide == slides.end() || slide->second.empty() || !monitor->m_activeWorkspace)
            continue;
        IPC::Socket2::sock()->postEvent({"workspaceslide", std::format("{},0,{},,0", monitor->m_name, monitor->m_activeWorkspace->addressableName())});
        g_pHyprRenderer->damageMonitor(monitor);
    }
    slides.clear();
}

} // namespace ScrollLimiter
