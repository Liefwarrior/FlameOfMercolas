# Phase 11: Simple Spells — Proof Frames

Captured on the Windows/MinGW GPU build (`NVIDIA GeForce RTX 5090 Laptop GPU`, `dist/granadad.exe`) against gate stamp `8c1ef2b29d2bd630cdc2945df73d73ea6eead66121c8e8805cc60543f1cc2358` (`1609` Linux ctest cases, `71/71` Windows content tests, `1527/1527` Windows sim tests across `20,788,527` assertions).

Every frame is driven through real player verbs (`castEquipped`, `stepMany`, `selectQuickSlot`, `giveItem`) with physical-anchor affordance inference active.

| Frame | Spell | Physical Anchor (`Kit`) | Verified Sim State Transition | Repro Command |
|---|---|---|---|---|
| `light.png` | **Lantern Wisp** (`LIGHT`, mag 3 → lum 17) | `lantern` | `lightOnPlayer()`: `9 -> 86` at 22:00 on Tarwalk; `playerLightLuminance() == 17`; warm per-pixel `ScenePointLight` + shoulder wisp + HUD `LANTERN WISP 600S` | `.\dist\granadad.exe --spell=light --width=1280 --height=720 --screenshot=docs\frames\phase11-spells\light.png` |
| `heal.png` | **Knit the Skin** (`VITALITY`, +1 / 10t × 4) | Bare hands (starter Heal) | `playerHp()`: `80 -> 81` after dose #1 with trickle active; rising gold heal motes + quick-bar `KNIT THE SKIN D4 589S` | `.\dist\granadad.exe --spell=heal --width=1280 --height=720 --screenshot=docs\frames\phase11-spells\heal.png` |
| `bolt.png` | **Spark Bolt** (`BOLT`, range 10, `VITALITY -4`) | `knife` (any blade/tool) | Fixed-point Q8 `SpellBolt` mid-flight illuminating Tarwalk walls at chest height (`+1.08F`), casting hand raised (`SPARK BOLT -- LOOSED.`) | `.\dist\granadad.exe --spell=bolt --width=1280 --height=720 --screenshot=docs\frames\phase11-spells\bolt.png` |
| `calm.png` | **Still the Blood** (`BOLT`, range 8, `MORALE +40`) | `bottle` (any vial/bottle) | Provoked Quayside Sailor (`fightUntil > 0`) calmed on bolt impact (`fightUntil == 0`, `moraleOffsetOf() == +40`); pale-blue halo + twin orbiting Calm crown crystals | `.\dist\granadad.exe --spell=calm --width=1280 --height=720 --screenshot=docs\frames\phase11-spells\calm.png` |
| `frenzy.png` | **Stir the Bile** (`BOLT`, range 8, `MORALE -40`) | `bottle` (any vial/bottle) | Peaceful Tarwalk bystander turned into `WardPolicy::Brawl` (`moraleOffsetOf() == -40`) outside The Gilded Gull; vivid crimson halo + orbiting Frenzy crown crystals | `.\dist\granadad.exe --spell=frenzy --width=1280 --height=720 --screenshot=docs\frames\phase11-spells\frenzy.png` |
