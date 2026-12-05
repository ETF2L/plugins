# etf2l: symbols the TF2 chat font can draw

Which Unicode symbols a TF2 client can show in chat, and why the ETF2L emotes are the ones they
are. Read this before you add an emote.

What a TF2 client on Windows draws of the characters a server sends into chat, tested on 2026-11-23 in a real 64-bit
client (`tf_win64`) with a custom HUD installed. The emotes of `scripting/include/etf2l/emotes.inc` come
from these tests.

## The font

The chat uses the scheme font `ChatFont`: the "TF2" font (`tf/resource/tf2.ttf`) at the lowest resolutions and
Verdana above, in the stock scheme as in common HUDs. Neither has symbols or emoji: `tf2.ttf` and
`tf2secondary.ttf` cover Latin, Cyrillic and a few signs (dashes, typographic quotes, euro, trade mark, minus).
Everything else is drawn by Windows' font fallback.

## What is drawn

- Every symbol of the blocks Arrows (U+2190-21FF), Misc Technical (U+2300-23FF), Geometric Shapes (U+25A0-25FF),
  Misc Symbols (U+2600-26FF) and Dingbats (U+2700-27BF) is drawn, in one color and smaller than the text. Many are
  too small to make out at chat size: most of U+2600-260F, U+26C0-26FF and U+2300-23FF.
- Wide glyphs are clipped at the width the client reserves for the character, not drawn over the next one. A space
  after them does not help.
- Some draw as something else: the negative circled digits (U+2776-277F, U+278A-2793) as filled circles, the
  trigrams (U+2630-2637) as "=", ☹ as "(", ♻ as "£", ⚔ as "}", ⛔ as "€", ⌚ as "(", ⌛ as "¦"; ⚡ is blank, ⏸ the
  missing glyph box, ⚠ only half its triangle.
- Characters above U+FFFF, the emoji, are drawn as two missing glyph boxes, one per half of their UTF-16 surrogate
  pair.
- The variation selector U+FE0E (text presentation) changes nothing.

## Legible at chat size

These were checked one by one and became emotes: ← ↑ → ↓ ↔ ➜ ↻ ★ ☆ ✦ ☐ ☒ ✓ ✗ ✘ ✚ • ° ♥ ♡ ♠ ♣ ♦ ☺ ☼ ♪ ♫ ⚑ ⌂ ✎ ▶ ■
● and the circled digits ➀ to ➉ (U+2780-2789). ☑, ✔ and ❤ are clipped but still recognisable. ❄ and ✉ are clipped
and rough, ☮ looks like "@" and ⚐ like "P"; none of them is an emote.

No stand-in for a pause, warning, frown or skull symbol was legible: ‖, ❚❚, ▮▮, ▌▌, ▲, ▲!, △!, ⍨, ⌢, ⌣, ✝, † and ⚰
were tried.
