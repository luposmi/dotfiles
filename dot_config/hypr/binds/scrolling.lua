--------------------
-- SCROLLING CONTROLS
--------------------

local util = require("lib.util")
local mainMod = util.mainMod
local bind_direction_keys = util.bind_direction_keys
local is_scrolling_workspace = util.is_scrolling_workspace
local window_axis = util.window_axis

-- Extra layout controls only act on scrolling workspaces.
local function scrolling_action(message)
    return function()
        if is_scrolling_workspace() then
            -- Explicit width changes return to the saved normal layout first.
            if message:match("^colresize ") then require("scrolling-workspace").disable() end
            hl.dispatch(hl.dsp.layout(message))
        end
    end
end

hl.bind(
    mainMod .. " + bracketleft",
    scrolling_action("colresize -conf"),
    { description = "Scrolling: Previous column width (1/3, 1/2, 2/3, full)" }
)

hl.bind(
    mainMod .. " + bracketright",
    scrolling_action("colresize +conf"),
    { description = "Scrolling: Next column width (1/3, 1/2, 2/3, full)" }
)

-- Include shifted symbols from the custom keyboard layout.
for _, key in ipairs({ "bracketleft", "braceleft" }) do
    hl.bind(mainMod .. " + SHIFT + " .. key, scrolling_action("colresize 0.5"),
        { description = "Scrolling: Set column width to 50%" })
end
for _, key in ipairs({ "bracketright", "braceright" }) do
    hl.bind(mainMod .. " + SHIFT + " .. key, scrolling_action("colresize 1.0"),
        { description = "Scrolling: Set column width to 100%" })
end

bind_direction_keys(
    mainMod .. " + CTRL",
    "left",
    scrolling_action("swapcol l"),
    { description = "Scrolling: Move column left" }
)

bind_direction_keys(
    mainMod .. " + CTRL",
    "right",
    scrolling_action("swapcol r"),
    { description = "Scrolling: Move column right" }
)

-- "consume" pulls the column on the right into the focused one. The last column has none,
-- so there it pushes the focused window down into the column on its left instead.
local function stack_into_column()
    if not is_scrolling_workspace() then return end
    local window = hl.get_active_window()
    if not window or window.floating then return end
    local right = window_axis(window.at, 1) + window_axis(window.size, 1)
    local has_right, has_left = false, false
    for _, other in ipairs(hl.get_workspace_windows(window.workspace)) do
        if other.mapped and not other.floating and other.address ~= window.address then
            if window_axis(other.at, 1) >= right - 1 then has_right = true end
            if window_axis(other.at, 1) + window_axis(other.size, 1) <= window_axis(window.at, 1) + 1 then has_left = true end
        end
    end
    if has_right or not has_left then
        hl.dispatch(hl.dsp.layout("consume"))
        return
    end
    hl.dispatch(hl.dsp.layout("focus l"))
    hl.dispatch(hl.dsp.layout("consume"))
    hl.dispatch(hl.dsp.focus({ window = "address:" .. window.address }))
end

-- Global for testing with `hyprctl repl 'bogoShellStackIntoColumn()'`
bogoShellStackIntoColumn = stack_into_column

bind_direction_keys(
    mainMod .. " + CTRL",
    "down",
    stack_into_column,
    { description = "Scrolling: Stack window into neighbouring column" }
)

bind_direction_keys(
    mainMod .. " + CTRL",
    "up",
    scrolling_action("expel"),
    { description = "Scrolling: Move window to its own column" }
)
