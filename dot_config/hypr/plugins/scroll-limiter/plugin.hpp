#pragma once

#include <hyprland/src/plugins/PluginAPI.hpp>
#include <hyprland/src/output/Monitor.hpp>
#include <hyprland/src/workspace/HLWorkspace.hpp>

#include <string_view>

namespace ScrollLimiter {

CFunctionHook* hookUniqueFunction(HANDLE handle, const char* symbol, std::string_view demangledPrefix,
                                  void* detour, const char* label);

bool isSwiping();

void initScrollBounds(HANDLE handle);
void exitScrollBounds();

void initBarClearance(HANDLE handle);
void exitBarClearance();

void initFullscreenViewport(HANDLE handle);
void exitFullscreenViewport();

void initWorkspaceSlide(HANDLE handle);
void exitWorkspaceSlide();
double slideOffset(const PHLMONITOR& monitor);
bool slidesAlong(const PHLWORKSPACE& workspace, const PHLMONITOR& monitor);
void announceWorkspaceSlide(const PHLMONITOR& monitor);

void initBarRenderer(HANDLE handle);
void exitBarRenderer();
bool isBarDrawn(const PHLMONITOR& monitor);
void followBarSlide(const PHLMONITOR& monitor);

} // namespace ScrollLimiter
