--------------------
-- AUTOSTART
--------------------

local hypr_dir = (os.getenv("HOME") or "") .. "/.config/hypr"

hl.on("hyprland.start", function()
    -- Disabled: replaced by Quickshell (ii) bar & notification daemon
    -- hl.exec_cmd("mako")
    -- hl.exec_cmd("waybar")
    hl.exec_cmd("hyprpaper")
    hl.exec_cmd("dbus-update-activation-environment --systemd WAYLAND_DISPLAY XDG_CURRENT_DESKTOP")
    hl.exec_cmd("qs -c ii")
    -- Loading the plugin reloads the config, so the apps start after it: Firefox on workspace 1, and
    -- Element, Proton Mail and Home Assistant on workspace 3 in that order. Home Assistant goes through
    -- its desktop entry, and its class (a Chromium app window) is a pattern, as its address is private.
    local launch = hypr_dir .. "/scripts/launch-in-order.sh"
    hl.exec_cmd(
        hypr_dir .. "/plugins/scroll-limiter/load.py; "
            .. launch .. " 1 firefox firefox & "
            .. launch .. " 3"
            .. " im.riot.Riot 'flatpak run im.riot.Riot'"
            .. " me.proton.Mail 'flatpak run me.proton.Mail'"
            .. " 'chrome-.*__-Default' 'gtk-launch home-assistant'"
    )
    hl.exec_cmd("wl-paste --type text --watch bash -c 'cliphist store && qs -c ii ipc call cliphistService update'")
    hl.exec_cmd("wl-paste --type image --watch bash -c 'cliphist store && qs -c ii ipc call cliphistService update'")
    hl.exec_cmd("/home/main/bin/awatcher")
end)
