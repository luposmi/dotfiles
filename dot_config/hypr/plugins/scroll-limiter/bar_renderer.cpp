#include "bounds.hpp"
#include "plugin.hpp"

#include <hyprland/src/desktop/view/LayerSurface.hpp>
#include <hyprland/src/ipc/s1/S1.hpp>
#include <hyprland/src/protocols/LayerShell.hpp>
#include <hyprland/src/render/Renderer.hpp>
#include <hyprland/src/state/MonitorState.hpp>
#include <hyprland/src/state/workspace/State.hpp>

#include <chrono>
#include <cmath>
#include <drm_fourcc.h>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace ScrollLimiter {

namespace {

// The bar's background, a layer of its own below the bar. While workspaces slide past each other it is drawn here
// instead, from the offsets their windows have in the same frame: the shell hears of those only afterwards.
constexpr auto BAR_LAYER = "quickshell:verticalBarBackground";
// How long the shell may take to show the last color itself. Until then it is drawn here.
constexpr auto BAR_HOLD = std::chrono::milliseconds(300);

struct BarTexture {
    uint32_t color;
    SP<Render::ITexture> texture;
    CRegion blurred; // Where it is opaque enough for the layer's blur
};

struct Bar {
    bool right = false;
    double width = 0, corner = 0;
    uint32_t empty = 0; // Beside a workspace without an entry in colors
    std::unordered_map<std::string, uint32_t> colors;

    Vector2D size; // In pixels. The textures are for this size, scale and ignoreAlpha.
    double scale = 0;
    float ignoreAlpha = 0;
    std::vector<BarTexture> textures;
    SP<Render::ITexture> clear;

