-- Copyright 2026 ETF2L Contributors, davenonymous

-- Every ETF2L plugin runs without the etf2l plugin: <etf2l> is included
-- while REQUIRE_PLUGIN is undefined, so the plugin is an optional dependency.
-- The directives are read in file order, as the preprocessor sees them;
-- REQUIRE_PLUGIN starts out defined, as SourceMod's core.inc defines it.

local function is_etf2l_include(argument)
    local name = argument:match("^<%s*(.-)%s*>$") or argument:match('^"%s*(.-)%s*"$')
    if not name then
        return false
    end
    name = name:gsub("%.inc$", "")
    return name == "etf2l"
end

local function registers_etf2l_library(file)
    for captures in file:query([[
        (call_expression
            function: (identifier) @function (#eq? @function "RegPluginLibrary")
            arguments: (call_arguments (string_literal) @library (#eq? @library "\"etf2l\""))) @call
    ]]) do
        return true
    end
    return false
end

return {
    name = "ETF2L::RequireOptionalEtf2lPlugin",
    severity = 5,
    themes = { "etf2l" },
    summary = "<etf2l> is included while REQUIRE_PLUGIN is defined, so the plugin requires the etf2l plugin",
    description = [[
        No ETF2L plugin may require the etf2l plugin; it always is an optional dependency.
        Include <etf2l> between `#undef REQUIRE_PLUGIN` and `#define REQUIRE_PLUGIN`
        and call the plugin's natives only while LibraryExists("etf2l"). The stocks of its
        include (messages, logs, panels) work without the plugin.

        The etf2l plugin itself, the file that calls RegPluginLibrary("etf2l"), is not checked.
    ]],
    check = function(file, ctx)
        if registers_etf2l_library(file) then
            return
        end
        local required = true
        for _, directive in ipairs(file:directives()) do
            local keyword, rest = directive.text:match("^#%s*(%a+)%s*(.-)%s*$")
            if keyword == "undef" and rest == "REQUIRE_PLUGIN" then
                required = false
            elseif keyword == "define" and rest:match("^REQUIRE_PLUGIN%f[%W]") then
                required = true
            elseif keyword == "include" and required and is_etf2l_include(rest) then
                ctx:report(directive, nil, {
                    hint = "#undef REQUIRE_PLUGIN / #include <etf2l> / #define REQUIRE_PLUGIN",
                })
            end
        end
    end,
}
