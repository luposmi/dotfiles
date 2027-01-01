#include "edge_strip.hpp"

#include <hyprland/src/desktop/view/window/Window.hpp>
#include <hyprland/src/desktop/view/window/WindowPresentation.hpp>
#include <hyprland/src/event/EventBus.hpp>
#include <hyprland/src/managers/fullscreen/FullscreenController.hpp>
#include <hyprland/src/render/OpenGL.hpp>

#include <GLES3/gl32.h>
#include <string>

namespace ScrollLimiter {

namespace {

using Desktop::View::IGeometric;
using Render::GL::CGLFramebuffer; // For GLFB
using Render::GL::g_pHyprOpenGL;

// Which pixels of a window count, from its edge. Not the first ones, which can be a line around it, and not many more,
// as what is further in is rarely background.
constexpr double EDGE_FROM = 2, EDGE_TO = 6;

constexpr auto VERTEX_SHADER = R"(#version 300 es
uniform mat3 proj;
in vec2 pos;
in vec2 texcoord;
out vec2 v_texcoord;
void main() {
    gl_Position = vec4(proj * vec3(pos, 1.0), 1.0);
    v_texcoord = texcoord;
}
)";

// To draw over all of a framebuffer
constexpr auto FILTER_VERTEX_SHADER = R"(#version 300 es
in vec2 pos;
void main() {
    gl_Position = vec4(pos * 2.0 - 1.0, 0.0, 1.0);
}
)";

// Text and icons at a window's edge must not run through the bar, but what is as long as a toolbar does, with sharp ends.
// A median does both: every row gets the color that most pixels in the rows around it have. It looks this far up and down,
// in logical pixels: a little more than a line of text with a cursor, and less than a toolbar.
constexpr int AROUND = 24;

// Draws one pixel for each row
constexpr auto FILTER_SHADER = R"(#version 300 es
precision highp float;
uniform sampler2D tex;
uniform ivec3 known; // The first row that was copied, the one after the last, and how many rows make a logical pixel
layout(location = 0) out vec4 fragColor;

const int COLUMNS = 3, AROUND = 24, SAMPLES = (2 * AROUND + 1) * COLUMNS;
const float SAME = 0.01;

float brightness(vec3 color) {
    return dot(color, vec3(0.299, 0.587, 0.114));
}

void main() {
    ivec2 size = textureSize(tex, 0);
    // All of the rows around it at the ends too, where there are fewer on one side
    int reach = AROUND * known.z;
    int first = max(known.x, min(int(gl_FragCoord.y) - reach, known.y - 2 * reach - 1));
    int last = min(known.y - 1, first + 2 * reach);
    vec3 colors[SAMPLES];
    float values[SAMPLES];
    int count = 0;
    for (int y = first; y <= last; y += known.z)
        for (int i = 0; i < COLUMNS; ++i) {
            colors[count] = texelFetch(tex, ivec2((2 * i + 1) * size.x / (2 * COLUMNS), y), 0).rgb;
            values[count] = brightness(colors[count]);
            ++count;
        }

    float low = 0.0, high = 1.0;
    for (int step = 0; step < 9; ++step) {
        float middle = 0.5 * (low + high);
        int below = 0;
        for (int i = 0; i < count; ++i)
            below += values[i] <= middle ? 1 : 0;
        if (2 * below > count)
            high = middle;
        else
            low = middle;
    }

    vec3 sum = vec3(0.0);
    float weight = 0.0;
    for (int i = 0; i < count; ++i)
        if (abs(values[i] - high) <= SAME) {
            sum += colors[i];
            weight += 1.0;
        }
    fragColor = vec4(weight > 0.0 ? sum / weight : colors[count / 2], 1.0);
}
)";

// The shape is that of bar_geometry.hpp
constexpr auto FRAGMENT_SHADER = R"(#version 300 es
precision highp float;
in vec2 v_texcoord;
uniform sampler2D tex;
uniform vec2 quad;         // Size of this part
uniform vec2 place;        // Its first row in the bar, and the bar's height
uniform vec4 shape;        // Width, corner, divider, and whether it is on the right
uniform float from;        // Where the color begins, from the screen's edge
uniform float windowTop;   // The window's first row in the bar
uniform ivec2 known;       // The first and the last row of the strip to use
uniform vec3 fallback;     // Without any
uniform float opacity;
layout(location = 0) out vec4 fragColor;
layout(location = 1) out vec4 unmodifiedColor; // Only if Hyprland keeps a copy without color management

