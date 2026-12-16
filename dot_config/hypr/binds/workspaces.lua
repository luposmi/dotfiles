--------------------
-- WORKSPACES
--------------------

local util = require("lib.util")
local mainMod = util.mainMod

-- SUPER + [1-0] switches to workspace 1-10.
--
-- SUPER + SHIFT + [1-0] moves the current window there without
-- following it, reproducing movetoworkspacesilent.
for i = 1, 10 do
    local key = tostring(i % 10)

    hl.bind(
        mainMod .. " + " .. key,
        hl.dsp.focus({
            workspace = i,
        }),
        { description = "Workspaces: Switch to workspace " .. i }
    )

    hl.bind(
        mainMod .. " + SHIFT + " .. key,
        hl.dsp.window.move({
            workspace = i,
            follow = false,
        }),
        { description = "Workspaces: Move window to workspace " .. i }
    )
end


-- Scroll through existing workspaces
hl.bind(
    mainMod .. " + mouse_down",
    hl.dsp.focus({
        workspace = "e+1",
    }),
    { description = "Workspaces: Next workspace" }
)

hl.bind(
    mainMod .. " + mouse_up",
    hl.dsp.focus({
        workspace = "e-1",
    }),
    { description = "Workspaces: Previous workspace" }
)


--------------------
-- MOUSE
--------------------

-- SUPER + LMB: move window
hl.bind(
    mainMod .. " + mouse:272",
    hl.dsp.window.drag(),
    {
        mouse = true,
        description = "Windows: Drag window",
    }
)

-- SUPER + RMB: resize window
hl.bind(
    mainMod .. " + mouse:273",
    hl.dsp.window.resize(),
    {
        mouse = true,
        description = "Windows: Resize window",
    }
)
