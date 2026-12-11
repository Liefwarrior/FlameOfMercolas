# Lane C -- character creation: notes, canon, questions

Phase 15+ UI rework, lane C. Branch `lane/p15p-create`.

## What's here

MAKE YOUR OWN is five steps under a step bar: NAME, HOMELAND, OMEN, CALLING,
REVIEW. Q/E, PAGE UP/DOWN or LB/RB walk the bar, and so does a click on a tab.
HESK and DEVIN stay as quick starts and apply exactly what they did before.

- NAME is the name field (keyboard or the pad's on-screen keyboard) plus LOOK.
  There's no sex or pronoun question.
- HOMELAND is four peoples from the novel. Each has small leanings (3 attribute
  points, two skills at +3) and ONE trait. Data lives in
  `content/raws/chargen/homelands/*.json`.
- OMEN is three birth-omens from the novel. Each grants a once-a-day verb that
  fires on its own. None of them is a stat bonus. Data lives in
  `content/raws/chargen/omens.json`, and the rules are in `sim/omen.hpp`.
- CALLING is the nine trades, ANSWER FOR YOURSELF (the quiz), or MAKE YOUR OWN.
  MAKE YOUR OWN means a register (THE HAND / THE MUDLARK / THE DISCIPLE), two
  favoured attributes and seven majors, with a live check in the header.
  Registers are in `content/raws/chargen/specialisations.json`.
- REVIEW back-links to every step. YOUR PAST (the twelve questions) is an
  optional row there. BEGIN builds a `CharacterBuildSpec` and hands it to
  `render::onCharacterCreated`, the one place the sim gets it.

Homeland and omen effects only apply to characters made through the steps. An
unset origin hashes nothing and saves nothing, so both quick starts and every
twin workload are byte-identical. A made character's origin is saved in a new
optional `BORN` section (SESS stays v1).

## The director's HESK notes (round 3), fixed for every creation page

- The band is never empty. A quick start shows its own `selfIntro` from its
  companion file (opening sentences that fit), and the door shows the line the
  old headline carried.
- The ROOM row is now LETTERS LEFT. LOOK's "OF 11" is now CHOICE 3 OF 11, and
  a fixed sheet doesn't show it at all.
- The dotted field is off (`CreationPage::stipple` defaults false). Its place
  goes to a figure preview: the ward's own actor sprite for the look,
  nearest-neighbour, as big as whole texels fit. HESK stands in his priest's
  look, and MAKE YOUR OWN stands in whatever LOOK you picked on every step.
- The feet are always worded on creation, and SPEND is dropped on a fixed sheet.
- A lit row fills the glyph box only (`OptionListStyle::tightSelection`,
  opt-in, so other screens are untouched), so it never sits on the next row.
- The page takes at least 90% of the window both ways
  (`kCreationFillPercent`), and a quick start's sheet is one column. No more
  thin strip at 1080.
- HESK's past is his file's `bio`, the owner's words, shown whole on the NAME
  row. I didn't write anything new in Gabri's mouth, see question 8.
- The word-diet ceilings went up to pay for the worded feet and the band
  (door 48 to 64, calling 80 to 96, quiz 82 to 90). See question 9.

## Frame rate (60 FPS rule), 1920x1080, Windows exe, hidden desktop

Each run is `granadad.exe --creation=<step> --creation-hold=10 --width=1920 --height=1080`,
10 s after a 1 s warm-up, vsync off. Add `--creation-hold-churn` to force a full
recompose, redraw and upload on every frame.

| step | settled avg | churn avg | page draw avg / worst (churn) |
|---|---|---|---|
| origin | 1727 | 178 | 3.9 / 6.5 ms |
| name | 1659 | 155 | 4.4 / 8.2 ms |
| homeland | 1339 | 177 | 3.9 / 7.6 ms |
| omen | 1641 | 184 | 3.9 / 7.3 ms |
| calling | 1471 | 166 | 4.2 / 8.1 ms |
| custom-mid | 1361 | 163 | 4.4 / 9.9 ms |
| quiz | 1222 | 178 | 4.0 / 11.5 ms |
| review | 1376 | 179 | 4.1 / 6.5 ms |
| hesk | 1484 | 166 | 4.2 / 12.8 ms |
| devin | 1462 | 164 | 4.4 / 17.8 ms |

- Before this lane the page draw was 48 ms (about 17 fps) at 1080. Two causes,
  both fixed:
  - `Framebuffer::fillRect` did a float lerp per pixel. It now reuses the last
    answer while the pixel under it repeats, which is byte-identical (every
    pixel test still passes). That cut it from 48 ms to about 2.5 ms.
  - The page redrew and re-uploaded every frame. It now does neither unless
    something visible changed (`drawCreationIfChanged`, and
    `Backend::drawOverlay(frame, changed)`).
- **The honest caveat on "min fps".** Over each hold, the single worst frame
  was 50-170 ms, and about 2% of frames went over 16.7 ms. That happens on the
  settled runs too, where the page did **zero** redraws and the CPU draw is
  0.002 ms. So those stalls are the present/driver on the hidden desktop while
  four lanes compile on the same box, not this screen. The page's own worst
  case is 17.8 ms (DEVIN, churn, once). Typical churn frames are 4 ms.

## Canon citations

The novel is `C:\repositories\LordOfTrojia-MVP` (line numbers are the novel's
text). The world bible is `Documentation/WorldBible.md` there.

### Homelands

| Homeland | Names and leanings | Trait | Canon |
|---|---|---|---|
| TROJIAN / TROJIA | VIG+2 MGT+1; shield-wall+3, lancework+3 | THE EMPIRE'S OWN: Watch standing +5 | "Trojia, who betrayed all nations and now rules with an iron fist" (L144); "the shield-wall of Trojia" (L729); Granadad is the Trojian capital on the Trojian coast (L2326-2327); the Trojian spear's "form of the dove" (L429) |
| MERCIAN / MERCIA | AGI+2 VIG+1; bladework+3, fieldcraft+3 | THE ARCHERS OF MERCIA: dire bows +10 | "Mercia where the hills hide the last remnants of rebellion" (L144); "the archers of Mercia" (L729); the rebels' archers, Third Snipers and blademaster unit (L1257); "fewer Mercian bottoms berth at the quay" (`content/raws/dialogue/topics.json:271`); farmers holding the Jagged Pass (WorldBible, Mercia) |
| REMAN / REMA | WIT+2 AGI+1; sidearms+3, kit keeping+3 | THE ENGINEERS OF REMA: cracksmanship +10 | "Rema where political freedom and justice reigned supreme" (L144); "the great war machines of Rema" (L729); "Rema supported them, engineering designs for weapons" (L2468); "nothing but ghost towns and rubble" (L3114); Hart Treeman, "a sellsword from Remes" (L1814); repeater crossbows (WorldBible, Rema) |
| FRANDIAN / FRANDIA | MGT+2 VIG+1; heavy arms+3, fishing+3 | WAR-HUNGRY: hp max +4 | "Frandia, where the war hungry Frelians lived in their huts" (L144); "the barbarians of Frandia" (L729); a fishing village on the Frandian coast (L1422); "a Frandian" among the six (L1479) |

### Omens

The novel has no zodiac: no "omen", "comet" or "born under". These are the
birth-signs it does name.

| Omen | Gift | Canon |
|---|---|---|
| THE ECLIPSE | NOBODY TELLS: once a day, the first person who sees you commit a crime keeps quiet, and it's logged as unseen | "There's an eclipse in the sky today, we must listen to the spirits alright? No telling anyone anything" (L1302) |
| THE OFFERING NIGHT | SPARED: once a day, a killing blow leaves you on 1 hp. A beating that only floors you never uses it | "Gifts of meat and cloth had been given to the sun god so that they would be spared another year from the volcano" (L1316) |
| THE ALMIGHTY | SECOND WIND: once a day, when your wind hits zero it refills | druids "believed in the six stewards and the almighty ... the almighty is the world itself" (L892); living things "draw you into them" (L503); Eric links to the fire to "rejuvenate himself" (L512) |

Left out on purpose, because canon makes them the Beast's or the plot's:
heartstones (L1172), the Y'marr's eclipse damnation (L1329), "touched by the
Flame", a Steward line (L1479), and a seventh magic system.

### Registers

THE HAND / THE MUDLARK / THE DISCIPLE are the quiz's own axes
(`content/raws/chargen/questions.json`). Their meanings come from the draft's
register words (`docs/design/CHARGEN-DAGGERFALL-DRAFT.md` section 1). Skills are
split the way the three pure-axis callings already split them.

## Questions for the owner

1. **Vervadia and Fiorra are left out.** Vervadians are horselords (L143) and
   Fiorrans were pegii riders "in the past" (L144). A Vervadian or Fiorran trait
   would want a horse or a pegasus, and the ward has neither. Better four true
   homelands than six thin ones. Do you want them in anyway, maybe with a trait
   that isn't about the animal?
2. **The traits are numbers, the omens are verbs.** Each homeland trait is one
   effect from the existing chargen vocabulary (a standing, a skill, hp max).
   Should they become verbs too, like the omens?
3. **The omen framing.** I picked "what you were born under" from the eclipse,
   the offering night and the druids' almighty. Are those the right three? Is
   once a day the right rhythm?
4. **The custom calling's numbers need a blessing.** Seven majors start at 20,
   or 25 in your register. The two favoured attributes get +12 each, which
   spends the same 24 points the old point-buy pool did. The old 3/3/6 sheet
   and its dagger are gone from the door.
5. **YOUR PAST is optional now.** It's a row on REVIEW instead of a forced stop.
   Is that right?
6. **Sex and pronouns are still unasked**, per the rule. The text stays
   neutral. That's flagged here in case a later ruling wants it.
7. **Trojian standing.** THE EMPIRE'S OWN gives Watch +5. Does a Trojian-born
   gutter rat really get a warmer Watch?
8. **HESK's past in Gabri's voice.** The director wants it. I showed the
   `hesk.json` bio as it stands, because writing new lines for Gabri is
   inventing canon. If you write a Gabri line, it goes in `hesk.json` and shows
   up with no code change.
9. **The word ceilings.** Worded feet and a full band cost words the old diet
   didn't budget. I raised the creation ceilings rather than drop the feet
   labels. Is that the right trade?
10. **The Mercian trait line** was trimmed to "Your hands know a bowstring.
    You still have the draw." The earlier "every child put to a bow" line was
    mine, not canon.
