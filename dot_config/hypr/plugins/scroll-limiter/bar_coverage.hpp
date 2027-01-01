#pragma once

#include "bar_geometry.hpp"
#include "edge_strip.hpp"

#include <vector>

namespace ScrollLimiter {

struct BarTints {
    uint32_t glass = 0;   // While the wallpaper shows
    uint32_t cut = 0;     // While the bar cuts off a window
    uint32_t covered = 0; // Without any wallpaper, where a window's own color is not known
};

// What the bar shows in one frame, all in pixels
struct BarView {
    std::vector<BarRows> rows; // The tints, from top to bottom
    std::vector<BarWindow> windows; // On top of them, in order
    std::vector<BarBackdrop> behind; // The windows below the bar, the lowest first
    bool operator==(const BarView&) const = default;
};

BarView barView(const PHLMONITOR& monitor, const BarSide& side, const BarTints& tints);
void forgetBarCoverage();

} // namespace ScrollLimiter
