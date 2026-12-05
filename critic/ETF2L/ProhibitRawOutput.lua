-- Copyright 2026 ETF2L Contributors, davenonymous

-- SourceMod's printing and logging functions, and those of morecolors, with
-- the stocks of etf2l.inc that replace them: those add the ETF2L prefix,
-- colors and emotes, and write the shared ETF2L log.
local replacements = {
    PrintToChat = "ETF2L_PrintToChat",
    PrintToChatAll = "ETF2L_PrintToChatAll",
    PrintToConsole = "ETF2L_PrintToConsole",
    PrintToServer = "ETF2L_PrintToServer",
    ReplyToCommand = "ETF2L_Reply",
    ShowActivity = "ETF2L_ShowActivity",
    ShowActivity2 = "ETF2L_ShowActivity",
    ShowActivityEx = "ETF2L_ShowActivity",
    LogMessage = "ETF2L_LogInfo",
    LogError = "ETF2L_LogError",
    LogToFile = "ETF2L_LogInfo",
    LogToFileEx = "ETF2L_LogInfo",
    CPrintToChat = "ETF2L_PrintToChat",
    CPrintToChatEx = "ETF2L_PrintToChatEx",
    CPrintToChatAll = "ETF2L_PrintToChatAll",
    CPrintToChatAllEx = "ETF2L_PrintToChatAllEx",
    CReplyToCommand = "ETF2L_Reply",
    CShowActivity = "ETF2L_ShowActivity",
    CShowActivity2 = "ETF2L_ShowActivity",
    CShowActivityEx = "ETF2L_ShowActivity",
    MC_PrintToChat = "ETF2L_PrintToChat",
    MC_PrintToChatEx = "ETF2L_PrintToChatEx",
    MC_PrintToChatAll = "ETF2L_PrintToChatAll",
    MC_PrintToChatAllEx = "ETF2L_PrintToChatAllEx",
    MC_ReplyToCommand = "ETF2L_Reply",
}

local calls = pawn.library("calls")

return {
    name = "ETF2L::ProhibitRawOutput",
    severity = 4,
    themes = { "etf2l" },
    summary = "a message or log line that bypasses the ETF2L chat and log stocks",
    description = [[
        Messages and logs go through the stocks of etf2l.inc (etf2l/chat.inc, etf2l/log.inc):
        they add the ETF2L prefix, color roles and emotes, follow the log level of the etf2l
        plugin and write the shared logs/etf2l_<date>.log. The functions they replace are
        reported with their replacement as hint.

        Functions without an ETF2L counterpart (LogAction, LogToGame, PrintHintText,
        PrintCenterText) are not reported. The stocks themselves carry `no critic`
        annotations where they call the functions they wrap.
    ]],
    on = {
        call_expression = function(node, ctx)
            local name, is_method = calls.name(node)
            if not name or is_method then
                return
            end
            local replacement = replacements[name]
            if not replacement then
                return
            end
            ctx:report(node, ("`%s()` bypasses the ETF2L stocks; use `%s()`"):format(name, replacement), {
                hint = replacement .. "(...)",
            })
        end,
    },
}
