--------------------
-- ANIMATIONS
--------------------

-- Window animation timings are shared between layouts.
-- A monotonic ease-out keeps scrolling and column changes responsive.
hl.curve("windowEaseOut", {
    type = "bezier",
    points = { { 0.22, 1 }, { 0.36, 1 } },
})

hl.animation({
    leaf = "windows",
    enabled = false,
})

hl.animation({
    leaf = "windowsMove",
    enabled = true,
    speed = 1.8,
    bezier = "windowEaseOut",
})

hl.animation({
    leaf = "windowsIn",
    enabled = true,
    speed = 1.4,
    bezier = "windowEaseOut",
    style = "popin 98%",
})

-- Keep closing windows at their full size while they fade out.
hl.animation({
    leaf = "windowsOut",
    enabled = true,
    speed = 1,
    bezier = "windowEaseOut",
    style = "popin 100%",
})

hl.animation({
    leaf = "fadeIn",
    enabled = true,
    speed = 1.4,
    bezier = "windowEaseOut",
})

hl.animation({
    leaf = "fadeOut",
    enabled = true,
    speed = 1,
    bezier = "windowEaseOut",
})

hl.animation({
    leaf = "border",
    enabled = true,
    speed = 1.2,
    bezier = "windowEaseOut",
})

hl.animation({
    leaf = "borderangle",
    enabled = true,
    speed = 2,
    bezier = "default",
})

hl.animation({
    leaf = "fade",
    enabled = true,
    speed = 2,
    bezier = "default",
})

-- Vertical movement matches the three-finger workspace gesture.
hl.animation({
    leaf = "workspaces",
    enabled = true,
    speed = 2,
    bezier = "default",
    style = "slidevert",
})

-- Layer animation curves & rules (ported from end-4/dots-hyprland)
hl.curve("emphasizedDecel", {
    type = "bezier",
    points = { { 0.05, 0.7 }, { 0.1, 1 } },
})
hl.curve("menu_decel", {
    type = "bezier",
    points = { { 0.1, 1 }, { 0, 1 } },
})
hl.curve("menu_accel", {
    type = "bezier",
    points = { { 0.52, 0.03 }, { 0.72, 0.08 } },
})
hl.curve("stall", {
    type = "bezier",
    points = { { 1, -0.1 }, { 0.7, 0.85 } },
})

hl.animation({
    leaf = "layersIn",
    enabled = true,
    speed = 2.0,
    bezier = "emphasizedDecel",
    style = "popin 94%",
})
hl.animation({
    leaf = "layersOut",
    enabled = true,
    speed = 1.8,
    bezier = "menu_accel",
    style = "popin 94%",
})
hl.animation({
    leaf = "fadeLayersIn",
    enabled = true,
    speed = 0.5,
    bezier = "menu_decel",
})
hl.animation({
    leaf = "fadeLayersOut",
    enabled = true,
    speed = 2.7,
    bezier = "stall",
})
