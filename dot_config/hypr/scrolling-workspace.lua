-- Workspace fullscreen uses native dispatchers: Hyprland owns every layout change.
local M = { states = {} }
local rules, pending, busy = {}, {}, false
local runtime = assert(os.getenv("XDG_RUNTIME_DIR"))
local signature = assert(os.getenv("HYPRLAND_INSTANCE_SIGNATURE"))
local state_path = runtime .. "/hypr/" .. signature .. "/bogo-scrolling-state.lua"

local function encode(value)
    if type(value) == "string" then return string.format("%q", value) end
    if type(value) == "number" or type(value) == "boolean" then return tostring(value) end
    assert(type(value) == "table", "Unsupported snapshot value")
    local parts = {}
    for key, item in pairs(value) do
        parts[#parts + 1] = "[" .. encode(key) .. "]=" .. encode(item)
    end
    return "{" .. table.concat(parts, ",") .. "}"
end
local function save()
    local file = assert(io.open(state_path .. ".tmp", "w"))
    file:write("return ", encode(M.states), "\n")
    file:close()
    assert(os.rename(state_path .. ".tmp", state_path))
end
local stored = loadfile(state_path, "t", {})
if stored then
    local ok, value = pcall(stored)
    if ok and type(value) == "table" then M.states = value end
end

-- Always release the event guard, even when a native command rejects a request.
local function guarded(action)
    local previous = busy
    busy = true
    local ok, err = pcall(action)
    busy = previous
    if not ok then error(err, 0) end
end
local function active_workspace()
    return hl.get_active_special_workspace() or hl.get_active_workspace()
end
local function windows(name)
    local result = {}
    for _, window in ipairs(hl.get_windows()) do
        if window.mapped and not window.floating and window.workspace
            and window.workspace.name == name and window.workspace.tiled_layout == "scrolling" then
            result[#result + 1] = window
        end
    end
    return result
end
local function find(address, name)
    for _, window in ipairs(windows(name)) do
        if window.address == address then return window end
    end
end
local function focus(window)
    hl.dispatch(hl.dsp.focus({ window = window }))
end
local function layout(message) hl.dispatch(hl.dsp.layout(message)) end
local function with_workspace(name, action)
    local workspace = active_workspace()
    local original = hl.get_active_window()
    local target = windows(name)[1]
    if not workspace or workspace.name ~= name then
        if target then focus(target) else return end
    end
    local ok, err = pcall(action)
    if workspace and workspace.name ~= name then
        if original and original.mapped then focus(original)
        else hl.dispatch(hl.dsp.focus({ workspace = workspace })) end
    end
    if not ok then error(err, 0) end
end
local function set_rules(name, enabled)
    if rules[name] then
        for _, rule in ipairs(rules[name]) do rule:set_enabled(false) end
        rules[name] = nil
    end
    if enabled then
        rules[name] = {
            hl.workspace_rule({ workspace = "r[" .. name .. "-" .. name .. "]", gaps_in = 0, gaps_out = 0 }),
            hl.window_rule({ name = "bogo-workspace-fullscreen-" .. name,
                match = { workspace = name, float = false }, rounding = 0, border_size = 0 }),
        }
    end
end
local function set_mode(window, mode)
    hl.dispatch(hl.dsp.window.fullscreen({ window = window, mode = mode, action = "set" }))
end
local function normal(window)
    if window.fullscreen ~= 0 then
        hl.dispatch(hl.dsp.window.fullscreen({ window = window, mode = "fullscreen", action = "unset" }))
        if window.fullscreen ~= 0 then
            hl.dispatch(hl.dsp.window.fullscreen({ window = window, mode = "maximized", action = "unset" }))
        end
    end
end
local function enforce(name)
    local state = M.states[name]
    if not state or busy then return end
    local expected = state.mode == "fullscreen" and 2 or 1
    local changed_members = false
    guarded(function()
        local original = hl.get_active_window()
        local changed_mode = false
        state.enrolled = state.enrolled or {}
        for address in pairs(state.enrolled) do
            local found
            for _, window in ipairs(hl.get_windows()) do
                if window.address == address and window.mapped then found = window; break end
            end
            if not found or found.floating or not found.workspace or found.workspace.name ~= name then
                state.enrolled[address] = nil
                changed_members = true
                if found then normal(found); changed_mode = true end
            end
        end
        for _, window in ipairs(windows(name)) do
            if not state.enrolled[window.address] then
                state.enrolled[window.address] = true
                changed_members = true
            end
            if #window.layout.column.windows > 1 then normal(window) end
            if window.fullscreen ~= expected then
                set_mode(window, state.mode)
                changed_mode = true
            end
        end
        if changed_mode and original and original.mapped then focus(original) end
    end)
    if changed_members then save() end
end
local function snapshot(name)
    local columns, ordered = {}, {}
    for _, window in ipairs(windows(name)) do
        local column = window.layout.column
        if column and not columns[column.index] then
            local saved = { width = column.width, members = {} }
            for _, member in ipairs(column.windows) do
                saved.members[#saved.members + 1] = { address = member.address, height = member.size.y }
            end
            columns[column.index] = saved
            ordered[#ordered + 1] = column.index
        end
    end
    table.sort(ordered)
    local state = { columns = {} }
    for _, index in ipairs(ordered) do state.columns[#state.columns + 1] = columns[index] end
    local selected = hl.get_active_window()
    if selected and selected.workspace and selected.workspace.name == name and not selected.floating then
        state.focus = selected.address
        state.reference = selected.address
        state.x = selected.at.x
    end
    return state
end
-- Move a native column, with a bound so stale or closing windows cannot loop.
local function move_column(window, destination)
    focus(window)
    for _ = 1, #windows(window.workspace.name) + 1 do
        local index = window.layout.column.index
        if index == destination then return end
        layout(index > destination and "swapcol l" or "swapcol r")
        if window.layout.column.index == index then return end
    end
end
local function restore(name, state)
    local selected = hl.get_active_window()
    for _, window in ipairs(windows(name)) do normal(window) end
    -- Fullscreen already separates stacks; also split stacks made while in this mode.
    for _, window in ipairs(windows(name)) do
        if #window.layout.column.windows > 1 then focus(window); layout("promote") end
    end
    local destination
    for _, column in ipairs(state.columns) do
        local members = {}
        for _, member in ipairs(column.members) do
            local window = find(member.address, name)
            if window then members[#members + 1] = { window = window, height = member.height } end
        end
        if #members > 0 then
            local anchor = members[1].window
            -- Column indices in the native API start at zero.
            destination = destination or 0
            move_column(anchor, destination)
            for index = 2, #members do
                move_column(members[index].window, anchor.layout.column.index + 1)
                focus(anchor)
                layout("consume")
            end
            focus(anchor)
            layout("colresize " .. tostring(column.width))
            local old_height, current_height = 0, 0
            for _, member in ipairs(members) do
                old_height = old_height + member.height
                current_height = current_height + member.window.size.y
            end
            for index = 1, #members - 1 do
                local member = members[index]
                hl.dispatch(hl.dsp.window.resize({ window = member.window,
                    x = 0, y = current_height * member.height / old_height - member.window.size.y, relative = true }))
            end
            destination = destination + 1
        end
    end
    local reference = state.reference and find(state.reference, name)
    if reference and state.x then
        local follow = hl.get_config("scrolling.follow_focus")
        hl.config({ scrolling = { follow_focus = 0 } })
        local ok, err = pcall(function()
            -- Out of view it is further left than its column (scroll-limiter), so the first move only brings it back.
            for _ = 1, 2 do layout("move " .. tostring(state.x - reference.at.x)) end
            layout("inhibit_scroll true")
            if selected and selected.mapped then focus(selected)
            elseif state.focus and find(state.focus, name) then focus(find(state.focus, name)) end
        end)
        layout("inhibit_scroll false")
        hl.config({ scrolling = { follow_focus = follow } })
        if not ok then error(err, 0) end
    elseif selected and selected.mapped then focus(selected) end
    if selected and selected.mapped and selected.workspace and selected.workspace.name == name
        and selected.address ~= state.focus then
        -- Navigation during fullscreen should leave the selected window visible.
        layout("fit_into_view")
    end
end
function M.disable(name)
    local workspace = active_workspace()
    name = name or (workspace and workspace.name)
    local state = name and M.states[name]
    if not state then return end
    M.states[name] = nil
    local ok, err = pcall(function()
        guarded(function()
            set_rules(name, false)
            with_workspace(name, function() restore(name, state) end)
        end)
    end)
    -- Keep the recovery snapshot if restoration failed.
    if not ok then M.states[name] = state end
    save()
    if not ok then error(err, 0) end
end
function M.toggle(mode)
    local workspace = active_workspace()
    local selected = hl.get_active_window()
    if not workspace or workspace.tiled_layout ~= "scrolling" or not workspace.id or workspace.id < 1
        or (selected and selected.floating) then
        hl.dispatch(hl.dsp.window.fullscreen({ mode = mode }))
        return
    end
    local name, state = workspace.name, M.states[workspace.name]
    if state and state.mode == mode then M.disable(name); return end
    if not state then
        guarded(function()
            for _, window in ipairs(windows(name)) do normal(window) end
        end)
        state = snapshot(name)
        M.states[name] = state
    end
    state.mode = mode
    save()
    set_rules(name, true)
    enforce(name)
end
local function queue(name)
    if not M.states[name] or pending[name] then return end
    pending[name] = hl.timer(function()
        pending[name] = nil
        enforce(name)
    end, { timeout = 1, type = "oneshot" })
end
local function changed(window)
    if busy or not window then return end
    if window.workspace then queue(window.workspace.name) end
    for name, state in pairs(M.states) do
        if state.enrolled and state.enrolled[window.address] then queue(name) end
    end
end
-- Remove closed addresses before a new window can reuse them.
hl.on("window.close", function(window)
    if not window then return end
    local modified = false
    for _, state in pairs(M.states) do
        if state.enrolled then state.enrolled[window.address] = nil end
        for _, column in ipairs(state.columns) do
            for index = #column.members, 1, -1 do
                if column.members[index].address == window.address then
                    table.remove(column.members, index)
                    modified = true
                end
            end
        end
        if state.reference == window.address then state.reference = nil end
    end
    if modified then save() end
end)
for _, event in ipairs({ "window.open", "window.fullscreen", "window.move_to_workspace", "window.update_state" }) do
    hl.on(event, changed)
end
for name in pairs(M.states) do
    set_rules(name, true)
    pending[name] = hl.timer(function() pending[name] = nil; enforce(name) end, { timeout = 1, type = "oneshot" })
end
return M
