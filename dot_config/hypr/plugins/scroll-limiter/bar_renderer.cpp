#include "bar_blur.hpp"
#include "bar_coverage.hpp"
#include "bar_geometry.hpp"
#include "edge_strip.hpp"
#include "plugin.hpp"

#include <hyprland/src/desktop/view/LayerSurface.hpp>
#include <hyprland/src/ipc/s1/S1.hpp>
#include <hyprland/src/protocols/LayerShell.hpp>
#include <hyprland/src/render/Renderer.hpp>
#include <hyprland/src/state/MonitorState.hpp>

#include <cmath>
#include <drm_fourcc.h>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace ScrollLimiter {

namespace {

// The bar's background, a layer of its own below the bar. It is drawn here instead, from where the windows are in the
// same frame: the shell hears of that only afterwards. What the shell draws in it shows only without this plugin.
constexpr auto BAR_LAYER = "quickshell:verticalBarBackground";

struct BarTexture {
    uint32_t color;
    SP<Render::ITexture> texture;
    CRegion blurred; // Where it is opaque enough for the layer's blur
};

struct Bar {
    BarSide side;
    double corner = 0;
    BarTints tints;
    uint32_t divider = 0;

    Vector2D size; // In pixels. The textures are for this size, shape and ignoreAlpha.
    BarShape shape;
    float ignoreAlpha = 0;
    std::vector<BarTexture> textures;

