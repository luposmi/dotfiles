local renderer = {
    'MeanderingProgrammer/render-markdown.nvim',
    dependencies = { 'nvim-treesitter/nvim-treesitter', 'echasnovski/mini.nvim' }, -- if you use the mini.nvim suite
    ---@module 'render-markdown'
    ---@type render.md.UserConfig
    opts = {
        latex = { enabled = false },
        win_options = { conceallevel = { rendered = 2 } },

        quote = {
            highlight = 'RenderMarkdownBullet'
        },
        checkbox = {
            enabled = true,
            position = 'inline',
            unchecked = {
                icon = '󰄱 ',
                highlight = 'RenderMarkdownUnchecked',
                scope_highlight = nil,
            },
            checked = {
                icon = '󰱒 ',
                highlight = 'RenderMarkdownChecked',
                scope_highlight = nil,
            },
            custom = {
                todo = { raw = '[-]', rendered = '', highlight = 'RenderMarkdownTodo', scope_highlight = nil },
                rightarrow = { raw = '[>]', rendered = '󰧛', highlight = 'RenderMarkdownRightArrow', scope_highlight = nil },
                tilde = { raw = '[~]', rendered = '󰰱', highlight = 'RenderMarkdownTilde', scope_highlight = nil },
                important = { raw = '[!]', rendered = '', highlight = 'RenderMarkdownImportant', scope_highlight = nil },
            },
        },
        callout = {
            note = { raw = '[!NOTE]', rendered = '󰋽 Note ', highlight = 'RenderMarkdownInfo' },
            tip = { raw = '[!TIP]', rendered = '󰌶 Tip ', highlight = 'RenderMarkdownSuccess' },
            definition = { raw = '[!DEF]', rendered = '󰌶 Definition', highlight = 'RenderMarkdownInfo' },
            important = { raw = '[!IMPORTANT]', rendered = '󰅾 Important ', highlight = 'RenderMarkdownHint' },
            warning = { raw = '[!WARNING]', rendered = '󰀪 Warning ', highlight = 'RenderMarkdownWarn' },
            caution = { raw = '[!CAUTION]', rendered = '󰳦 Caution ', highlight = 'RenderMarkdownError' },
            -- Obsidian: https://help.obsidian.md/Editing+and+formatting/Callouts
            abstract = { raw = '[!ABSTRACT]', rendered = '󰨸 Abstract ', highlight = 'RenderMarkdownInfo' },
            summary = { raw = '[!SUMMARY]', rendered = '󰨸 Summary ', highlight = 'RenderMarkdownInfo' },
            tldr = { raw = '[!TLDR]', rendered = '󰨸 Tldr ', highlight = 'RenderMarkdownInfo' },
            info = { raw = '[!INFO]', rendered = '󰋽 Info ', highlight = 'RenderMarkdownInfo' },
            todo = { raw = '[!TODO]', rendered = '󰗡 Todo ', highlight = 'RenderMarkdownInfo' },
            hint = { raw = '[!HINT]', rendered = '󰌶 Hint ', highlight = 'RenderMarkdownSuccess' },
            success = { raw = '[!SUCCESS]', rendered = '󰄬 Success ', highlight = 'RenderMarkdownSuccess' },
            check = { raw = '[!CHECK]', rendered = '󰄬 Check ', highlight = 'RenderMarkdownSuccess' },
            done = { raw = '[!DONE]', rendered = '󰄬 Done ', highlight = 'RenderMarkdownSuccess' },
            question = { raw = '[!QUESTION]', rendered = '󰘥 Question ', highlight = 'RenderMarkdownWarn' },
            help = { raw = '[!HELP]', rendered = '󰘥 Help ', highlight = 'RenderMarkdownWarn' },
            faq = { raw = '[!FAQ]', rendered = '󰘥 Faq ', highlight = 'RenderMarkdownWarn' },
            attention = { raw = '[!ATTENTION]', rendered = '󰀪 Attention ', highlight = 'RenderMarkdownWarn' },
            failure = { raw = '[!FAILURE]', rendered = '󰅖 Failure ', highlight = 'RenderMarkdownError' },
            fail = { raw = '[!FAIL]', rendered = '󰅖 Fail ', highlight = 'RenderMarkdownError' },
            missing = { raw = '[!MISSING]', rendered = '󰅖 Missing ', highlight = 'RenderMarkdownError' },
            danger = { raw = '[!DANGER]', rendered = '󱐌 Danger ', highlight = 'RenderMarkdownError' },
            error = { raw = '[!ERROR]', rendered = '󱐌 Error ', highlight = 'RenderMarkdownError' },
            bug = { raw = '[!BUG]', rendered = '󰨰 Bug ', highlight = 'RenderMarkdownError' },
            example = { raw = '[!EXAMPLE]', rendered = '󰉹 Example ', highlight = 'RenderMarkdownHint' },
            quote = { raw = '[!QUOTE]', rendered = '󱆨 Quote ', highlight = 'RenderMarkdownQuote' },
            cite = { raw = '[!CITE]', rendered = '󱆨 Cite ', highlight = 'RenderMarkdownQuote' },
        },

    }
}
local function addSource(source)
    vim.ui.input({ prompt = "Enter File Name" }, function(input)
        if #input == 0 then
            return
        end
        local client = require("obsidian").get_client()
        -- vim.cmd(string.format("ObsidianNewFromTemplate 1-source_material/%s/%s source.md",source,input))
        local note = client:create_note({
            title = input,
            id = input,
            tags = { source },
            -- TODO: How can i set the id independent of the files name?
            --id = string.format("source-%s-%s",source,input),
            dir = string.format("1-source_material/%s", source),
            no_write = true,
        })
        client:open_note(note, { sync = true })
        client:write_note_to_buffer(note, { template = "source.md" })
    end)
