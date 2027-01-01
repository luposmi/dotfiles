#include "bar_blur.hpp"

#include <hyprland/src/config/ConfigValue.hpp>
#include <hyprland/src/desktop/state/FadingOutState.hpp>
#include <hyprland/src/desktop/state/WindowState.hpp>
#include <hyprland/src/desktop/view/window/Window.hpp>
#include <hyprland/src/desktop/view/window/WindowPresentation.hpp>
#include <hyprland/src/managers/fullscreen/FullscreenController.hpp>
#include <hyprland/src/render/OpenGL.hpp>
#include <hyprland/src/render/WindowRenderPresentation.hpp>

#include <GLES3/gl32.h>
#include <algorithm>
#include <drm_fourcc.h>

namespace ScrollLimiter {

namespace {

using Desktop::View::IGeometric;
using Render::GL::CGLFramebuffer; // For GLFB
using Render::GL::g_pHyprOpenGL;

SP<Render::ITexture> clear;

CRegion regionOf(const std::vector<BarSpan>& spans) {
    CRegion region;
    for (const auto& span : spans)
        region.add(CBox(span.left, span.top, span.right - span.left, span.bottom - span.top));
    return region;
}

// Hyprland's blur of the wallpaper, from before it draws any window
bool hasWallpaperBlur(Render::CRenderContext& ctx) {
    const CConfigValue<Config::INTEGER> optimized("decoration:blur:new_optimizations");
    const auto texture = g_pHyprRenderer->getBlurTexture(ctx);
    return *optimized && texture && texture->ok() && !g_pHyprRenderer->blurProviderRequiresLiveBlur();
}

class WindowBlur : public IPassElement {
  public:
    WindowBlur(const BarBackdrop& window, const CBox& area, const CRegion& region, float alpha) : area(area), region(region), alpha(alpha) {
        // Only what is behind the bar counts, as the bar is not drawn again for anything beside it
        for (auto span : backdropSpans(window, false)) {
            span.left = std::max(span.left, int(area.x));
            span.right = std::min(span.right, int(area.x + area.w));
            span.top = std::max(span.top, int(area.y));
            span.bottom = std::min(span.bottom, int(area.y + area.h));
            if (span.left < span.right && span.top < span.bottom)
                spans.push_back(span);
        }
    }

    std::vector<UP<IPassElement>> draw(Render::CRenderContext& ctx) override {
        const auto source = ctx.m_data.currentFB;
        const auto monitor = ctx.m_data.pMonitor.lock();
        const auto damage = ctx.m_data.damage.copy().intersect(region);
        if (!source || !monitor || spans.empty() || damage.empty())
            return {};
        const auto alone = g_pHyprRenderer->getWorkBuffer(ctx);
        if (!alone || alone == source)
            return {};

        SP<Render::IFramebuffer> blurred;
        {
            Render::GL::CFramebufferBindingGuard bindings{g_pHyprOpenGL};
            isolate(source, alone);
            blurred = g_pHyprRenderer->blurFramebuffer(ctx, alone, alpha, damage);
        }
        if (!blurred || !blurred->getTexture())
            return {};
        CTexPassElement::SRenderData data;
        data.tex = blurred->getTexture();
        data.box = {{}, monitor->m_transformedSize};
        data.a = alpha;
        g_pHyprRenderer->draw(ctx, data, damage);
        return {};
    }

    // So that all around what changes is drawn again as well
    bool needsLiveBlur(Render::CRenderContext&) override { return true; }
    bool needsPrecomputeBlur(Render::CRenderContext&) override { return false; }
    const char* passName() override { return "ScrollLimiterWindowBlur"; }
    ePassElementType type() override { return EK_CUSTOM; }
    std::optional<CBox> boundingBox(Render::CRenderContext& ctx) override { return area.copy().scale(1.F / ctx.m_data.pMonitor->m_scale).round(); }