    bool sliding = false;
    std::vector<BarRows> drawn;
    std::optional<uint32_t> held; // The color after a slide, until the shell shows it
    std::chrono::steady_clock::time_point heldSince;
    bool committed = false;
    CHyprSignalListener commitListener;
};

using RenderLayer = void (*)(Render::IHyprRenderer*, Render::CRenderContext&, PHLLS, PHLMONITOR, const Time::steady_tp&, bool, bool, bool);

HANDLE pluginHandle = nullptr;
CFunctionHook* layerHook = nullptr;
SP<IPC::Socket1::SCommand> barCommand;
std::unordered_map<std::string, Bar> bars; // By monitor

uint32_t barColor(const Bar& bar, const PHLWORKSPACE& workspace) {
    const auto color = bar.colors.find(workspace->addressableName());
    return color == bar.colors.end() ? bar.empty : color->second;
}

// The layer, if the shell shows the bar that it sent the colors for
PHLLS barLayer(const PHLMONITOR& monitor, const Bar& bar) {
    for (const auto& ref : monitor->m_layerSurfaceLayers[ZWLR_LAYER_SHELL_V1_LAYER_TOP]) {
        const auto layer = ref.lock();
        if (!layer || layer->m_namespace != BAR_LAYER || !layer->mapped())
            continue;
        const auto size = layer->size(Desktop::View::IGeometric::GEOMETRIC_CURRENT);
        if (std::abs(size.x - bar.width - bar.corner) < 1 && std::abs(size.y - monitor->logicalBox().h) < 1)
            return layer;
    }
    return {};
}

// What the bar shows now if it is drawn here, else nothing
std::vector<BarRows> barRowsNow(const PHLMONITOR& monitor, const Bar& bar) {
    const double height = monitor->logicalBox().h;
    const int pixels = std::lround(height * monitor->m_scale);
    if (slideOffset(monitor) == 0)
        return bar.held ? std::vector<BarRows>{{0, pixels, *bar.held}} : std::vector<BarRows>{};

    std::vector<BarRows> places;
    const auto add = [&](const PHLWORKSPACE& workspace) {
        const double y = workspace->m_renderOffset->value().y; // Rounded to pixels like the windows
        places.push_back({int(std::lround(y * monitor->m_scale)), int(std::lround((y + height) * monitor->m_scale)), barColor(bar, workspace)});
    };
    for (const auto& ref : State::Workspace::state()->workspaceRefs())
        if (const auto workspace = ref.lock(); slidesAlong(workspace, monitor))
            add(workspace);
    add(monitor->m_activeWorkspace);
    return barRows(pixels, bar.empty, places);
}

const BarTexture& barTexture(Bar& bar, uint32_t color) {
    for (const auto& texture : bar.textures)
        if (texture.color == color)
            return texture;

    const int width = bar.size.x, height = bar.size.y;
    const double alpha = (color >> 24) / 255.0;
    std::vector<uint32_t> pixels(size_t(width) * height);
    CRegion blurred;
    for (int y = 0; y < height; ++y) {
        int opaque = 0;
        for (int across = 0; across < width; ++across) {
            const double a = alpha * barCoverage(across, y, height, bar.width * bar.scale, bar.corner * bar.scale);
            if (a <= 0)
                break;
            if (a > bar.ignoreAlpha)
                opaque = across + 1;
            uint32_t pixel = std::lround(a * 255) << 24;
            for (const int shift : {16, 8, 0})
                pixel |= uint32_t(std::lround(a * (color >> shift & 0xff))) << shift;
            pixels[size_t(y) * width + (bar.right ? width - 1 - across : across)] = pixel;
        }
        if (opaque)
            blurred.add(CBox(bar.right ? width - opaque : 0, y, opaque, 1));
    }
    return bar.textures.emplace_back(color, g_pHyprRenderer->createTexture(DRM_FORMAT_ARGB8888, reinterpret_cast<uint8_t*>(pixels.data()), width * 4, bar.size), blurred);
}

bool drawBar(Render::CRenderContext& ctx, const PHLLS& layer, const PHLMONITOR& monitor) {
    const auto entry = bars.find(monitor->m_name);
    if (entry == bars.end() || barLayer(monitor, entry->second) != layer)
        return false;
    auto& bar = entry->second;
    const auto rows = barRowsNow(monitor, bar);
    // What keeps Hyprland from drawing a layer
    if (rows.empty() || !ctx.shouldRenderContent(layer->m_ruleApplicator->noScreenShare().valueOrDefault()) || !layer->acceptsInput() || !layer->alphaNonZero())
        return false;

    CBox box = {layer->position(Desktop::View::IGeometric::GEOMETRIC_CURRENT) - monitor->m_position, layer->size(Desktop::View::IGeometric::GEOMETRIC_CURRENT)};
    box.scale(monitor->m_scale).round();
    const float ignoreAlpha = layer->m_ruleApplicator->ignoreAlpha().valueOrDefault();
    if (bar.size != box.size() || bar.scale != monitor->m_scale || bar.ignoreAlpha != ignoreAlpha) {
        bar.textures.clear();
        bar.size = box.size();
        bar.scale = monitor->m_scale;
        bar.ignoreAlpha = ignoreAlpha;
    }

    CTexPassElement::SRenderData data;
    data.box = box;
    data.a = layer->alpha()[Desktop::View::LS_ALPHA_FADE]->value();
    data.blurA = data.a;
    data.currentLS = layer;
    data.discardMode = 0;

    // Blur what is behind all of the bar once, before any color is on it that could run into the blur beside it
    if (layer->shouldBlur() && !ctx.m_renderingSnapshot) {
        CRegion blurred;
        for (const auto& row : rows)
            blurred.add(barTexture(bar, row.color).blurred.copy().intersect(0, row.top, box.w, row.bottom - row.top));
        if (!blurred.empty()) {
            if (!bar.clear) {
                uint32_t pixel = 0;
                bar.clear = g_pHyprRenderer->createTexture(DRM_FORMAT_ARGB8888, reinterpret_cast<uint8_t*>(&pixel), 4, Vector2D(1, 1));
            }
            auto blur = data;
            blur.tex = bar.clear;
            blur.blur = true;
            blur.clipRegion = blurred.translate(box.pos());
            Render::IHyprRenderer::addPassElement(ctx, makeUnique<CTexPassElement>(std::move(blur)));
        }
    }
    for (const auto& row : rows) {
        auto tint = data;
        tint.tex = barTexture(bar, row.color).texture;
        tint.clipBox = {box.x, box.y + row.top, box.w, double(row.bottom - row.top)};
        Render::IHyprRenderer::addPassElement(ctx, makeUnique<CTexPassElement>(std::move(tint)));
    }
    return true;
}

void renderLayer(Render::IHyprRenderer* renderer, Render::CRenderContext& ctx, PHLLS layer, PHLMONITOR monitor, const Time::steady_tp& time,
                 bool popups, bool lockscreen, bool workspaceScene) {
    if (!popups && !lockscreen && !workspaceScene && layer && monitor && layer->m_namespace == BAR_LAYER && drawBar(ctx, layer, monitor))
        return;
    reinterpret_cast<RenderLayer>(layerHook->m_original)(renderer, ctx, layer, monitor, time, popups, lockscreen, workspaceScene);
}

// An animation damages only the windows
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

// "scrolllimiter:barcolors MONITOR left|right WIDTH CORNER EMPTY [WORKSPACE=COLOR ...]" from the shell, in logical
// pixels; with only the monitor, the shell draws that bar alone. A space in a workspace's address is %20.
std::string setBar(const std::string& command) {
    std::istringstream words(command);
    std::string name, monitorName, side, width, corner, empty, word;
    words >> name >> monitorName >> side >> width >> corner >> empty;
    if (monitorName.empty())
        return "error: no monitor";
    const auto monitor = State::monitorState()->query().name(monitorName).run();
    if (side.empty()) {
        if (const auto entry = bars.find(monitorName); entry != bars.end()) {
            const auto layer = monitor ? barLayer(monitor, entry->second) : nullptr;
            bars.erase(entry);
            if (layer)
                damageBar(layer);
        }
        return "ok";
    }
    try {
        Bar next;
        next.right = side == "right";
        next.width = std::stod(width);
        next.corner = std::stod(corner);
        next.empty = parseColor(empty);
        while (words >> word) {
            const auto split = word.rfind('=');
            if (split == std::string::npos)
                throw std::invalid_argument(word);
            auto address = word.substr(0, split);
            for (size_t i = 0; (i = address.find("%20", i)) != std::string::npos; ++i)
                address.replace(i, 3, " ");
            next.colors[address] = parseColor(word.substr(split + 1));
        }
        auto& bar = bars[monitorName]; // Keeps what is going on
        bar.right = next.right;
        bar.width = next.width;
        bar.corner = next.corner;
        bar.empty = next.empty;
        bar.colors = std::move(next.colors);
        bar.textures.clear();
        if (const auto layer = bar.sliding && monitor ? barLayer(monitor, bar) : nullptr)
            damageBar(layer); // A resting finger causes no frames
    } catch (const std::exception& error) {
        return std::string("error: ") + error.what();
    }
    return "ok";
}

} // namespace

