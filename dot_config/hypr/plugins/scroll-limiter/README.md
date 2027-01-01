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
that it is out of sight. While fingers scroll the columns it stays with them and only goes
when the view snaps into place. Swiping up or down to another workspace leaves it away: a swipe
counts as scrolling once it goes sideways by Hyprland's own measure, and only for the workspace
that it scrolls. Column order, widths and the viewport stay the same.
When the bar's edge starts or stops cutting off a column, the plugin sends the event
`scrollcut>>WORKSPACE,1` or `,0` on Hyprland's event socket, as Hyprland announces no
scrolling; bogoShell changes the bar's tint with it.

The plugin draws the background of bogoShell's vertical bar (the layer
`quickshell:verticalBarBackground`) itself. It takes the positions that the windows have in
the same frame, so the bar changes along with them, without the frame or more that the shell
would need to follow:
- While the wallpaper shows, the bar is glass. Another tint is for a bar that cuts off a column.
- What is behind the glass is blurred without running over a window's edge. Beside windows it is
  Hyprland's own blur of the wallpaper, from before any window is drawn. Each window that reaches
  below the bar is copied and blurred by itself, with its outermost pixels repeated around it, and
  drawn only where the window is, round corners included. Its border is not blurred and goes on as
  a line. This needs `decoration:blur:new_optimizations`; without it the wallpaper's blur also
  takes in what is beside it. The layer's `xray` rule only matters for what the shell draws.
- Where windows hide the wallpaper, each row of the bar has the color of the window beside it.
  It comes from the window's side as the gap to the bar closes, in the last 8 pixels, and goes
  the same way. A closed window's color fades with it.
- While two workspaces slide past each other, each part of the bar goes with its workspace.

Whether windows hide the wallpaper is decided by where they are going, the rest by where they
are. The color is that of the pixels 2 to 6 from the window's edge, copied on the GPU right
after the window was drawn, and never read back. Each row takes the median of the rows around
it: a toolbar or a gradient goes on through the bar, but a line of text, a cursor or anything
else of up to about 24 rows does not. Only what is drawn again is copied, as Hyprland drops the
rest of its buffer after each frame, and the bar is drawn again in those rows. The bar's icons
are light, so light colors get darker, up to `#535353` for white. Screenshots of a window or a
workspace are not copied from. On a HDR monitor, windows all get the same color, `@covered`.

The plugin also draws the divider between the bar and the windows: a little lighter than the
color it is on, or darker beside a light window.

The shell sends the bar's shape and the tints whenever they change, in logical pixels and as
`#AARRGGBB`:

    hyprctl 'scrolllimiter:barcolors MONITOR left|right WIDTH CORNER GLASS [@cut=COLOR] [@covered=COLOR] [@divider=COLOR]'

The answer is `drawn`. Without `@divider` there is none. Other names are ignored: version 1.7
needs the tint of every workspace, and the shell still sends them. With only the monitor, as
for a floating or automatically hidden bar, the shell draws it alone, and the answer is `ok`.
This is a hyprctl command because `HyprlandAPI::addDispatcherV2` does nothing in Hyprland
0.57.2. When the plugin is loaded or unloaded it sends the event `barcolors>>`, and a running
shell sends the tints, or finds that it has to draw the bar.

bogoShell's open menus lie above each other in the order in which they were opened, and one that
is selected goes to the top. The shell sends their namespaces whenever that changes, the lowest first:

    hyprctl 'scrolllimiter:menustack [NAMESPACE ...]'

The plugin keeps them in that order on the overlay layer of every monitor, for drawing and for the
pointer, which both go by the same list in Hyprland. Everything else on that layer, such as
notifications, the on-screen keyboard and the session screen, stays above all menus. A menu that
the shell no longer names keeps its place until it is off the screen. Hyprland sorts that list by
the layer rules' `order` whenever a surface comes, goes or changes, so the plugin does so right
after it. When it is loaded or unloaded it sends the event `menustack>>`, and a running shell sends
its menus, or finds that it only has the two layers that it can use itself.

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
- `bar_renderer.cpp` — hooks `Render::IHyprRenderer::renderLayer` and handles `scrolllimiter:barcolors` to draw the bar's background.
- `bar_coverage.cpp` — decides in each frame which rows of the bar are glass and which have a window's color, and how much of it.
- `bar_blur.cpp` — finds the windows below the bar, and blurs them and the wallpaper apart from each other.
- `edge_strip.cpp` — copies the edges of windows and draws them in the bar, with the limit for light colors and the divider.
- `menu_stack.cpp` — hooks `Render::IHyprRenderer::arrangeLayersForMonitor` and handles `scrolllimiter:menustack` to keep menus in order.
- `bounds.hpp`, `bar_geometry.hpp`, `menu_order.hpp` and `test_bounds.cpp` — pure geometry/clamping math and standalone unit tests.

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
