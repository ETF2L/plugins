-- Copyright 2026 ETF2L Contributors, davenonymous

-- The ways to create a SourceMod menu, panel or vote of one's own.
local creators = {
    Menu = true,
    Panel = true,
    TopMenu = true,
    CreateMenu = true,
    CreateMenuEx = true,
    CreatePanel = true,
    CreatePanelFromMenu = true,
    CreateTopMenu = true,
    VoteMenu = true,
    VoteMenuToAll = true,
}

local calls = pawn.library("calls")

return {
    name = "ETF2L::ProhibitNativeMenus",
    severity = 4,
    themes = { "etf2l" },
    summary = "a SourceMod menu or panel instead of an ETF2L panel",
    description = [[
        Players see only ETF2L panels (ETF2LPanel of etf2l/panel.inc): key 0 is always Back
        or Exit, the navigation labels are translated, and the panels of all ETF2L plugins
        stack and close the same way. Creating a Menu, Panel, TopMenu or menu vote is reported.

        Adding a category or items to SourceMod's own admin menu (GetAdminTopMenu) is not
        reported. ETF2LPanel itself draws through a Panel and carries a `no critic` annotation.
    ]],
    on = {
        call_expression = function(node, ctx)
            local name, is_method = calls.name(node)
            if name and not is_method and creators[name] then
                ctx:report(node, ("`%s()` creates a SourceMod menu; use an ETF2LPanel"):format(name), {
                    hint = 'ETF2LPanel panel = new ETF2LPanel("id", OnSelect);',
                })
            end
        end,
        new_expression = function(node, ctx)
            local name = calls.name(node)
            if name and creators[name] then
                ctx:report(node, ("`new %s` creates a SourceMod menu; use an ETF2LPanel"):format(name), {
                    hint = 'ETF2LPanel panel = new ETF2LPanel("id", OnSelect);',
                })
            end
        end,
    },
}
