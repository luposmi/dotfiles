--------------------
-- INPUT / APPEARANCE
--------------------

local function read_theme_color(key, fallback)
    local path = (os.getenv("HOME") or "") .. "/.local/state/quickshell/user/generated/colors.json"
    local f = io.open(path, "r")
    if not f then return fallback end
    local content = f:read("*a")
    f:close()
    local hex = content:match('"' .. key .. '"%s*:%s*"#([0-9a-fA-F]+)"')
    if hex and #hex == 6 then
        return "rgba(" .. hex .. "ff)"
    end
    return fallback
end

-- The color halfway between two
local function between(one, other)
    local channels = {}
    for i = 6, 10, 2 do
        channels[#channels + 1] = math.floor((tonumber(one:sub(i, i + 1), 16) + tonumber(other:sub(i, i + 1), 16)) / 2 + 0.5)
    end
    return string.format("rgba(%02x%02x%02xff)", table.unpack(channels))
end

local active_border_col = read_theme_color("outline", "rgba(8e9285ff)")
-- outline_variant alone hardly shows on a dark wallpaper. The bar's corners have the same color (bogoShell's VerticalBar.qml).
local inactive_border_col = between(active_border_col, read_theme_color("outline_variant", "rgba(44483dff)"))

hl.config({
    input = {
        kb_layout = "custom",
        follow_mouse = 1,

        touchpad = {
            natural_scroll = false,
        },
    },

    general = {
        gaps_in = -1,
        gaps_out = 0,
        border_size = 2,

        col = {
            active_border = active_border_col,
            inactive_border = inactive_border_col,
        },

        layout = "dwindle",
    },

    group = {
        col = {
            border_active = active_border_col,
            border_inactive = inactive_border_col,
            border_locked_active = active_border_col,
            border_locked_inactive = inactive_border_col,
        },
        groupbar = {
            font_size = 11,
            height = 18,
            gradients = true,
            rounding = 8,
            gradient_rounding = 8,
            indicator_height = 0,
            col = {
                active = read_theme_color("secondary_container", "rgba(3e4b30ff)"),
                inactive = read_theme_color("surface_container_high", "rgba(292b25ff)"),
                locked_active = read_theme_color("secondary_container", "rgba(3e4b30ff)"),
                locked_inactive = read_theme_color("surface_container_high", "rgba(292b25ff)"),
            },
            text_color = read_theme_color("on_secondary_container", "rgba(d6e5c2ff)"),
            text_color_inactive = read_theme_color("on_surface_variant", "rgba(c4c8b9ff)"),
        },
    },

    scrolling = {
        column_width = 0.5,
        explicit_column_widths = "0.333, 0.5, 0.667, 1.0",
        focus_fit_method = 1,
        follow_min_visible = 0.25,
        wrap_focus = false,
        wrap_swapcol = false,
    },

    decoration = {
        rounding_power = 2.5,
        rounding = 18,

        blur = {
            enabled = true,
            xray = false,
            special = false,
            new_optimizations = true,
            size = 4,
            passes = 2,
            brightness = 1,
            noise = 0.05,
            contrast = 0.89,
            vibrancy = 0.5,
            vibrancy_darkness = 0.5,
            popups = false,
            popups_ignorealpha = 0.6,
            input_methods = true,
            input_methods_ignorealpha = 0.8,
        },

        shadow = {
            enabled = true,
            range = 20,
            offset = { 0, 2 },
            render_power = 4,
            color = "rgba(00000020)",
        },

        dim_inactive = true,
        dim_strength = 0.05,
        dim_special = 0.2,
    },

    animations = {
        enabled = true,
    },

    gestures = {
        workspace_swipe_forever = true,
        workspace_swipe_invert = false,
    },

    misc = {
        vrr = 2,
    },
})
