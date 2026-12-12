# Scrolling boundary limiter

Keeps Hyprland's scrolling viewport inside the window strip whenever the columns
fill at least one screen. A lone full-width column stays fixed, so horizontal
three-finger swipes cannot move it. This applies during touchpad gestures,
keyboard navigation, column resizing, fullscreen restoration, and window removal.
It changes neither window widths nor focus. Strips narrower than the viewport keep
Hyprland's normal centering; floating windows and other layouts are unaffected.

The plugin hooks `CScrollTapeController::calculateCameraOffset`, clamps its result
to `[0, strip extent - viewport size]`, and updates the stored offset. It has no
polling timer. The compositor's API/ABI hash must match the installed headers.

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
