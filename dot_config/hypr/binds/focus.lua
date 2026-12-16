--------------------
-- WINDOW FOCUS / MOVEMENT
--------------------

local util = require("lib.util")
local mainMod = util.mainMod
local bind_direction_keys = util.bind_direction_keys
local is_scrolling_workspace = util.is_scrolling_workspace
local window_axis = util.window_axis

-- Scrolling's focus dispatcher can navigate away from fullscreen columns.
local function focus_horizontal(dir)
    return function()
        if is_scrolling_workspace() then
            hl.dispatch(hl.dsp.layout("focus " .. dir))
        else
            hl.dispatch(hl.dsp.focus({ direction = dir }))
        end
    end
end

-- Move focus
bind_direction_keys(
    mainMod,
    "left",
    focus_horizontal("l"),
    { description = "Windows: Focus left" }
)

bind_direction_keys(
    mainMod,
    "right",
    focus_horizontal("r"),
    { description = "Windows: Focus right" }
)


-- Whether a window of the same workspace lies above ("u") or below ("d") and overlaps
-- horizontally. Without one, up/down does nothing instead of jumping sideways.
local function has_vertical_neighbour(window, dir)
    local left, top = window_axis(window.at, 1), window_axis(window.at, 2)
    local right, bottom = left + window_axis(window.size, 1), top + window_axis(window.size, 2)
    for _, other in ipairs(hl.get_workspace_windows(window.workspace)) do
        local same_group = window.group and other.group and other.group == window.group
        if other.address ~= window.address and other.mapped and not other.hidden and not same_group then
            local oleft, otop = window_axis(other.at, 1), window_axis(other.at, 2)
            local oright, obottom = oleft + window_axis(other.size, 1), otop + window_axis(other.size, 2)
            local overlaps = math.min(right, oright) - math.max(left, oleft) > 1
            if overlaps and ((dir == "u" and obottom <= top + 1) or (dir == "d" and otop >= bottom - 1)) then
                return true
            end
        end
    end
    return false
end

-- In tabs, up/down step through them first: a tab group stands in for a stacked column.
local function focus_vertical(dir)
    return function()
        local window = hl.get_active_window()
        if not window then return end
        local group = window.group
        if group and group.size > 1 then
            if dir == "d" and group.current_index < group.size then
                hl.dispatch(hl.dsp.group.next())
                return
            elseif dir == "u" and group.current_index > 1 then
                hl.dispatch(hl.dsp.group.prev())
                return
            end
        end
        if has_vertical_neighbour(window, dir) then
            hl.dispatch(hl.dsp.focus({ direction = dir }))
        end
    end
end

-- Global for testing with `hyprctl repl 'return bogoShellHasVerticalNeighbour("d")'`
function bogoShellHasVerticalNeighbour(dir)
    local window = hl.get_active_window()
    return window ~= nil and has_vertical_neighbour(window, dir)
end

bind_direction_keys(
    mainMod,
    "up",
    focus_vertical("u"),
    { description = "Windows: Focus up (previous tab)" }
)

bind_direction_keys(
    mainMod,
    "down",
    focus_vertical("d"),
    { description = "Windows: Focus down (next tab)" }
)


-- Move windows
local function move_window_and_refresh(dir)
    return function()
        hl.dispatch(hl.dsp.window.move({ direction = dir }))
        hl.exec_cmd("qs -c ii ipc call bar refreshCorners")
    end
end

-- On scrolling workspaces, left/right swap the whole column with its neighbour instead of
-- moving the window out of its column. The outermost column stays put (wrap_swapcol = false).
local function move_horizontal(dir)
    local move = move_window_and_refresh(dir)
    return function()
        if is_scrolling_workspace() then
            hl.dispatch(hl.dsp.layout("swapcol " .. dir))
            hl.exec_cmd("qs -c ii ipc call bar refreshCorners")
        else
            move()
        end
    end
end

bind_direction_keys(
    mainMod .. " + SHIFT",
    "left",
    move_horizontal("l"),
    { description = "Windows: Move window left (scrolling: swap column)" }
)

bind_direction_keys(
    mainMod .. " + SHIFT",
    "right",
    move_horizontal("r"),
    { description = "Windows: Move window right (scrolling: swap column)" }
)

bind_direction_keys(
    mainMod .. " + SHIFT",
    "up",
    move_window_and_refresh("u"),
    { description = "Windows: Move window up" }
)

bind_direction_keys(
    mainMod .. " + SHIFT",
    "down",
    move_window_and_refresh("d"),
    { description = "Windows: Move window down" }
)