  private:
    // Copies the window without anything around it. Its outermost pixels go on instead, further than the blur reaches.
    void isolate(const SP<Render::IFramebuffer>& source, const SP<Render::IFramebuffer>& target) const {
        CRegion around{CBox(0, 0, 1, 1)};
        g_pHyprRenderer->expandBlurDamage(around, 2.F);
        const int reach = std::ceil(around.getExtents().w / 2) + 4;

        g_pHyprOpenGL->disableScissor();
        target->bind();
        GLFB(target)->clearAfterInvalidation();
        const auto copy = [](int fromLeft, int fromTop, int fromRight, int fromBottom, int left, int top, int right, int bottom) {
            glBlitFramebuffer(fromLeft, fromTop, fromRight, fromBottom, left, top, right, bottom, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        };
        g_pHyprOpenGL->bindFramebuffer(GL_READ_FRAMEBUFFER, GLFB(source)->getFBID());
        g_pHyprOpenGL->bindFramebuffer(GL_DRAW_FRAMEBUFFER, GLFB(target)->getFBID());
        const auto row = [&](const BarSpan& span, int fromTop, int fromBottom, int top, int bottom) {
            copy(span.left, fromTop, span.right, fromBottom, span.left, top, span.right, bottom);
            copy(span.left, fromTop, span.left + 1, fromBottom, span.left - reach, top, span.left, bottom);
            copy(span.right - 1, fromTop, span.right, fromBottom, span.right, top, span.right + reach, bottom);
        };
        for (const auto& span : spans)
            row(span, span.top, span.bottom, span.top, span.bottom);
        const auto& first = spans.front();
        const auto& last = spans.back();
        row(first, first.top, first.top + 1, first.top - reach, first.top);
        row(last, last.bottom - 1, last.bottom, last.bottom, last.bottom + reach);
    }

    CBox area;
    CRegion region;
    float alpha;
    std::vector<BarSpan> spans;
};

} // namespace

std::vector<BarBackdrop> barBackdrops(const PHLMONITOR& monitor, const CBox& area) {
    const double scale = monitor->m_scale;
    struct Found {
        int level;
        BarBackdrop window;
    };
    std::vector<Found> found;
    const auto add = [&](int level, CBox box, int border, double rounding, double power) {
        box.translate(-monitor->m_position).scale(scale).round();
        const BarBackdrop window = {int(box.x), int(box.y), int(box.x + box.w), int(box.y + box.h), int(std::round(border * scale)), rounding * scale, power};
        if (window.left - window.border < area.x + area.w && window.right + window.border > area.x && window.top - window.border < area.y + area.h
            && window.bottom + window.border > area.y)
            found.push_back({level, window});
    };
    for (const auto& window : Desktop::windowState()->windows()) {
        if (!window->mapped() || window->isHidden() || !g_pHyprRenderer->shouldRenderWindow(window, monitor))
            continue;
        const auto presentation = window->presentation().renderPresentation();
        if (!presentation.alphaVisible)
            continue;
        const bool fullscreen = Fullscreen::controller()->isFullscreen(window);
        const auto box = window->geometricBox(IGeometric::GEOMETRIC_CURRENT).translate(presentation.workspaceOffset + presentation.floatingOffset);
        add((window->onSpecialWorkspace() ? 4 : 0) + (window->isFloating() ? 2 : 0) + (fullscreen ? 1 : 0), box, window->presentation().borderSize(),
            window->presentation().rounding(), window->presentation().roundingPower());
    }
    // A closed window fades out as a picture of itself, with its border
    for (const auto& fadeout : Desktop::fadingOutState()->fadeouts())
        if (fadeout->monitor() == monitor && fadeout->source().type == Desktop::eFadeoutSource::WINDOW && fadeout->workspace() == monitor->m_activeWorkspace)
            add(3, fadeout->geometricBox(IGeometric::GEOMETRIC_CURRENT), 0, 0, 2);
    std::ranges::stable_sort(found, {}, &Found::level);

    std::vector<BarBackdrop> windows;
    for (const auto& [level, window] : found)
        windows.push_back(window);
    return windows;
}

void blurBehindBar(Render::CRenderContext& ctx, const PHLLS& layer, const CBox& area, const CRegion& mask, float alpha, const std::vector<BarBackdrop>& windows) {
    // From the top: what a window covers is not behind the glass anymore for those below it
    CRegion open = mask;
    std::vector<UP<IPassElement>> elements;
    for (auto window = windows.rbegin(); window != windows.rend() && !open.empty(); ++window) {
        const auto inside = regionOf(backdropSpans(*window, false)).intersect(open);
        if (!inside.empty())
            elements.push_back(makeUnique<WindowBlur>(*window, area, inside, alpha));
        open.subtract(regionOf(backdropSpans(*window, true)));
    }
    if (!open.empty()) {
        if (!clear) {
            uint32_t pixel = 0;
            clear = g_pHyprRenderer->createTexture(DRM_FORMAT_ARGB8888, reinterpret_cast<uint8_t*>(&pixel), 4, Vector2D(1, 1));
        }
        CTexPassElement::SRenderData data;
        data.tex = clear;
        data.box = area;
        data.a = alpha;
        data.blurA = alpha;
        data.blur = true;
        data.currentLS = layer;
        data.discardMode = 0;
        data.clipRegion = open;
        if (hasWallpaperBlur(ctx))
            data.liveBlurOverride = false; // Whatever the layer's xray rule is, which the shell's own drawing goes by
        Render::IHyprRenderer::addPassElement(ctx, makeUnique<CTexPassElement>(std::move(data)));
    }
    for (auto& element : elements)
        Render::IHyprRenderer::addPassElement(ctx, std::move(element));
}

void exitBarBlur() {
    clear.reset();
}

} // namespace ScrollLimiter
