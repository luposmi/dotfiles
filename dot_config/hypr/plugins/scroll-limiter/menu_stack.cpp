#include "menu_order.hpp"
#include "plugin.hpp"

#include <hyprland/src/desktop/view/LayerSurface.hpp>
#include <hyprland/src/event/EventBus.hpp>
#include <hyprland/src/ipc/s1/S1.hpp>
#include <hyprland/src/ipc/s2/S2.hpp>
#include <hyprland/src/managers/input/InputManager.hpp>
#include <hyprland/src/protocols/LayerShell.hpp>
#include <hyprland/src/render/Renderer.hpp>
#include <hyprland/src/state/MonitorState.hpp>

#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <unordered_set>

namespace ScrollLimiter {

namespace {

using ArrangeLayers = void (*)(Render::IHyprRenderer*, const MONITORID&);
static_assert(std::is_same_v<decltype(&Render::IHyprRenderer::arrangeLayersForMonitor), void (Render::IHyprRenderer::*)(const MONITORID&)>);

HANDLE pluginHandle = nullptr;
CFunctionHook* arrangeHook = nullptr;
SP<IPC::Socket1::SCommand> menuCommand;
CHyprSignalListener closedListener;

std::vector<std::string> order; // By namespace, the lowest first, with those that are closing
std::unordered_set<std::string> open;
std::unordered_set<std::string> menus; // All that were ever open

// Everything else on this layer, such as notifications and the session screen, is above the menus. So is none that has
// just opened and is not in the order yet: it will be the highest menu.
size_t heightOf(const PHLLSREF& ref) {
    const auto layer = ref.lock();
    if (!layer)
        return order.size() + 1;
    const auto place = std::ranges::find(order, layer->m_namespace);
    return place != order.end() || menus.contains(layer->m_namespace) ? place - order.begin() : order.size() + 1;
}

// Hyprland draws the surfaces of a layer in the order of this list, and looks for the one below the pointer from its end
bool arrangeMenus(const PHLMONITOR& monitor) {
    auto& layers = monitor->m_layerSurfaceLayers[ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY];
    if (std::ranges::is_sorted(layers, {}, heightOf))
        return false;
    std::ranges::stable_sort(layers, {}, heightOf);
    return true;
}

// It sorts the lists by the layer rules' order, whenever a surface comes, goes or changes its layer
void arrangeLayers(Render::IHyprRenderer* renderer, const MONITORID& id) {
    const MONITORID monitorId = id;
    reinterpret_cast<ArrangeLayers>(arrangeHook->m_original)(renderer, id);
    if (const auto monitor = State::monitorState()->query().id(monitorId).run())
        arrangeMenus(monitor);
}

// "scrolllimiter:menustack [NAMESPACE ...]" from the shell: the open menus, the lowest first
std::string setMenus(const std::string& command) {
    std::istringstream words(command);
    std::vector<std::string> next;
    std::string word;
    words >> word;
    while (words >> word)
        next.push_back(word);

    order = nextMenuOrder(order, next);
    open = {next.begin(), next.end()};
    menus.insert(next.begin(), next.end());
    bool changed = false;
    for (const auto& monitor : State::monitorState()->monitors())
        if (arrangeMenus(monitor)) {
            g_pHyprRenderer->damageMonitor(monitor);
            changed = true;
        }
    if (changed)
        g_pInputManager->refocusPointer(); // Another one can be below it now
    return "ok";
}

} // namespace

void initMenuStack(HANDLE handle) {
    arrangeHook = hookUniqueFunction(handle, "arrangeLayersForMonitor", "Render::IHyprRenderer::arrangeLayersForMonitor(",
                                     reinterpret_cast<void*>(arrangeLayers), "layer order");
    closedListener = Event::bus()->m_events.layer.closed.listen([](PHLLS layer) {
        if (layer && !open.contains(layer->m_namespace))
            std::erase(order, layer->m_namespace);
    });
    pluginHandle = handle;
    menuCommand = HyprlandAPI::registerHyprCtlCommand(handle, {"scrolllimiter:menustack", IPC::Socket1::COMMAND_MATCH_PREFIX,
                                                               [](const IPC::Socket1::SRequest& request) -> IPC::Socket1::SResponse { return setMenus(request.command); }});
    if (!menuCommand)
        throw std::runtime_error("scroll-limiter: could not register the command for the menus' order");
    // A shell that already runs sends its menus
    IPC::Socket2::sock()->postEvent({"menustack", ""});
}

void exitMenuStack() {
    if (menuCommand)
        HyprlandAPI::unregisterHyprCtlCommand(pluginHandle, menuCommand);
    menuCommand.reset();
    closedListener.reset();
    if (arrangeHook)
        arrangeHook->unhook();
    arrangeHook = nullptr;
    order.clear();
    open.clear();
    menus.clear();
    pluginHandle = nullptr;
    // The shell asks again, and finds that nothing keeps the order anymore
    IPC::Socket2::sock()->postEvent({"menustack", ""});
}

} // namespace ScrollLimiter
