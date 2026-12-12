#pragma once

#include <algorithm>
#include <cstddef>

inline double boundedOffset(std::size_t columns, double extent, double viewport, double offset) {
    // Narrow strips retain Hyprland's normal centering; widths are never changed.
    if (columns == 0 || viewport <= 0.0 || extent < viewport)
        return offset;
    return std::clamp(offset, 0.0, extent - viewport);
}
