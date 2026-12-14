# DOCKS-GAZETTEER — The Docks of Granadad, single-district bible for the MVP

**Status:** design bible, spec-first. Deep enough to author every Tiled map from.
**Authority chain:** novel wins (`C:\repositories\LordOfTrojia-MVP\Lore\Lord of Trojia (indexable).txt`, cited `L<line>`); WorldBible.md cited `WB §n`; everything else here is invention and is marked **(placeholder)**.
**Governing rulings (DECISIONS.md, Eli 2026-07-12):** MVP world = ONE district, THE DOCKS, plus a 2–3 level starter dungeon beneath it; the game opens with Gabri investigating there; the rest of Granadad is off-map narrative context. Actor roster = the eight locked groups (§4). Art register = luminous-on-black.
**IP boundary:** the harbor-ward *archetype* (categories of shop/NPC/street/building, how a docks ward breathes) is structural inspiration from Ptolus/ptol.us. No names, prose, NPCs, establishments, or layouts are copied; every concrete thing below is original invention.
**Canon honesty note (binding):** the novel never shows a harbor, dock, ship, pier, or sailor anywhere (canon-dossier grep: zero hits). The entire ward is **(placeholder)**, justified as structurally inevitable: Granadad is the largest city in the world (L2327) on the point of the Trojian peninsula with sea on multiple sides (L2326–2328), and sea crossings demonstrably happen — Devin was born "in the lands across the sea" and the monks brought him back to Granadad (L2406). Where canon *does* speak (suburbs squalor, sewers, Divine Light, Wielder immunity, passports, materials), this document obeys it and cites it.

---

## 1. Context — Granadad as seen from the Docks (one page)

Granadad covers the point of the Trojian peninsula: a fortified **Inner City** of "the finest buildings and merchandise that one could ever hope to see" (L2327) ringed by suburbs that "stretched for miles in either direction… like the sea beating on an island when compared to the Inner City" (L2328). The suburbs are unwalled — Zradist walks in off the open coast with no gate mentioned (L2330) — and they are squalid: trash dumped in the streets, "shit and piss filled the alleys, and blood running down the roads was a common sight" (L2328), air "stale… like moldy bread" (L2330).

The Docks are the wettest, lowest hem of those suburbs **(placeholder — ward itself invented)**: the strip where the peninsula's north shore meets deep water, where everything the largest city in the world eats, wears, and taxes comes ashore. From the quays, looking up-slope through the fog, the player sees three things that are never maps, only backdrops:

- **The Inner Wall**, somewhere up-slope to the south, with its gate where a guard checks passports — even the Wielder presents one (L2410). Off-map exit label: **"Saltgate Road — to the Inner City" (placeholder name)**. This is the district's single land chokepoint: customs point, watch-post, and MVP map edge in one.
- **The palace**, "standing tall at the far end of the city" (L2326) — a silhouette on the skyline, nothing more.
- **The suburb sprawl** east and west along the shore: miles of the same squalor, referenced by role only — "the Shambles inland" **(placeholder label)** (the poor fighting over dumped trash is canon, L2328), "the abbey road south" (the alms-abbey a mile south of the walls, L2420), "the coast road" Zradist walked (L2326). Off-map exits carry those narrative labels and lead nowhere in the MVP.

**What ships bring:** grain, timber, wine, cloth, salt, foreign luxuries, foreign passengers — and, once, whatever this story is about **(placeholder cargo list; canon shows only that fresh salmon reaches the palace kitchens, L2351)**. **What ships take:** Trojian steel, worked goods, soldiers' pay flowing back out to a fifteen-year war (Gunthred launched it fifteen years prior, WB §5, L1220). **Why the empire watches its harbor:** tariffs are the visible hand of the off-map city — the posted rates at the customs house explain the whole smuggling economy without rendering another district **(tariff regime placeholder; passports as state control documents are canon, L2410)** — and because the deeper fear is doctrinal: "no bloodletter can enter the Trojian territory" (L2422). The border is theological. The harbor is the border. That is why a Wielder investigating the waterline is the most natural opening this setting can stage.

**The rollout and the arc (Eli, 2026-09-02).** The city ships in districts as chapters — "all expansions or chapters", Skyrim scope with no base game. Each district's cases lead to the agent of evil behind that district's unrest, the chapter ends in a big climax, and then the player is allowed to travel onward; and *"each district [has] its own agent of evil with the Bloodletter being the leader of them all."* For the Docks this composes with §5's opening investigation — the case already hunts what crossed the sea. Whether the thing at the heart of the Docks is the Bloodletter itself or its local agent is **(deliberately unresolved — needs an Eli ruling before the climax is authored)**. Diction (Eli, same day): *"Very few people know what a bloodletter is"* — the term belongs to priests and the well-studied only; everyone else speaks of it by effect or rumor. The casebook case that carries the name was opened through the Mission, which is why its paper may say the word; a dockhand would not.

**The economy split (Eli, 2026-09-02).** The wharf carries about 75% of Granadad's GDP — most, not all. The rest moves overland: caravans on the roads, and traders traveling by drake-back **(drakes as pack/riding animals are owner-granted canon; this sentence is their entire lore so far — invent nothing further without a ruling)**.

---

## 2. District geography

### 2.1 Shape and scale (in tiles)

**Surface map: 192 × 128 tiles, 16 z-levels** = 6 × 4 × 2 chunks (48 chunks of 32×32×8, ARCHITECTURE §8) — comfortably inside the ACTIVE bubble budget (7×7 focus columns, §7). Long axis east–west, water along the full north edge.

**Z-profile (local z 0–15):**

| z | Content |
|---|---|
| 15 | air / gull line |
| 13–14 | second stories, roofs (thatch inland, tile near the tar yard — see §7 fire map) |
| 12–13 | first-story interiors up-slope; quayside roofs. The street plane itself climbs up-slope: Saltgate Rise rises from z11 at the water to z13 at the south map edge |
| **11** | **quayside street level** — the baseline walking plane |
| 10 | high-tide water surface; quayside cellars; under-pier mudflats at low tide; **dungeon L1** (smuggler cellars/undercellars) |
| 9 | low-tide water surface; **dungeon L2** (sewer outfall junction) |
| 8 | harbor bottom; **dungeon L3** (drowned structure) |
| 0–7 | solid substrate (granite/dirt fill, no authored content) — exists so the map is a whole number of z-chunks; the importer bakes it procedurally (§8.1). Shrinking to 8 z-levels (6×4×1 = 24 chunks) is a live alternative — see §9 |

The two-level tide swing (z10 ↔ z9) is the district's second clock: deep-draft loading, under-pier scavenging, and sewer-outfall passability all key off it (§7.4). **(Tide mechanics placeholder; sewers themselves are canon — Zradist dens in them via a street grate, L2345.)**

### 2.2 The waterfront line (north edge, west → east)

1. **The Long Quay (placeholder)** — stone seawall quay, 3 deep-water berths with mooring posts and one timber crane gantry. Granite seawall face, brick paving (canon road recipe: gravel base, bedrock, brick top, L2247 / WB §1).
2. **Pier Row (placeholder)** — four timber finger-piers on trudgeon-trunk pilings **(trudgeon is canon timber, L1082; its use here placeholder)**; the easternmost, **Wormwood Pier (placeholder)**, is condemned and rotten — rotten-pier collapse is on the environmental danger list (§4, §7).
3. **The Beaching Strand (placeholder)** — shingle beach where hulls are careened; shades into mudflats at low tide (mudlark territory).
4. **The Outfall (placeholder)** — the sewer mouth in the seawall's east end, barred by a corroded tide-grate. Passable at low tide, drowned at high. Dungeon L2 access (§6). **(Outfall invented; a sewer network under the city is canon, L2345.)**

### 2.3 Named streets and lanes (all names placeholder — canon names zero streets in Granadad)

| Street | Run | Character |
|---|---|---|
| **Tarwalk** | E–W along the whole waterfront, z11 | The working spine: quays on one side, warehouses/chandlers on the other. Crowded by day, fog-blind by night. |
| **Saltgate Rise** | N–S, from the Long Quay up to the south map edge (off-map: Inner Wall gate) | The chokepoint road. Watch-post, notice board, and gibbet cage at its top **(gibbet placeholder — law texture)**. Climbs z11→z13. |
| **Ropewynd** | E–W, one block up-slope, parallel to Tarwalk | Fitting trades: ropewalk, sailmakers, coopers, chandlery. Long straight run (a ropewalk needs one). |
| **Herring Lane** | Short N–S link, west end | Fish market, salting sheds, offal drain running open down its gutter to the sea (canon suburb register: filth in the streets, L2328). |
| **The Gullet** | Crooked alley-net east end, around the condemned warehouse | Wastrel territory. Narrow, unlit, half its doors nailed shut. The player learns to fear it at night. |

### 2.4 Landmark placement logic

