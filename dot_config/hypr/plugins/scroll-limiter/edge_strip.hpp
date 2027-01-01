#pragma once

#include "bar_geometry.hpp"
#include "plugin.hpp"

#include <hyprland/src/desktop/state/Fadeout.hpp>
#include <hyprland/src/render/Framebuffer.hpp>
#include <hyprland/src/render/Renderer.hpp>

#include <vector>

namespace ScrollLimiter {

// The pixels just inside a window's edge beside the bar, in the window's own rows: they stay right while it slides, and
// where something is in front of it or it is off the screen. Only the GPU has them.
struct EdgeStrip {
    PHLWINDOWREF window;
    PHLWORKSPACEREF workspace;
    SP<Render::IFramebuffer> pixels; // As they are in the window
    SP<Render::IFramebuffer> colors; // One for each row, without what is written there
    int first = 0, last = 0;         // The rows that were copied
    uint64_t copied = 0;     // In which frame
    bool shown = false;      // Whether the bar has its color
    bool closed = false;
    WP<Desktop::IFadeout> fadeout; // Of the closed window
};

// A part of the bar in a window's color, in pixels
struct BarWindow {
    SP<EdgeStrip> strip;
    int top = 0, bottom = 0;
    int start = 0, end = 0; // The rows of the window that have its color, which can be fewer
    int windowTop = 0;
    int from = 0; // Its color begins this far from the screen's edge
    float alpha = 1;
    bool operator==(const BarWindow&) const = default;
};

// How far a window is from the bar's edge in logical pixels, without its border. Negative if the bar cuts it off.
double gapToBar(const CBox& window, double border, const PHLMONITOR& monitor, const BarSide& side);

bool canCopyEdges(const PHLMONITOR& monitor);
SP<EdgeStrip> edgeStrip(const PHLWINDOW& window);
std::vector<SP<EdgeStrip>> closedEdgeStrips(const PHLWORKSPACE& workspace);
// Takes note of which windows the bar shows. Only those are copied, all of it at first.
void showEdges(const PHLMONITOR& monitor, const BarSide& side, const std::vector<BarWindow>& before, const std::vector<BarWindow>& now);
// The rows of the monitor in which the edge of a shown window is drawn again in the next frame, and so the bar must be
CRegion edgeDamage(const PHLMONITOR& monitor, const BarSide& side, const std::vector<BarWindow>& windows);
void drawEdges(Render::CRenderContext& ctx, const CBox& box, const BarShape& shape, bool right, uint32_t fallback, float alpha, std::vector<BarWindow> windows);

} // namespace ScrollLimiter
