-- Copyright 2026 ETF2L Contributors, davenonymous

-- The files other plugins include, as Lua patterns matched against "/"
-- followed by the file's path: the stocks of common/, the plugins' public
-- includes directly in scripting/include/, and the parts of etf2l.inc.
local default_shared = {
    "/common/scripting/include/",
    "/scripting/include/[^/]+%.inc$",
    "/etf2l/scripting/include/etf2l/",
}

local function is_shared(path, patterns)
    local anchored = "/" .. path:gsub("\\", "/"):gsub("^%./", "")
    for _, pattern in ipairs(patterns) do
        if anchored:find(pattern) then
            return true
        end
    end
    return false
end

local function is_stock(definition)
    local visibility = definition:child_by_field("visibility")
    return visibility ~= nil and visibility:text():find("%f[%w_]stock%f[^%w_]") ~= nil
end

return {
    name = "ETF2L::ProhibitStockOutsideSharedIncludes",
    severity = 4,
    themes = { "etf2l" },
    summary = "a `stock` function in a plugin's own file",
    description = [[
        `stock` belongs only in the includes other plugins use: common/, a plugin's public
        include directly in scripting/include/ and the parts of etf2l.inc. In a plugin's own
        files a function is `static` when only its file calls it, and plain otherwise. `stock`
        there would hide a function nobody calls, because the compiler drops it silently.
    ]],
    options = {
        shared = {
            default = default_shared,
            description = 'Lua patterns of the shared includes, matched against "/" and the file\'s path.',
        },
    },
    on = {
        function_definition = function(node, ctx)
            if not is_stock(node) or is_shared(ctx.file.path, ctx.options.shared) then
                return
            end
            local name = node:child_by_field("name")
            ctx:report(node:child_by_field("visibility"),
                ("`%s` is a stock in a plugin's own file"):format(name and name:text() or "the function"), {
                    hint = "make it `static` when only this file calls it, plain otherwise",
                })
        end,
    },
}
