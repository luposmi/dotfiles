--------------------
-- KEYBINDS
--------------------

local util = require("lib.util")
local mainMod = util.mainMod
local focus_return = util.focus_return

-- Utility programs (handled by Quickshell dialogs & launcher)
hl.bind(
    mainMod .. " + A",
    hl.dsp.global("quickshell:audioOutputToggle"),
    { description = "Apps: Audio output & volume mixer" }
)

hl.bind(
    mainMod .. " + B",
    hl.dsp.global("quickshell:bluetoothToggle"),
    { description = "Apps: Bluetooth devices" }
)

hl.bind(
    mainMod .. " + SHIFT + S",
    hl.dsp.global("quickshell:calendarWeekToggle"),
    { description = "Apps: Calendar week view" }
)

-- Arm stacking only after a launcher entry is accepted, not when the menu opens.
local pending_stacked_launch = nil
function bogoShellPrepareLaunch(expected_class, anchor_address)
    pending_stacked_launch = nil
    if expected_class == false then return false end
    local workspace = hl.get_active_workspace()
    local window = hl.get_active_window()
    if anchor_address and anchor_address ~= "" then
        window = nil
        for _, candidate in ipairs(hl.get_windows()) do
            if candidate.address == anchor_address then window = candidate; break end
        end
    end
    if not workspace or workspace.tiled_layout ~= "scrolling" or not window
        or window.floating or window.workspace ~= workspace then
        return false
    end
    hl.dispatch(hl.dsp.focus({ window = window }))
    local request = { workspace = workspace.name, class = (expected_class or ""):lower(), anchor = window }
    pending_stacked_launch = request
    hl.timer(function()
        if pending_stacked_launch == request then pending_stacked_launch = nil end
    end, { timeout = 15000, type = "oneshot" })
    return true
end

hl.on("window.open", function(window)
    local request = pending_stacked_launch
    if not request or not window.workspace or window.workspace.name ~= request.workspace
        or (request.class ~= "" and (window.class or ""):lower() ~= request.class) then
        return
    end
    pending_stacked_launch = nil
    if window.floating then return end
    -- window.open fires after layout mapping and before the first rendered frame.
    local workspace = hl.get_active_workspace()
    if window.mapped and not window.floating and window.workspace.name == request.workspace
        and workspace and workspace.name == request.workspace
        and workspace.tiled_layout == "scrolling" then
        local anchor = request.anchor
        if not anchor.mapped or anchor.floating or anchor.workspace ~= workspace then return end
        local anchor_column = anchor.layout and anchor.layout.column
        if not anchor_column then return end
        -- Snap the new window and its stack to the final geometry for the first frame.
        local instant_windows = { window }
        for _, member in ipairs(anchor_column.windows) do
            if member ~= window then table.insert(instant_windows, member) end
        end
        for _, member in ipairs(instant_windows) do
            hl.dispatch(hl.dsp.window.set_prop({ window = member, prop = "no_anim", value = "1" }))
        end
        hl.timer(function()
            for _, member in ipairs(instant_windows) do
                if member.mapped then
                    hl.dispatch(hl.dsp.window.set_prop({ window = member, prop = "no_anim", value = "unset" }))
                end
            end
        end, { timeout = 100, type = "oneshot" })
        hl.dispatch(hl.dsp.focus({ window = window }))
        -- Placement can follow the pointer rather than the old keyboard focus.
        -- Bring only the new column beside the anchor before consuming it.
        for _ = 1, #hl.get_windows() + 1 do
            local column = window.layout and window.layout.column
            local previous = anchor.layout and anchor.layout.column
            if not column or not previous then return end
            if column.index == previous.index then return end
            if column.index == previous.index + 1 then
                -- consume pulls the next column into the focused one.
                hl.dispatch(hl.dsp.focus({ window = anchor }))
                hl.dispatch(hl.dsp.layout("consume"))
                hl.dispatch(hl.dsp.focus({ window = window }))
                return
            end
            hl.dispatch(hl.dsp.layout(column.index < previous.index and "swapcol r" or "swapcol l"))
        end
    end
end)

-- Application launcher (Centered Quickshell popup)
hl.bind(
    mainMod .. " + D",
    hl.dsp.global("quickshell:launcherToggle"),
    { description = "Apps: Application launcher" }
)

hl.bind(
    mainMod .. " + SHIFT + D",
    hl.dsp.global("quickshell:launcherStackToggle"),
    { description = "Apps: Launch stacked in scrolling column" }
)

-- Search the windows on the current workspace.
hl.bind(
    mainMod .. " + W",
    hl.dsp.global("quickshell:windowSearchToggle"),
    { description = "Windows: Search current workspace" }
)

