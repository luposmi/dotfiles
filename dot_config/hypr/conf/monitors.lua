--------------------
-- MONITORS
--------------------

-- This computer's monitors are in hosts/<hostname>.lua, if there is one (up to the first dot,
-- as chezmoi names hosts). Without one, only the fallback below applies.
local function hostname()
    local f = io.open("/etc/hostname", "r")
    if not f then return nil end
    local name = f:read("l")
    f:close()
    return name and name:match("^%s*([^%s%.]+)")
end

local host = hostname()
if host and package.searchpath("hosts." .. host, package.path) then
    require("hosts." .. host)
end

-- Fallback for all otherwise unspecified monitors.
hl.monitor({
    output = "",
    mode = "preferred",
    position = "auto",
    scale = 1,
})


-- Trial scrolling layout on workspaces 1-3; the default remains dwindle.
-- Global: the shell reads it (hyprctl repl) for the layout of workspaces that do not exist yet.
bogoShellScrollingWorkspaces = { 1, 2, 3 }
for _, i in ipairs(bogoShellScrollingWorkspaces) do
    hl.workspace_rule({
        workspace = tostring(i),
        layout = "scrolling",
        gaps_in = 4,
        -- Scrolling adds the inner gap at the horizontal edges too.
        gaps_out = { top = 6, right = 2, bottom = 6, left = 2 },
    })
end

-- A lone tiled window fills the usable area; floating windows do not count.
hl.workspace_rule({
    workspace = "r[1-3]w[t1]",
    gaps_in = 0,
    gaps_out = 0,
})

-- Maximized windows fill the usable area, as on the dwindle workspaces.
hl.workspace_rule({
    workspace = "r[1-3]f[1]",
    gaps_in = 0,
    gaps_out = 0,
})
