#pragma once

#include <hyprland/src/plugins/PluginAPI.hpp>
#include <hyprland/src/output/Monitor.hpp>
#include <hyprland/src/workspace/HLWorkspace.hpp>

#include <optional>
#include <string_view>

namespace ScrollLimiter {

CFunctionHook* hookUniqueFunction(HANDLE handle, const char* symbol, std::string_view demangledPrefix,
                                  void* detour, const char* label);

// Whether fingers move the columns of a workspace right now
bool isScrolling(const PHLWORKSPACE& workspace);

void initScrollBounds(HANDLE handle);
void exitScrollBounds();

void initBarClearance(HANDLE handle);
void exitBarClearance();
bool isColumnCut(const PHLWORKSPACE& workspace);

void initFullscreenViewport(HANDLE handle);
void exitFullscreenViewport();

void initWorkspaceSlide(HANDLE handle);
void exitWorkspaceSlide();
double slideOffset(const PHLMONITOR& monitor);
bool slidesAlong(const PHLWORKSPACE& workspace, const PHLMONITOR& monitor);
void announceWorkspaceSlide(const PHLMONITOR& monitor);

// The bar of a monitor, in logical pixels
struct BarSide {
    bool right = false;
    double width = 0;
};

void initBarRenderer(HANDLE handle);
void exitBarRenderer();
std::optional<BarSide> drawnBar(const PHLMONITOR& monitor);
void followBar(const PHLMONITOR& monitor);

void initEdgeStrips();
void exitEdgeStrips();

void initMenuStack(HANDLE handle);
void exitMenuStack();

} // namespace ScrollLimiter
