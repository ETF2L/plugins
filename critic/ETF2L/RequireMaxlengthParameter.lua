-- Copyright 2026 ETF2L Contributors, davenonymous

-- The other spellings of a buffer's size in the plugins and in SourceMod.
local other_spellings = pawn.set({ "maxlen", "maxLen", "maxLength", "maxsize", "maxSize" })

return {
    name = "ETF2L::RequireMaxlengthParameter",
    severity = 4,
    themes = { "etf2l" },
    summary = "a buffer's size parameter not named maxlength",
    description = [[
        A function that writes into a buffer takes `char[] buffer, int maxlength`. A second
        buffer's size is named after it, such as `errorLength` for `error`.
    ]],
    on = {
        parameter_declaration = function(node, ctx)
            local name = node:child_by_field("name")
            if name and other_spellings[name:text()] then
                ctx:report(name, ("the buffer's size is named `%s`, not maxlength"):format(name:text()), {
                    hint = "int maxlength",
                })
            end
        end,
    },
}
