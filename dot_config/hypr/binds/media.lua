--------------------
-- MEDIA
--------------------

local util = require("lib.util")
local mainMod = util.mainMod

-- bindl -> locked = true
-- bindle -> locked = true, repeating = true

hl.bind(
    "XF86AudioPlay",
    hl.dsp.exec_cmd("playerctl play-pause"),
    {
        locked = true,
        description = "Media: Play / pause",
    }
)

hl.bind(
    "SHIFT + XF86AudioPlay",
    hl.dsp.exec_cmd("wpctl set-mute @DEFAULT_AUDIO_SINK@ toggle"),
    {
        locked = true,
        description = "Media: Toggle mute",
    }
)

hl.bind(
    "XF86AudioPrev",
    hl.dsp.exec_cmd("playerctl previous"),
    {
        locked = true,
        description = "Media: Previous track",
    }
)

hl.bind(
    "XF86AudioNext",
    hl.dsp.exec_cmd("playerctl next"),
    {
        locked = true,
        description = "Media: Next track",
    }
)

hl.bind(
    "XF86AudioMute",
    hl.dsp.exec_cmd("pactl set-sink-mute @DEFAULT_SINK@ toggle"),
    {
        locked = true,
        description = "Media: Mute audio sink",
    }
)

hl.bind(
    "XF86AudioRaiseVolume",
    hl.dsp.exec_cmd("pactl set-sink-volume @DEFAULT_SINK@ +5%"),
    {
        locked = true,
        repeating = true,
        description = "Media: Volume +5%",
    }
)

hl.bind(
    "XF86AudioLowerVolume",
    hl.dsp.exec_cmd("pactl set-sink-volume @DEFAULT_SINK@ -5%"),
    {
        locked = true,
        repeating = true,
        description = "Media: Volume -5%",
    }
)

hl.bind(
    "SHIFT + XF86AudioRaiseVolume",
    hl.dsp.exec_cmd("playerctl next"),
    {
        locked = true,
        description = "Media: Next track",
    }
)

hl.bind(
    "SHIFT + XF86AudioLowerVolume",
    hl.dsp.exec_cmd("playerctl previous"),
    {
        locked = true,
        description = "Media: Previous track",
    }
)


--------------------
-- BRIGHTNESS
--------------------

hl.bind(
    "XF86MonBrightnessUp",
    hl.dsp.exec_cmd("qs -c ii ipc call brightness adjust 10"),
    {
        locked = true,
        repeating = true,
        description = "Media: Brightness +10%",
    }
)

hl.bind(
    "XF86MonBrightnessDown",
    hl.dsp.exec_cmd("qs -c ii ipc call brightness adjust -10"),
    {
        locked = true,
        repeating = true,
        description = "Media: Brightness -10%",
    }
)

hl.bind(
    "SHIFT + XF86MonBrightnessUp",
    hl.dsp.exec_cmd("qs -c ii ipc call brightness adjust 1"),
    {
        locked = true,
        repeating = true,
        description = "Media: Brightness +1%",
    }
)

hl.bind(
    "SHIFT + XF86MonBrightnessDown",
    hl.dsp.exec_cmd("qs -c ii ipc call brightness adjust -1"),
    {
        locked = true,
        repeating = true,
        description = "Media: Brightness -1%",
    }
)

hl.bind(
    mainMod .. " + F6",
    hl.dsp.exec_cmd("qs -c ii ipc call brightness adjust 10"),
    {
        locked = true,
        repeating = true,
        description = "Media: Brightness +10%",
    }
)

hl.bind(
    mainMod .. " + F5",
    hl.dsp.exec_cmd("qs -c ii ipc call brightness adjust -10"),
    {
        locked = true,
        repeating = true,
        description = "Media: Brightness -10%",
    }
)

hl.bind(
    mainMod .. " + SHIFT + F6",
    hl.dsp.exec_cmd("qs -c ii ipc call brightness adjust 1"),
    {
        locked = true,
        repeating = true,
        description = "Media: Brightness +1%",
    }
)

hl.bind(
    mainMod .. " + SHIFT + F5",
    hl.dsp.exec_cmd("qs -c ii ipc call brightness adjust -1"),
    {
        locked = true,
        repeating = true,
        description = "Media: Brightness -1%",
    }
)
