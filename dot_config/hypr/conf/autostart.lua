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
end)

-- Chat and mail on workspace 3: Element first, so it is the strip's first window, then Proton Mail
-- once Element's window is there. The exec rule places the window; the move covers a Flatpak window
-- whose process Hyprland does not trace back to the command.
local CHAT_WORKSPACE = 3
local chat_apps = {
    { class = "im.riot.Riot", cmd = "flatpak run im.riot.Riot" },
    { class = "me.proton.Mail", cmd = "flatpak run me.proton.Mail" },
}

local function launch_chat_app(index)
    local app = chat_apps[index]
    if not app then
        return
    end
    local subscription
    local timeout
    local function next_app()
        subscription:remove()
        if timeout then
            timeout:set_enabled(false)
        end
        launch_chat_app(index + 1)
    end
    subscription = hl.on("window.open", function(window)
        if not window or window.initial_class ~= app.class then
            return
        end
        if not window.workspace or window.workspace.id ~= CHAT_WORKSPACE then
            hl.dispatch(hl.dsp.window.move({ window = window, workspace = CHAT_WORKSPACE, follow = false }))
        end
        next_app()
    end)
    -- If the app never opens a window (not installed, already running in the tray), go on after 60 s
    timeout = hl.timer(function()
        if subscription:is_active() then
            next_app()
        end
    end, { timeout = 60000, type = "oneshot" })
    hl.exec_cmd(app.cmd, { workspace = CHAT_WORKSPACE .. " silent" })
end

hl.on("hyprland.start", function()
    launch_chat_app(1)
end)
