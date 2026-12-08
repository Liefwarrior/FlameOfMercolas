# Phase 11 frames -- simple spells

Captured at 1280x720 on Windows (`dist\granadad.exe`, default `--scale=2` over 640x360).

- **Base commit (`before/`):** `main` @ `dedbaf5a` (built from identical `native/` and `content/` tree).
- **Branch (`after/` and spell captures):** `phase/11-simple-spells` @ `ac15cdec` (`native/` digest `4bdd3840dfe072c82567dd8e98ea65e81bb7d9035231ec67292e8538a83aa612`; final docs commit & `GATE-STAMP.txt` recorded in the Phase 11 PR).

Every shot is:

    $env:GRANADAD_CONTENT_DIR = '<tree>\content'
    <tree>\dist\granadad.exe <flags> --screenshot=<path>.png

## Standard captures (OBLIVION-PLAN section 9)

All seven `before/` vs `after/` PNG pairs are byte-for-byte identical (no visual regression when no spells are active):

| name | flags | bytes (before == after) |
| --- | --- | --- |
| `before/morning.png` / `after/morning.png` | `--smoke=0 --hold --time=8` | 549,540 |
| `before/dusk.png` / `after/dusk.png` | `--smoke=0 --hold --time=19` | 524,552 |
| `before/night.png` / `after/night.png` | `--smoke=0 --hold --time=22` | 530,558 |
| `before/gull.png` / `after/gull.png` | `--threshold=gull --time=20` | 469,919 |
| `before/piers.png` / `after/piers.png` | `--threshold=piers --time=9` | 391,962 |
| `before/look-up.png` / `after/look-up.png` | `--smoke=0 --hold --time=8 --pitch=45` | 381,892 |
| `before/look-down.png` / `after/look-down.png` | `--smoke=0 --hold --time=8 --pitch=-45` | 498,256 |

## Spell captures

Note on staging: `--spell=*` stages showcase preconditions (`grimoire().learn()`, `skills().setLevel(60)` + `syncSkillWatch()`, `injurePlayer()`, `bindSpellToSlot()`, `placeBodyAt()`) and then drives each crafting through real `Session` verbs (`castEquipped()`, `punch()`, `stepMany()`, `skipSeconds()`, `selectQuickSlot()`), verifying each simulation transition before capturing.

| name | flags | what it shows |
| --- | --- | --- |
| `light-before.png` | `--spell=light-before` | Dark Tarwalk corner at 22:00 before casting (`lightOnPlayer = 9`): dark timber facade, crate, and moonlit blue cobblestones. |
| `light.png` | `--spell=light` | Exact same 22:00 spot after casting Lantern Wisp (`lightOnPlayer 9 -> 86`): warm golden Q8 point-light pool lighting the timber wall, crate, barrel, and cobblestones, glowing shoulder wisp + halo, `LANTERN WISP -- HELD.` banner, and active hold timer (`599S`) top-right. |
| `heal.png` | `--spell=heal` | Injured player on sunlit 10:00 Tarwalk after casting Knit the Skin (`HP 80 -> 81`): rising close-foreground golden heal motes, healed green bar, and quick-bar showing real wind cost and WIT-scaled cooldown (`KNIT THE SKIN D4 W5 589S WHEEL - STEP`). |
| `bolt.png` | `--spell=bolt` | Open Quayside plaza at 18:00 right after loosing Spark Bolt: bright amber fixed-point bolt mid-flight ahead of an isolated wastrel, illuminating the cobblestones and facade with its single Q8 point light, `SPARK BOLT -- LOOSED.` banner, and unobstructed center viewport. |
| `calm.png` | `--spell=calm` | Long Piers at 14:00 after provoking a Sailor with a bare-fist tap and casting Still the Blood: `BERTA ROPEWYND STANDS DOWN -- CALMED.`, brawl cleared, and three bright cyan Calm crystals hovering unobstructed overhead. |
| `frenzy.png` | `--spell=frenzy` | Ropewynd at 14:00 after casting Stir the Bile at a peaceful bystander: `WENN FATHOMER SNARLS -- FRENZIED.`, centered frenzied body entering `WardPolicy::Brawl` with three blazing crimson Frenzy crystals cleanly overhead. |