// The bar's icons are light. Above KNEE, a color gets darker and ends at LIMIT (#535353 for white), but keeps its hue.
const float KNEE = 0.27, LIMIT = 0.325;

float brightness(vec3 color) {
    return pow(dot(pow(max(color, 0.0), vec3(2.2)), vec3(0.2126, 0.7152, 0.0722)), 1.0 / 2.2);
}

void main() {
    vec2 pixel = v_texcoord * quad + vec2(0.0, place.x);
    float across = shape.w > 0.5 ? quad.x - pixel.x : pixel.x;
    if (across < from)
        discard;

    vec3 color = fallback;
    if (known.x <= known.y)
        color = texelFetch(tex, ivec2(0, clamp(int(floor(pixel.y - windowTop)), known.x, known.y)), 0).rgb;
    float original = brightness(color);
    if (original > KNEE)
        color *= (KNEE + (LIMIT - KNEE) * (1.0 - exp((KNEE - original) / (LIMIT - KNEE)))) / original;

    float end = min(pixel.y, place.y - pixel.y);
    float bar = across < shape.x ? 1.0 : 0.0;
    float line = bar * step(shape.x - shape.z, across);
    if (end < shape.y) {
        float distance = length(vec2(shape.x + shape.y - across, shape.y - end));
        bool corner = across >= shape.x && across < shape.x + shape.y;
        line = corner ? clamp(min(shape.y - distance, distance - shape.y + shape.z) + 0.5, 0.0, 1.0) : 0.0;
        if (corner)
            bar = clamp(distance - shape.y + 0.5, 0.0, 1.0);
    }
    if (shape.z < 0.5)
        line = 0.0;
    // The divider is a little lighter than what it is on, or darker beside a light window
    float ink = 1.0 - smoothstep(0.4, 0.6, original);
    line *= 0.25;
    fragColor = vec4(mix(color * bar, vec3(ink), line), mix(bar, 1.0, line)) * opacity;
    unmodifiedColor = fragColor;
}
)";

struct Uniforms {
    GLint quad, place, shape, from, windowTop, known, fallback, opacity;
};

std::vector<SP<EdgeStrip>> strips;
SP<CShader> shader, filter;
Uniforms uniforms;
GLint filterKnown = -1;
bool shaderFailed = false;
uint64_t frame = 1;
CHyprSignalListener stageListener, closeListener, destroyListener;

bool prepareShader() {
    if (shader || shaderFailed)
        return !!shader;
    auto next = makeShared<CShader>(), nextFilter = makeShared<CShader>();
    if (!next->createProgram(VERTEX_SHADER, FRAGMENT_SHADER, true, true) || !nextFilter->createProgram(FILTER_VERTEX_SHADER, FILTER_SHADER, true, true)) {
        shaderFailed = true;
        return false;
    }
    shader = next;
    filter = nextFilter;
    filterKnown = glGetUniformLocation(filter->program(), "known");
    const auto find = [&](const char* name) { return glGetUniformLocation(shader->program(), name); };
    uniforms = {find("quad"), find("place"), find("shape"), find("from"), find("windowTop"), find("known"), find("fallback"), find("opacity")};
    return true;
}

int rowsPerPixel(const PHLMONITOR& monitor) {
    return std::max(1, int(std::lround(monitor->m_scale)));
}

// The columns to copy, in pixels of the monitor
CBox edgeColumns(const CBox& window, const PHLMONITOR& monitor, const BarSide& side) {
    const double scale = monitor->m_scale;
    const double x = (side.right ? window.x + window.w - EDGE_TO : window.x + EDGE_FROM) - monitor->m_position.x;
    return {double(std::lround(x * scale)), double(std::lround((window.y - monitor->m_position.y) * scale)),
            double(std::lround((EDGE_TO - EDGE_FROM) * scale)), double(std::lround(window.h * scale))};
}

CBox shownBox(const PHLWINDOW& window) {
    const auto presentation = window->presentation().renderPresentation();
    return window->geometricBox(IGeometric::GEOMETRIC_CURRENT).translate(presentation.workspaceOffset + presentation.floatingOffset);
}

class EdgeCopy : public IPassElement {
  public:
    EdgeCopy(SP<EdgeStrip> strip, const CBox& columns) : strip(std::move(strip)), columns(columns) {}

