--------------------
-- AUTOSTART
--------------------

hl.on("hyprland.start", function()
    -- Disabled: replaced by Quickshell (ii) bar & notification daemon
    -- hl.exec_cmd("mako")
    -- hl.exec_cmd("waybar")
    hl.exec_cmd("hyprpaper")
    hl.exec_cmd("dbus-update-activation-environment --systemd WAYLAND_DISPLAY XDG_CURRENT_DESKTOP")
    hl.exec_cmd("qs -c ii")
    hl.exec_cmd((os.getenv("HOME") or "") .. "/.config/hypr/plugins/scroll-limiter/load.py")
    hl.exec_cmd("wl-paste --type text --watch bash -c 'cliphist store && qs -c ii ipc call cliphistService update'")
    hl.exec_cmd("wl-paste --type image --watch bash -c 'cliphist store && qs -c ii ipc call cliphistService update'")
    hl.exec_cmd("/home/main/bin/awatcher")
    hl.exec_cmd("element-desktop --hidden")
end)
