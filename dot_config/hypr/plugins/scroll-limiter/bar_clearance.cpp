#include "bounds.hpp"
#include "plugin.hpp"

#include <hyprland/src/ipc/s2/S2.hpp>
#include <hyprland/src/layout/algorithm/Algorithm.hpp>
#include <hyprland/src/layout/algorithm/tiled/scrolling/ScrollTapeController.hpp>
#include <hyprland/src/layout/algorithm/tiled/scrolling/ScrollingAlgorithm.hpp>

#include <format>
#include <string>
#include <type_traits>
#include <unordered_map>

namespace ScrollLimiter {

namespace {

using Controller = Layout::Tiled::CScrollTapeController;
using StripBox = CBox (*)(Controller*, size_t, const CBox&, const Vector2D&, bool);
static_assert(std::is_same_v<decltype(&Controller::calculateStripBox), CBox (Controller::*)(size_t, const CBox&, const Vector2D&, bool)>);

CFunctionHook* stripHook = nullptr;
std::unordered_map<std::string, bool> cutWorkspaces;

PHLWORKSPACE workspaceOf(const Controller* controller, size_t index) {
    if (index >= controller->stripCount())
        return {};
    const auto column = controller->getStrip(index).userData.lock();
    if (!column || column->targetDatas.empty())
        return {};
    const auto target = column->targetDatas.front()->target.lock();
    return target ? target->workspace() : nullptr;
}

// Hyprland announces no scrolling. The bar looks different while it cuts off a window, so tell it when that changes.
void announceCut(Controller* controller, const CBox& area, double bar, bool fullscreenOnOne, const PHLWORKSPACE& workspace) {
    bool& before = cutWorkspaces[workspace->addressableName()];
    bool now = false;
    for (size_t i = 0; i < controller->stripCount() && !now; ++i) {
        const double start = controller->calculateStripStart(i, area, fullscreenOnOne) - controller->getOffset();
        const double visible = start + controller->calculateStripSize(i, area, fullscreenOnOne);
        now = cutsColumn(start, visible - shiftBelowBar(visible, bar, isScrolling(workspace)), before);
    }
    if (now == before)
        return;
    before = now;
    IPC::Socket2::sock()->postEvent({"scrollcut", std::format("{},{}", workspace->addressableName(), now ? 1 : 0)});
}

// A column that ends beside the bar would still reach below it, and show through a translucent bar as if it went on.
CBox clearedStripBox(Controller* controller, size_t index, const CBox& area, const Vector2D& origin, bool fullscreenOnOne) {
    CBox box = reinterpret_cast<StripBox>(stripHook->m_original)(controller, index, area, origin, fullscreenOnOne);
    if (!controller->isPrimaryHorizontal() || controller->isReversed())
        return box;
    const auto workspace = workspaceOf(controller, index);
    const auto monitor = workspace ? workspace->m_monitor.lock() : nullptr;
    if (!monitor)
        return box;
    const double bar = origin.x - monitor->logicalBox().x;
    if (index == 0)
        announceCut(controller, area, bar, fullscreenOnOne, workspace);
    box.x -= shiftBelowBar(box.x + box.w - origin.x, bar, isScrolling(workspace));
    return box;
}

} // namespace

bool isColumnCut(const PHLWORKSPACE& workspace) {
    const auto cut = cutWorkspaces.find(workspace->addressableName());
    return cut != cutWorkspaces.end() && cut->second;
}

void initBarClearance(HANDLE handle) {
    stripHook = hookUniqueFunction(handle, "calculateStripBox",
                                   "Layout::Tiled::CScrollTapeController::calculateStripBox(",
                                   reinterpret_cast<void*>(clearedStripBox), "column");
}

void exitBarClearance() {
    if (stripHook)
        stripHook->unhook();
    stripHook = nullptr;
    cutWorkspaces.clear();
}

} // namespace ScrollLimiter
