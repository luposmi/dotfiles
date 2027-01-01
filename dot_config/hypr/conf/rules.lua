--------------------
-- WINDOW RULES
--------------------

hl.window_rule({
    name = "square-tiled",

    match = {
        float = false,
    },

    rounding = 0,
})

hl.window_rule({
    name = "noborder-single",

    match = {
        float = false,
        workspace = "w[tv1]",
    },

    border_size = 0,
})

hl.window_rule({
    name = "noborder-maximized",

    match = {
        float = false,
        workspace = "f[1]",
    },

    border_size = 0,
    rounding = 0,
})

-- Match the left bar's 23px circular screen corners.
hl.window_rule({
    name = "rounded-scrolling",
    match = {
        float = false,
        workspace = "r[1-3]",
    },
    rounding = 23,
    rounding_power = 2,
})

-- The bar supplies the left corners for a lone tiled window.
-- Keep the window itself square so the right screen edge has no cutouts.
hl.window_rule({
    name = "square-single-scrolling",
    match = {
        float = false,
        workspace = "r[1-3]w[t1]",
    },
    rounding = 0,
})

-- Chat and mail open two thirds wide on scrolling workspaces.
hl.window_rule({
    name = "wide-chat-and-mail",
    match = { class = "^(im\\.riot\\.Riot|me\\.proton\\.Mail)$" },
    scrolling_width = 0.667,
})

hl.window_rule({
    name = "noborder-fullscreen",

    match = {
        fullscreen = true,
    },

    decorate = false,
    border_size = 0,
    rounding = 0,
})

-- Window & Layer rules for Quickshell (ported from end-4/dots-hyprland)
hl.window_rule({ match = { class = "^()$", title = "^()$" }, no_blur = true })
hl.window_rule({ match = { class = "negative:^(hyprfm|io\\.github\\.soyeb_jim285\\.HyprFM)$" }, no_blur = true })
-- bogoShell makes the background of terminals see-through while the wallpaper shows.
hl.window_rule({ match = { class = "^Alacritty$" }, no_blur = false })
hl.window_rule({ match = { class = "^moe\\.sable\\.client$" }, no_blur = false })
hl.window_rule({ match = { float = 0 }, no_shadow = true })
hl.window_rule({ match = { title = ".*Shell conflicts.*" }, float = true })

hl.window_rule({
    name = "hyprfm-floating",
    match = {
        class = "^(hyprfm|io\\.github\\.soyeb_jim285\\.HyprFM)$",
    },
    float = true,
    center = true,
    size = { "(monitor_w*0.60)", "(monitor_h*0.68)" },
    no_blur = false,
    xray = false,
    opacity = "0.80 0.74",
    rounding = 18,
})

hl.layer_rule({ match = { namespace = ".*" }, xray = true })
hl.layer_rule({ match = { namespace = "quickshell:.*" }, blur_popups = true })
hl.layer_rule({ match = { namespace = "quickshell:.*" }, blur = true })
hl.layer_rule({ match = { namespace = "quickshell:.*" }, ignore_alpha = 0.35 })
hl.layer_rule({ match = { namespace = "quickshell:background" }, blur = false })
-- The bar's background is a layer of its own: the scroll-limiter plugin draws it while workspaces slide. A higher
-- order is further below. Columns scrolled under the bar show through it; the plugin moves those that end beside it away.
hl.layer_rule({ match = { namespace = "quickshell:verticalBarBackground" }, animation = "slide", order = 1, xray = false })
hl.layer_rule({ match = { namespace = "quickshell:verticalBar" }, animation = "slide", blur = false, xray = false })
hl.layer_rule({ match = { namespace = "quickshell:cheatsheet" }, animation = "slide bottom", xray = false })
hl.layer_rule({ match = { namespace = "quickshell:notificationPopup" }, animation = "fade", xray = false })
hl.layer_rule({ match = { namespace = "quickshell:overlay" }, no_anim = true, blur = true, xray = false, ignore_alpha = 0.35 })
hl.layer_rule({ match = { namespace = "quickshell:overview" }, no_anim = true, xray = false })
hl.layer_rule({ match = { namespace = "quickshell:launcher" }, animation = "popin 94%", blur = true, xray = false })
hl.layer_rule({ match = { namespace = "quickshell:windowSearch" }, animation = "popin 94%", blur = true, xray = false })
hl.layer_rule({ match = { namespace = "quickshell:osk" }, animation = "slide bottom" })
hl.layer_rule({ match = { namespace = "quickshell:osk" }, order = -1 })
hl.layer_rule({ match = { namespace = "quickshell:polkit" }, no_anim = true })
hl.layer_rule({ match = { namespace = "quickshell:popup" }, blur = true, xray = false })
hl.layer_rule({ match = { namespace = "quickshell:clockPopup" }, animation = "popin 94%", blur = true, xray = false })
hl.layer_rule({ match = { namespace = "quickshell:musicPlayer" }, animation = "popin 94%", blur = true, xray = false })
hl.layer_rule({ match = { namespace = "quickshell:mediaControls" }, xray = false })
hl.layer_rule({ match = { namespace = "quickshell:reloadPopup" }, animation = "slide" })
hl.layer_rule({ match = { namespace = "quickshell:regionSelector" }, no_anim = true })
hl.layer_rule({ match = { namespace = "quickshell:screenshot" }, no_anim = true })
hl.layer_rule({ match = { namespace = "^quickshell:session$" }, blur = true, xray = false, no_anim = true, ignore_alpha = 0, order = 1 })
hl.layer_rule({ match = { namespace = "^quickshell:sessionControls$" }, blur = false, no_anim = true })
hl.layer_rule({ match = { namespace = "quickshell:sidebarRight" }, no_anim = true, xray = false })
hl.layer_rule({ match = { namespace = "quickshell:sidebarRightInstant" }, no_anim = true, xray = false })
