-- Display config: main PC
hl.monitor({
    output = "DP-3",
    mode = "2560x1440@180",
    position = "0x0",
    scale = 1,
})

hl.monitor({
    output = "DP-2",
    mode = "1920x1080@60",
    position = "2560x0",
    scale = 1,
    transform = 0,
})

-- Workspaces 1-5 on DP-3
for i = 1, 5 do
    hl.workspace_rule({
        workspace = tostring(i),
        persistent = true,
        monitor = "DP-3",
    })
end

-- Workspaces 6-10 on DP-2
for i = 6, 10 do
    hl.workspace_rule({
        workspace = tostring(i),
        persistent = true,
        monitor = "DP-2",
    })
end
