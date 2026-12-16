-- Shared by the files in binds/: the main modifier, direction keys and small window helpers.

local mainMod = "SUPER"

-- Arrow and Vim navigation share the same actions and modifier combinations.
local vim_direction_keys = { left = "H", down = "J", up = "K", right = "L" }
local function bind_direction_keys(modifiers, arrow, action, options)
    hl.bind(modifiers .. " + " .. arrow, action, options)
    hl.bind(modifiers .. " + " .. vim_direction_keys[arrow], action, options)
end

-- Use the visible workspace, including a special workspace if one is open.
local function is_scrolling_workspace()
    local workspace = hl.get_active_special_workspace() or hl.get_active_workspace()
    return workspace and workspace.tiled_layout == "scrolling"
end

local function window_axis(value, index)
    return value[index] or (index == 1 and value.x or value.y)
end

-- Gives the keyboard back to the window you were in after a temporary window (like a file manager
-- shown on top) goes away. Without it Hyprland picks the window under the mouse or its own last one.
-- is_temporary(win) tells which windows never get the keyboard back.
--   tracker.remember(workspace): before showing it, remember the focused window of that workspace
--   tracker.leave(workspace, hide): run hide(), then focus the window you were last in: the one
--     focused now if you clicked into another window meanwhile, else the remembered one
local function focus_return(is_temporary)
    local remembered = {}
    local tracker = {}

    function tracker.remember(workspace)
        remembered[workspace.name] = hl.get_active_window()
    end

    function tracker.leave(workspace, hide)
        local current = hl.get_active_window()
        local back = current and not is_temporary(current) and current
            or remembered[workspace.name] or hl.get_last_window()
        remembered[workspace.name] = nil
        hide()
        if back and back.mapped and back.workspace == workspace and not is_temporary(back) then
            hl.dispatch(hl.dsp.focus({ window = back }))
        end
    end

    return tracker
end

return {
    mainMod = mainMod,
    vim_direction_keys = vim_direction_keys,
    bind_direction_keys = bind_direction_keys,
    is_scrolling_workspace = is_scrolling_workspace,
    window_axis = window_axis,
    focus_return = focus_return,
}
