#include "bounds.hpp"
#include "plugin.hpp"

#include <hyprland/src/layout/algorithm/tiled/scrolling/ScrollTapeController.hpp>

#include <type_traits>

namespace ScrollLimiter {

namespace {

using Controller = Layout::Tiled::CScrollTapeController;
using CameraOffset = double (*)(Controller*, const CBox&, bool);
static_assert(std::is_same_v<decltype(&Controller::calculateCameraOffset), double (Controller::*)(const CBox&, bool)>);

CFunctionHook* cameraHook = nullptr;

double limitedCameraOffset(Controller* controller, const CBox& area, bool fullscreenOnOne) {
    const double offset = reinterpret_cast<CameraOffset>(cameraHook->m_original)(controller, area, fullscreenOnOne);
    const double viewport = controller->isPrimaryHorizontal() ? area.w : area.h;
    const double extent = controller->calculateMaxExtent(area, fullscreenOnOne);
    const double limited = boundedOffset(controller->stripCount(), extent, viewport, offset);
    if (limited != offset) {
        auto& inhibitor = controller->getScrollInhibitor();
        if (inhibitor.isInhibited)
            inhibitor.offsetWhenInhibited = limited;
        controller->setOffset(limited);
    }
    return limited;
}

} // namespace

void initScrollBounds(HANDLE handle) {
    cameraHook = hookUniqueFunction(handle, "calculateCameraOffset",
                                    "Layout::Tiled::CScrollTapeController::calculateCameraOffset(",
                                    reinterpret_cast<void*>(limitedCameraOffset), "camera boundary");
}

void exitScrollBounds() {
    if (cameraHook)
        cameraHook->unhook();
    cameraHook = nullptr;
}

} // namespace ScrollLimiter
