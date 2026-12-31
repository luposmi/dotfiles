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
scrolling; bogoShell changes the bar's tint with it. While two workspaces slide past
each other, `workspaceslide>>MONITOR,Y,ACTIVE,OTHER` says with every frame how far the
active one is from its place, and once with 0 when it has arrived, so that the bar can
show both workspaces' tints. Nothing is sent while nothing slides.

The plugin hooks `CScrollTapeController::calculateCameraOffset` to clamp its
result to `[0, strip extent - viewport size]`, `CScrollTapeController::calculateStripBox` to move columns out from under the bar, and
`Fullscreen::CFullscreenController::setFullscreenMode` to save and restore the
viewport around fullscreen changes. It uses no polling timer or focus changes.
The compositor's API/ABI hash must match the installed headers.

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
