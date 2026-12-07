-- Copyright 2026 ETF2L Contributors, davenonymous

local calls = pawn.library("calls")

-- The name of the buffer an argument writes into: `buffer` of `buffer` and
-- of `buffer[offset]`.
local function buffer_name(argument)
    if argument:kind() == "identifier" then
        return argument:text()
    end
    if argument:kind() == "array_indexed_access" then
        local array = argument:child_by_field("array")
        return array and array:kind() == "identifier" and array:text() or nil
    end
    return nil
end

local function mentions(argument, name)
    if argument:kind() == "identifier" then
        return argument:text() == name
    end
    for _, identifier in ipairs(argument:find("identifier")) do
        if identifier:text() == name then
            return true
        end
    end
    return false
end

-- Whether the format or one of its values reads the buffer, the case
-- Format exists for.
local function reads_buffer(arguments, name)
    for i = 3, #arguments do
        if mentions(arguments[i], name) then
            return true
        end
    end
    return false
end

return {
    name = "ETF2L::RequireFormatEx",
    severity = 4,
    themes = { "etf2l" },
    summary = "Format() into a buffer that none of its values read; use FormatEx()",
    description = [[
        Format() copies its values first, so that the buffer may be one of them. Where the
        buffer is none of them, FormatEx() does the same without the copy, and the plugins
        use it there.
    ]],
    on = {
        call_expression = function(node, ctx)
            local name, is_method = calls.name(node)
            if name ~= "Format" or is_method then
                return
            end
            local arguments = calls.arguments(node)
            local buffer = arguments[1] and buffer_name(arguments[1])
            if not buffer or reads_buffer(arguments, buffer) then
                return
            end
            ctx:report(node:child_by_field("function"), nil, { hint = "FormatEx(" .. buffer .. ", ...)" })
        end,
    },
}