    std::vector<UP<IPassElement>> draw(Render::CRenderContext& ctx) override {
        const auto& source = ctx.m_data.currentFB;
        const auto monitor = ctx.m_data.pMonitor.lock();
        if (!source || !monitor)
            return {};
        // Hyprland drops what it drew in the frame before. Only what was drawn in this one is there, and what is hidden
        // behind something opaque was not.
        auto region = ctx.m_data.damage.copy().intersect(ctx.m_data.finalDamage).intersect(columns.x, columns.y, columns.w, columns.h);
        region.intersect(0, 0, monitor->m_transformedSize.x, monitor->m_transformedSize.y);
        if (region.empty())
            return {};

        if (!prepareShader())
            return {};

        Render::GL::CFramebufferBindingGuard bindings{g_pHyprOpenGL};
        const int height = std::max(columns.h, monitor->m_transformedSize.y);
        if (!allocate(strip->pixels, columns.w, height, source->m_drmFormat))
            strip->first = strip->last = 0;
        allocate(strip->colors, 1, height, source->m_drmFormat);
        if (!strip->pixels->isAllocated() || !strip->colors->isAllocated())
            return {};

        g_pHyprOpenGL->disableScissor();
        g_pHyprOpenGL->bindFramebuffer(GL_READ_FRAMEBUFFER, GLFB(source)->getFBID());
        g_pHyprOpenGL->bindFramebuffer(GL_DRAW_FRAMEBUFFER, GLFB(strip->pixels)->getFBID());
        region.forEachRect([&](const auto& rect) {
            const int left = columns.x, top = columns.y;
            glBlitFramebuffer(rect.x1, rect.y1, rect.x2, rect.y2, rect.x1 - left, rect.y1 - top, rect.x2 - left, rect.y2 - top, GL_COLOR_BUFFER_BIT, GL_NEAREST);
            const bool none = strip->first >= strip->last;
            strip->first = none ? rect.y1 - top : std::min(strip->first, rect.y1 - top);
            strip->last = none ? rect.y2 - top : std::max(strip->last, rect.y2 - top);
        });

        strip->colors->bind();
        const auto texture = strip->pixels->getTexture();
        g_pHyprOpenGL->blend(false);
        g_pHyprOpenGL->useShader(filter);
        filter->setUniformInt(SHADER_TEX, 0);
        glUniform3i(filterKnown, strip->first, strip->last, rowsPerPixel(monitor));
        g_pHyprOpenGL->setActiveTexture(GL_TEXTURE0);
        texture->bind();
        glBindVertexArray(filter->getUniformLocation(SHADER_SHADER_VAO));
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        glBindVertexArray(0);
        texture->unbind();
        g_pHyprOpenGL->blend(true);
        return {};
    }

    bool needsLiveBlur(Render::CRenderContext&) override { return false; }
    bool needsPrecomputeBlur(Render::CRenderContext&) override { return false; }
    const char* passName() override { return "ScrollLimiterEdgeCopy"; }
    ePassElementType type() override { return EK_CUSTOM; }
    std::optional<CBox> boundingBox(Render::CRenderContext& ctx) override { return columns.copy().scale(1.F / ctx.m_data.pMonitor->m_scale).expand(1); }

  private:
    // Whether it still has what was in it
    static bool allocate(SP<Render::IFramebuffer>& framebuffer, int width, int height, uint32_t format) {
        if (!framebuffer)
            framebuffer = g_pHyprRenderer->createFB("scroll-limiter edge");
        if (framebuffer->isAllocated() && framebuffer->m_drmFormat == format && framebuffer->m_size.x == width && framebuffer->m_size.y >= height)
            return true;
        if (framebuffer->alloc(width, height, format)) {
            framebuffer->bind();
            GLFB(framebuffer)->clearAfterInvalidation();
        }
        return false;
    }

    SP<EdgeStrip> strip;
    CBox columns;
};

class EdgeDrawing : public IPassElement {
  public:
    EdgeDrawing(const CBox& box, const BarShape& shape, bool right, uint32_t fallback, float alpha, std::vector<BarWindow> windows) :
        box(box), shape(shape), right(right), fallback(fallback), alpha(alpha), windows(std::move(windows)) {}

    std::vector<UP<IPassElement>> draw(Render::CRenderContext& ctx) override {
        if (!prepareShader())
            return {};
        for (const auto& window : windows)
            drawPart(ctx, window);
        return {};
    }

