#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>

inline double boundedOffset(std::size_t columns, double extent, double viewport, double offset) {
    // Narrow strips retain Hyprland's normal centering; widths are never changed.
    if (columns == 0 || viewport <= 0.0 || extent < viewport)
        return offset;
    return std::clamp(offset, 0.0, extent - viewport);
}

// How much further left a column goes that has left the viewport on that side, where a bar covers its end.
// visible: how far the column still reaches into the viewport. bar: from the monitor's edge to the viewport.
// Not while fingers move the columns: it stays with the others, and goes when the view snaps into place.
inline double shiftBelowBar(double visible, double bar, bool scrolling) {
    return !scrolling && bar > 0.0 && visible <= 2.0 ? bar : 0.0;
}

// Whether the viewport's left edge cuts off a column. In between, the last answer stays, so that a finger
// resting there does not switch it back and forth.
inline bool cutsColumn(double start, double visible, bool before) {
    return before ? start < -2.0 && visible > 1.0 : start < -14.0 && visible > 10.0;
}

// From how far the fingers have gone, when a swipe gets its direction and which one. It keeps that one until it ends.
// As in Hyprland's CTrackpadGestures::gestureUpdate.
inline bool hasSwipeDirection(double x, double y) {
    return std::abs(x) >= 5.0 || std::abs(y) >= 5.0;
}
inline bool isSwipeSideways(double x, double y) {
    return std::abs(x) > std::abs(y);
}
