#include "bar_coverage.hpp"

#include <hyprland/src/desktop/state/FadingOutState.hpp>
#include <hyprland/src/desktop/state/WindowState.hpp>
#include <hyprland/src/desktop/view/window/Window.hpp>
#include <hyprland/src/desktop/view/window/WindowPresentation.hpp>
#include <hyprland/src/managers/fullscreen/FullscreenController.hpp>
#include <hyprland/src/render/WindowRenderPresentation.hpp>
#include <hyprland/src/state/workspace/State.hpp>

#include <string>
#include <unordered_map>

namespace ScrollLimiter {

namespace {

using Desktop::View::IGeometric;

// Workspaces whose windows hide the wallpaper, or did until they moved
std::unordered_map<std::string, bool> covered;

struct Candidate {
    BarWindow part;
    double gap = 0;
    bool fullscreen = false;
};

bool isMoving(const PHLWINDOW& window) {
    return window->positionAnimation()->isBeingAnimated() || window->sizeAnimation()->isBeingAnimated();
}

// Floating windows are only on top of the wallpaper, unless they are maximized or fullscreen
std::vector<PHLWINDOW> coveringWindows(const PHLWORKSPACE& workspace, const PHLWORKSPACE& special) {
    std::vector<PHLWINDOW> windows;
    for (const auto& window : Desktop::windowState()->windows())
        if (window->mapped() && !window->isHidden() && window->m_workspace && (window->m_workspace == workspace || window->m_workspace == special)
            && (!window->isFloating() || Fullscreen::controller()->isFullscreen(window)))
            windows.push_back(window);
    return windows;
}

// The rows beside a window, and how much of them it colors. Its border, and the rounding that is left, count as it.
void place(BarWindow& part, const CBox& box, double inset, double fill, const PHLMONITOR& monitor, const BarSide& side, int top, int bottom) {
    const double scale = monitor->m_scale;
    const int reach = std::ceil(WINDOW_REACH * scale);
    const int windowTop = std::lround((box.y - monitor->m_position.y) * scale), windowBottom = std::lround((box.y + box.h - monitor->m_position.y) * scale);
    part.windowTop = windowTop;
    part.top = std::max(top, windowTop - reach);
    part.bottom = std::min(bottom, windowBottom + reach);
    part.start = windowTop + std::ceil(inset * scale);
    part.end = windowBottom - std::ceil(inset * scale);
    part.from = std::lround(side.width * scale * (1 - fill));
}

// A closed window fades out as a picture of itself, which Hyprland does not connect to the window
SP<Desktop::IFadeout> fadeoutOf(EdgeStrip& strip) {
    if (const auto known = strip.fadeout.lock())
        return known;
    const auto strips = closedEdgeStrips(strip.workspace.lock());
    for (const auto& fadeout : Desktop::fadingOutState()->fadeouts()) {
        const auto source = fadeout->source();
        if (source.type != Desktop::eFadeoutSource::WINDOW || source.workspace != strip.workspace || fadeout->plane() != Desktop::FADEOUT_PLANE_WINDOW_TILED
            || std::ranges::any_of(strips, [&](const auto& other) { return other->fadeout == fadeout; }))
            continue;
        strip.fadeout = fadeout;
        return fadeout;
    }
    return {};
}

} // namespace

// Whether the wallpaper shows is decided by where the windows are going, so that it does not change halfway. How much of
// the bar has their color then follows from where they are in this very frame: it comes and goes along with their edge.
BarView barView(const PHLMONITOR& monitor, const BarSide& side, const BarTints& tints) {
    const double scale = monitor->m_scale;
    const int height = std::lround(monitor->logicalBox().h * scale);
    const auto usable = monitor->logicalBoxMinusReserved();
    const bool edges = canCopyEdges(monitor);

    BarView view;
    std::vector<BarRows> places;
    const auto add = [&](const PHLWORKSPACE& workspace) {
        const double offset = workspace->m_renderOffset->value().y; // Rounded to pixels like the windows
        const int top = std::lround(offset * scale), bottom = std::lround(offset * scale + height);
        const auto windows = coveringWindows(workspace, workspace == monitor->m_activeWorkspace ? monitor->m_activeSpecialWorkspace : nullptr);

        std::vector<BarBox> goals;
        for (const auto& window : windows) {
            const auto goal = window->geometricBox(IGeometric::GEOMETRIC_GOAL);
            goals.push_back({goal.x, goal.y, goal.x + goal.w, goal.y + goal.h});
        }
        // Also asked of the windows, as nothing is announced for a workspace that has become empty
        const double edge = side.right ? monitor->m_position.x + monitor->m_size.x - side.width : monitor->m_position.x + side.width;
        const bool cut = isColumnCut(workspace) && std::ranges::any_of(goals, [&](const BarBox& box) { return box.left < edge - WINDOW_REACH && box.right > edge + WINDOW_REACH; });
        const bool covers = !cut && coversArea(goals, {usable.x, usable.y, usable.x + usable.w, usable.y + usable.h});
        const uint32_t behind = cut ? tints.cut : tints.glass;
        bool& before = covered[workspace->addressableName()];
        if (!edges) {
            before = covers;
            places.push_back({top, bottom, covers ? tints.covered : behind});
            return;
        }
        if (!covers && !before) {
            places.push_back({top, bottom, behind});
            return;
        }

        bool moving = false;
        std::vector<Candidate> candidates;
        for (const auto& window : windows) {
            const auto presentation = window->presentation().renderPresentation();
            if (!presentation.alphaVisible)
                continue;
            moving = moving || isMoving(window);
            const auto box = window->geometricBox(IGeometric::GEOMETRIC_CURRENT).translate(presentation.workspaceOffset + presentation.floatingOffset);
            const double gap = gapToBar(box, window->presentation().borderSize(), monitor, side);
            const double visible = side.right ? monitor->m_position.x + monitor->m_size.x - side.width - box.x : box.x + box.w - monitor->m_position.x - side.width;
            if (visible <= 0)
                continue;
            const auto strip = edgeStrip(window);
            // One that leaves below the bar for the next one keeps its color until that one comes. Under a finger the
            // wallpaper or the cut window show as soon as it goes, and one that was cut off before gets no color.
            const double fill = barFill(gap < 0 && (!covers || isScrolling(window->m_workspace) || !strip->shown) ? -gap : gap);
            if (fill <= 0)
                continue;
            Candidate candidate = {.gap = gap, .fullscreen = Fullscreen::controller()->isFullscreen(window)};
            candidate.part.strip = strip;
            place(candidate.part, box, window->presentation().rounding(), fill, monitor, side, top, bottom);
            candidates.push_back(std::move(candidate));
        }
        std::ranges::stable_sort(candidates, [](const auto& a, const auto& b) { return a.fullscreen != b.fullscreen ? b.fullscreen : a.gap < b.gap; });
        for (const auto& strip : closedEdgeStrips(workspace)) {
            const auto fadeout = strip->shown ? fadeoutOf(*strip) : nullptr;
            if (!fadeout)
                continue;
            moving = true;
            const auto box = fadeout->geometricBox(IGeometric::GEOMETRIC_CURRENT);
            Candidate candidate;
            candidate.part.strip = strip;
            candidate.part.alpha = std::clamp(fadeout->alpha(), 0.F, 1.F);
            place(candidate.part, box, 0, 1, monitor, side, top, bottom);
            candidates.push_back(std::move(candidate));
        }
        before = covers || (moving && !candidates.empty());
        if (!before)
            candidates.clear();

        // Nothing of the tint shows where windows have the whole width
        std::vector<BarBox> full;
        for (const auto& candidate : candidates)
            if (candidate.part.from <= 0 && candidate.part.alpha >= 1)
                full.push_back({0, double(candidate.part.top), 1, double(candidate.part.bottom)});
        const bool hidden = coversArea(full, {0, double(top), 1, double(bottom)});
        places.push_back({top, bottom, hidden ? tints.covered | 0xff000000 : behind});
        for (auto& candidate : candidates)
            if (candidate.part.top < candidate.part.bottom && candidate.part.top < height && candidate.part.bottom > 0)
                view.windows.push_back(std::move(candidate.part));
    };
    for (const auto& ref : State::Workspace::state()->workspaceRefs())
        if (const auto workspace = ref.lock(); slidesAlong(workspace, monitor))
            add(workspace);
    add(monitor->m_activeWorkspace);
    view.rows = barRows(height, tints.glass, places);
    return view;
}

void forgetBarCoverage() {
    covered.clear();
}

} // namespace ScrollLimiter