    bool needsLiveBlur(Render::CRenderContext&) override { return false; }
    bool needsPrecomputeBlur(Render::CRenderContext&) override { return false; }
    const char* passName() override { return "ScrollLimiterEdge"; }
    ePassElementType type() override { return EK_CUSTOM; }
    std::optional<CBox> boundingBox(Render::CRenderContext& ctx) override { return box.copy().scale(1.F / ctx.m_data.pMonitor->m_scale).round(); }

  private:
    void drawPart(Render::CRenderContext& ctx, const BarWindow& window) {
        const int top = std::max(window.top, 0), bottom = std::min(window.bottom, shape.height);
        if (top >= bottom)
            return;
        CBox quad = {box.x, box.y + top, box.w, double(bottom - top)};
        ctx.m_data.renderModif.applyToBox(quad);
        const auto region = ctx.m_data.damage.copy().intersect(quad.x, quad.y, quad.w, quad.h);
        if (region.empty())
            return;

        const auto& strip = *window.strip;
        const bool usable = strip.colors && strip.colors->isAllocated();
        const int first = usable ? std::max(strip.first, window.start - window.windowTop) : 1;
        const int last = usable ? std::min(strip.last, window.end - window.windowTop) - 1 : 0;

        g_pHyprOpenGL->blend(true);
        g_pHyprOpenGL->useShader(shader);
        shader->setUniformMatrix3fv(SHADER_PROJ, 1, GL_TRUE, g_pHyprRenderer->projectBoxToTarget(ctx, quad).getMatrix());
        shader->setUniformInt(SHADER_TEX, 0);
        glUniform2f(uniforms.quad, box.w, bottom - top);
        glUniform2f(uniforms.place, top, shape.height);
        glUniform4f(uniforms.shape, shape.bar, shape.corner, shape.line, right ? 1 : 0);
        glUniform1f(uniforms.from, window.from);
        glUniform1f(uniforms.windowTop, window.windowTop);
        glUniform2i(uniforms.known, first, last);
        glUniform3f(uniforms.fallback, (fallback >> 16 & 0xff) / 255.F, (fallback >> 8 & 0xff) / 255.F, (fallback & 0xff) / 255.F);
        glUniform1f(uniforms.opacity, window.alpha * alpha);

        const auto texture = usable ? strip.colors->getTexture() : nullptr;
        g_pHyprOpenGL->setActiveTexture(GL_TEXTURE0);
        if (texture)
            texture->bind();
        glBindVertexArray(shader->getUniformLocation(SHADER_SHADER_VAO));
        region.forEachRect([&](const auto& rect) {
            g_pHyprOpenGL->scissor(ctx, &rect, ctx.m_data.transformDamage);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        });
        g_pHyprOpenGL->disableScissor();
        glBindVertexArray(0);
        if (texture)
            texture->unbind();
    }

    CBox box;
    BarShape shape;
    bool right;
    uint32_t fallback;
    float alpha;
    std::vector<BarWindow> windows;
};

// Right after a window was drawn, before anything that floats above it
void copyEdge(const Event::SRenderStageEvent& event) {
    if (event.stage == RENDER_PRE)
        ++frame;
    if (event.stage != RENDER_POST_WINDOW || !event.context || !event.monitor)
        return;
    auto& ctx = event.context->get();
    const auto window = ctx.m_data.currentWindow.lock();
    // Screenshots of a window or a workspace, and pictures of closed windows, are drawn apart from the screen
    if (!window || ctx.m_mode != Render::RENDER_MODE_NORMAL || ctx.readOnlyEffects() || ctx.m_renderingSnapshot || ctx.m_renderingCapture)
        return;
    if (!window->m_workspace || (window->isFloating() && !Fullscreen::controller()->isFullscreen(window)))
        return;
    const auto strip = edgeStrip(window);
    if (!strip->shown || strip->copied == frame) // Its menus are drawn after it, in a second pass
        return;
    const auto side = drawnBar(event.monitor);
    const auto box = shownBox(window);
    // One that leaves below the bar keeps the color it had
    if (!side || gapToBar(box, window->presentation().borderSize(), event.monitor, *side) < -WINDOW_REACH || box.w < 2 * EDGE_TO || box.h < 1)
        return;
    strip->copied = frame;
    Render::IHyprRenderer::addPassElement(ctx, makeUnique<EdgeCopy>(strip, edgeColumns(box, event.monitor, *side)));
}

} // namespace

double gapToBar(const CBox& window, double border, const PHLMONITOR& monitor, const BarSide& side) {
    const double x = window.x - monitor->m_position.x;
    return (side.right ? monitor->m_size.x - x - window.w : x) - border - side.width;
}