-- Search the windows on all workspaces; selecting one switches to its workspace.
hl.bind(
    mainMod .. " + SHIFT + W",
    hl.dsp.global("quickshell:windowSearchAllToggle"),
    { description = "Windows: Search all workspaces" }
)


-- General
hl.bind(
    mainMod .. " + X",
    hl.dsp.exec_cmd("hyprlock"),
    { description = "System: Lock screen (Hyprlock)" }
)

hl.bind(
    mainMod .. " + Q",
    hl.dsp.exec_cmd("alacritty -e zellij"),
    { description = "Apps: Terminal (Zellij)" }
)

hl.bind(
    mainMod .. " + SHIFT + Q",
    hl.dsp.exec_cmd("alacritty"),
    { description = "Apps: Terminal (Alacritty)" }
)

hl.bind(
    mainMod .. " + C",
    hl.dsp.window.close(),
    { description = "Windows: Close window" }
)

hl.bind(
    mainMod .. " + P",
    hl.dsp.global("quickshell:sessionToggle"),
    { description = "System: Power / session menu" }
)


local hyprfm_toggle_addr = nil

local function is_hyprfm_window(win)
    local cls = win and win.class or ""
    return cls == "hyprfm" or cls == "io.github.soyeb_jim285.HyprFM"
end

local hyprfm_focus = focus_return(is_hyprfm_window)

local function toggle_hyprfm_impl()
    local active_ws = hl.get_active_workspace()
    if not active_ws then
        return
    end

    local on_active = {}
    local in_stash = {}
    local elsewhere = {}

    for _, win in ipairs(hl.get_windows() or {}) do
        if is_hyprfm_window(win) then
            local ws = win.workspace
            if ws and ws.id == active_ws.id then
                table.insert(on_active, win)
            elseif ws and ws.name == "special:hyprfm" then
                table.insert(in_stash, win)
            else
                table.insert(elsewhere, win)
            end
        end
    end

    local function pick(list)
        if #list == 0 then return nil end
        for _, win in ipairs(list) do
            if hyprfm_toggle_addr and win.address == hyprfm_toggle_addr then
                return win
            end
        end
        return list[1]
    end

    local active_win = pick(on_active)
-- Moving a floating window can refocus and refit the scrolling strip.
-- Keep its offset fixed until HyprFM and the previous window have exchanged focus.
    if active_win then
        hyprfm_toggle_addr = active_win.address
        hyprfm_focus.leave(active_ws, function()
            hl.dispatch(hl.dsp.window.move({
                window = active_win,
                workspace = "special:hyprfm",
                follow = false,
            }))
        end)
        return
    end

    hyprfm_focus.remember(active_ws)
    local target = pick(in_stash) or pick(elsewhere)
    if target then
        hyprfm_toggle_addr = target.address
        hl.dispatch(hl.dsp.window.move({
            window = target,
            workspace = active_ws.id,
            follow = false,
        }))
        hl.dispatch(hl.dsp.focus({ window = target }))
        return
    end

    hyprfm_toggle_addr = nil
    hl.exec_cmd("flatpak run io.github.soyeb_jim285.HyprFM")
end

local function toggle_hyprfm()
    local workspace = hl.get_active_workspace()
    local scrolling = workspace and workspace.tiled_layout == "scrolling"
    -- inhibit scrolling as otherwise, the focus could switch to the window to the right
    if scrolling then hl.dispatch(hl.dsp.layout("inhibit_scroll true")) end
    local ok, err = pcall(toggle_hyprfm_impl)
    if scrolling then hl.dispatch(hl.dsp.layout("inhibit_scroll false")) end
    if not ok then error(err, 0) end
end

hl.bind(
    mainMod .. " + E",
    toggle_hyprfm,
    { description = "Apps: Toggle file manager (HyprFM)" }
)

hl.bind(
    mainMod .. " + SHIFT + E",
    hl.dsp.exec_cmd("flatpak run io.github.soyeb_jim285.HyprFM"),
    { description = "Apps: New file manager instance (HyprFM)" }
)

hl.bind(
    mainMod .. " + V",
    hl.dsp.window.float({
        action = "toggle",
    }),
    { description = "Windows: Toggle floating" }
)



-- Scrolling workspaces share a fullscreen mode; other layouts use native fullscreen.
hl.bind(
    mainMod .. " + F",
    function() require("scrolling-workspace").toggle("maximized") end,
    { description = "Windows: Toggle maximize (workspace on scrolling layouts)" }
)

hl.bind(
    mainMod .. " + SHIFT + F",
    function() require("scrolling-workspace").toggle("fullscreen") end,
    { description = "Windows: Toggle fullscreen (workspace on scrolling layouts)" }
)
