#pragma once

#include <algorithm>
#include <cstddef>

inline double boundedOffset(std::size_t columns, double extent, double viewport, double offset) {
    // Narrow strips retain Hyprland's normal centering; widths are never changed.
    if (columns == 0 || viewport <= 0.0 || extent < viewport)
        return offset;
    return std::clamp(offset, 0.0, extent - viewport);
}

// How much further left a column goes that has left the viewport on that side, where a bar covers its end.
// visible: how far the column still reaches into the viewport. bar: from the monitor's edge to the viewport.
// Not during a swipe: the column stays with the fingers, and goes when the view snaps into place.
inline double shiftBelowBar(double visible, double bar, bool swiping) {
    return !swiping && bar > 0.0 && visible <= 2.0 ? bar : 0.0;
}

// Whether the viewport's left edge cuts off a column. In between, the last answer stays, so that a finger
// resting there does not switch it back and forth.
inline bool cutsColumn(double start, double visible, bool before) {
    return before ? start < -2.0 && visible > 1.0 : start < -14.0 && visible > 10.0;
}
