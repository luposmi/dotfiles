#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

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

// Rows of pixels beside one workspace, and the bar's color (0xAARRGGBB) there
struct BarRows {
    int top, bottom;
    uint32_t color;
    bool operator==(const BarRows&) const = default;
};

// The whole height of the bar in order, from the places of the sliding workspaces. Later ones lie on top, and
// where there is none, as between two that move apart after a reversal, the wallpaper shows.
inline std::vector<BarRows> barRows(int height, uint32_t empty, const std::vector<BarRows>& workspaces) {
    std::vector<int> edges = {0, height};
    for (const auto& workspace : workspaces)
        for (const int edge : {workspace.top, workspace.bottom})
            if (edge > 0 && edge < height)
                edges.push_back(edge);
    std::ranges::sort(edges);

    std::vector<BarRows> rows;
    for (std::size_t i = 1; i < edges.size(); ++i) {
        if (edges[i - 1] == edges[i])
            continue;
        uint32_t color = empty;
        for (const auto& workspace : workspaces)
            if (workspace.top <= edges[i - 1] && workspace.bottom >= edges[i])
                color = workspace.color;
        if (!rows.empty() && rows.back().color == color)
            rows.back().bottom = edges[i];
        else
            rows.push_back({edges[i - 1], edges[i], color});
    }
    return rows;
}

// How much of a pixel the bar covers, across pixels from the screen's edge: a strip, and beside both of its
// ends a concave corner. All in pixels.
inline double barCoverage(int across, int y, int height, double bar, double corner) {
    const double x = across + 0.5;
    if (x < bar)
        return 1.0;
    const double end = std::min(y, height - 1 - y) + 0.5;
    if (end >= corner || x >= bar + corner)
        return 0.0;
    return std::clamp(std::hypot(bar + corner - x, corner - end) - corner + 0.5, 0.0, 1.0);
}