    BarView drawn;
};

using RenderLayer = void (*)(Render::IHyprRenderer*, Render::CRenderContext&, PHLLS, PHLMONITOR, const Time::steady_tp&, bool, bool, bool);

HANDLE pluginHandle = nullptr;
CFunctionHook* layerHook = nullptr;
SP<IPC::Socket1::SCommand> barCommand;
std::unordered_map<std::string, Bar> bars; // By monitor

// The layer, if the shell shows the bar that it sent the colors for
PHLLS barLayer(const PHLMONITOR& monitor, const Bar& bar) {
    for (const auto& ref : monitor->m_layerSurfaceLayers[ZWLR_LAYER_SHELL_V1_LAYER_TOP]) {
        const auto layer = ref.lock();
        if (!layer || layer->m_namespace != BAR_LAYER || !layer->mapped())
            continue;
        const auto size = layer->size(Desktop::View::IGeometric::GEOMETRIC_CURRENT);
        if (std::abs(size.x - bar.side.width - bar.corner) < 1 && std::abs(size.y - monitor->logicalBox().h) < 1)
            return layer;
    }
    return {};
}

const BarTexture& barTexture(Bar& bar, uint32_t color) {
    for (const auto& texture : bar.textures)
        if (texture.color == color)
            return texture;

    const int width = bar.size.x, height = bar.size.y;
    const double alpha = (color >> 24) / 255.0, dividerAlpha = (bar.divider >> 24) / 255.0;
    std::vector<uint32_t> pixels(size_t(width) * height);
    CRegion blurred;
    for (int y = 0; y < height; ++y) {
        int opaque = 0;
        for (int across = 0; across < width; ++across) {
            const double tint = alpha * barCoverage(bar.shape, across, y), line = dividerAlpha * barLine(bar.shape, across, y);
            const double a = line + tint * (1 - line);
            if (a <= 0)
                continue;
            if (tint > bar.ignoreAlpha)
                opaque = across + 1;
            uint32_t pixel = std::lround(a * 255) << 24;
            for (const int shift : {16, 8, 0})
                pixel |= uint32_t(std::lround(line * (bar.divider >> shift & 0xff) + tint * (1 - line) * (color >> shift & 0xff))) << shift;
            pixels[size_t(y) * width + (bar.side.right ? width - 1 - across : across)] = pixel;
        }
        if (opaque)
            blurred.add(CBox(bar.side.right ? width - opaque : 0, y, opaque, 1));
    }
    return bar.textures.emplace_back(color, g_pHyprRenderer->createTexture(DRM_FORMAT_ARGB8888, reinterpret_cast<uint8_t*>(pixels.data()), width * 4, bar.size), blurred);
}

CBox layerBox(const PHLLS& layer, const PHLMONITOR& monitor) {
    return layer->geometricBox(Desktop::View::IGeometric::GEOMETRIC_CURRENT).translate(-monitor->m_position).scale(monitor->m_scale).round();
}

bool drawBar(Render::CRenderContext& ctx, const PHLLS& layer, const PHLMONITOR& monitor) {
    const auto entry = bars.find(monitor->m_name);
    if (entry == bars.end() || barLayer(monitor, entry->second) != layer)
        return false;
    auto& bar = entry->second;
    const auto& rows = bar.drawn.rows;
    // What keeps Hyprland from drawing a layer
    if (rows.empty() || !ctx.shouldRenderContent(layer->m_ruleApplicator->noScreenShare().valueOrDefault()) || !layer->acceptsInput() || !layer->alphaNonZero())
        return false;

    const CBox box = layerBox(layer, monitor);
    const float ignoreAlpha = layer->m_ruleApplicator->ignoreAlpha().valueOrDefault();
    const BarShape shape = {int(box.h), std::round(bar.side.width * monitor->m_scale), bar.corner * monitor->m_scale, bar.divider ? std::max(1, int(std::lround(monitor->m_scale))) : 0};
    if (bar.size != box.size() || bar.shape != shape || bar.ignoreAlpha != ignoreAlpha) {
        bar.textures.clear();
        bar.size = box.size();
        bar.shape = shape;
        bar.ignoreAlpha = ignoreAlpha;
    }

    CTexPassElement::SRenderData data;
    data.box = box;
    data.a = layer->alpha()[Desktop::View::LS_ALPHA_FADE]->value();
    data.currentLS = layer;
    data.discardMode = 0;

    // Before any color is on the bar
    if (layer->shouldBlur() && !ctx.m_renderingSnapshot) {
        CRegion glass;
        for (const auto& row : rows)
            if (row.color >> 24 < 0xff)
                glass.add(barTexture(bar, row.color).blurred.copy().intersect(0, row.top, box.w, row.bottom - row.top));
        if (!glass.empty())
            blurBehindBar(ctx, layer, box, glass.translate(box.pos()), data.a, bar.drawn.behind);
    }
    for (const auto& row : rows) {
        auto tint = data;
        tint.tex = barTexture(bar, row.color).texture;
        tint.clipBox = {box.x, box.y + row.top, box.w, double(row.bottom - row.top)};
        Render::IHyprRenderer::addPassElement(ctx, makeUnique<CTexPassElement>(std::move(tint)));
    }
    if (!bar.drawn.windows.empty())
        drawEdges(ctx, box, shape, bar.side.right, bar.tints.covered, data.a, bar.drawn.windows);
    return true;
}

void renderLayer(Render::IHyprRenderer* renderer, Render::CRenderContext& ctx, PHLLS layer, PHLMONITOR monitor, const Time::steady_tp& time,
                 bool popups, bool lockscreen, bool workspaceScene) {
    if (!popups && !lockscreen && !workspaceScene && layer && monitor && layer->m_namespace == BAR_LAYER && drawBar(ctx, layer, monitor))
        return;
    reinterpret_cast<RenderLayer>(layerHook->m_original)(renderer, ctx, layer, monitor, time, popups, lockscreen, workspaceScene);
}

void damageBar(const PHLLS& layer) {
    g_pHyprRenderer->damageBox(layer->geometricBox(Desktop::View::IGeometric::GEOMETRIC_CURRENT));
}

uint32_t parseColor(const std::string& text) { // #RRGGBB or #AARRGGBB, as Qt writes them
    size_t end = 0;
    const auto value = text.starts_with('#') ? std::stoul(text.substr(1), &end, 16) : 0;
    if (end + 1 != text.size() || (end != 6 && end != 8))
        throw std::invalid_argument("color " + text);
    return end == 6 ? 0xff000000 | value : value;
}

// "scrolllimiter:barcolors MONITOR left|right WIDTH CORNER GLASS [NAME=COLOR ...]" from the shell, in logical pixels.
// The names are @cut, @covered and @divider; others, the workspaces' colors for version 1.7, do not matter. With only
// the monitor, the shell draws that bar alone. The answer is "drawn" if it is drawn here, with the divider if it has a color.
std::string setBar(const std::string& command) {
    std::istringstream words(command);
    std::string name, monitorName, side, width, corner, glass, word;
    words >> name >> monitorName >> side >> width >> corner >> glass;
    if (monitorName.empty())
        return "error: no monitor";
    const auto monitor = State::monitorState()->query().name(monitorName).run();
    const auto entry = bars.find(monitorName);
    if (side.empty()) {
        if (entry != bars.end()) {
            const auto layer = monitor ? barLayer(monitor, entry->second) : nullptr;
            if (monitor)
                showEdges(monitor, entry->second.side, entry->second.drawn.windows, {});
            bars.erase(entry);
            if (layer)
                damageBar(layer);
        }
        return "ok";
    }
    try {
        BarSide nextSide = {side == "right", std::stod(width)};
        const double nextCorner = std::stod(corner);
        BarTints tints = {.glass = parseColor(glass), .cut = parseColor(glass), .covered = 0xff050505};
        uint32_t divider = 0;
        while (words >> word) {
            const auto split = word.rfind('=');
            if (split == std::string::npos)
                throw std::invalid_argument(word);
            const auto key = word.substr(0, split);
            const auto color = parseColor(word.substr(split + 1));
            if (key == "@cut")
                tints.cut = color;
            else if (key == "@covered")
                tints.covered = color;
            else if (key == "@divider")
                divider = color;
        }
        auto& bar = bars[monitorName]; // Keeps what is going on
        bar.side = nextSide;
        bar.corner = nextCorner;
        bar.tints = tints;
        bar.divider = divider;
        bar.textures.clear();
        if (const auto layer = monitor ? barLayer(monitor, bar) : nullptr)
            damageBar(layer);
    } catch (const std::exception& error) {
        return std::string("error: ") + error.what();
    }
    return "drawn";
}

} // namespace

