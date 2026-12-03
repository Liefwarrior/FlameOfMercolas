# Phase 10 frames -- shops and trading

Captured from `phase/10-shops-trading` at 1280x720 on Windows (`dist\granadad.exe`).

Every shot is:

    $env:GRANADAD_CONTENT_DIR = '<tree>\content'
    <tree>\dist\granadad.exe <flags> --screenshot=<name>.png

| name | flags | what it proves |
| --- | --- | --- |
| `wares.png` | `--shop=wares` | Two-column trade page at Brann's Chandlery: live shelf stock (`X4`), prices through barter/guild terms, detail strip (`DISPOSITION`, `STREETWISE`, `GUILD`), and running session total. |
| `buy.png` | `--shop=bought` | Complete buy of a lantern across Brann's counter: stock drops `X4 -> X3`, player purse drops `40C -> 30C`, Brann's purse rises `12C -> 22C`, green confirmation line, running total `BOUGHT 1 (-10C) NET -10C`. |
| `sell.png` | `--shop` | Complete sell of the lantern across Fenner's Pawn: player purse rises `30C -> 34C`, Fenner's purse drops `12C -> 8C`, sold lantern appears on Fenner's left shelf (`LANTERN X1 10C`), running total `SOLD 1 (+4C) NET +4C`. |
| `refused.png` | `--shop=refused` | Refused stolen-goods sale at Fenner's Pawn under Watch warrant heat (`HEAT 72` in red): `LANTERN THEIRS` highlighted in red with `REFUSED` and `WATCH PAPER IS OUT ON YOU. COME BACK WHEN IT COOLS.` |
| `haggle.png` | `--shop=haggle` | Extended `Haggle` sub-mode active inside the two-column trade screen on Brann's lantern (`HAGGLE LANTERN  ASKING 10C  YOUR NUMBER 8C  PATIENCE 3`). |
