-- Copyright 2026 ETF2L Contributors, davenonymous

-- The helpers plugins wrote for themselves before etf2l.inc or common/ had
-- them, as "Name=Replacement".
local default_helpers = {
    -- etf2l.inc
    "IsNativeAvailable=ETF2L_IsPluginNativeAvailable",
    "IsNativeThere=ETF2L_IsPluginNativeAvailable",
    "Asker_OfCommand=ETF2L_AskerOfCommand",
    "AskerClient=ETF2L_GetAskerClient",
    "IsAskerGone=ETF2L_IsAskerGone",
    -- etf2l-common/clientinfo.inc
    "CountHumans=ClientInfo_CountHumans",
    "HasRealPlayers=ClientInfo_HasHumans",
    "HumanClients=ClientInfo_ListHumans",
    "IsSdrAddress=ClientInfo_IsSdrAddress",
    "IsSdrClient=ClientInfo_IsSdr",
    "Clients_IsSdrIp=ClientInfo_IsSdrAddress",
    "Clients_IsSdrAddress=ClientInfo_IsSdr",
    "Clients_GetSteamId64=ClientInfo_GetSteamId64",
    "Clients_FindBySteamId64=ClientInfo_FindBySteamId64",
    -- etf2l-common/cvarlock.inc
    "Lock_Guard=CvarLock_Guard",
    "Lock_Engage=CvarLock_Engage",
    -- etf2l-common/detours.inc
    "Detour_Enable=Detours_Require",
    -- etf2l-common/directories.inc
    "CreateDirectories=Directories_Create",
    "MapFiles_EnsureDirectory=Directories_Create",
    -- etf2l-common/duration.inc
    "FormatDuration=Duration_Format",
    "FormatClock=Duration_Format",
    -- etf2l-common/game.inc
    "AreTeamsSwitched=Game_AreTeamsSwitched",
    "Match_AreTeamsSwitched=Game_AreTeamsSwitched",
    "Match_OpponentOf=Game_OpponentOf",
    "Match_IsTeam=Game_IsPlayingTeam",
    "FindObjectiveResource=Game_FindObjectiveResource",
    -- etf2l-common/math.inc
    "Min=Math_Min",
    "Max=Math_Max",
    "AbsoluteValue=Math_Abs",
    -- etf2l-common/secrets.inc
    "IsSecret=Secrets_IsSecretCvar",
    "Settings_IsSecret=Secrets_IsSecretCvar",
    -- etf2l-common/serverinfo.inc
    "CanHash=ServerInfo_CanHash",
    "Hashes_CanHash=ServerInfo_CanHash",
    -- etf2l-common/strings.inc
    "StrEndsWith=Strings_EndsWith",
    "LowercaseAscii=Strings_ToLowerAscii",
    "Names_LowerCase=Strings_ToLowerAscii",
    "Settings_LowerCase=Strings_ToLowerAscii",
    "Commands_LowerCase=Strings_ToLowerAscii",
    "TrimLineBreak=Strings_TrimLineBreaks",
    "IsUtf8Continuation=Strings_IsUtf8Continuation",
    "ShortenInMiddle=Strings_ShortenInMiddle",
    "Labels_CutToCharacters=Strings_CutToCharacters",
    "NormalizeDirectory=Strings_NormalizeDirectory",
    "PercentEncode=Strings_AppendUrlEncoded",
    "Util_AppendUrlEncoded=Strings_AppendUrlEncoded",
    -- etf2l-common/tempfiles.inc
    "MapFiles_RemoveTempFilesIn=TempFiles_RemoveIn",
    "MapFiles_FormatTempMark=TempFiles_FormatMark",
}

local parsed_options, replacements
local function read_replacements(options)
    if parsed_options == options then
        return replacements
    end
    parsed_options = options
    replacements = {}
    for _, entry in ipairs(options.helpers) do
        local name, replacement = entry:match("^%s*([%w_]+)%s*=%s*([%w_]+)%s*$")
        if not name then
            error(("option `helpers`: `%s` is not of the form Name=Replacement"):format(entry))
        end
        replacements[name] = replacement
    end
    return replacements
end

return {
    name = "ETF2L::ProhibitRewrittenSharedHelpers",
    severity = 4,
    themes = { "etf2l" },
    summary = "a plugin's own copy of a helper etf2l.inc or common/ has",
    description = [[
        A helper that etf2l.inc or an include of common/ already has is not written again in
        a plugin: the copies drift apart. A function of one of the names in the option
        `helpers` is reported, with the shared helper that replaces it.
    ]],
    options = {
        helpers = {
            default = default_helpers,
            description = "The known copies, as Name=Replacement.",
        },
    },
    on = {
        function_definition = function(node, ctx)
            local name = node:child_by_field("name")
            local replacement = name and read_replacements(ctx.options)[name:text()]
            if replacement then
                ctx:report(name, ("`%s` copies a shared helper; use %s"):format(name:text(), replacement))
            end
        end,
    },
}
