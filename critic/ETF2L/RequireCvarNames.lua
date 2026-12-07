-- Copyright 2026 ETF2L Contributors, davenonymous

local function is_convar(declaration)
    local type_node = declaration:child_by_field("type")
    return type_node ~= nil and type_node:text() == "ConVar"
end

local function expected_name(name)
    local scope, rest = name:match("^([gs])_(.*)$")
    rest = (rest or name):gsub("^[Cc][Vv][Aa][Rr]_?", ""):gsub("^cv_?", ""):gsub("^%l", string.upper)
    return ("%s_Cvar%s"):format(scope or "g", rest)
end

return {
    name = "ETF2L::RequireCvarNames",
    severity = 4,
    themes = { "etf2l" },
    summary = "a ConVar global not named g_Cvar... or s_Cvar...",
    description = [[
        A global ConVar is named g_Cvar<Name>, or s_Cvar<Name> when it is static, so every
        plugin's cvars read the same: not g_cvUrl, not s_Tournament.
    ]],
    on = {
        global_variable_declaration = function(node, ctx)
            if not is_convar(node) then
                return
            end
            for _, variable in ipairs(node:find("variable_declaration")) do
                local name_node = variable:child_by_field("name")
                local name = name_node and name_node:text()
                if name and not name:match("^[gs]_Cvar%u") then
                    ctx:report(name_node, ("the ConVar `%s` is not named g_Cvar... or s_Cvar..."):format(name), {
                        hint = expected_name(name),
                    })
                end
            end
        end,
    },
}
