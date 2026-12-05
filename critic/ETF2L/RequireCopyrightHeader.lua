-- Copyright 2026 ETF2L Contributors, davenonymous

-- Every file of ours starts with the ETF2L copyright header, a doc comment
-- whose first line names the year and the holder. The holder starts with
-- "ETF2L Contributors"; whatever follows it is free:
--
--     /**
--      * Copyright 2026 ETF2L Contributors, davenonymous
--      *
--      * What the file is.
--      */

local function first_token(file)
    for _, token in ipairs(file:tokens()) do
        return token
    end
    return nil
end

local function header_problem(token, prefix)
    if token == nil or token.kind ~= "block_comment" or not pawn.starts_with(token.text, "/**") then
        return "the file does not start with the ETF2L copyright header"
    end
    local lines = pawn.split(token.text, "\n")
    local copyright = (lines[2] or ""):gsub("\r$", "")
    local years, named = copyright:match("^ %* Copyright (%d%d%d%d[%-%d]*) (.-)%s*$")
    if not years or not (years:match("^%d%d%d%d$") or years:match("^%d%d%d%d%-%d%d%d%d$")) then
        return "the header's second line is not ` * Copyright <year> " .. prefix .. "...`"
    end
    if not pawn.starts_with(named, prefix) then
        return ("the copyright holder `%s` does not start with `%s`"):format(named, prefix)
    end
    return nil
end

return {
    name = "ETF2L::RequireCopyrightHeader",
    severity = 4,
    themes = { "etf2l" },
    summary = "the file does not start with the ETF2L copyright header",
    description = [[
        Every plugin and include file of ours starts with a doc comment whose second line is
        ` * Copyright <year> ETF2L Contributors...` (a year or a range such as 2025-2026, and
        a holder that starts with "ETF2L Contributors", followed by anything such as
        `, <name>`), followed by what the file is, as in sm-archive and sm-getopt.
    ]],
    options = {
        holder_prefix = {
            default = "ETF2L Contributors",
            description = "What the copyright holder after the year starts with.",
        },
    },
    check = function(file, ctx)
        local prefix = ctx.options.holder_prefix
        local token = first_token(file)
        local problem = header_problem(token, prefix)
        if problem == nil then
            return
        end
        local target = token or { line = 1 }
        ctx:report(target.kind == "block_comment" and target or { line = 1 }, problem, {
            hint = ("/**\\n * Copyright 2026 %s\\n *\\n * ...\\n */"):format(prefix),
        })
    end,
}
