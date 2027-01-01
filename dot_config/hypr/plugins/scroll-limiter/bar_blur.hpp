#pragma once

#include "bar_geometry.hpp"
#include "plugin.hpp"

#include <hyprland/src/render/Renderer.hpp>

#include <vector>

namespace ScrollLimiter {

// The windows that reach below the bar, the lowest first. area: the bar's layer, in pixels of the monitor.
std::vector<BarBackdrop> barBackdrops(const PHLMONITOR& monitor, const CBox& area);

// Blurs what is behind the bar in the mask, in pixels of the monitor. Each window is blurred by itself and the wallpaper
// without any window, so that nothing runs over a window's edge. Borders stay as sharp as they are.
void blurBehindBar(Render::CRenderContext& ctx, const PHLLS& layer, const CBox& area, const CRegion& mask, float alpha, const std::vector<BarBackdrop>& windows);

void exitBarBlur();

} // namespace ScrollLimiter