end

local function insert_screenshot_link()
    vim.fn.system("screenshot_area")

    -- Define the screenshot directory
    local screenshot_dir = vim.fn.expand("~/Pictures/Screenshots/")

    -- Get the most recently created screenshot file
    local last_screenshot = vim.fn.systemlist(string.format("ls -t %s | head -n 1", screenshot_dir))[1]
    if not last_screenshot or last_screenshot == "" then
        print("No screenshot found!")
        return
    end

    -- Get the full path of the screenshot
    local screenshot_path = screenshot_dir .. last_screenshot

    -- :p for full path, :h for directory
    local buffer_path = vim.fn.expand("%:p:h")
    --local target_path = buffer_path .. "/assets/" .. last_screenshot
    local assets_dir = buffer_path .. "/assets/"
    vim.fn.mkdir(assets_dir, "p")
    local target_path = assets_dir .. last_screenshot

    -- Copy the screenshot to the current buffer's directory
    print("test")
    local result = vim.fn.system(string.format("cp -p %s %s", vim.fn.shellescape(screenshot_path),
        vim.fn.shellescape(target_path)))
    if vim.v.shell_error ~= 0 then
        print("Error copying screenshot: " .. result)
        return
    end

    -- Replace the line under the cursor with the Markdown image link
    local image_link = string.format("![](assets/%s)", last_screenshot)
    vim.api.nvim_set_current_line(image_link)
end

local function relative_path(from_dir, target_path)
    local from_parts = vim.split(vim.fs.normalize(from_dir), "/", { trimempty = true })
    local target_parts = vim.split(vim.fs.normalize(target_path), "/", { trimempty = true })

    local i = 1
    while i <= #from_parts and i <= #target_parts and from_parts[i] == target_parts[i] do
        i = i + 1
    end

    local result = {}
    for _ = i, #from_parts do
        table.insert(result, "..")
    end
    for j = i, #target_parts do
        table.insert(result, target_parts[j])
    end

    return table.concat(result, "/")
end

