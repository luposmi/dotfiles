# Scrolling boundary limiter

Keeps Hyprland's scrolling viewport inside the window strip whenever the columns
fill at least one screen. A lone full-width column stays fixed, so horizontal
three-finger swipes cannot move it. This applies during touchpad gestures,
keyboard navigation, column resizing, fullscreen restoration, and window removal.
It changes neither window widths nor focus. Strips narrower than the viewport keep
Hyprland's normal centering; floating windows and other layouts are unaffected.

Fullscreen and maximized windows remember the viewport offset from before they
were enlarged. Exiting restores that view after Hyprland has restored column
widths and workspace rules, so enlarging the right window of a visible pair does
not replace the left neighbor with the next column. Switching between fullscreen
and maximized modes keeps the original snapshot. Each window has its own saved
view, and restoration only applies while it still belongs to the same scrolling
layout. The boundary limiter clamps the restored view if the strip has shrunk.

A column that ends beside the left bar would still reach below it, and show through
the translucent bar. Such a column moves further left, by the width of the bar, so
that it is out of sight. During a swipe it stays with the fingers and only goes when
the view snaps into place. Column order, widths and the viewport stay the same.
When the bar's edge starts or stops cutting off a column, the plugin sends the event
`scrollcut>>WORKSPACE,1` or `,0` on Hyprland's event socket, as Hyprland announces no
scrolling; bogoShell changes the bar's tint with it.

While two workspaces slide past each other, the plugin draws the background of bogoShell's
vertical bar (the layer `quickshell:verticalBarBackground`) itself. It takes the offsets that
the windows have in the same frame, so the edge between the two tints stays beside the
workspaces' edge, without the frame or more that the shell would need to follow. What is behind
the bar is blurred once, then each part gets its color. After a slide it keeps drawing until
the shell has shown the last color, for at most 300 ms. Everything else, such as the fade when
a window opens, is drawn by the shell. The shell sends the bar's shape and the colors whenever
they change, in logical pixels and as `#AARRGGBB`:

    hyprctl 'scrolllimiter:barcolors MONITOR left|right WIDTH CORNER EMPTY [WORKSPACE=COLOR ...]'

EMPTY is the color beside workspaces that are not listed. With only the monitor, as for a
floating or automatically hidden bar, the shell draws the slide as well. This is a hyprctl
command because `HyprlandAPI::addDispatcherV2` does nothing in Hyprland 0.57.2. When the plugin
is loaded it sends the event `barcolors>>`, and a running shell answers with the colors.

`workspaceslide>>MONITOR,Y,ACTIVE,OTHER,DRAWN` reports the active workspace's
vertical offset and sends 0 once it arrives, or when the plugin is unloaded during a slide.
DRAWN is 1 if the plugin draws the bar. The plugin reads offsets after a batch
of swipe input so that a bar drawn by the shell can update before the next frame. It also checks
at render time for keyboard switches and animations after release. Identical updates are
skipped. A workspace still moving away on the same side after a reversal is ignored.

The plugin is split by feature:
- `main.cpp` and `plugin.hpp` — `PLUGIN_INIT`/`PLUGIN_EXIT`, shared hook helper, and gesture/frame signal wiring.
- `scroll_bounds.cpp` — hooks `CScrollTapeController::calculateCameraOffset` to clamp its result to `[0, strip extent - viewport size]`.
- `bar_clearance.cpp` — hooks `CScrollTapeController::calculateStripBox` to move columns out from under the bar and send `scrollcut` events.
- `fullscreen_viewport.cpp` — hooks `Fullscreen::CFullscreenController::setFullscreenMode` to save and restore the viewport around fullscreen changes.
- `workspace_slide.cpp` — tracks vertical workspace offsets and sends `workspaceslide` events.
- `bar_renderer.cpp` — hooks `Render::IHyprRenderer::renderLayer` and handles `scrolllimiter:barcolors` to draw the bar's background during slides.
- `bounds.hpp` and `test_bounds.cpp` — pure geometry/clamping math and standalone unit tests.

It uses no polling timer or focus changes. The compositor's API/ABI hash must match the installed headers.

`load.py` compiles and tests the source on the first start for each source/ABI
combination, then caches the shared library in
`$XDG_CACHE_HOME/hyprland/scroll-limiter` (normally `~/.cache/hyprland/scroll-limiter`).
Hyprland autostart invokes it. Compilation needs the matching Hyprland headers,
GCC and pkg-config; the Ansible setup already installs Hyprland and base-devel.
It will refuse to build against upgraded headers while an older compositor is
still running; restart the session after upgrading Hyprland.

Inspect it with `hyprctl plugin list`. To unload it, use
`hyprctl plugin unload /full/path/to/the/cached/library.so`.
After changing the source, unload the old plugin and run `load.py`, or restart
Hyprland. The loader leaves an already loaded instance alone.
