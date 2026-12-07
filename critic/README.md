# ETF2L pawncritic policies

These custom policies of pawncritic (<https://github.com/davenonymous/sourcepawn-tools>) enforce the
rules every ETF2L plugin of this repository follows, such as an optional etf2l plugin, translated
messages and ETF2L panels only, so a reviewer does not have to check them by hand.

`.pawncritic.toml` in the repository root loads them, so a run from anywhere in the repository has
them next to the built-in policies:

```sh
pawncritic .                                 # every policy of severity 3 and above, the ETF2L ones included
pawncritic --single-policy '^ETF2L::' .      # only the ETF2L policies
pawncritic --explain ETF2L::ProhibitRawOutput
```

| Policy | Severity | Reports |
|--------|---------:|---------|
| `ETF2L::RequireOptionalEtf2lPlugin` | 5 | `#include <etf2l>` while `REQUIRE_PLUGIN` is defined: no plugin may require the etf2l plugin. The etf2l plugin itself (the file with `RegPluginLibrary("etf2l")`) is left out. |
| `ETF2L::RequireCopyrightHeader` | 4 | A file that does not start with a doc comment `/**` whose second line is ` * Copyright <year> ETF2L Contributors...`: a year or a range such as `2025-2026`, and a holder that starts with `ETF2L Contributors` (option `holder_prefix`), followed by anything, such as `, davenonymous`. |
| `ETF2L::ProhibitRawOutput` | 4 | SourceMod's (and morecolors') printing and logging functions that etf2l.inc has a stock for, such as `PrintToChat`, `ReplyToCommand`, `LogError`; the hint names the stock. `LogAction`, `LogToGame`, `PrintHintText` and `PrintCenterText` have none and are allowed. |
| `ETF2L::RequireAllowedIncludes` | 4 | An `#include <...>` or `#tryinclude <...>` that is not on the hand-written whitelist in the policy file (option `allowed`; an entry ending in `/` allows every include below that directory). A new dependency goes into that list. Includes in quotes are the plugin's own files and always allowed. |
| `ETF2L::RequireTranslatedMessages` | 4 | A message to players (the ETF2L chat, console, reply and activity stocks, hint and center texts, the title, texts and item labels of an ETF2LPanel) whose format has words but no `%t` or `%T`, also through a buffer built with `Format`, `FormatEx`, `strcopy` or `StrCat` earlier in the same function. When the format is not translated, the texts it formats in, such as a literal or a buffer for `%s`, are checked the same way. Logs are not checked. |
| `ETF2L::ProhibitPlayerNamesInMessages` | 4 | `%N` in the format of an ETF2L message or log stock, or of a `Format` or `FormatEx` whose format holds a color or emote code: a name goes in escaped, from `ETF2L_GetEscapedName` with `%s`. Phrases are not checked. |
| `ETF2L::ProhibitNativeMenus` | 4 | A SourceMod `Menu`, `Panel`, `TopMenu` or menu vote of one's own: players see only ETF2L panels. Adding a category or items to SourceMod's admin menu (`GetAdminTopMenu`) is allowed. |
| `ETF2L::ProhibitStockOutsideSharedIncludes` | 4 | A `stock` function outside the includes other plugins use: `common/scripting/include/`, a public include directly in `<plugin>/scripting/include/`, and `etf2l/scripting/include/etf2l/` (option `shared`, Lua patterns matched against `/` and the path). |
| `ETF2L::RequireCvarNames` | 4 | A global `ConVar` not named `g_Cvar<Name>` or `s_Cvar<Name>`; the hint gives the name. |
| `ETF2L::RequireMaxlengthParameter` | 4 | A parameter named `maxlen`, `maxLen`, `maxLength`, `maxsize` or `maxSize`: a buffer's size is `maxlength`. |
| `ETF2L::RequireFormatEx` | 4 | A `Format` whose buffer (also `buffer[offset]`) is none of its format and values: `FormatEx` does the same without copying them. |
| `ETF2L::ProhibitRewrittenSharedHelpers` | 4 | A function with the name of a known copy of a helper of etf2l.inc or `common/` (option `helpers`, entries `Name=Replacement`, such as `IsNativeAvailable=ETF2L_IsPluginNativeAvailable`). |

A deliberate exception carries a `no critic` annotation with its reason, such as the stocks of etf2l.inc that wrap the
functions they replace:

```sourcepawn
PrintToServer("%s", line); // no critic (ProhibitRawOutput) - the stock that replaces it
```

The policies were tested with pawncritic 0.2.0.