local function insert_file_link()
    local builtin = require("telescope.builtin")
    local actions = require("telescope.actions")
    local action_state = require("telescope.actions.state")
    local from_entry = require("telescope.from_entry")

    local win = vim.api.nvim_get_current_win()
    local cwd = vim.fn.getcwd()
    local buf_dir = vim.fn.expand("%:p:h")

    builtin.find_files({
        prompt_title = "Insert Markdown Link",
        attach_mappings = function(prompt_bufnr)
            actions.select_default:replace(function()
                local selection = action_state.get_selected_entry()
                actions.close(prompt_bufnr)
                if not selection then
                    return
                end

                local entry_path = from_entry.path(selection, false, false)
                if not entry_path or entry_path == "" then
                    return
                end

                local full_path = vim.fn.fnamemodify(entry_path, ":p")
                local link_path = vim.fs.relpath(cwd, full_path)
                if not link_path then
                    link_path = relative_path(buf_dir, full_path)
                end

                if link_path:find("%s") then
                    link_path = "<" .. link_path .. ">"
                end

                local label = vim.fn.fnamemodify(full_path, ":t:r")

                local link = string.format("[%s](%s)", label, link_path)
                if vim.api.nvim_win_is_valid(win) then
                    vim.api.nvim_set_current_win(win)
                end
                vim.api.nvim_put({ link }, "c", true, true)
            end)
            return true
        end,
    })
end

vim.api.nvim_create_autocmd("FileType", {
    group = vim.api.nvim_create_augroup("MarkdownTelescopeLinks", { clear = true }),
    pattern = "markdown",
    callback = function(args)
        vim.keymap.set("n", "<leader>ol", insert_file_link, {
            buffer = args.buf,
            desc = "insert markdown file link",
        })
    end,
})

local obsidian = {
    "epwalsh/obsidian.nvim",
    version = "*", -- recommended, use latest release instead of latest commit
    lazy = true,
    event = {
       "BufReadPre " .. vim.fn.expand "~" .. "/Documents/**/*.md",
       "BufNewFile " .. vim.fn.expand "~" .. "/Documents/**/*.md",
    },
    dependencies = {
        "nvim-lua/plenary.nvim",
        "nvim-telescope/telescope.nvim",
        "nvim-treesitter/nvim-treesitter",
        "hrsh7th/nvim-cmp"
    },
    keys = {
        { "<leader>ot",  "<cmd>ObsidianTags<CR>",                 desc = "obsidian tags" },
        { "<leader>oc",  "<cmd>ObsidianTOC<CR>",                  desc = "obsidian table of content" },
        { "<leader>ob",  "<cmd>ObsidianBacklinks<CR>",            desc = "obsidian backlinks" },
        { "<leader>ob",  "<cmd>ObsidianBacklinks<CR>",            desc = "obsidian backlinks" },
        { "<leader>ot",  "<cmd>ObsidianToday<CR>",                desc = "obsidian today" },
        { "<leader>osy", function() addSource("youtube") end,     desc = "new youtube source" },
        { "<leader>osw", function() addSource("website") end,     desc = "new youtube source" },
        { "<leader>oa",  function() insert_screenshot_link() end, desc = "new youtube source" },
    },

    config = function()
        require("obsidian").setup({
            workspaces = {
                {
                    name = "personal",
                    path = "~/Documents",
                },
            },
            ui = { enable = false },
            follow_url_func = function(url)
                vim.fn.jobstart({ "xdg-open", url })
            end,
            daily_notes = {
                folder = "5_dailies",
                date_format = "%Y-%m-%d",
                -- alias_format
                default_tags = { "daily-note" },
                template = "daily.md"
            },
            templates = {
                folder = "9-templates",
                substitutions = {}
            },
        })
    end
}
local preview = {
    "jannis-baum/vivify.vim",
    config = function()
        vim.keymap.set("n", "<leader>op", "<cmd>Vivify<CR>", { desc = "open markdown preview" })
    end

}
return { { 'jbyuki/nabla.nvim' }, renderer, obsidian, preview }
