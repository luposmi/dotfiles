#!/usr/bin/env bash
# Open apps on a workspace one after another, so their windows end up in that order:
#   launch-in-order.sh WORKSPACE CLASS COMMAND [CLASS COMMAND]...
# CLASS is a regular expression for the whole initial class.
# This is a script and not Lua in the config because a config reload discards pending Lua timers and
# event handlers, and loading a plugin at login reloads the config.

workspace=$1
shift

# Address and workspace of the first window whose class matches, or nothing
find_window() {
    hyprctl -j clients | jq -r --arg class "$1" \
        'first(.[] | select(.mapped and (.initialClass | test("^(" + $class + ")$")))) | "\(.address) \(.workspace.id)"'
}

# While an app starts, a window rule opens its window directly on the workspace. (A rule on the exec
# would miss Flatpak and Chromium windows, as Hyprland cannot trace them back to the command.)
rule="launch_rule_$$"
add_rule() {
    hyprctl eval "$rule = hl.window_rule({ match = { class = [[^($1)\$]] }, workspace = \"$workspace silent\" })" >/dev/null
}
remove_rule() {
    hyprctl eval "if $rule then $rule:set_enabled(false); $rule = nil end" >/dev/null
}
trap remove_rule EXIT

while (($# >= 2)); do
    class=$1
    command=$2
    shift 2

    add_rule "$class"
    hyprctl dispatch "hl.dsp.exec_cmd([[$command]])" >/dev/null

    # If the app never opens a window (not installed, starts in the tray), go on after 60 s
    deadline=$((SECONDS + 60))
    window=
    while [[ -z $window ]] && ((SECONDS < deadline)); do
        sleep 0.2
        window=$(find_window "$class")
    done

    remove_rule

    # Only needed if a config reload dropped the rule before the window opened
    if [[ -n $window && ${window#* } != "$workspace" ]]; then
        hyprctl dispatch "hl.dsp.window.move({ window = \"address:${window% *}\", workspace = $workspace, follow = false })" >/dev/null
    fi
done
