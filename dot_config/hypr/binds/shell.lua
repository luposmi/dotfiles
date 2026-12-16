--------------------
-- SCREENSHOTS (end-4 ii)
--------------------

local util = require("lib.util")
local mainMod = util.mainMod

hl.bind(
    mainMod .. " + O",
    hl.dsp.global("quickshell:regionScreenshot"),
    { description = "Screenshots: Area screenshot" }
)

hl.bind(
    mainMod .. " + SHIFT + O",
    hl.dsp.exec_cmd("qs -c ii ipc call screenshot window"),
    { description = "Screenshots: Window screenshot" }
)

hl.bind(
    mainMod .. " + CTRL + O",
    hl.dsp.exec_cmd("qs -c ii ipc call screenshot screen"),
    { description = "Screenshots: Screen screenshot" }
)

hl.bind(
    mainMod .. " + CTRL + SHIFT + O",
    hl.dsp.exec_cmd("qs -c ii ipc call screenshot all"),
    { description = "Screenshots: All screens screenshot" }
)


--------------------
-- QUICKSHELL (end-4 ii)
--------------------

hl.bind(mainMod .. " + S", hl.dsp.global("quickshell:sidebarRightToggle"), { description = "Shell: Toggle right sidebar" })
hl.bind(mainMod .. " + Tab", hl.dsp.global("quickshell:overviewWorkspacesToggle"), { description = "Shell: Toggle overview" })
hl.bind(mainMod .. " + M", hl.dsp.global("quickshell:mediaControlsToggle"), { description = "Shell: Toggle media controls" })
hl.bind(mainMod .. " + T", hl.dsp.global("quickshell:clockPopupToggle"), { description = "Shell: Toggle taskwarrior popup" })
hl.bind(mainMod .. " + G", hl.dsp.global("quickshell:overlayToggle"), { description = "Shell: Toggle widget overlay" })
hl.bind(mainMod .. " + Slash", hl.dsp.global("quickshell:cheatsheetToggle"), { description = "Shell: Toggle cheatsheet" })
hl.bind("CTRL + " .. mainMod .. " + SHIFT + D", hl.dsp.global("quickshell:toggleLightDark"), { description = "Shell: Toggle light/dark mode" })
hl.bind("CTRL + " .. mainMod .. " + R", hl.dsp.exec_cmd("killall qs quickshell; qs -c ii &"), { description = "Shell: Reload Quickshell" })
