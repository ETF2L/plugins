## Summary

<!-- What does this change do, and why? Link the issue it closes, such as "Closes #12". -->

## Checklist

- [ ] `VERSION` is bumped (a new major version for a change that breaks existing setups)
- [ ] The plugin's README or `docs/` describe the new behaviour, commands, cvars or API
- [ ] `pawncritic` reports nothing and `pawntidy` changes nothing
- [ ] The sm-runner tests pass, and new behaviour has tests
- [ ] Every new message to players is a phrase in `translations/<plugin>.phrases.txt`, with `en`
- [ ] The design rules hold: optional etf2l, `ETF2L_*` messages and panels, getopt, no ETF2L API calls outside etf2l-api, nothing that disturbs a running match