std::optional<BarSide> drawnBar(const PHLMONITOR& monitor) {
    const auto bar = monitor ? bars.find(monitor->m_name) : bars.end();
    if (bar == bars.end() || !barLayer(monitor, bar->second))
        return {};
    return bar->second.side;
}

// Before each frame: what the bar shows in it
void followBar(const PHLMONITOR& monitor) {
    const auto entry = monitor ? bars.find(monitor->m_name) : bars.end();
    if (entry == bars.end() || !monitor->m_activeWorkspace)
        return;
    auto& bar = entry->second;
    const auto layer = barLayer(monitor, bar);
    auto view = layer ? barView(monitor, bar.side, bar.tints) : BarView{};
    if (layer)
        view.behind = barBackdrops(monitor, layerBox(layer, monitor));
    showEdges(monitor, bar.side, bar.drawn.windows, view.windows);
    const bool changed = view != bar.drawn;
    bar.drawn = std::move(view);
    if (!layer)
        return;
    if (changed) {
        damageBar(layer); // An animation damages only the windows
        return;
    }
    auto rows = edgeDamage(monitor, bar.side, bar.drawn.windows);
    if (rows.empty())
        return;
    const auto box = layerBox(layer, monitor);
    rows.forEachRect([&](const auto& rect) { monitor->addDamage(CBox(box.x, rect.y1, box.w, rect.y2 - rect.y1)); });
}

void initBarRenderer(HANDLE handle) {
    layerHook = hookUniqueFunction(handle, "renderLayer",
                                   "Render::IHyprRenderer::renderLayer(",
                                   reinterpret_cast<void*>(renderLayer), "layer");

    pluginHandle = handle;
    // Not a dispatcher: addDispatcherV2 does nothing in this version
    barCommand = HyprlandAPI::registerHyprCtlCommand(handle, {"scrolllimiter:barcolors", IPC::Socket1::COMMAND_MATCH_PREFIX,
                                                              [](const IPC::Socket1::SRequest& request) -> IPC::Socket1::SResponse { return setBar(request.command); }});
    if (!barCommand)
        throw std::runtime_error("scroll-limiter: could not register the command for the bar's colors");
}

void exitBarRenderer() {
    if (barCommand)
        HyprlandAPI::unregisterHyprCtlCommand(pluginHandle, barCommand);
    barCommand.reset();
    if (layerHook)
        layerHook->unhook();
    layerHook = nullptr;
    for (const auto& [name, bar] : bars)
        if (const auto monitor = State::monitorState()->query().name(name).run())
            g_pHyprRenderer->damageMonitor(monitor);
    bars.clear();
    forgetBarCoverage();
    exitBarBlur();
    pluginHandle = nullptr;
}

} // namespace ScrollLimiter
