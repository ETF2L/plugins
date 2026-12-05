-- Copyright 2026 ETF2L Contributors, davenonymous

-- The calls that show players a message, with the position of the argument
-- that holds the message's format or text.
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
    PrintHintText = 2,
    PrintHintTextToAll = 1,
    PrintCenterText = 2,
    PrintCenterTextAll = 1,
}

-- The methods of ETF2LPanel that put text on a panel.
local message_methods = {
    SetTitle = 1,
    AddText = 1,
    AddItem = 2,
    AddItemOnKey = 3,
}

local calls = pawn.library("calls")
local functions = pawn.library("functions")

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

-- Whether a format uses a translation phrase (%t or %T).
local function is_translated(value)
    local plain = value:gsub("%%%%", "")
    return plain:match("%%[-+ 0#]*%d*%.?%d*[tT]") ~= nil
end

-- Whether a format holds words of its own, beyond format specifiers, color
-- tags such as {team}, emote codes such as :gg:, file extensions such as
-- .bsp and punctuation.
local function has_words(value)
    local rest = value:gsub("%%%%", "")
    rest = rest:gsub("%%[-+ 0#]*%d*%.?%d*%a", "")
    rest = rest:gsub("{[%w_]*}", "")
    rest = rest:gsub(":[%w_]+:", "")
    rest = rest:gsub("%.%w+", "")
    return rest:match("%a") ~= nil
end

-- The functions that write a text into a buffer: the positions of the
-- buffer and of the text.
local builders = {
    Format = { 1, 3 },
    FormatEx = { 1, 3 },
    strcopy = { 1, 3 },
    StrCat = { 1, 3 },
}

-- The text of a string literal, or of literals joined with `...`, without
-- the quotes; nil for any other node. Escapes are kept as written.
local function literal_value(node)
    local kind = node:kind()
    if kind == "string_literal" then
        return node:text():sub(2, -2)
    end
    if kind == "concatenated_string" or kind == "binary_expression" then
        local value = ""
        for _, child in ipairs(node:named_children()) do
            local part = literal_value(child)
            if part == nil then
                return nil
            end
            value = value .. part
        end
        return value
    end
    return nil
end

-- The literals an argument stands for: itself, or for a buffer the texts
-- of the builder calls that write it before the argument, in its function.
local function literal_sources(argument)
    local value = literal_value(argument)
    if value ~= nil then
        return { { node = argument, value = value } }
    end
    if argument:kind() ~= "identifier" then
        return {}
    end
    local scope = argument:ancestor(table.unpack(functions.kinds))
    if scope == nil then
        return {}
    end
    local sources = {}
    local start = argument:byte_range()
    for _, call in ipairs(scope:find("call_expression")) do
        local name, is_method = calls.name(call)
        local positions = not is_method and builders[name]
        if positions and call:byte_range() < start then
            local list = arguments_of(call)
            local buffer, text = list[positions[1]], list[positions[2]]
            local text_value = text and literal_value(text)
            if buffer and buffer:text() == argument:text() and text_value then
                sources[#sources + 1] = { node = text, value = text_value }
            end
        end
    end
    return sources
end

-- Reports the literals of a message argument that hold words but no
-- translation phrase. Returns whether any literal is translated.
local function check_literals(argument, ctx)
    local translated = false
    for _, source in ipairs(literal_sources(argument)) do
        if is_translated(source.value) then
            translated = true
        elseif has_words(source.value) then
            ctx:report(source.node, "the message is not a translation phrase", {
                hint = 'add a phrase to the plugin\'s translations and pass it as "%t" or "%T"',
            })
        end
    end
    return translated
end

-- Checks the message's format and, unless it is translated, the arguments
-- its specifiers fill in: "%s" with a buffer of words is no translation.
local function check_message(list, position, ctx)
    if check_literals(list[position], ctx) then
        return
    end
    for index = position + 1, #list do
        check_literals(list[index], ctx)
    end
end

return {
    name = "ETF2L::RequireTranslatedMessages",
    severity = 4,
    themes = { "etf2l" },
    summary = "a message to players that is not a translation phrase",
    description = [[
        Every text an ETF2L plugin shows (chat, consoles, replies, activity, hint and center
        texts, panel titles, texts and item labels) comes from a translation phrase: its format
        uses %t or %T. A format that is only format specifiers, color tags, emote codes, file
        extensions and punctuation, such as "%s" for a line of data, needs none.

        String literals are checked where they are passed, and where a Format, FormatEx,
        strcopy or StrCat call before the message in the same function built its buffer.
        Logs are not messages to players and are not checked.
    ]],
    on = {
        call_expression = function(node, ctx)
            local name, is_method = calls.name(node)
            if not name then
                return
            end
            local position
            if is_method then
                position = message_methods[name]
            else
                position = message_functions[name]
            end
            if not position then
                return
            end
            local list = arguments_of(node)
            if list[position] then
                check_message(list, position, ctx)
            end
        end,
    },
}
