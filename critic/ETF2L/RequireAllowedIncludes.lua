-- Copyright 2026 ETF2L Contributors, davenonymous

-- The includes, and so the extensions and plugins, an ETF2L plugin may
-- depend on, kept by hand. An entry ending in "/" allows every include
-- below that directory. Includes in quotes are files of the plugin itself.
local default_allowed = {
    -- SourceMod and its bundled extensions
    "sourcemod",
    "sdktools",
    "adminmenu",
    "clientprefs",
    "regex",
    "dhooks",
    "sdkhooks",
    "tf2",
    "tf2_stocks",
    -- third-party extensions
    "SteamWorks",
    "smjansson",
    "smjansson-ng",
    "sourcetvmanager",
    -- our extensions
    "getopt",
    "git",
    "smarchive",
    "demo-add-data",
    "demo-add-stocks",
    "stvcameras",
    "tf2director",
    "smcrypto",
    -- our plugins
    "etf2l",
    "etf2l/",
    "etf2l-api",
    "etf2l-api/",
    "etf2l-branding/",
    "etf2l-common/",
    "etf2l-configs",
    "etf2l-configs/",
    "etf2l-connect",
    "etf2l-connect/",
    "etf2l-demo-additions-client-cvars/",
    "etf2l-demo-additions-hitscan/",
    "etf2l-demo-additions-inputs/",
    "etf2l-demo-additions-networking/",
    "etf2l-demo-additions-server-info/",
    "etf2l-director/",
    "etf2l-division/",
    "etf2l-feedback/",
    "etf2l-maps/",
    "etf2l-pause/",
    "etf2l-preflight/",
    "etf2l-sourcetv",
    "etf2l-sourcetv/",
    "etf2l-team",
    "etf2l-team/",
    "etf2l-tournament-state",
    "etf2l-tournament-state/",
    -- sm-runner's test API, for the tests
    "smrunner",
    "smrunner-steamworks",
}

local parsed_options, exact, prefixes
local function read_options(options)
    if parsed_options == options then
        return exact, prefixes
    end
    parsed_options = options
    exact, prefixes = {}, {}
    for _, entry in ipairs(options.allowed) do
        if pawn.ends_with(entry, "/") then
            prefixes[#prefixes + 1] = entry
        else
            exact[entry] = true
        end
    end
    return exact, prefixes
end

local function is_allowed(name, options)
    local allowed, directories = read_options(options)
    if allowed[name] then
        return true
    end
    for _, directory in ipairs(directories) do
        if pawn.starts_with(name, directory) then
            return true
        end
    end
    return false
end

return {
    name = "ETF2L::RequireAllowedIncludes",
    severity = 4,
    themes = { "etf2l" },
    summary = "an include that is not on the ETF2L whitelist",
    description = [[
        ETF2L plugins depend only on the extensions and plugins of a hand-written whitelist,
        the option `allowed`: include names without `.inc`, an entry ending in `/` allowing
        every include below that directory. A new dependency is a decision: add it to the
        list in the policy file, not with an annotation. Includes in quotes are the plugin's
        own files and always allowed.
    ]],
    options = {
        allowed = { default = default_allowed, description = "The allowed includes; `dir/` allows a directory." },
    },
    check = function(file, ctx)
        for _, directive in ipairs(file:directives()) do
            local name = directive.text:match("^#%s*include%s*<%s*(.-)%s*>")
                or directive.text:match("^#%s*tryinclude%s*<%s*(.-)%s*>")
            if name then
                name = name:gsub("%.inc$", "")
                if not is_allowed(name, ctx.options) then
                    ctx:report(directive, ("<%s> is not on the ETF2L include whitelist"):format(name), {
                        hint = "add it to `allowed` of critic/ETF2L/RequireAllowedIncludes.lua if the dependency is wanted",
                    })
                end
            end
        end
    end,
}