- **Authority sits at the chokepoint:** Weighhouse + watch-post flank the foot and head of Saltgate Rise. The state exists where cargo funnels; it is absent everywhere else (dossier pattern; canon shows no street watch in Granadad at all — the watch is invented, equipped per Trojian infantry canon WB §8).
- **Fire and water self-sort:** the tar yard (Pitchfield) is pushed to the west map edge, downwind-of-nothing, surrounded by wet strand; the Divine Light mission sits mid-district where alms traffic is; taverns cluster where wages are paid (Tarwalk's center).
- **The east end decays:** condemned pier, condemned warehouse, the Gullet, the outfall — the whole dungeon seam is gathered at the east end so the investigation's surface trail walks the player naturally from busy west (market, Weighhouse) to dark east (the descent).
- **Verticality is legible:** up-slope = safer, brighter, closer to the law; down-slope = wetter, darker, closer to the water and the underworld. The z-gradient IS the danger gradient.

### 2.5 Housing typology: Compounds (DECISIONS.md, Eli 2026-07-13)

Trojian residential space is organized into walled **Compounds**, not detached single-family houses: one large lot with a courtyard/atrium farm at the center (crops for the resident families) ringed by condo-like apartments or mansions belonging to owning families, built up multiple stories where land is scarce. The rooftop of a tall compound is walled off and rented out as mass low-income housing — tents/mud huts, cheap and flammable. The wealth gradient rides the MATERIAL, not the floor plan: owning-family units are Reman-engineered (`reman_concrete` — the canon engineer-civilization's concrete-equivalent); rooftop-slum units are cloth/leather/mudbrick. Visual touchstone: "the big crab in Ald-Ruhn" (Morrowind) — one architectural shell holding a stratified community, not a suburb of identical lots.

**Social consequence, binding:** rooftops are unseemly for every Trojian except a presented Wielder (whose maxed social immunity exempts him alone) — this is *why* the poor live there and *why* burglars/assassins (**"Skyrunners"**) use the rooftop-slum layer as their highway, fleeing across compound roofs after breaking in through a ceiling.

**Applies to the Docks:** every K-site with resident staff (K01 Weighhouse clerks, K05 the Lantern Room's landlady, K17 the Mission's disciple dormitory, etc. — §3) houses its people in a Compound, not a standalone building; a "dozen homes" is a dozen dwelling UNITS inside one compound, never a dozen separate lots. Worked precedent: `content/maps/src/compound_block.tmx` (one mansion + 8 condo units + 3 rooftop huts around a courtyard farm, populated at lore-derived full occupancy with ~64 actors — owning-family mansion with six servant/dependent households, one household per condo, a canon-packed rooftop slum hiding a Skyrunner, a robber and two cutpurses under rooftop covers; all 9 actor groups, all 13 civic jobs and all 6 relationship kinds exercised, F2.5) — the pattern the eventual `docks_surface.tmx` residential blocks (§8.1) should reuse rather than re-deriving.

**Population density (lore-derived, `CompoundBlockPopulation`).** Canon fixes no Docks-ward population, so it is extrapolated from canon troop numbers (novel): a single harbour ward is garrisoned at internal-security scale — ~1 platoon (canon platoon ≈ 100 men, L2074; cf. the capital's palace household-guard ≈ 60, L2074), **not** the field army deployed to the fifteen-year six-front war (30–40k at one front, L2146; legions in the thousands, L1226). Applying the ruled **1 enlisted : 10 not-enlisted heads-of-household** ratio to ~100 enlisted heads gives 1,100 households; the canonical household-size distribution (`household.json` weights {1:20,2:35,3:25,4:15,5:5}, mean 2.5) yields a ward target of **~2,750 people (~1,100 households)** — sensitivity range ~1,650 (palace-guard anchor) to ~2,750 (platoon anchor). One fully-occupied Compound holds ~64, so the ward implies **~40 Compounds**; the `docks_surface.tmx` MVP fixture (post-2026-07-14 fishbone-pier/topology redesign, §8.1) realizes **four Compounds (C1 Quayward, C2 Netters', C3 Saltgate Terrace, C4 Gullet) plus 45 hovels** — a whole-district roster of ~350+ actors, the surface geometry's densest sustainable slice, **~13% of the ward** (see `DocksPopulation`'s own Javadoc) — the rest being off-map narrative context. Every figure above the platoon anchor is **(placeholder)** — the derivation, not the number, is the canon-grounded part.

### 2.6 The climb made real — S4 vertical-integrity pass (2026-07-23)

Sprint 4 made the z-profile WALKABLE (sim: baked `ZLinkTable` connectors + `ZRouter`, opt-in
movers — the player, homeward commutes, custody escorts, and the **Saltgate Rise patrol beat**:
the K21 sergeant and the RISE_TOP watch now genuinely walk head z13 → roadbed z12 → foot z11 and
back, patrol route index 3). Sensing/economy/hunts stay same-z BY DESIGN this sprint — the
roof-slums remain outside the law (§2.5's social rule, kept deliberately).

With climbing real, sealed connectors stopped being invisible. The `StairRampPass` validator
(stair pairing + ramp head-room/exit rules) now gates every map regen, and its first run over the
committed district caught — and the S4 world pass FIXED — three authored defects:

- **K01 Weighhouse:** the z12 strongroom lockbox was painted directly on the archive stair's
  head, sealing the customs archive off the ward. Lockbox moved one cell; **the archive above the
  Weighhouse is now reachable canon** (racking, clerks' rest nook, strongroom).
- **C4 Gullet:** the K35 Roost's south wall had sealed the c05/c06 tower's roof access; the stair
  moved one cell clear — the Gullet's roof decks connect to their own condo again (the Roost keeps
  its no-new-door law, §3.1).
- **C2 Netters':** condo c04's door opened INTO its neighbor's east wall — the whole unit (and
  its stair-only upper story) was a sealed pocket, the dominant finding of the S4 3D reachability
  audit (91 actors on hub-unreachable cells at spawn). Its door now opens east onto the Gullet G3
  back-lane (the C4 outer-ring-door precedent): **the Netters' east wing tenants rejoin the ward**.

Remaining unreachable pockets are dominated by DESIGN, not defect: decorative single-story roof
decks (no stair up, intentionally), the fluid-gated dungeon seams, and roof-slum planes whose
same-z isolation is the point until the law/economy layers learn to climb (S5+). The audit rides
`runDocksActors` (`ZReachability`, per-band tables) — regressions are visible on every soak.

### 2.7 The working city + the water gives — S6 live-ops pass (2026-07-24)

Eli's live-ops soak found the ward standing still: 378 laborers shared 151 anchors and the top
9 — every one a SINGLE CELL — bound 177 of them; ~121 more had no work point at all (min
mobility: 1 distinct cell in 2 sim days). The S6 world pass, changelog register:

**Sealed ground unsealed (walkable-but-unreachable, the §2.6 defect class):**
- **K06 timber yard:** the three full-width log-stack rows sealed every aisle south of y38 — the
  yard's own work stand could never be reached. Stack rows now stagger into one aisle circuit; the
  west fence gained a cart gate (150,40–41). Three aisle stations authored.
- **West Garden Court:** sealed since authoring (every door faced the inner court; the shells
  back onto K26/K08 party walls). South garden gate (19,77–78) onto the Walkback path; three
  garden-hand stands bound.
- **Mission garden:** the old (90,88) marker predated K29's relocation onto that lot and sat on a
  Long Store rack wall. The garden is now the strip the Mission's own west garden door opens onto
  (81,73) — commons larder, both garden hands, the mouse den and the cat anchor moved with it.
- **Tarry Jek's berth** was ON the careened hull's planking; moved one row south (150,23,z10).

**The work-point expansion (fix for the monoculture):** the Ropewalk's 50-hand gang now works six
rope-laying stations down the full shed; the King's Bond 28 spread over five aisle/bay stations;
the Long Store — the warehouse where "nothing ever happens" — runs seven rack/dispatch stations;
the Bilgewater Gap market row, quay crate stands, sweep stands (Tarwalk + Saltgate), the
Dawnstalls muster, Pitchfield, the timber-yard aisles and the west garden absorb every previously
work-pointless laborer on its own band (Band B/C surplus joins the terrace/plaza/farm-plot
stands). ZERO laborers still anchor the three old single cells; ZERO still idle at the Mission
bunkroom (the almshouse pool is the ward's casual-labor pool now, as K17's canon always said).

**Carter rounds (16 carters, 3 circuits):** EAST (Long Store dispatch → dock-load east → Bond →
market), WEST (dock-load west → crane → Dawnstalls muster → Salt Row → cooperage → Ropewalk),
TIMBER (yard aisle → Harl's workshop → fishbone spine → Merle's). Multi-stop `serf.carter`
rounds with id-staggered starts (sim S6) — the de-synchronized "own thing" traffic Eli asked for.

**Fishing (S6, "it's the ocean and a port"):** 26 authored spawn zones — 10 small (inshore
shingle, cast from the strand), 10 medium (Pier Row flanks, Merle's channel, the condemned
Wormwood side — hazard flavor), 6 large (the fishbone's deep east channel, finger_03's south gap,
the pier-head open sea). Each zone = 2–3 contiguous open-water cells + one walkable cast stand;
live spots cap at 3/2/1 by size (sim registry). Ten `maritime.fisher` crew two-man the five
fishbone stands — the redesigned showpiece pier, ZERO visits in the S6 48k soak, is now the
fishers' home water. FISH sells at any counter (the S6 buy-side coin faucet) and eats as a meal.
The **42nd notable** joins the roll: **Haddie Longline, the line-fisher** (`haddie`, authored
FISHING 40 — the ward's master of the new craft, the mastery-board floor), bound by anchor onto
the first fisher crewing the finger_03 stand; Merle the waterman gains authored FISHING 30 (the
adept who taught half the pier without meaning to). Both carry `personal.*` bark tables;
`mastery.fishing.*` bands ship with the S5 triple contract.

**Patrol de-conflict (world side):** Ropewynd's route no longer threads the 1-wide y65 gut in
either direction (it rounds the K28 block via the Fenner plaza); the K34 garrison pair beats from
separated anchors. The Tarwalk arcade pinch (48,34)/(52,34) is ACCEPTED as flavor — the S6
sim-side shove etiquette + yield handles incidental meetings in colonnade slots.

All station/stand/circuit/zone cells are walk- and flood-verified on every test run
(`DocksWorkPointsBakeTest`, `DocksFishingZoneBakeTest`) — the §2.6 discipline, extended to work
points and water.

---

### 2.8 The charge and the bond — Trojian tenure (DECISIONS.md, Eli 2026-07-29)

**AMENDED 2026-09-02 (Eli): the duke↔house-owner agreement is called a COVENANT** — the Den Duke owns the land and makes covenants with house-owners to build and farm on it, meant to run indefinitely; the ground penny is the covenant's rent. "Charge" retires from player-facing speech (this section's heading stays for history). **Resolved same day (Eli, verbatim):** *"the Flame holds the plot in trust....FOR the Den Dukes. The mission has lawyers and administrators and keep safe all the covenants."* The trust runs in the dukes' favor. The Mission is the ward's covenant registry — lawyers and administrators keeping every local covenant safe — and the central **HALL OF COVENANTS** is a named future location in another district (Eli, same day): off-map context for this chapter, buildable when its district ships. **Clarified moments later**, Eli verbatim: *"Now the Flame still is the top dog, they just use the DEN DUKES so that they don't have to do the work of landlording the compounds."* So the trust-for-dukes is delegation, not surrender: the Flame remains supreme, and the Den Dukes are its working landlords — the layer that spares the Flame the labor of running compounds. And the working analogy, Eli verbatim: *"The DEN DUKES are like property management companies."*

The ground of Granadad is not property. It is a **charge**: a trust the Priests of the
Flame hold for historical and legal preservation, and let out. Three tiers, and nobody
at any tier owns the earth. The Flame holds every **plot** and will not sell one. A
**Den Duke** holds the charge on a plot — the compound, its wall, its gate, its
courtyard — pays the Flame a charge-rent each quarter, and lets the ground under each
house to that house's owner. **Individuals own their houses outright**, standing on
ground they will never own.

The consequence is the point. A family can own its house free and clear and still owe
the man who rents the earth beneath it, and that man does not own the earth either. You
are not landless; you are ground-rented, and the thing you own cannot be moved off the
thing you do not.

The Church's register of who holds what is **the roll**. A thing is true in Granadad
when it is on the roll.

**The ground penny.** Ground rent falls due each quarter, owed by each house-owner to
the plot's Den Duke. It is never rent on the dwelling — the dwelling is the tenant's
own — only on the earth under it. It is payable in Royals. It is also payable in
yourself.

**Going bondsworn.** A house-owner who cannot find the penny may lease their own labour
to their Den Duke until the arrears are worked off. The tenant becomes **bondsworn**;
the Den Duke becomes their **bondholder**. While the bond runs, the bondsworn's wage is
the bondholder's and their work is the bondholder's yard; in return the bondholder owes
**keep** — board and biscuit, set low. Working the bond out is **discharge**, and the
Flame blesses a discharged debt, which is cheap for the Flame and worth a great deal to
the discharged. This is what Trojian serfdom is: not a caste and not a birth, but a debt
relation dressed as a tenancy, entered voluntarily by people with one asset left. A serf
is not born a serf. A serf is a house-owner who had a bad quarter. (This supersedes the
"'serf' framing placeholder" note in §4.2.)

**The same instrument, three uses.** A Den Duke settles ground rent with it. A
**Craftlord** staffs a shed with it, and the ward has been doing so since the identity
pass without a name for it — Cooper Aldous Stave's "six apprentices bunked in the loft,
the trade's old arrangement"; Salla's "eight seasonal curers bunked in the lofts";
Squall's "six stokers who bunk by the fires"; Dagny's "six haulers bunking rough among
the flotsam". Every bunked-staff line in §4.4 is a bond that has been in the ward since
S1. And a **Guild** acquires competition with it: you do not undercut a rival, you buy
the paper on his hands, and then his output is yours. A bond is a transferable holding —
that is the whole guild mechanic, and it needs no other machinery.

**Canon grounding.** The institution is **(placeholder — invented for v0)**; the novel
names no landlord, tenant, lease, freehold or duke. Two canon anchors carry it. L1481
establishes that land in Trojia is **stewarded**: magic passes "to the next person with
the closest tie to their land's steward", and a descendant of a steward is *recognized* —
land-stewardship is a real Trojian legal and magical category, and it is held in trust
rather than owned outright. That is the rhyme the Church freehold is built on. L1820
establishes debt as a power of the first magnitude: "I do not wish to continue on while
in the debt of another man. It is a power that has broken thrones." Leasing yourself in
lieu of Royals is that line made into an instrument. L2077 (rooms rented from an
innkeeper) establishes that commercial letting exists; L2328 (the squalid suburbs, the
poor fighting over the dumping) establishes the class outcome. §2.8 names the tenure that
produces it.

**The rooftop tier.** A rooftop lodger rents from the **house-owner beneath them**, not
from the Den Duke of the plot. A roof is part of a house and the house is individually
owned, so the roof is its owner's to let. Three consequences, and all three are wanted.
Every mansion-poor house-owner becomes a petty landlord — which is exactly Goodman
Saltgate's authored posture: he does not think about the roof people because they are not
his tenants, they are his tenants' tenants. Roof income is what makes a struggling
house-owner look solvent enough to bear a raised ground penny, so the Duke has an interest
in the roofs he cannot touch. And when a house is taken for arrears, **the roof goes with
it, and the roof people were never parties to the case**: a hearing that saves one family
can turn out six who never spoke. The Flame weighs the tenant. Nobody weighs the lodgers.
The §2.5 rule stands unchanged — rooftops are unseemly for every Trojian except a
presented Wielder — and this is now also an economic fact and not only a social one.

**Who holds the ground in the Docks.** The ruling is that the existing owning family IS
the Den Duke of its own plot; §4.4 already committed to it, and demoting these five to
house-owners under an absentee Duke would throw away authored fiction to import an
off-map actor.

| Plot | Den Duke | Defence, from §4.4 |
|---|---|---|
| C1 The Quayward | **Ceffa Quayward** | "runs the courtyard market her farming tenants stock" — three generations of ground, low pennies, high standing with the Flame. She is the good Duke, which is what makes "grooming an heir at her elbow" the ward's slowest-burning threat. C1 has no rooftop slum: under this model that is not a map fact but a choice by her house-owners not to let their roofs. |
| C2 The Netters' | **Widow Annis Netter** — *and the charge is pledged* | §4.5's `netter-fenner-debt` was authored (S4, 2026-07-23) before this ruling and originally read "signed against the house itself" and "the house stands on his patience" — a contradiction closed 2026-08-09 (task #65; see the reconciliation note below the table), now reading "the charge, not the house" throughout §4.5, §4.7, `histories.json` and `quests.json`. Ruling: what she pledged is **the charge**, not the house. If she defaults, **Fenner becomes Den Duke of the Netters' compound** — a pawnbroker one bad quarter from holding the ground under forty dockworker families. This makes §4.7 THE WIDOW'S PAPER load-bearing rather than decorative. |
| C3 Saltgate Terrace | **Goodman Tarl Saltgate** | "mansion-poor and tenant-rich" is a rent roll with no cash behind it. He is himself in arrears to the Flame, so he petitions most and loses most: the ward's distraint engine. "The terrace roofs above him house people he prefers not to think about" is now literally true — they are not his tenants. |
| C4 The Gullet | **none — the charge is vacant** | The Flame has not re-let it. §4.4: "Rent is not paid in the Gullet, but respects are, and they are paid to Mag." **Gullet Mag** is the Gullet's ground-holder in fact and not in law. A vacant charge is a prize; any actor, including the player, may petition for it. |
| The 45 hovels | **none — this is the glebe** | Church ground never let to anyone, squatted and worked directly, token alms in place of a penny. This explains the Mission's alms traffic, explains why the hovel rows are the only unsigned dwellings in the ward, and produces the good inversion: **the poorest are the least enserfed**. A Duke who wants labour cannot get it from the glebe; he must go to the Gullet, to the Rows, or to his own tenants. |

**Reconciliation note (2026-08-09, task #65) — the Widow's paper/charge.** DOCKS-GAZETTEER
previously carried both readings of the same debt: this section said "the charge is pledged, not
the house," while §4.5's `netter-fenner-debt` and §4.7 THE WIDOW'S PAPER (both authored in S4,
2026-07-23 — five days before this tenure ruling) said the widow signed "against the house
itself." **Sources checked, in the project's own precedence order:** the novel
(`LordOfTrojia-MVP\Lore\Lord of Trojia (indexable).txt`) names no Widow Netter, no Fenner, no Den
Duke and no charge/house tenure of any kind — the only "widow" hit in the whole text is a generic
one about townsfolk fighting to defend their home (L2132), unrelated. The WorldBible is likewise
silent (this whole tenure system is `(placeholder — invented for v0)` per this section's own
"Canon grounding" paragraph above). With the novel and WorldBible both silent, precedence falls to
the most recent invented-design ruling: **Eli, 2026-07-29** (`DECISIONS.md`, "Trojian tenure: the
charge and the bond" row) — *"Individuals own their houses outright, standing on ground they will
never own"* — which this section's own table already applied to C2 ("what she pledged is the
charge, not the house") but which the earlier-authored §4.5/§4.7 prose and the `histories.json`/
`quests.json` raws it was quoting never got updated to match. **Resolution:** the charge/not-house
reading is correct and is now the only reading in the doc — §4.5's table row, §4.7's paper
description, and the two raws records that back them
(`content/raws/names/histories.json:netter-fenner-debt`, the `trouble` stage's `log` line in
`content/raws/quests/quests.json:widows-paper`) all now read "the charge, not the house." The
compound ownership table (`content/raws/compounds/compounds.json`, C2's note: *"The charge is
pledged, not the house"*) and the C2 gate/door plaques (§3.3 below) were already correct — they
postdate the S7 roll and never carried the error. Left untouched, deliberately: the "the house
stands on \[someone's\] patience" turns of phrase elsewhere in `quests.json`'s later stages and the
bark line `gossip.netter-fenner-debt` ("They whisper... The HOUSE, some say") — these describe the
*consequence* of the debt (the house's fate rides on the paper) or are explicitly framed as
possibly-mistaken ward gossip, not a claim about what instrument was pledged, so they do not
contradict the ruling.

Working ground is held on the same terms by **Craftlords**: Foreman Hemp at the Ropewalk,
Ulwer at Pitchfield, Cooper Stave at the cooperage, Salla on Salt Row, Harl at the yard,
Dagny at the Wrackhouse, Squall at the bathhouse, and Keeper Vetch — "Landlord of the
Rows" — who is a house-owner sub-letting hammock-space nightly while paying a work charge
quarterly, which is precisely what §4.4 already says he does.

**Wastrels** own nothing, so nothing can be taken from them; the only thing they can
pledge is themselves. They are the bond pool of last resort, and at the ward's starvation
margin that is not a figure of speech.

**The hearing.** A Den Duke cannot turn a family out. He brings a **petition** to the
Mission, and the plot's charter priest — in the Docks, Father Maell — hears it. The Duke
makes an **offering**; it is an offering and not a fee, and it does not buy the verdict.
The priest weighs, in the Flame's own register of concern for the soul rather than
commercial interest:

- *what the Duke must show* — arrears proved by the roll, and that he offered terms
  before he asked for the ground back;
- *what the tenant may plead* — years kept on that ground, actors under the roof, what the
  household gives at the Mission, honest custom at the counters, and labour already given
  under a former bond;
- *what the priest brings* — his own **faith**, which a well-tended Mission raises and a
  neglected one does not;
- *what the ward brings* — the Flame does not put a family on the street in a hungry
  quarter;
- *what the Duke's own conduct costs him* — a Duke behind on his own charge-rent pleads
  badly, and a Duke known for hard dealing pleads worse.

Six outcomes, and only one of them is eviction:

1. **Dismissed** — the petition refused and the Duke warned; his standing with the Flame falls.
2. **A stay** — one quarter's grace, arrears frozen.
3. **An abatement** — the priest permanently reduces the ground penny. The Duke eats it
   forever. The Flame shaving a Duke's income is the sharpest instrument in the ward.
4. **A bond ordered** — the tenant keeps the house and the Duke takes the labour. A
   court-ordered bond cannot be sold on to anyone else.
5. **Distraint** — the house passes to the Duke. The family is **roofed**: turned out of
   the house and onto a roof deck, or into the Gullet. The lodgers above them go too.
6. **The charge revoked** — available only against the Duke, when his own arrears and
   conduct bottom out: the Flame strips the plot's charge and re-lets it. This is how a
   tenant, or a player, brings a case rather than only defends one.

Two words for the two fates of a defaulter: **bondsworn** (kept the house, sold the
years) and **roofed** (kept the years, lost the house).

**What a Duke does with a distrained house**, in order: install a bondsworn worker who has
nowhere to sleep; sell it to whoever can pay; re-let it at lodging rates to the
highest-standing homeless actor; or let it rot, which is how the Gullet got the way it is.

**Presentation, binding.** None of this is drawn. There is no ownership overlay, no
painted ground and no boundary line. Ownership is reported by the signage register
(§3.3): a compound's gate plaque names who holds the charge, and where the plot and the
house disagree, the house says so. The C2 pair is the teaching case — the gate reads
*"the charge is pledged at Fenner's"* and the Netter mansion door, twenty tiles away,
reads *"hers; the ground is not."* A player standing between the two learns the whole
model without a word of interface.

---

## 3. Establishments (keyed locations)

"Runs it" gives the §4 actor group; K# keys are the Tiled marker ids (§8). Investigation-relevant sites flagged ◆. **Proprietor names are CANON as of the S1 identity pass (2026-07-22)** — every named proprietor below (and one authored head per remaining staffed site) is bound to its real spawned actor in `content/raws/names/notables.json` (§4.4, the Forty Notables); the in-table "(placeholder)" tags are retained only as the original authorship record.

| K# | Name | One line | Runs it | Sim/investigation relevance |
|---|---|---|---|---|
| K01 ◆ | **The Weighhouse** (harbormaster + customs house) | Berth ledger, tariff scales, impound yard behind; the district's truth-database, and everyone in it lies to everyone except the Wielder | Harbormaster **Ottavan Crell (placeholder)** — Shopkeeper group, bureaucrat variant | Clue site 2 (§5). The Wielder-vs-bureaucracy stage: doors open, ledgers open, clerks seethe (immunity canon, L2414) |
| K02 | **Impound Yard** | Seized cargo behind a spike fence; a bored watchman and a dog | Militia Watch + Animal Keeper | Loot/economy texture; the dog notices things people don't |
| K03 ◆ | **The Gilded Gull** | Captains' tavern: charts on the walls, factors doing deals, the good wine | Shopkeeper (landlord **Master Venn**, placeholder) | Rumor tier: manifests, sailings, which ship came in the night of the killings |
| K04 | **The Bilge** | Sailor dive on the Tarwalk: hammocks upstairs, knives checked at the door, mostly | Shopkeeper | Pay-night economy; Wastrel/Serf mixing bowl; brawl seed generator |
| K05 ◆ | **The Lantern Room** | The neutral-ground house — crews and cliques don't fight here, by ancient unwritten law; the landlady hears everything | Shopkeeper (**Mother Sethra**, placeholder) | The information broker. Deference means she TELLS Gabri things she'd sell anyone else (§5.3) |
| K06 | **Harl's Yard** (shipwright) | Slipway, saw pit, timber pond; a hull up on blocks with something wrong about it | Shopkeeper (**Harl**, placeholder) | Hook: what the wrights found inside a hull under repair (dossier pattern) — seed, not MVP content |
| K07 | **The Ropewalk** | A 60-tile-long shed where cable is laid; longest interior in the district | Shopkeeper + Serf labor | Fire-risk chain (dry hemp); long-sightline interior for one great encounter space |
| K08 | **Brann's Chandlery** | Ship stores: lamp oil, biscuit, cordage, two sets of books | Shopkeeper (**Brann**, placeholder) | Smuggler-facing front (gray ledger); lamp-oil = fire accelerant economy |
| K09 | **Pitchfield** (tar & pitch yard) | Cauldrons, tar barrels, a permanent reek; the one place everyone fears fire | Shopkeeper + Serf | THE fire-risk site (§7.3). Flagship-adjacent: tar fire is the district's tavern-fire analog |
| K10 | **Dawnstalls** (fish market) | Dawn auction off the boats; fishwives, gulls, ice from nowhere the player asks about | Serf (fishwives) + Shopkeeper (auctioneer) | Dawn rhythm anchor; "what came up in the nets" rumor tier; salmon to the palace is canon-adjacent flavor (L2351) |
| K11 | **Salt Row** | Gutting sheds, salting tubs, smokehouses; offal gutter to the sea | Serf | Smell, gulls, Animals scavenging; smokehouse = contained-fire texture |
| K12 | **The King's Bond** (bonded warehouse) | Sealed pending tariff, royal padlocks; even the harbormaster knocks | Militia Watch guards it | Bonded vs gray goods teaches the tax regime in one image |
| K13 ◆ | **The Drowned Hold** — THE warehouse | Condemned, east end, half its floor sagging toward the water; officially empty for nine years, and lamplight has been seen under its doors | nobody — officially | **Clue site 3 and dungeon entrance (§5, §6).** Undercellars below the tide line |
| K14 | **Wrackhouse** (salvage broker) | Buys what the sea spits up, no questions; diving hooks and a bell on the wall | Shopkeeper (**Dagny**, placeholder) | Fence tier; mudlark patron; knows the outfall grate's secret (low tide) |
| K15 | **Fenner's Pawn** | Three brass balls of a sort; wage-advance usury in the back | Shopkeeper (**Fenner**, placeholder) | Stolen-goods laundering chain; economy sink |
| K16 ◆ | **The Drowned-Name Wall** (sailors' shrine) | A seawall niche of candle stubs and names scratched for those the sea kept; folk practice, no priest | nobody — Serfs and sailors tend it | **(placeholder folk practice — canon religion is the Divine Light only; this is explicitly non-doctrinal grief-custom, tolerated).** New names appear here before bodies are found: quiet clue surface |
| K17 ◆ | **Mission of the Flame** | Divine Light almshouse: soup, bunks, a disciple always awake; the white garb locals distrust | Priest of the Flame (**Father Maell**, placeholder) + Disciples | Canon-consistent (Divine Light runs alms deliveries in the suburbs, L2420; white garb "not a welcome sight" outside the walls, L2410). Gabri's daytime anchor and report point |
| K18 | **Squall's Bathhouse** | Copper boilers, steam, the only warm floor in the ward; everyone is unarmed and equal in the steam | Shopkeeper (**Squall**, placeholder) | Texture + a socially-flat rumor room (deference is awkward when nobody wears rank) |
| K19 | **The Rows** (flophouse) | Hammock-space by the night; the landlord remembers every face | Shopkeeper | Where crews sleep; where someone didn't come back to their hammock |
| K20 | **Merle's Boats** | Boathouse and waterman's hire; the floor over the water has a section that lifts | Shopkeeper (**Merle**, placeholder) | Smuggler infrastructure: false floor, night tide-runs; alternate late-game surface↔water route |
| K21 | **Saltgate Watch-Post** | The ward's one watch station, at the top of the Rise; notice board and gibbet cage outside | Militia Watch (**Sergeant Vess**, placeholder) | The state's only ambient voice. Watch = order-keepers, not investigators — they haven't looked at the bodies properly and defer the whole matter to Gabri on sight |
| K22 | **Netmenders' Arcade** | Old women, needles, and the district's collective memory under a leaky colonnade | Serf | Ambient-rumor surface; they saw the ship come in; they always see everything |
| K23 | **Cooper & Blockmaker's shed** | Barrels and pulley-blocks; sawdust ankle-deep | Shopkeeper + Serf | Fire chain (sawdust); barrel props for the smuggler cellars below |
| K24 | **The Eel-Pots** | Night food stalls on the Tarwalk, lantern-lit; the only honest light after dark | Serf | Night-rhythm anchor; lantern light profile (§7.2) |
| K25 | **Kennel Row** | Rat-catchers' yard: dogs, cages, the men the city calls when things gnaw | Animal Keeper (**Old Cobb**, placeholder) | The underworld's surface interface — rat-catchers are the natural dungeon guides; Cobb's dog refuses the Drowned Hold's door (clue texture) |

### 3.1 Establishment sizing standard and the K26–K35 roster (Eli 2026-07-13)

**The shop standard.** A "simple shop" = **7×8 tiles (56 total, walls included)**: 5×3 interior
walking/customer space (the room the customer stands in, door included) + a 3×3 storage nook
(one shelf run + a restocking aisle — 2×3 was tried and rejected: no room for both) + a 2×2
sleeping nook for the shopkeeper (one bed cell + one tile of breathing room — home==work, per
the Compound wealth-tier convention, §2.5). This is the baseline scale anchor for every ordinary
shop trade in the ward; taverns scale up modestly beyond it (they need floor for tables and
patrons, not just counter trade); civic/grand sites (Weighhouse, King's Bond, the Mission) scale
up further still; the Ropewalk stays a genuine long shed per its own description below — it is
NOT shrunk to this standard, it is deliberately elongated.

**No two K-sites may share an identical footprint.** Every establishment below is sized
individually against the gazetteer's own descriptive language (grand/civic biggest; taverns
above shop-scale for their trade; ordinary shops at-or-near the 7×8 standard; hovels/niches
smaller still) and checked pairwise against every other site's W×H (as an unordered pair — a
building rotated 90° still counts as a repeat). Implemented in `tools/scripts/gen_docks_surface.py`
(regenerate `content/maps/src/docks_surface.tmx` from it — never hand-edit the `.tmx`); every
K01–K25 footprint was resized to this pass's pinned table (e.g. K08 Brann's Chandlery, the
flagged 14×14 oversized "plain shop" that was identical in size to K05's old footprint, is now
8×8, near the new baseline).

**K26–K35 — new establishments (per Eli's directive, 2026-07-13):**

| K# | Name | One line | Runs it | Sim/investigation relevance |
|---|---|---|---|---|
| K26 | **Sailmaker's Loft** | Net-mending and sail repair; canvas laid out floor-to-wall on slack days | Shopkeeper | Distinct trade from Brann's general chandlery; formalizes the ward's previously-unkeyed sailmaker structure into the roster **(placeholder)** |
| K27 | **The Hardtack Oven** | Ship's-biscuit bakery; one bake-oven, one counter, flour dust everywhere | Shopkeeper | Provisions outbound ships — distinct from Brann's (which only stocks biscuit, doesn't bake it); adds a contained-daily-flame site to §7.3's fire map **(placeholder)** |
| K28 | **The Slop-Chest** | Sailors' clothing and dry-goods; a counter and a few racks, nothing more | Shopkeeper | The plainest shop in the ward, sited by K19 The Rows so crews can outfit near where they bunk **(placeholder)** |
| K29 | **The Long Store** | General dry-goods warehouse: open floor, racking, a foreman's desk nook, no bed | Shopkeeper (foreman) | Storage-dominant, genuinely different in character from K12 (sealed/bonded, civic) and K13 (condemned, decayed) **(placeholder)** |
| K30–K32 | **Long Quay hulls** (*The Kestrel*, *Bregga's Promise*, *The Deep Keel*) | Three moored trade vessels of increasing size, occupying the Long Quay's 3 deep-water berths | — (ambient) | Gives the previously-bare berth anchors visible hulls; a walkable deck each, no interior simulation **(placeholder)** |
| K33 | **Wormwood Pier wreck** (*The Widow's Grief*) | A half-capsized derelict hull under the condemned finger-pier | — (ambient) | Reinforces the pier's existing hazard/condemned texture rather than contradicting it with a pristine ship **(placeholder)** |
| K34 | **Guardhouse** (Militia Watch foot-garrison) | Holding cell, armory nook, watch-room, at the QUAY end of Saltgate Rise | Militia Watch | Fulfills §2.4's own stated pairing ("Weighhouse + watch-post flank the foot and head of Saltgate Rise") — only the head post (K21) was ever authored; this is the foot post |
| K35 | **The Skyrunner's Roost** *(unmarked — no sign, no door on the establishments layer)* | A concealed nook on the Gullet Compound's rooftop-slum deck, reached only through a crawl-gap, not a threshold | nobody — a Skyrunner (villain.skyrunner) presents as an ordinary rooftop tenant | Per DECISIONS.md's Trojian Compounds ruling: rooftops are the burglar/assassin highway precisely because they're socially unseemly. This site must never appear on any discoverable establishments list — that IS the design |

Every W×H figure for K01–K35 is recorded in `gen_docks_surface.py`'s per-site comments; the
rule going forward is the same one applied there: **pin the footprint from the gazetteer's own
descriptive adjectives before writing a single `shell()` call, and check it against every other
named site's footprint before finalizing.**

Street-width note (also this pass): the long uniform-width Tarwalk quay apron and Saltgate
Rise's Band-A leg read as monolithic ("big squares everywhere," alongside the oversized
buildings); both were narrowed to 6-wide along their long middle stretches, keeping 8-wide only
as deliberate plazas (the Weighhouse frontage, outside the Gilded Gull, the quay civic cluster
at the Rise's foot) — see the generator's section-1 comments for the exact bands.

### 3.2 Redesigned topology — the napkin-sketch pass (Eli 2026-07-14)

Eli hand-sketched a rough "DOCKS" napkin map and asked for it as inspiration to redesign the
district's real topology (street backbone + pier/shipyard shape), not a literal tile-by-tile
blueprint. Grounded against the roster and generator above, here is what changed and what was
found to already satisfy the sketch:

- **The road spine needed no relocation.** Saltgate Rise already *is* the sketch's single
  strongest N–S axis — it already crosses Ropewynd (the "lower-middle" road) at its own 8-wide
  plaza and Gallows Row (the "top of district" road) at Band C, and it already splits the ward
  into a denser west cluster (K01, K02, K05, K07–K11, K16, K21–K23, K26, K27) from a more open
  east cluster (K03, K12–K15, K17–K19, K24, K25, K29, K34). No perimeter wall was retrofitted
  around the west cluster — its existing density plus the new Garden Court (below) already read
  as a distinct, older quarter without new geometry risk. The sketch's diagonal road (east
  cluster → bottom-right) was already satisfied by the existing Gullet lane network (G2, the
  Bottom link, G3, Backwall Alley). One point-marker addition: `exit_shambles_east_upper`
  (188,121) mirrors Band A's `exit_shambles_east` for the top road's off-map continuation.
- **The fishbone pier.** The spine's water-ward continuation (x72–79) now runs from Gallows Row
  all the way to the seawall as an 8-wide timber pier deck (z:+11, y1–25 — the previous y25
  seawall-lip row, which had no floor at all, is now part of this authored run), crossed by 3
  perpendicular finger piers (`finger_01/02/03_anchor`) at y9/17/23. The gaps between the
  fingers became the 3 hull slips: **K30 *The Kestrel*** (66,20), **K31 *Bregga's Promise***
  (64,13), **K32 *The Deep Keel*** (63,4) — all three re-sited from their old Long Quay berths
  onto the fishbone, W×H unchanged, their old footprints reverted to plain water. **K33 the
  *Widow's Grief* wreck stays put** at the condemned Wormwood Pier (Pier Row, east) — folding it
  into the new fishbone would have crowded a condemned derelict next to three working hulls,
  undercutting its own "condemned" character. No new light sources on the pier (design law:
  waterline dim, §7.2).
- **West Garden Court** (ambient, no K-site) — the sketch's garden blob + 2 plots, sited in the
  open pocket between K26 Sailmaker's Loft and K08 Brann's Chandlery: two fenced garden plots
  (`west_garden_plot_01/02_anchor`) flanking an open, unwalled courtyard blob
  (`west_garden_court_anchor`) — a shared kitchen-garden for the shopkeeper cluster around it.
- **East market lane** — the sketch's green squiggle is the district's existing Bilgewater Gap
  (x80–131 y50–51), now formalized as a covered market walk with an open gutter (Herring Lane's
  "cosmetic fluid" precedent), marked by 3 stall-awning posts at (90,50)/(105,50)/(120,50).
- **Cache Row** (ambient, no K-site) — the sketch's 3 isolated far-right rectangles, read as an
  unlicensed/off-grid smuggling pocket (no road drawn to them in the sketch = no legitimate
  access here either). Sited at (165–190, 112–115) in Band B, south of the hovel row and the
  goat pen — cheap `dirt` shell construction, no lamps, no door onto any street layer. (The
  first-drafted siting at y101–114 physically overlapped Hovel #11 — caught and fixed by the
  overlap checker described below, not by re-reading the plan text alone.)
- **Hard-lesson compliance:** every relocated/new rect in this pass was checked with a
  from-scratch Python overlap checker (parses every `shell()`/`border()`/`frect()`/`trect()`/
  `cells()` call for every named structure into `(z,x0,y0,x1,y1)` rects, groups them by true
  runtime call order — not source line number, since loops like HOVELS/compound wings/cache
  sheds reuse the same source lines per iteration — and AABB-tests every same-z pair across
  different structures, exempting full bounding-box containment as the documented
  nested-parent case, e.g. a roof-hut inside its own compound's roof deck). Final result: zero
  collisions across 139 structure labels / 318 rects.

Street/waterfront names, K-site roster identity, and every un-mentioned coordinate above are
unchanged from §3/§3.1.

### 3.3 The ward names itself — the place-sign pass (Eli 2026-07-28)

Eli, exploring the shipped district: *"We also need to label buildings! Let's use NES style
black box pop ups with signs (just like in zelda 2 or in early final fantasy games)"*. Until
this pass every name in §3/§3.1 lived only in this document — the baked world knew a
building's walls and its work anchor, never what it was called.

**Where the names live now:** a `place_sign` marker class in `docks_surface.tmx`'s existing
`markers` object layer (authored in `gen_docks_surface.py` §7 and §7b, contract in
`content/maps/README.md`, validated by `MarkerContractPass`). One marker per named site,
placed at the site's own MARK cell, carrying `place` (the sign's words), `what` (the second
line), the site's own FOOTPRINT rect, and `kind`. Every string is this document's own wording,
trimmed — the generator refuses any line over 36 characters or outside plain ASCII, refuses a
sign that drifts more than 2 tiles off its own footprint, and refuses two signs on one cell.

**Signed (40 buildings):** K01–K34, K36, the four Compounds C1–C4 at their gates, and — added by the tenure pass (§2.8) — the Netter mansion's own door, the one house in the ward whose plaque disagrees with its gate's.

**Signed (29 ways) — added in round 2 (Eli: "THE STREETS HAVE NO NAMES ... a player pans the
ward and every road is anonymous"), closing what the paragraph below used to file as open.**
`kind=way` marks a place you travel ALONG rather than go IN; its mark is a kerb FINGERPOST, not
a hanging plaque, because a plaque hangs over a doorway and a street has no door. A way is long
and thin, so it carries several signs, one per segment rect, all saying the same words:

| Way | Signs | Source |
|---|---|---|
| Tarwalk | 6, along the whole waterfront run | §2.3 |
| Saltgate Rise | 4, one per leg (z11 quay, z11 mid, z12 terrace, z13 head) | §2.3 |
| Ropewynd | 2 | §2.3 |
| Herring Lane | 1 | §2.3 |
| The Gullet | 4, through the alley-net (G1, G2, the Bottom link, G3) | §2.3 |
| The Long Quay | 1 | §2.2 |
| Pier Row / Wormwood Pier | 1 each | §2.2 |
| The Beaching Strand | 1 (z10, the strand walk plane) | §2.2 |
| The Outfall | 1, on the seawall above the grate | §2.2 |
| The Fishbone Pier / First, Second, Third Finger | 1 each | §3.2 |
| Flame ground (the glebe) | 3, one at each hovel-band head | §2.8 |

The three finger piers carry §3.2's own numbering (`finger_01/02/03`) spelled out; no other way
name is invented here. The Outfall's sign stands at z11 on the seawall the grate is set into,
because z11 is the plane a player walks and pans — the seam itself stays at z9.

**The wording is checked, not claimed.** Round 1 asserted that every string is this document's
own words and shipped one that was not (Saltgate Terrace's "a cramped compound"). A test now
walks every sign line in the committed map and fails on any word over four characters that
appears nowhere in this file; the only allowed inflection is "condos" for the "condo-like
apartments" of 2.5, named in the test rather than hidden behind a stemmer.

**Which name a reader is told, where places overlap** (a shop's door cell IS a Tarwalk cell,
the Eel-Pots stand ON the Tarwalk, Wormwood Pier is part of Pier Row): the client resolves it
in one written-down order — a mark cell always names its own place; else the nearest footprint;
else the more SPECIFIC place (smaller rect); else a building before a way; else authored order.
Round 1 had none of that and six plaques named a neighbour when pointed at.

**Deliberately unsigned, and it must stay that way:**

- **K35 The Skyrunner's Roost** — §3.1's own ruling: "(unmarked — no sign, no door on the
  establishments layer) … must never appear on any discoverable establishments list — that IS
  the design." A test asserts it never gains one.
- **Cache Row** — §3.2: unlicensed, off-grid, "no lamps, NO door onto any street layer". A
  smuggling shed does not hang a sign.

**Still unlabelled (open, §9-tier):** the ambient sites that have never had a K-key and were
never meant to hang a sign — West Garden Court, the Bilgewater Gap market walk's stall posts —
plus every named place of the OTHER map files of §8.1, which do not exist yet. The hovel rows
have left this list: the individual hovels are still unsigned and always will be, but each band
now carries a glebe fingerpost saying WHY (§2.8 — Church ground, no charge let), which turns an
absence into a statement.
Every named street and waterfront feature of §2.2/§2.3 is now signed (the table above).

**Ownership on the plaques (§2.8, Eli 2026-07-29).** Eli ruled that plot ownership is
never rendered — *"no it doesn't need to be visible, just use the info to populate
signage appropriately"* — so the four compound gate plaques carry it on their second
line, in the register's own terse voice, and one new door plaque carries the plot/house
disagreement:

| Mark | Line 1 | Line 2 | Chars |
|---|---|---|---|
| C1 gate | The Quayward Compound | Ceffa Quayward holds the charge | 31 |
| C2 gate | The Netters' Compound | the charge is pledged at Fenner's | 33 |
| C3 gate | Saltgate Terrace | Tarl Saltgate holds the charge | 30 |
| C4 gate | The Gullet Compound | the charge is vacant; ask Mag | 29 |
| C2 mansion door (new) | The Netter house | hers; the ground is not | 23 |

A house within a compound says something different from the plot it stands on **only
where the two genuinely disagree**. The ward does not sign forty condos; a register names
the gate and the great house and nothing else, which is what a real register would do.
That is why exactly one door plaque is added and not five: at C1, C3 and C4 the gate's
answer is also the house's answer, and a second sign twenty tiles away repeating it would
teach the player that the two lines are the same thing — which is the one idea §2.8 needs
them not to believe.

A third family, legal under §9's "open" tier: one fingerpost at each hovel-band head
reading *"Flame ground; no charge is let"* (30). This is how a player learns the glebe
exists at all — the 45 hovels are the ward's only unsigned dwellings precisely because
nobody holds their charge, and an unsigned row reads as an oversight until something on
the ground says the absence is the point.

Presentation contract, binding: a place name is a way of LOOKING at the ward, not a fact in
it. The signs are never baked into the TROJSAV, never enter sim-core, never feed the world
hasher, and no actor can perceive one.

---

## 4. People — the eight actor groups (RULED BY ELI, 2026-07-12)

The spawning roster IS these groups; each becomes an `Actor` subclass (thin: composed behavior policies + raws-driven stats, DECISIONS.md Actors row). All group *behavior specifics* below are design targets for ACTORS-SPEC.md, **(placeholder)** throughout except where canon is cited. Identity note (DECISIONS.md Identity row): every deference reaction below reads the **presented** identity — Persona-shaped from day one.

### 4.1 Deference master table (reaction to the Wielder, presented identity)

Canon anchor: "complete lawful immunity, no door was locked to the Wielder of the Flame nor action forbidden" (L2414, L2967); but "the white garb of the Divine Light was not a welcome sight in these parts of the city" (L2410). The Docks stages BOTH: deference that opens doors, resentment that colors it.

| Group | To the Wielder | Texture |
|---|---|---|
| Militia Watch | Full deference: never HOSTILE toward Gabri (COMBAT-SCREEN-SPEC §5.3, binding), unlocks anything, answers anything — through gritted teeth | The bureaucrat-seethe surface: compliance logged, resentment accrued (narrative only — Presence is immutable, PROGRESSION-SPEC §5) |
| Serf | Awed, frightened, truthful; may flee the conversation after answering | They tell him things because refusing a Wielder is unthinkable — and then avoid him |
| Wastrel | Defers face-to-face, vanishes after; will NOT initiate crime in his sight; some sell information unprompted | Deference ≠ loyalty: they warn each other he's asking |
| Priest of the Flame | Warm, hierarchical deference; expects reports in return (Minister John pattern, L2414–2428) | The one group with claims ON Gabri |
| Disciple of the Flame | Reverent, eager, follows him around if allowed | Escort/witness resource; can be sent with messages |
| Shopkeeper | Open books, open back rooms, free samples, visible calculation | "No door locked" (L2414) applied to commerce: the gray ledger comes out only for him |
| Animal Keeper | Plain deference; the useful one — hires out dogs and knowledge cheap or free | Old Cobb is the descent's Virgil if asked |
| Animal | None. Animals do not defer. | **The north-star joke made flesh: deference is social; a dog, a tide, and a fire are not social** |

### 4.2 Group dossiers

Each: docks presence · needs/rhythm · idle behavior · reactions (fire/water/crime; Wielder covered above) · FACES-SPEC archetype mapping (v0 set: `guard, cultist, monk, noble, thug, laborer` — extensions flagged).

**MILITIA WATCH** — *(invented; no street watch shown in Granadad; equipment per Trojian infantry canon WB §8: leather jerkin, chainmail for the wealthier, hobnailed boots, spear-dominant)*
- Presence: 4–6 on shift. Static post at K21; one 2-man patrol looping Saltgate Rise–Tarwalk-west by day; they do not enter the Gullet, ever; night presence collapses to the post (dossier day/night pattern).
- Needs/rhythm: shift changes dawn/dusk; food from the Eel-Pots; boredom is the default state.
- Idle: lean on spears, check carts at the Rise chokepoint, feed the impound dog, harass Wastrels within sight of the post.
- Fire: respond, form bucket lines, conscript Serfs — competently for structures, uselessly for tar. Water/flood: rope off, don't enter. Crime: detain or beat per watch raws; brutality normalized, investigation nonexistent — they keep order, they don't solve anything.
- Faces: `guard`.

**SERF** — *(canon-adjacent: the suburb poor of L2328 are the parent texture. The placeholder caste framing is retired by §2.8: a serf is a house-owner who went bondsworn against the ground penny, not a class anyone is born into.)*
- Presence: the crowd. 30–50 by day (stevedore gangs on the quays, fishwives at Dawnstalls, gutting crews on Salt Row, sweepers, water-carriers); drops to a handful at night.
- Needs/rhythm: paid daily in coin, spent nightly in the ward (dossier labor-market pattern): dawn muster → cargo/fish work → dusk pay-out → tavern → the Rows or a cellar bunk.
- Idle: queue, gossip at the Netmenders' Arcade, mend, scavenge the strand at low tide, tend the Drowned-Name Wall.
- Fire: flee, then loot the edges if it's someone else's. Water: they know the tide table in their bones; never caught by it. Crime: see nothing, say nothing — to anyone but the Wielder (§4.1 — this asymmetry IS the investigation mechanic, §5.3).
- Faces: `laborer`.

**WASTREL** — *(invented; Tora's alley-parasite register is the imported texture — "creeping in the alleyways… One would be strangled instantly if they left the safety of the crowd," L426 — that is Tora canon, applied here as placeholder)*
- Presence: 8–15, skewing night. Mudlark kids on the strand at low tide; pickpockets in the day crowd; toughs in the Gullet after dark; one crimp working the Bilge's drunks.
- Needs/rhythm: inverse of the Serfs — sleep by day (the Rows, condemned buildings), work the dusk pay-out and the fog.
- Idle: watch. Wastrels are the district's other information network, the bought one.
- Fire: first to loot. Water: mudlarks profit from low tide, know the outfall grate. Crime: they ARE the ambient crime — robbery, crimping, cellar-cracking; strictly night-and-fog, strictly away from the post.
- Faces: `thug` (adult), plus **extension: `urchin` archetype (placeholder)** for mudlark kids — thug tag-multipliers at child band if the part library supports bands, else fold into `thug`.

**PRIEST OF THE FLAME** — *(canon group: Divine Light ministry, monastery hierarchy, alms in the suburbs, L2410–2428)*
- Presence: exactly one — Father Maell at the Mission (K17). More priests exist off-map (the Cathedral is inside the walls, L2410–2413).
- Needs/rhythm: dawn office, alms at midday, doors barred an hour after dark (he knows what the suburbs are, L2410).
- Idle: ledger of souls fed, letters to the monastery, worry.
- Fire: sees the Flame in it — organizes help, fearless (doctrinally awkward to fear fire). Water: blesses departures. Crime: shelters victims, won't name culprits to the Watch — will to Gabri.
- Faces: `monk`.

**DISCIPLE OF THE FLAME** — *(canon-adjacent: seminary initiates chosen by the Flame, L2413; docks posting placeholder)*
- Presence: 2–3 at the Mission; one always awake (night soup, night door).
- Needs/rhythm: serve, study, sleep in shifts.
- Idle: chores, catechism, staring at the sea (most are suburb-born; one is terrified of it).
- Fire: runs TOWARD it (doctrine + youth). Water: normal fear. Crime: reports everything to Maell, breathlessly. **Special: a Disciple who spots bloodletter sign recognizes it from catechism and does exactly the wrong thing** (see seeds, §4.3).
- Faces: `cultist` (per the shipped `content/art/faces/face-archetypes.json` / FACES-SPEC.md §3.3 amendment, not `monk`) — **extension: `acolyte` tag-multiplier profile under `cultist` (placeholder)**.

**SHOPKEEPER** — *(invented; category per dossier)*
- Presence: one per K-site above (~14 active), living over or behind the shop.
- Needs/rhythm: open at dawn bell (Dawnstalls earlier), shutter at dusk, count coin by lamplight. Stock arrives by quay and cart; each shop has 1–3 supply dependencies (§7.1 economy graph).
- Idle: tend shop, gossip across thresholds, adjust prices when the economy layer says so.
- Fire: THE terror — they own the flammable capital. Bucket-chain instantly; will pay for prevention (fire-watch fees, an economy sink). Water/flood: cellar stock is the exposure; flood = ruin. Crime: protection-shaped silence toward the Watch; itemized grievance lists for the Wielder.
- Faces: `noble` (per the shipped `content/art/faces/face-archetypes.json` / FACES-SPEC.md §3.3 amendment — prosperous/proprietor base, not `laborer`).

**ANIMAL KEEPER** — *(invented; invariant per Eli's ruling: always owns ≥1 Animal)*
- Presence: 3–4. Old Cobb (Kennel Row, rat-dogs), the impound watchman (yard dog), a carter (dray horse) on the Tarwalk day-loop, a goose-woman on Herring Lane.
- Needs/rhythm: animals set it — feeding, working the animal, stabling at dusk.
- Idle: talk to the animal; talk to anyone about the animal.
- Fire: saves the animal first, always — a scripted-feeling scene the sim generates for free. Water: horses balk at flooded fords; dogs swim. Crime: the dog reacts first (see Animal).
- Faces: `laborer`, weathered tags.

**ANIMAL** — *(invariant: always belongs to a Keeper; strays are a spawn-validation error, not a feature — ACTORS-SPEC must enforce)*
- Presence: 1 per Keeper minimum; dogs, a dray horse, geese; gulls are ambience/particles, not Actors **(ruling suggestion for ACTORS-SPEC)**.
- Needs/rhythm: food, the Keeper's proximity, sleep. Leash-follow behavior policy; bounded wander when idle.
- Idle: scavenge Salt Row, sleep in doorways, bark at the tide.
- Fire: flee, loudly — animals are the district's fire alarm. Water: dogs swim, horses panic, geese win. Crime/danger: **animals sense what people don't** — canon precedent: sensing is mutual and instinctive around bloodletters (the hair-prickling scream of instinct, L2339, L2344). A dog refusing a door is this district's canary **(system placeholder: Animal fear-aura response to tagged entities/sites)**. No deference: an Animal reacts to Gabri's smell, not his office.
- Faces: none (no face panel for animals; bestiary art seam instead — **flag for FACES-SPEC**).

### 4.3 Emergent-scenario seeds (group × group)

Sim-pressure seeds, not scripts — each is a state overlap the ACTORS-SPEC behavior policies should make *possible*, Streets-of-Rogue-style. **(all placeholder)**

| Pairing | Seeds |
|---|---|
| Wastrel × Watch | 1. Pickpocket bolts through the fish market; the pursuit knocks over braziers (fire seed). 2. The Watch beats a mudlark at the post; Serf crowd sours, work slows — Gabri witnesses institutional rot firsthand. 3. Crimp drugs a drunk in the Bilge; the "body" is carried past the patrol, and the patrol is paid not to look. |
| Wastrel × Shopkeeper | 1. Night cellar-cracking at Brann's hits the SMUGGLER goods — the loudest silence in the ward; nobody can report it. 2. Protection dispute: shutters smashed at dawn; Fenner knows who, sells it. 3. A mudlark fences salvage at the Wrackhouse that came off a corpse (§5 clue vector). |
| Animal × Keeper (slip) | 1. The dray horse bolts on the Tarwalk at a fire-smell; cargo, stalls, and a Serf's leg in its path. 2. Cobb's best ratter slips down the Drowned Hold breach; Cobb begs the Wielder to get her back — a heart-hook into the dungeon. 3. Geese loose in the Weighhouse: the ledger page count is suddenly relevant comedy. |
| Disciple × bloodletter sign | 1. The night-soup Disciple finds the tide-line body FIRST, recognizes the sign from catechism, and moves it to the Mission for rites — contaminating the scene before Gabri arrives. 2. A Disciple tails a "shadow" into the Gullet alone (canon: the sign means terror deliberately maximized, rent robes, claw wounds, L2337/L2341 — this should nearly kill them). 3. A Disciple preaches the breach openly at the Eel-Pots; panic rumor spreads; night streets empty; the Wastrel economy notices. |
| Serf × tide | 1. Cargo gang works a deep-draft ship against the falling tide; the last pallet is a drowning roll. 2. Strand-scavenging Serf finds §5's second body at low tide — a clock: the tide will take it back. 3. A flooded cellar bunk-room at spring tide; the Rows overflows; tempers at the Bilge. |
| Fire × everyone | 1. Pitchfield ember day: one spark event escalates group-by-group (Animals alarm → Serfs flee → Shopkeepers bucket-chain → Watch conscripts → Wastrels loot → Priest walks in). The district's whole social physics in one scenario. 2. Smokehouse flare on Salt Row blamed on a Wastrel who didn't do it. |
| Watch × Priest | 1. The Watch wants a culprit for the bodies (any culprit); Maell shelters the accused Wastrel in the Mission; standoff at the door only the Wielder can walk through. |
| Shopkeeper × Shopkeeper | 1. Chandlery vs Wrackhouse: salvage undercuts new stores; the gray ledgers compete; one of them tips the Watch about the other's night boats. |

### 4.4 Named NPCs — THE FORTY NOTABLES (CANON as of the S1 identity pass, 2026-07-22)

**Status change:** this list is no longer placeholder. The S1 "Every Soul Has a Name" pass
shipped the Trojian NameForge (every one of the ward's 692 souls carries a deterministic
name/epithet/bio — `content/raws/names/names.json`) and canonized this section's blessed
names as **the Forty Notables** (`content/raws/names/notables.json`): forty hand-authored
identities bound onto the real spawned actors **by spawn site** (anchor key + group + rank,
never raw ActorId — a map regen re-resolves every binding instead of orphaning it). Each
notable carries a 2–3 sentence bio tied to its true sim job/home/relationships; a villain
notable's authored name is its **cover** name (presented-identity convention). Tarry Jek,
blessed here since the first draft but never spawned, now lives on the Beaching Strand
(roster 691 → 692). Binding tests: `DocksIdentityTest`; §9 resolution 8's "bless or rename
freely" was exercised — the original ten stand unrenamed.

**The original ten (unchanged, now canon):**

| Name | Group | Hook |
|---|---|---|
| **Harbormaster Ottavan Crell** | Shopkeeper (bureaucrat) | Meticulous, furious, compliant: his ledger has one erased line, and he will show the Wielder even that — while making him ask for it item by item |
| **Sergeant Vess** | Militia Watch | Relieved, not resentful: dumps the whole bodies matter on Gabri with both hands and a salute |
| **Mother Sethra** | Shopkeeper (Lantern Room) | The neutral ground made flesh; trades in everyone's secrets and gives Gabri's to no one — tells him so to his face |
| **Father Maell** | Priest of the Flame | Runs the Mission; wrote three unanswered letters to the monastery about "something wrong on the water" before the first body |
| **Onna** | Disciple of the Flame | The night-soup disciple; found the first body; hasn't slept since; knows one detail she doesn't know matters |
| **Old Cobb** | Animal Keeper | Rat-catcher; his dogs won't pass the Drowned Hold's door and he's been drinking about it |
| **Tarry Jek** | Wastrel (mudlark) | Sold something off a corpse to the Wrackhouse; the ward's cheapest and best pair of eyes if Gabri thinks to hire what everyone else kicks |
| **Dagny** | Shopkeeper (Wrackhouse) | Bought Jek's find, no questions; her stock room holds clue-adjacent salvage and her silence has a Wielder-sized exception |
| **Harl** | Shopkeeper (shipwright) | Repairing the hull of the ship that came in that night; found scratch-marks inside the hold he's been paid not to mention |
| **Brann** | Shopkeeper (chandler) | Two ledgers; the gray one shows night-oil sold to nobody he'll name — except to the Flame |

**The other thirty (authored this pass; full bios in `notables.json`):**

| Name | Group / site | Hook |
|---|---|---|
| **Master Venn** | Shopkeeper (K03 Gilded Gull) | Careful civilities with Mother Sethra, each certain the other hears more |
| **Fenner** | Shopkeeper (K15 pawn) | Knows who is desperate in this ward — a kind of ledger too |
| **Merle** | Shopkeeper (K20 boats) | Rows for honest coin by day; does not discuss the other hours |
| **Squall** | Shopkeeper (K18 bathhouse) | Hears rank confess to no-rank daily; remembers none of it aloud |
| **Redda** | Shopkeeper (K04 Bilge) | Reads pay-night like a tide |
| **Foreman Cathal Hemp** | Shopkeeper (K07 Ropewalk) | The ward's biggest gang; nothing moves on the west quay unseen |
| **Pitch-Master Ulwer** | Shopkeeper (K09 Pitchfield) | The one man everyone agrees should fear fire |
| **Salla** | Shopkeeper (K11 Salt Row) | Herring pays her in silver and smell |
| **Bondsman Grieve** | Shopkeeper (K12 King's Bond) | The erased line troubles him more than he lets on |
| **Keeper Vetch** | Shopkeeper (K19 Rows) | Remembers every face — and the night any face stopped coming back |
| **Grandmother Withy** | Shopkeeper (K22 Arcade) | The district's memory; decides what seeing is worth |
| **Cooper Aldous Stave** | Shopkeeper (K23 cooperage) | Recognizes his own hoop-marks in the smuggler cellars; keeps that quiet |
| **Sailmaker Luff** | Shopkeeper (K26 Loft) | Can date any canvas in the harbor by its patch-work |
| **Baker Hobb Crumb** | Shopkeeper (K27 Hardtack Oven) | Knows sailing dates better than the Weighhouse posts them |
| **Slops Neddry** | Shopkeeper (K28 Slop-Chest) | Tells a man's ship by his oilskin and a liar by his boots |
| **Foreman Dray** | Shopkeeper (K29 Long Store) | Reported the missing night-watchman twice, then stopped reporting |
| **Captain Ivo Wake** | Serf (K30 *Kestrel*) | At sea the night of the killings and can prove it — which interests him |
| **Captain Wull Bregga** | Serf (K31 *Bregga's Promise*) | His mother's name on the bow and her debt in the hold |
| **Captain Sorrel Vane** | Serf (K32 *Deep Keel*) | A manifest the Weighhouse reads twice; rumor of an erased line reached him |
| **Ceffa Quayward** | Shopkeeper (C1 mansion) | Head of House Quayward; grooming an heir at her elbow |
| **Widow Annis Netter** | Shopkeeper (C2 mansion) | Widowed twice by the sea; sells at the Dawnstalls herself |
| **Goodman Tarl Saltgate** | Shopkeeper (C3 mansion) | Counts harvest baskets the way the banker counts Royals |
| **Master Ondrey Gilt** | Shopkeeper (K36 Counting-House) | Never once robbed — a fact he attributes to arithmetic |
| **Sergeant Brakk** | Militia Watch (K34 guardhouse) | Nine steel cells and a by-the-book escort ledger |
| **Watchman Cull** | Animal Keeper (K02 impound) | Has learned to watch the dog |
| **Herdis the Goatwife** | Animal Keeper (goat pen) | Vess climbs down to talk goats; gossip moves through her pen |
| **Carter Weyland** | Animal Keeper (Tarwalk day-loop) | Knows the weight of every crate — including the ones he was paid not to weigh |
| **Mad Tolley** | Wastrel (K13 Drowned Hold) | Saw the lamplight; stopped telling people because of how they looked at him |
| **Gullet Mag** | Wastrel (C4 ruin) | Rent is not paid in the Gullet, but respects are — to Mag |
| **"Finch"** | Wastrel (Gullet roof decks) | A quiet tenant the Watch has never had reason to write down — no one has *(cover identity; see K35)* |

### 4.5 The Stories Between Them — authored micro-histories (CANON as of the S2 world pass, 2026-07-23)

Fifteen hand-authored feuds, debts, romances and pacts among the Forty Notables, shipped as data
(`content/raws/names/histories.json`) and realized at bake as **real RelationshipRegistry edges plus a
bio-addendum sentence on each side** — so the character sheet reads the story, the bark selector greets
the pair by it, and the gossip tables (`content/raws/barks/barks.json`, `gossip.<historyId>`) tell it on
the street. Parties are bound by notables.json id (spawn-site keyed, never raw ActorId). Edge realization
uses the current append-only RelationshipKind vocabulary: feud → NEIGHBOR, debt → MENTOR (creditor →
debtor), romance/pact/secret → FRIEND; RIVAL/DEBTOR/ROMANCE proper are flagged to sim-core for a future
append, at which point the file migrates values without reshaping.

| History id | Kind | The story in one line |
|---|---|---|
| `brann-dagny-grayledger` | feud | Brann's manifests keep surfacing in Dagny's Wrackhouse with the labels sanded off |
| `fenner-jek-hook` | debt | Fenner holds paper on every treasure Tarry Jek pulls from the strand |
| `fenner-neddry-paper` | debt | The Slop-Chest's stock past the third hook is quietly Fenner's — Neddry signed in a bad winter |
| `netter-fenner-debt` | debt | The Widow Netter signed quiet paper against the charge, not the house, after the boats were lost |
| `vess-venn-grudge` | feud | Sergeant Vess's clean cases keep dying in the Gilded Gull's back room |
| `gilt-crell-erasure` | secret | One Weighhouse number never happened; Crell's erased line ends in Gilt's blotter |
| `harl-quayward-silence` | pact | House Quayward pays Harl's yard a whistling-wage for midnight lighters |
| `netter-saltgate-wall` | feud | Two spans of party wall, twenty years of lawyers, two proud houses |
| `finch-mag-loyalty` | secret | Gullet Mag asks the quiet tenant no questions he'd have to answer with lies |
| `vess-brakk-rivalry` | feud | Two sergeants, one captaincy coming; Saltgate reports against guardhouse cells |
| `cobb-cull-line` | feud | A pup mis-kenneled twenty years ago; the feud outlived the dog |
| `sethra-maell-ember` | romance | Promised once, before the Flame claimed them for different vigils |
| `onna-jek-tideglass` | romance | Tide-glass on the Mission step; the soup runs thicker those days |
| `salla-stave-barrels` | romance | Salt Row orders more barrels than fish; the cooper delivers each one himself |
| `luff-redda-lamp` | romance | The Loft's lamp burns late whenever the Bilge's does |

The same pass ships **faction leanings** (`content/raws/factions/leanings.json`): fifteen per-actor
standing seeds where job→faction membership is too coarse — Temple-devout Captain Wake, Merchant-hostile
Mag and Jek, Watch-adjacent Grieve/Gilt/Cull, the Bilge and the Gull leaning away from the law. Bars
guard: negative Watch seeds stay above −20 (below Barter's surcharge band, far above refusal), so no
authored leaning can move food access or the starvation bars. And the **bark text tables** land
(`content/raws/barks/barks.json`, 170 tables / 500 rows): full greet coverage over the nine presented job
families × six attitudes with time-band refinements, the six mood-override tables, personal lines for all
Forty Notables, and one gossip table per micro-history — validated against BarkSelector's key vocabulary
by `DocksBarkContentTest`.

### 4.6 THE VANISHED CLERK — the first authored quest (CANON as of the S3 world pass, 2026-07-23)

The game's first authored quest, grown out of the `gilt-crell-erasure` micro-history (§4.5): a
counting-house clerk vanished the night one line was scraped from the Weighhouse ledger. Data:
`content/raws/quests/quests.json` (stages/triggers/effects), `barks.json` `quest.vanished-clerk.*`
(the talk-surface beats), bake gates in `DocksQuestBakeTest`, played end-to-end in
`DocksQuestWalkthroughTest`.

**The clerk (canon; text, not an actor).** **Tam Sedge**, junior copy-clerk of the Royal
Counting-House (K36), in Master Gilt's pay, lodged in his aunt's rooming house on the counting-row
four doors west of the hall. Nephew of Widow Maren Sedge (his father's sister). Habit — taught to
him by Harbormaster Crell, whose tariff papers he sometimes copied fair: he kept a private
fair-copy of everything he inked. The night the erased line was scraped he left after supper with
his coat and pen-case, was last seen on the quay wall walking toward the Weighhouse, and was never
seen again. He **never spawns** (roster stays 692): he is his locked desk in the hall, the torn
ledger leaf inside it, his paid-up room, and the people who remember him. **Deliberately open:**
the quest recovers the *line*, never the *man* — what happened to Tam Sedge is unanswered canon,
reserved for a future pass.

**The 41st notable.** `sedge` — **Widow Maren Sedge, the clerk's landlady** — joins the Forty
(the roster is now forty-one; `DocksIdentityTest` pins her). She binds an EXISTING lodger body:
the staff-lodging dwelling at map `{146,53}` (z:+11) is promoted to the named site
`CLERKS_ROOMING_HOUSE` / register name "Sedge's rooming house" — no map regen, no new actor. She
works Harl's yard by day, keeps lodgers by night, and keeps Tam's room paid, swept and lit. This
folds the S2-cut kinship/house depth in at quest scale; the wider worried-household cast stays cut.

**Who knows what (the rumor stage's knowledge domains, `quest.vanished-clerk.rumor.*`):**

| Notable | Domain | The fragment they hold |
|---|---|---|
| Onna | the Mission night-pot | Tam ate there Firstdays; the last night he kept looking toward the Weighhouse |
| Tarry Jek | the Beaching Strand | a brass cuff-button a week later; the last sighting — quay wall, papers, fast |
| Dagny | the Wrackhouse ledger | no body ever logged; a salvage chit in his hand for a crate never claimed |
| Widow Sedge | the rooming house | his name; the pen-case he took and the lamp he didn't; Crell asked twice, the Watch once |

**Structure (all existing verbs):** rumor (talk any of the four) → Crell at the Weighhouse →
into the Watch-gated hall (present a Watch face / dash the 12-tick grace / pickpocket Gilt's key)
→ the drawer (keyed = draw-free; else streetwise+WIT pry vs lock 12) → the choice. Three endings,
each a permanent world-read: **Crell** (Watch +25 / Merchants +15, FRIEND Crell, Gilt holds a
directed GRUDGE — his greeting goes hostile forever), **Gilt** (40 Royals seized-what-exists,
Watch −20 / Temple −15, FRIEND the King's banker), **Finch** (Skyrunners +30 / Watch −10, FRIEND
the quiet tenant — the only thing that can warm his greeting).

**S3 world-pass cuts (declared):** no new micro-history edges and no faction leaning for sedge
(both would touch bake sim-state and move the tick hash; her ties live in bio/barks/this section);
no notable for the clerk himself (he is text); `personal.*` tables stay runtime-unselected ambient
content *(cut RESOLVED by the S4 rumor verb, §4.8)*; the rooming house names one cell, not a new
fixture (the room itself is prose).

### 4.7 THE WIDOW'S PAPER — the second authored quest (CANON as of the S4 world pass, 2026-07-23)

The second authored quest, grown out of the `netter-fenner-debt` micro-history (§4.5) — and the
proof the S3 quest engine is a general machine: **zero engine edits** (the whole quest is
`quests.json` data, one append-only `ItemKinds.DEBT_PAPER` constant, and bake bindings). Where the
Clerk is an investigation, this is a **judgment/leverage quest** — the player decides what a debt
is worth and to whom. Data: `content/raws/quests/quests.json` (`widows-paper`), `barks.json`
`quest.widows-paper.*`, bake gates in `DocksQuestBakeTest`, played to all three endings in
`DocksWidowsPaperWalkthroughTest`.

**The paper (canon; an item, not a person).** After the Netter boats were lost, **Widow Annis
Netter** signed quiet paper at Fenner's window **against the charge, not the house itself** (§2.8's
tenure ruling — the widow owns her house outright; what she pledged was the ground-charge under
it). Fenner has never once
demanded payment — the holding, not the collecting, is the profit: half the east quay watches how
the Netters are handled before signing anything themselves. The paper lives in the strongbox
behind his cage (K15's back room, the authored strongbox furniture at map `{127,57}`).

**Structure (all existing verbs).** Hook: talk to the widow herself, Grandmother Withy, or Herdis
(the ward's two wide ears, §4.8). Then three acquisition routes into one `holding` stage:
**crack** the strongbox (cracksmanship+WIT pry vs lock 13, cooldown-gated — the pawn shop is a
policed Trader zone, so the box answers to a Trader face or quick nerves), **buy** it (talk to
Fenner carrying Royals; his price is thirty, counted seize-what-exists per coin), or **let him
fold** (`standing_at_least` Merchants 20 on the PRESENTED face — Bregga's authored leaning is the
proof face; Fenner wants no quarrel with the Guild). Three endings: **the widow** (Dockhands +25 /
Merchants −15, FRIEND Annis, Fenner's directed GRUDGE), **Fenner's buy-back** (25 Royals
seize-what-exists, Merchants +15 / Dockhands −20, FRIEND the pawnbroker, the widow's directed
GRUDGE), or **keep it** (`after_ticks` 1500 — *sitting on the paper IS the choice*, and the
journal objective says so out loud: Skyrunners +15 / Merchants −10, Fenner's GRUDGE, no friends —
leverage held is leverage earning).

**S4 world-pass declarations:** the bought stage's thirty repeated `give_item royals` effects ARE
the purchase price (the engine has no pay-a-party effect; declared in the raws' own notes —
collapse to one effect if sim-core ever grows it). Fenner's pocket is topped to 40 Royals at bake
(the Gilt precedent) to fund the buy-back. The paper cannot be destroyed (no such verb): the keep
ending leaves it physically in the keeper's coat, which is the fiction.

### 4.8 THE RUMOR VERB — ask-topics and knowledge domains (CANON as of the S4 world pass, 2026-07-23)

S2 authored the ward's stories; S4 makes the ward able to TELL them. Sim's S4 topic seam
(`BarkSelector.selectAsk`) serves a speaker's own `personal.<notableId>` monologue or a
`gossip.<historyId>` story, rotating deterministically on a pinned presentation lane — sim-silent,
draw-free, twin-identical. The WORLD side is **`content/raws/rumors/rumors.json`**: per-history
**knowledge domains** — who can gossip what beyond the two parties (who always know their own
story). Compiled at bake by `AskTopicsBake` into per-actor topic lists
(`DocksPopulation.askTopicsOf`), which is the exact read the client's ask surface makes.

Domain logic (authored from §4.4/§4.5 canon): **Herdis** ("gossip moves through her pen") and
**Grandmother Withy** ("decides what seeing is worth") are the ward's two wide ears, on most
public stories; **secrets stay tight** (`gilt-crell-erasure` is speakable only by Widow Sedge and
Finch — the landlady who lost her lodger and the roofs that bank what bankers bury);
**romances travel through the counterpart trades** (Salla and Luff can each tell the other's);
watch-internal feuds circulate through the watch-adjacent keepers (Cull, Grieve, Redda's taproom).
The reachability gate is `DocksAskTopicsTest`: **zero dead topic tables** — every authored
`personal.*`/`gossip.*` table is provably served by some (speaker, tick), both directions.
The un-storied notables (Ulwer, Hemp, Vetch, Weyland, Dray...) keep personal monologues but no
gossip; growing the history pile 15→~30 INTO this now-live channel is the declared next authoring
pass, not this one (channel first, then breadth — the S2 dead-table lesson).

### 4.9 THE WARD'S MASTERS — authored starting mastery (CANON as of the S5 world pass, 2026-07-24)

The Sprint-5 directive ("skills affect everything, everyone levels") gave every civic job a
trainable trade (§`PROGRESSION-SPEC.md` §2 rows 17–18 + the job training map). This section is
the other half: **the ward's veterans START as what their bios claim** — 37 of the 41 notables
carry authored starting skills (`notables.json` `"skills"` maps, seeded onto the live
`SkillTrackRegistry` at bake by `NotableSkillsBake`; masters ~30–50, journeymen ~10–25, levels
placeholder pending Eli's blessing pass). Ordinary souls start 0 and earn it through work —
in a long soak the ward grows its own next generation of these names.

Bands (the frozen bark vocabulary, `mastery.<skillId>.<band>`): **novice** 1–9, **adept**
10–29, **master** 30+.

**The masters (level 30+), by craft:**

| Craft (skill) | The ward's best | The rest of the bench |
|---|---|---|
| **Kit-Keeping** | Grandmother Withy **50** — no hand on the quay splices like the Eldest needle's | Harl 45, Cooper Stave 45, Foreman Hemp 40, Sailmaker Luff 40 |
| **Seacraft** | Captain Sorrel Vane **50** — deep water made him careful, the tariff scales made him exact | Captain Bregga 40, Merle the waterman 40, Captain Wake 35, Harl 30 |
| **Streetwise** | Mother Sethra **45** — trades in everyone's secrets, gives nobody's away | Crell 40, Fenner 40, Sergeant Vess 35, Widow Netter 35, Venn 30, Redda 30, Jek 30, Dagny 30, Sergeant Brakk 30 |
| **Fieldcraft** | Old Cobb **40** — the city calls him when things gnaw | Herdis 35, Goodman Saltgate 30, Carter Weyland 30 |
| **Channeling** | Father Maell **40** — the Mission's flame has never once gone out on his watch | Onna 12 (journeyman, rising) |
| **Mixtures** | Pitch-Master Ulwer **35** — cauldrons, cures and a permanent reek | Salla 20 (brines and smoke) |
| **Skyrunning** | *"Finch" **50*** — the ward does not know it has a master; his sheet is on the TRUE body, behind the cover *(see K35)* |

**Authoring rules (binding for future grants):** a grant needs a bio that already claims the
craft — the number agrees with the fiction or the grant does not ship. Deliberately unseeded:
**Squall** (hears everything, *remembers none of it aloud* — his mastery is the not-keeping),
Crumb and Neddry (their crafts have no skill row yet — no fake grants), Mad Tolley. Rivalry
color for the masters' bench (Withy/Luff needle-feud, Stave's apprentice pipeline) is queued
for the histories 15→~30 authoring pass (§4.8), not minted here.

---

## 5. THE OPENING INVESTIGATION (scene-level)

### 5.1 Canon frame and the honest adaptation note

Canon's breach arc: the Flame calls Gabri, event-driven and directional (L2420, "the call grew stronger…"); the impossible-breach thesis — "no bloodletter can enter the Trojian territory" (L2422); bloodletter sign as a readable forensic language (§5.2); the trail leads DOWN (Zradist dens in the sewers via a grate, L2345). The MVP opening **precedes and mirrors** the canon abbey beat rather than replacing it: something ELSE came in first, by sea, weeks before the novel's Part One — a lesser vector, not Zradist **(placeholder creature; preserves canon's timeline and the abbey scene for post-MVP content)**. Consistency guards: the Flame's guidance stays event-driven, never at-will divination (canon shows exactly one call on page — dossier §E note); the breach thesis is why a single body at a dock is a Wielder matter at all.

### 5.2 The hook

Two nights ago a body came up against the outfall grate at low tide — a stevedore, robes rent, claw-penetration wounds, bled far past what the wounds explain, face fixed in terror (bloodletter sign per canon: L2337, L2341 — terror deliberately maximized before feeding). Onna found it doing night rounds and the Mission took it in for rites. Last night the Flame stirred Gabri awake — a directional call toward the waterline, faint, gone by morning **(placeholder event, canon-patterned on L2420)**. Sergeant Vess, out of his depth and glad of it, posted the matter to the monastery; Gabri arrives at the Docks at dawn with a passport, white garb, and the only authority in the ward that everyone answers.

### 5.3 How deference gates information (the design law of this game's investigation)

**People TELL the Wielder things. The investigation is never persuasion — it is knowing WHERE to ask.** No dialogue-skill checks exist; the gate is geographic and social-topological: which door you've found, which group's knowledge-domain you've realized is relevant, which name you've heard. Serfs answer and flee; Shopkeepers open the gray ledger; the Watch unlocks the impound; Wastrels must be FOUND first (finding them is the puzzle — deference doesn't help you locate someone hiding from you); Animals can't testify but react (Cobb's dogs). The bureaucrat-seethe texture: information is never refused, but it can be surrendered maliciously literally — Crell answers exactly what is asked, so the player must learn to ask better questions **(interaction design placeholder for the G-track)**.

### 5.4 The three surface clue sites

1. **The Mission's back room (K17)** — the body. Readable sign (canon forensic set): claw penetration, catastrophic blood loss, rent clothing, terror rictus; and on the flagstones where it lay overnight, a residue trace — black, tacky ichor (dead-bloodletter marker, L2979) that shouldn't be there if the victim merely died. Onna's unknowing detail: the body was ABOVE the grate, inside the outfall — it came from the sewer side, not the sea. Points to: the outfall (but the grate is corroded shut… from outside).
2. **The Weighhouse ledger (K01)** — the ship. One arrival matches the timeline: a grain coaster from across the sea **(placeholder — sea trade canon-plausible per Devin's origin, L2406)**, berthed three nights, sailed on the dawn tide after the killing. The erased line: a cargo item struck from the manifest after inspection, initialed by a clerk who has since stopped coming to work. Crell surrenders everything, seething. Points to: where the struck cargo went — carted east, to a warehouse that is officially empty. Harl's yard corroborates (scratch-marks inside the repaired hold — something rode in that hull, L-pattern: entry without forced entry, slides through cracks "like a snake," L2335).
3. **The Drowned Hold (K13)** — the trail. Lamplight seen under the doors of a nine-years-condemned warehouse; Cobb's dogs refuse the threshold; Tarry Jek (if found — the Wastrel-locating sub-puzzle) saw men carry crates in by night and "a thin fellow walk in through the gap no man fits." Inside: smuggler occupation debris (recent, abandoned in a hurry), a second body — a smuggler this time, same sign, hung by the feet (the mutilation signature escalating toward the canon crypt-guardian display, L2706, deliberately quoted-by-the-monster) — and the sagging floor's breach into the undercellar. The descent begins.

**Structure note:** sites 1–2 are parallel (either first); both point to 3; 3 is gated only by finding it (the Gullet at night is the physical danger tax — fragile Gabri among Wastrels who don't recognize him in the dark: deference requires RECOGNITION, the north-star fence in miniature).

### 5.5 The descent

The undercellar breach (K13, z11→z10) is the surface/dungeon seam. The trail is physical and canonical in language: ichor traces, drag marks, terror-dead vermin, and cold — each level reads as "it went down." Every third building COULD do this (dossier lesson: descent as integrated infrastructure); the MVP scripts one entrance and hints at two more (Merle's false floor K20, the outfall grate K—§2.2) for post-MVP delving texture.

---

## 6. Starter dungeon (locked chain: smuggler cellars → sewer outfall → drowned structure)

Three z-levels under the east end, each ~one 32×32 chunk footprint expanding downward **(all placeholder; only sewers L2345 and the distant royal crypts L2703+ are canon undergrounds — the crypts are near the Inner City, NOT here; this structure only gestures toward them)**. Threat calibration: the canon ladder's bottom rungs — vermin, desperate men, environment, and at the very bottom one taste of the real ladder. Fragile Gabri: flee is a first-class verb (COMBAT-SCREEN-SPEC §4.5), surprise kills (§1.4), and the environment is the boss.

### L1 — The Undercellars (z10) — *men and rats*

- **Character:** smuggler-cut cellars linking three surface buildings' foundations (Drowned Hold, Brann's back-cellar, a collapsed third). Dry brick and dirt west, seeping wet east. Barrel mazes, a contraband cache (the struck cargo, breached and empty — whatever it held let ITSELF out), a cold firepit, bedrolls for six, five sets of gear.
- **Beats:** (1) entry shaft + rat skirmishes (tutorial combats, terrain tag `interior`); (2) the cache room — investigation beat: the crate is scratched from the INSIDE (mirrors Harl's hull); (3) the holdout — the smuggler crew's last man, half-mad, barricaded: the MVP's first human encounter and first deference subversion — he doesn't recognize the Wielder in the dark and attacks (or, approached with light, surrenders and TELLS everything: the player's first taught choice between light-as-safety and light-as-warning); (4) the tunnel down — smuggler-cut stair toward the sewer level, marked with their tide-chalk.
- **Threats:** rats (2–4), the holdout (1, weak, crossbow), rotten floor tiles (fall to L2).
- **Texture:** lantern-warm browns in the black; dry → damp gradient; first darkness deeper than street night.

### L2 — The Outfall Junction (z9) — *the tide is the boss*

- **Character:** brick sewer galleries converging on the seawall outfall (canon anchor: sewers under the city, grate-entered, L2345). The tide clock rules: at high tide the outfall arm floods to the crown (impassable, drowning-real); at low tide it drains to shin-deep. FLUID lane showpiece (§7.4).
- **Beats:** (1) junction chamber — three arms: outfall (west, tidal), city-drain (south, barred by ancient bars, faint air from beyond: the off-map sewers toward the Inner City — narrative pointer, permanently sealed in MVP); collapse arm (east, down to L3); (2) the den — a scraped nest above the waterline, fish and rat bones, ichor smears: it slept here (canon behavior quote: dens in sewers to "rest and recuperate," L2345); (3) the second-victim alcove — the missing customs clerk, sign complete; his satchel holds the struck manifest line (paper clue closing the Weighhouse thread); (4) the tide gauntlet — reaching the east collapse requires the low-tide window or a swim-and-pray.
- **Threats:** drowning (the honest killer), sewer vermin swarms, one crazed hermit-wastrel who lived down here until two weeks ago and now won't stop whispering about "the wet man" (information, or a knife in the dark if startled — surprise rules).
- **Texture:** black water with lantern-cone reflections (luminous-on-black flagship imagery); sound design hooks: drip, surge, the grate's boom at tide-turn.

### L3 — The Drowned Structure (z8) — *the crypt edge*

- **Character:** the collapse arm drops into something older than Granadad's port — cut-stone foundations, a sunken colonnade hall, half-flooded, of a predecessor settlement **(pure placeholder — canon is silent on pre-Granadad ruins)**. Materials shift: brick → granite ashlar; and a cold red glow from a cracked wall-socket — a single dying **glowstone** (canon material: "eerie red light," unattended for ages, L917; its presence here placeholder) — the level's only non-carried light.
- **Beats:** (1) the colonnade — flooded aisles, dry spine, drowned-hall dread; (2) the display — the thing's larder/warning: a corpse hung by the feet, mutilated in the crypt-guardian signature (jaw, ribs — L2706's language at minimum-viable horror); one reanimated drowned corpse as guardian that wakes at light/proximity (canon trap-guardian behavior, L2708–2713) — the MVP's hardest fight and fully fleeable; (3) the bottom — **the hook, not the resolution (placeholder, needs Eli):** a fresh-scratched mark on the oldest wall — the mark of the Y'marr (canon sign, L2421) — above a gap in the stones the size of a crawling man, breathing cold air from the dark toward the Inner City… and the crypts (L2703). Gabri can't follow (gap too small / flooded beyond — hard gate). What he takes up: the manifest page, the mark's rubbing, and the thesis that should be impossible: *something crossed the sea into Trojian territory* (L2422). Report to Father Maell → letter to Minister John → MVP narrative close, sequel hook armed.
- **Threats:** the guardian (1, slow, relentless, water-immune — flee across flooded aisles is the intended solve for a weak Gabri), cold-water exhaustion **(system placeholder)**, darkness itself.
- **Texture:** red glowstone vs Gabri's white-gold Flame light in black water — the art register's thesis statement. Materials on-palette: granite, brick, water, ash, glowstone (all in MATERIALS-CANON §1).

---

## 7. Sim hooks

### 7.1 Economy sites (macro layer)

- **Produces:** fish (Dawnstalls → Salt Row preserved; S6 adds live line-fishing — FISH minted at the harbor's spawn-zone spots, sold at any counter via the buy-side, the citizen coin faucet), salt goods, cordage (Ropewalk), barrels/blocks (K23), tar/pitch (Pitchfield), repairs (Harl's), salvage (Wrackhouse).
- **Consumes:** timber (into Harl's, from off-map by sea), hemp (Ropewalk), grain/oil (Brann's, Eel-Pots), coin (the daily wage loop: quay → pay-out → taverns/Rows/Fenner's, a closed circulator the macro layer can run whole).
- **Interface flows (off-map):** imports up Saltgate Rise to the Inner City; tariff skim at the Weighhouse; smuggler leakage bypassing it (Merle's, the gray ledgers) priced ~10% under official (dossier pattern, placeholder rate).
- Chunk summaries carry these as the ECON section's site list **(mapping to ARCHITECTURE §9 ECON placeholder)**.
- **Overland share (Eli, 2026-09-02):** the wharf is ~75% of GDP; the remainder arrives overland by caravan and by drake-back trader **(no overland trade sites on the Docks map — narrative context, entering play only through the off-map interface flows above)**.

### 7.2 Light profile (the luminous-on-black star)

- **Ambient:** fog off the water most nights — depressed ambient tiers, shortened sightlines **(fog system placeholder)**; moonless canon-dark suits the register.
- **Sources:** Eel-Pot lanterns (warm points along the Tarwalk), tavern windows, the Weighhouse signal mast lamp, the Mission's night lamp (doctrinal: the Flame is kept lit), Watch-post brazier, Pitchfield's banked cauldron glow (ominous red), the drowned glowstone (L917 red, dungeon L3), and Gabri's own light — the Flame's blinding radiance is canon combat kit (L2339–2341).
- **Design law:** up-slope bright, waterline dim, Gullet black; the district teaches light = safety, then L1's holdout beat teaches light = announcement.

### 7.3 Fire risk map

| Tier | Sites | Notes |
|---|---|---|
| Extreme | Pitchfield (tar, pitch, open cauldrons) | The district's flagship-fire candidate; getilia-soaked trudgeon fence around it **(canon material behavior — fireproof, L1083; placement placeholder)** as the sim's own firebreak |
| High | Ropewalk (dry hemp), Cooper's shed (sawdust), Salt Row smokehouses (contained flame daily), Brann's (lamp oil) | The chained-ignition corridor along Ropewynd |
| Medium | Taverns, the Rows, thatch roofs up-slope | Standard oak/thatch raws (MATERIALS-CANON §1.10–1.11) |
| Low | Quays and strand (wet), stone Weighhouse, the Bond (brick), flooded cellars | Wet quays are the natural firebreak line — fire wants to run east–west along Ropewynd, not north into the water |

### 7.4 Fluid features

- **Tide:** harbor water surface oscillates z10 ↔ z9 on a fixed deterministic cycle **(period placeholder; must be save-stable)** — gates the outfall, the mudflats, under-pier scavenging, and dungeon L2.
- **Tide grates:** the Outfall (K–§2.2) and two storm-drain grates on Tarwalk (street grate = canon sewer access image, L2345).
- **Flooded cellars:** east-end cellars flood at spring tide; the Drowned Hold's undercellar east rooms stand shin-wet permanently (L1 texture); dungeon L3 is permanently part-flooded.
- **The offal gutter** (Herring Lane → sea): a surface fluid ribbon, filth texture per canon suburb register (L2328) — cosmetic fluid, sim-cheap.

---

## 8. Tiled authoring plan

### 8.1 File breakdown

| File | Size | z-levels | Content |
|---|---|---|---|
| `maps/docks_surface.tmx` | 192×128 | z8–z15 (8 layers) | The whole ward: terrain, buildings (1–2 stories), quays, water at both tide marks (low-tide lane baked as metadata, tide handled by sim) |
| `maps/docks_under_L1.tmx` | 64×64 | z10 | Undercellars (overlaps surface footprint east end; importer stitches by world offset) |
| `maps/docks_under_L2.tmx` | 64×64 | z9 | Outfall junction + sewer arms |
| `maps/docks_under_L3.tmx` | 64×64 | z8 | Drowned structure |
| `maps/interiors_*.tmx` | as needed | — | Only if the importer wants big interiors (Ropewalk, Weighhouse) as separate stamps; default: inline in surface file |

Importer contract: emits TROJSAV at tick 0, byte-deterministic (ARCHITECTURE §9). Underground files occupy the same world chunks as the surface file's low z-layers — **ruling needed: one merged 16-z file vs. the split above; split recommended** for authoring sanity, importer stitches.

Residential blocks within `docks_surface.tmx` follow the Compound typology (§2.5), not detached buildings — author them the way `content/maps/src/compound_block.tmx` already does (courtyard-farm center, condo/mansion ring, rooftop-slum layer), not as one-lot-per-household stamps.

### 8.2 Layer & marker conventions (extends F2's TMX reader conventions — reconcile with `docs/art/TILE-ART-SPEC.md`)

- **Tile layers:** `z<k>_material`, `z<k>_form` per z-level (material id = raws id string via tileset property).
- **Object layers:**
  - `establishments` — one rect per K-site, props: `key` (K01…K25), `name`, `group` (owner actor group), `door` points.
  - `npc_spawns` — points, props: `group` (one of the eight), `named` (optional NPC id from §4.4), `schedule_anchor` (home/work/night refs by K-key).
  - `clue_sites` — points/rects, props: `clue_id` (C1–C3 surface, D1–D6 dungeon), `stage_gate` (which prior clue unlocks visibility of the interaction, not the geometry).
  - `exits` — edge rects, props: `label` ("Saltgate Road — to the Inner City", "the coast road", "the Shambles", "the abbey road"), `enabled:false` (all MVP exits are narrative-only walls).
  - `fluids` — tide-zone polygons (`tide_low_z`, `tide_high_z`), flooded-cellar volumes, gutter ribbon.
  - `fire_risk` — optional polygons with `tier` for the macro layer's risk map (§7.3) if not derivable from materials alone.
- **Material palette per map:** granite, brick, dirt, oak, thatch, trudgeon_wood (+`@getilia_soak` at Pitchfield fence), steel (fixtures), water, ash, glowstone (L3 only) — all raws exist in MATERIALS-CANON §1; **no new materials required for the ward.**

### 8.3 Effort estimate (placeholder, for planning)

| Item | Estimate |
|---|---|
| Surface terrain + streets + waterline | 2–3 days |
| 25 establishment buildings + interiors | 4–6 days (biggest line item; reuse building stamps aggressively) |
| Dungeon L1–L3 | 2–3 days |
| Object layers (spawns, clues, exits, fluids) | 1–2 days |
| Importer round-trip + fixups | 1–2 days |
| **Total** | **~10–16 author-days**, one author, before art pass (Kenney 1-bit adaptation is the TILE-ART-SPEC seam) |

---

## 9. Open questions / needs-blessing (Eli)

1. The opening PREQUEL framing (§5.1): a lesser vector arrives by sea before the novel's abbey events, preserving canon timeline — bless the adaptation stance.
2. What the vector IS (never fully shown in MVP — sign only) and what the L3 bottom-hook mark implies — placeholder creature identity needs a canon-safe ruling.
3. The sailors' shrine (K16) as non-doctrinal folk practice — confirm it doesn't collide with Divine Light exclusivity.
4. Map split (8.1): surface + 3 underground files vs one 16-z file.
5. Tide period + spring-tide events — sim crew ruling, this doc only requires determinism.
6. FACES-SPEC extensions: `merchant`, `urchin`/`acolyte` profiles; Animals get no face panel.
7. Gulls/vermin as ambience vs Actor instances (recommended: ambience; Animals-as-Actors only when Keeper-owned, per the roster invariant).
8. Named-NPC list (§4.4) — bless names or rename freely; all placeholder.
9. Vertical extent: keep 192×128×16 (48 chunks) with z0–7 as importer-baked solid substrate, or shrink to 192×128×8 (24 chunks) — all authored content lives in z8–z15 either way (§2.1, §8.1); sim/importer crew's call.

### §9 RESOLUTIONS — all nine blessed by Eli, 2026-07-12

1. **BLESSED**: prequel framing stands (lesser vector by sea, before the novel's abbey events).
2. **RULED**: the vector is a **lesser bloodletter spawn**, off-screen in MVP — sign only; the L3 bottom hook implies it without showing it.
3. **BLESSED**: sailors' shrine stays as tolerated folk practice; Disciples quietly disapprove (tension intended).
4. **RULED (off-recommendation)**: ONE 16-z map file — §8.1 authoring plan updates to a single tavern-convention file with 16 z layer-groups; no split files.
5. **DELEGATED**: tide period + spring-tide events → sim crew picks deterministic values (F4 fluids milestone).
6. **BLESSED**: FACES extensions approved — merchant, urchin, acolyte profiles; Animals get no face panel.
7. **RULED (off-recommendation)**: ALL animals are Actors, including gulls/vermin. Reconciliation (proposed, veto-able): the Keeper-owned `Animal` type keeps its invariant; wild creatures become a new thin `Feral` subclass (no owner, scavenging policies, raws-driven population caps) -- the add-a-type walkthrough's first real exercise. ACTORS-SPEC addendum required.
8. **BLESSED**: named-NPC list as shipped (§4.4).
9. **RULED**: keep 192×128×16 (48 chunks) with z0–7 solid substrate — digging headroom retained.
