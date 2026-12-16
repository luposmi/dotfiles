--
-- Hyprland configuration
--
-- Settings are in conf/, keybinds in binds/, each computer's monitors in hosts/<hostname>.lua,
-- and what several files share in lib/util.lua. Hyprland finds them through its config folder:
-- require("binds.focus") loads binds/focus.lua. On a config reload every file is read again.
--
-- The order is the order of the old single file. It matters where noted.

require("conf.autostart")
require("conf.monitors")
require("conf.environment")
require("conf.appearance")
require("conf.animations")
require("conf.gestures")
require("binds.apps")
require("conf.rules")
require("binds.focus")
require("binds.scrolling")
require("binds.tabs")
require("binds.workspaces")
require("binds.media")
require("binds.shell")

-- Load after the regular window rules so active modes keep square, borderless columns.
-- The fullscreen and column width keys look it up with require("scrolling-workspace").
require("scrolling-workspace")
