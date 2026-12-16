--------------------
-- TABS
--------------------

local util = require("lib.util")
local mainMod = util.mainMod
local is_scrolling_workspace = util.is_scrolling_workspace

-- Super+R turns the focused window's column (the windows stacked above each other) into one
-- tab group, and a tab group back into a stacked column. Scrolling workspaces have real
-- columns; other layouts use the tiled windows that share the focused window's horizontal span.
-- A window without vertical neighbours becomes a one-tab group that new windows join.
local function axis(value, index)
    return value[index] or (index == 1 and value.x or value.y)
end

local function by_address(window)
    return { window = "address:" .. window.address }
end

local function column_windows(window)
    if window.floating then return { window } end
    local x, width = axis(window.at, 1), axis(window.size, 1)
    local members = {}
    for _, other in ipairs(hl.get_workspace_windows(window.workspace)) do
        if other.mapped and not other.floating and not other.group
            and math.abs(axis(other.at, 1) - x) <= 2 and math.abs(axis(other.size, 1) - width) <= 2 then
            members[#members + 1] = other
        end
    end
    table.sort(members, function(a, b) return axis(a.at, 2) < axis(b.at, 2) end)
    if #members == 0 then members = { window } end
    return members
end

local function make_tabs(window)
    local members = column_windows(window)
    hl.dispatch(hl.dsp.group.toggle(by_address(members[1])))
    local group = members[1].group
    if not group then return end
    for i = 2, #members do group:add(members[i]) end
    hl.dispatch(hl.dsp.focus(by_address(window)))
end

local function stack_tabs(window)
    local group = window.group
    local members = {}
    for _, member in ipairs(group.members) do members[#members + 1] = member end
    local first = members[1]
    if is_scrolling_workspace() and #members > 1 then
        -- Removed tabs land right of the group, so remove from the last one backwards,
        -- then pull them into the first window's column ("consume" takes the next column).
        hl.dispatch(hl.dsp.focus(by_address(first)))
        for i = #members, 2, -1 do
            group:remove(members[i])
            hl.dispatch(hl.dsp.focus(by_address(first)))
        end
        hl.dispatch(hl.dsp.group.toggle(by_address(first)))
        hl.dispatch(hl.dsp.focus(by_address(first)))
        for _ = 2, #members do hl.dispatch(hl.dsp.layout("consume")) end
    else
        hl.dispatch(hl.dsp.group.toggle(by_address(first)))
    end
    hl.dispatch(hl.dsp.focus(by_address(window)))
end

-- Global so it can also be run with `hyprctl repl 'bogoShellToggleTabs()'`
function bogoShellToggleTabs()
    local window = hl.get_active_window()
    if not window then return end
    if window.group then stack_tabs(window) else make_tabs(window) end
end

hl.bind(
    mainMod .. " + R",
    bogoShellToggleTabs,
    { description = "Windows: Toggle tabs for the column (stacked windows)" }
)