// The shader works with the colors as they are on an ordinary screen. Those of a HDR screen mean something else.
bool canCopyEdges(const PHLMONITOR& monitor) {
    if (shaderFailed)
        return false;
    switch (monitor->workBufferImageDescription()->value().transferFunction) {
        case NColorManagement::CM_TRANSFER_FUNCTION_LINEAR:
        case NColorManagement::CM_TRANSFER_FUNCTION_EXT_LINEAR:
        case NColorManagement::CM_TRANSFER_FUNCTION_ST2084_PQ:
        case NColorManagement::CM_TRANSFER_FUNCTION_HLG: return false;
        default: return true;
    }
}

SP<EdgeStrip> edgeStrip(const PHLWINDOW& window) {
    for (const auto& strip : strips)
        if (!strip->closed && strip->window == window) {
            strip->workspace = window->m_workspace;
            return strip;
        }
    auto strip = makeShared<EdgeStrip>();
    strip->window = window;
    strip->workspace = window->m_workspace;
    return strips.emplace_back(std::move(strip));
}

std::vector<SP<EdgeStrip>> closedEdgeStrips(const PHLWORKSPACE& workspace) {
    std::vector<SP<EdgeStrip>> closed;
    for (const auto& strip : strips)
        if (strip->closed && strip->workspace == workspace)
            closed.push_back(strip);
    return closed;
}

void showEdges(const PHLMONITOR& monitor, const BarSide& side, const std::vector<BarWindow>& before, const std::vector<BarWindow>& now) {
    const auto known = [&](const BarWindow& part) { return std::ranges::any_of(before, [&](const auto& other) { return other.strip == part.strip; }); };
    for (const auto& part : now)
        if (const auto window = part.strip->window.lock(); window && !part.strip->closed && !known(part))
            monitor->addDamage(edgeColumns(shownBox(window), monitor, side));
    for (const auto& part : before)
        part.strip->shown = false;
    for (const auto& part : now)
        part.strip->shown = true;
}

CRegion edgeDamage(const PHLMONITOR& monitor, const BarSide& side, const std::vector<BarWindow>& windows) {
    CRegion damage;
    const auto current = monitor->m_damage.getBufferDamage(1);
    const double around = 2 * AROUND * rowsPerPixel(monitor) + 1 + 2 * WINDOW_REACH * monitor->m_scale; // What the median and the window's border can move
    for (const auto& part : windows) {
        const auto window = part.strip->window.lock();
        if (part.strip->closed || !window)
            continue;
        const auto columns = edgeColumns(shownBox(window), monitor, side);
        auto changed = current.copy().intersect(columns.x, columns.y, columns.w, columns.h);
        if (changed.empty())
            continue;
        const auto rows = changed.getExtents();
        damage.add(CBox(0, rows.y - around, 1, rows.h + 2 * around));
    }
    return damage;
}

void drawEdges(Render::CRenderContext& ctx, const CBox& box, const BarShape& shape, bool right, uint32_t fallback, float alpha, std::vector<BarWindow> windows) {
    Render::IHyprRenderer::addPassElement(ctx, makeUnique<EdgeDrawing>(box, shape, right, fallback, alpha, std::move(windows)));
}

void initEdgeStrips() {
    stageListener = Event::bus()->m_events.render.stage.listen([](const Event::SRenderStageEvent& event) { copyEdge(event); });
    closeListener = Event::bus()->m_events.window.close.listen([](PHLWINDOW window) {
        for (const auto& strip : strips)
            if (strip->window == window)
                strip->closed = true;
    });
    // A closed one is kept as long as its window fades out
    destroyListener = Event::bus()->m_events.render.pre.listen([](PHLMONITOR) {
        std::erase_if(strips, [](const auto& strip) { return strip->closed ? !strip->shown : !strip->window; });
    });
}

void exitEdgeStrips() {
    stageListener.reset();
    closeListener.reset();
    destroyListener.reset();
    if (g_pHyprOpenGL)
        g_pHyprOpenGL->makeEGLCurrent();
    strips.clear();
    if (shader) // Hyprland remembers which one is in use by its number, which the next one could get
        g_pHyprOpenGL->useShader(g_pHyprOpenGL->getShaderVariant(Render::SH_FRAG_PASSTHRURGBA));
    shader.reset();
    filter.reset();
    shaderFailed = false;
}

} // namespace ScrollLimiter
