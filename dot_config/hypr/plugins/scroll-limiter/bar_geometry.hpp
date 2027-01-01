#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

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

// The bar's shape, in pixels: a strip along the screen's edge, and beside both of its ends a concave corner. line is
// the width of the divider: the strip's last pixels, and along the corners' arcs just outside of them.
// edge_strip.cpp has the same in its shader.
struct BarShape {
    int height = 0;
    double bar = 0, corner = 0;
    int line = 0;
    bool operator==(const BarShape&) const = default;
};

// How much of a pixel the bar covers, across pixels from the screen's edge
inline double barCoverage(const BarShape& shape, int across, int y) {
    const double x = across + 0.5;
    if (x < shape.bar)
        return 1.0;
    const double end = std::min(y, shape.height - 1 - y) + 0.5;
    if (end >= shape.corner || x >= shape.bar + shape.corner)
        return 0.0;
    return std::clamp(std::hypot(shape.bar + shape.corner - x, shape.corner - end) - shape.corner + 0.5, 0.0, 1.0);
}

// The same for the divider
inline double barLine(const BarShape& shape, int across, int y) {
    const double x = across + 0.5;
    const double end = std::min(y, shape.height - 1 - y) + 0.5;
    if (end >= shape.corner)
        return x < shape.bar && x > shape.bar - shape.line ? 1.0 : 0.0;
    if (x < shape.bar || x >= shape.bar + shape.corner)
        return 0.0;
    const double distance = std::hypot(shape.bar + shape.corner - x, shape.corner - end);
    return std::clamp(std::min(shape.corner - distance, distance - shape.corner + shape.line) + 0.5, 0.0, 1.0);
}

struct BarBox {
    double left, top, right, bottom;
};

// Around a window, in logical pixels: its border, which is not part of its size, and rounding
constexpr double WINDOW_REACH = 3;

// Whether windows hide all of area. Any gap shows what is behind them: around several tiled windows, or beside a
// narrow column. The shell has the same in window_cover.js.
inline bool coversArea(const std::vector<BarBox>& windows, const BarBox& area) {
    std::vector<BarBox> boxes;
    std::vector<double> xs = {area.left, area.right}, ys = {area.top, area.bottom};
    for (const auto& window : windows) {
        const BarBox box = {std::max(area.left, window.left - WINDOW_REACH), std::max(area.top, window.top - WINDOW_REACH),
                            std::min(area.right, window.right + WINDOW_REACH), std::min(area.bottom, window.bottom + WINDOW_REACH)};
        if (box.left >= box.right || box.top >= box.bottom)
            continue;
        boxes.push_back(box);
        xs.insert(xs.end(), {box.left, box.right});
        ys.insert(ys.end(), {box.top, box.bottom});
    }
    std::ranges::sort(xs);
    std::ranges::sort(ys);
    // Between neighbouring edges a box covers all or nothing
    for (std::size_t i = 1; i < xs.size(); ++i)
        for (std::size_t j = 1; j < ys.size(); ++j)
            if (xs[i - 1] < xs[i] && ys[j - 1] < ys[j] && std::ranges::none_of(boxes, [&](const BarBox& box) {
                    return box.left <= xs[i - 1] && box.right >= xs[i] && box.top <= ys[j - 1] && box.bottom >= ys[j];
                }))
                return false;
    return true;
}

// How much of the bar's width a window colors, from the gap between them in logical pixels: nothing at the gap that
// windows keep while the wallpaper shows, and everything once it is closed.
inline double barFill(double gap) {
    return std::clamp((8.0 - gap) / 6.0, 0.0, 1.0);
}

// A window behind the bar, in pixels of the monitor: without its border, which goes around it
struct BarBackdrop {
    int left = 0, top = 0, right = 0, bottom = 0;
    int border = 0;
    double rounding = 0, power = 2;
    bool operator==(const BarBackdrop&) const = default;
};

// Columns from left to before right, in the rows from top to before bottom
struct BarSpan {
    int left, top, right, bottom;
    bool operator==(const BarSpan&) const = default;
};

// The pixels of a window from top to bottom: with border those that it touches at all, without only those that are
// whole and have nothing of the border's smooth edge. Both follow its rounded corners.
inline std::vector<BarSpan> backdropSpans(const BarBackdrop& window, bool withBorder) {
    const int around = withBorder ? window.border : 0;
    const int left = window.left - around, top = window.top - around, right = window.right + around, bottom = window.bottom + around;
    const double radius = window.rounding > 0 ? window.rounding + around : 0;
    const double reach = radius + (withBorder ? 0.6 : -0.6); // Hyprland smooths the edge over that much on both sides
    std::vector<BarSpan> spans;
    for (int y = top; y < bottom; ++y) {
        int inset = 0;
        const double rise = radius - (std::min(y - top, bottom - 1 - y) + 0.5);
        if (rise > 0)
            while (inset < radius && std::pow(std::pow(std::max(radius - inset - 0.5, 0.0), window.power) + std::pow(rise, window.power), 1 / window.power) > reach)
                ++inset;
        const BarSpan row = {left + inset, y, right - inset, y + 1};
        if (row.left >= row.right)
            continue;
        if (!spans.empty() && spans.back().bottom == y && spans.back().left == row.left && spans.back().right == row.right)
            spans.back().bottom = y + 1;
        else
            spans.push_back(row);
    }
    return spans;
}
