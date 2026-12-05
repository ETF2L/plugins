-- Copyright 2026 ETF2L Contributors, davenonymous

-- The calls that print or log a message, with the position of the argument
-- that holds the message's format.
local message_functions = {
    ETF2L_PrintToChat = 2,
    ETF2L_PrintToChatEx = 3,
    ETF2L_PrintToChatAll = 1,
    ETF2L_PrintToChatAllEx = 2,
    ETF2L_PrintToTeam = 2,
    ETF2L_PrintToTeamEx = 3,
    ETF2L_PrintToAdmins = 2,
    ETF2L_PrintToAdminsEx = 3,
    ETF2L_ShowActivity = 2,
    ETF2L_PrintToServer = 1,
    ETF2L_PrintToConsole = 2,
    ETF2L_Reply = 2,
    ETF2L_ReplyEx = 3,
    ETF2L_LogDebug = 1,
    ETF2L_LogInfo = 1,
    ETF2L_LogWarning = 1,
    ETF2L_LogError = 1,
}

-- The functions that format a text into a buffer, with the position of the
-- format.
local builders = {
    Format = 3,
    FormatEx = 3,
}

local calls = pawn.library("calls")

-- The argument nodes of a call, comments left out.
local function arguments_of(call)
    local list = {}
    local arguments = call:child_by_field("arguments")
    if arguments == nil then
        return list
    end
    for _, child in ipairs(arguments:named_children()) do
        if child:kind() ~= "comment" then
            list[#list + 1] = child
        end
    end
    return list
end

-- The string literals of an argument: itself, or the literals joined with
-- `...` or a `?:` of literals.
local function literals_of(node, found)
    found = found or {}
    local kind = node:kind()
    if kind == "string_literal" then
        found[#found + 1] = node
        return found
    end
    if kind == "concatenated_string" or kind == "binary_expression" or kind == "ternary_expression"
        or kind == "parenthesized_expression" then
        for _, child in ipairs(node:named_children()) do
            literals_of(child, found)
        end
    end
    return found
end

-- Whether a format formats a player's name with %N.
local function has_name(value)
    local plain = value:gsub("%%%%", "")
    return plain:match("%%[-+ 0#]*%d*%.?%d*N") ~= nil
end

-- Whether a format holds a color code such as {team} or an emote code such
-- as :check:, which makes it part of a message.
local function has_codes(value)
    return value:match("{[#%w_]+}") ~= nil or value:match(":[%a_]+:") ~= nil
end

local function report(ctx, node)
    ctx:report(node, "the player's name is formatted with %N, so its codes and emotes are expanded", {
        hint = "format ETF2L_GetEscapedName(client, ...) with %s",
    })
end

return {
    name = "ETF2L::ProhibitPlayerNamesInMessages",
    severity = 4,
    themes = { "etf2l" },
    summary = "a player's name formatted into a message with %N",
    description = [[
        The ETF2L message and log stocks expand color codes and emotes in the whole formatted
        message, so a player named "{admin}ADMIN" would get the admin color in every message
        that formats the name with %N. A name goes in as the escaped text of
        ETF2L_GetEscapedName with %s, which keeps its codes as text.

        Reported is %N in the format of an ETF2L message or log stock, and in the format of a
        Format or FormatEx that holds a color code or emote code and so builds a part of a
        message. Phrases cannot be checked here: they take the escaped name as {1:s}, not
        {1:N}.
    ]],
    on = {
        call_expression = function(node, ctx)
            local name, is_method = calls.name(node)
            if not name or is_method then
                return
            end
            local list = arguments_of(node)
            local position = message_functions[name]
            if position and list[position] then
                for _, literal in ipairs(literals_of(list[position])) do
                    if has_name(literal:text()) then
                        report(ctx, literal)
                    end
                end
                return
            end
            position = builders[name]
            if position and list[position] then
                for _, literal in ipairs(literals_of(list[position])) do
                    local value = literal:text()
                    if has_name(value) and has_codes(value) then
                        report(ctx, literal)
                    end
                end
            end
        end,
    },
}
