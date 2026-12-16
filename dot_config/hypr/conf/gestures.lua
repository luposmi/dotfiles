--------------------
-- GESTURES
--------------------

-- Three-finger vertical swipes change workspaces.
hl.gesture({
    fingers = 3,
    direction = "vertical",
    action = "workspace",
    scale = 1.6,
})

-- Three-finger horizontal swipes move the scrolling layout's window strip.
hl.gesture({
    fingers = 3,
    direction = "horizontal",
    action = "scroll_move",
    scale = -4,
})