bool isBarDrawn(const PHLMONITOR& monitor) {
    if (!monitor)
        return false;
    const auto bar = bars.find(monitor->m_name);
    return bar != bars.end() && barLayer(monitor, bar->second);
}

// Before each frame: whether the bar is still, or again, drawn here
void followBarSlide(const PHLMONITOR& monitor) {
    const auto entry = monitor ? bars.find(monitor->m_name) : bars.end();
    if (entry == bars.end() || !monitor->m_activeWorkspace)
        return;
    auto& bar = entry->second;
    const auto layer = barLayer(monitor, bar);
    if (!layer) {
        bar.sliding = false;
        bar.held.reset();
        bar.commitListener.reset();
        bar.drawn.clear();
        return;
    }
    if (slideOffset(monitor) != 0) {
        bar.sliding = true;
        bar.held.reset();
        bar.commitListener.reset();
    } else if (bar.sliding) {
        bar.sliding = false;
        bar.held = barColor(bar, monitor->m_activeWorkspace);
        bar.heldSince = std::chrono::steady_clock::now();
        bar.committed = false;
        bar.commitListener = layer->m_layerSurface->m_events.commit.listen([&bar] { bar.committed = true; });
    } else if (bar.held && (bar.committed || std::chrono::steady_clock::now() - bar.heldSince > BAR_HOLD)) {
        bar.held.reset();
        bar.commitListener.reset();
    }
    if (auto rows = barRowsNow(monitor, bar); rows != bar.drawn) {
        bar.drawn = std::move(rows);
        damageBar(layer);
    }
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
    bars.clear();
    pluginHandle = nullptr;
}

} // namespace ScrollLimiter
