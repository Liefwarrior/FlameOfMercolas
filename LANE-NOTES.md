# Lane T (talk and trade) -- notes and open questions

Branch `lane/p15p-talk`. What I picked where nothing was ruled, written as
questions for the owner. Every one is a default, and each is easy to change.

## Open questions

1. **No mend or recharge service.** The ask was for "mending/recharge if it
   exists". Neither does: no topic kind, no sim verb, and nothing in
   `content/raws/shops/shops.json` or the dialogue topics. The service row
   shows only what a person really offers: WARES / PAWN (a counter),
   LEARN (a crafting taught, `TopicKind::Learn`), COMPOSE (the workbench,
   `TopicKind::Forge`), HAGGLE (drink or room, `TopicKind::Trade`), BUY,
   SELL WHAT YOU TOOK (the fence). Do we want a mender, and who in the
   gazetteer does it? I didn't invent one.
2. **Nothing goes back into a container.** The corpse and the strongbox
   have no slot in the sim to hold a dropped item, so YOUR PACK on the
   container page says so honestly (no PUT verb that does nothing). Is a
   put-back wanted, and does it need saving (a new optional SESS section)?
3. **A strongbox gives up everything at once.** `crackStrongbox` empties the
   box in one go (coin, pieces for a fence, the named piece), so on a box
   TAKE and TAKE ALL are the same act and the button says EMPTY IT. One item
   at a time would be a sim change to the burglary (twin-neutral, but not
   mine to make without a yes).
4. **No dungeon stashes.** The Outfall's drops go straight to the pack, so
   the container page is wired to the two containers the game has: a body
   you search (`--kit=search`, Ox Gullbane) and a lodger's strongbox you've
   picked open (`--burgle=open`). If the dungeon should get stashes, they'd
   open on this same page.
5. **The box's name.** "A LODGER'S STRONGBOX" / "NOT YOUR ROOM" -- the
   rooms upstairs at the Gull have no canon names for their boxes. Fine, or
   is there a word in the novel?
6. **Asked topics are remembered for the visit, not the save.** The dimmed
   rows are a session-only set keyed by person and topic. Keeping them
   across a load needs a new optional tagged SESS section -- want it?
7. **The haggle reach numbers.** Reach = attitude (Hostile 0, Cold 30,
   Neutral 55, Warm 70, Friend 85, Kin 100) plus half the Streetwise gap
   (clamped -30..+20), clamped 0..100. Inside the reach the deal is struck
   at the slid price; past it nothing moves. The deed is what pushing costs:
   0 = PaidAsking, up to half the reach = HaggledFair, past half =
   HaggledHard -- the ledger rows the old argument already wrote, so
   disposition moves through deeds only (no persuasion wheel). Tuning is
   yours.
8. **The old H-key argument is gone from the page.** The slider replaces it
   on the barter screen; the Phase 10 argument is still in the sim and its
   tests. Keep it reachable somewhere, or retire it?
9. **The oversell frame drains Fenner's till.** A pawn with less coin than
   the lantern fetches doesn't happen early in a fresh game, so
   `--shop=oversell` takes coin off him before the sale (capture plumbing,
   the same kind the other drives use). The confirm itself is the real
   path: the keeper pays what he has.

10. **The clock and purse stand down during a conversation.** The director
    critic caught the top band stopping short of the right edge -- it was
    keeping the corner for a clock that only shows for a beat after it
    changes, so it read as a clipped header. The band now runs the full
    width while somebody's talking and the clock and purse step aside, the
    way they already do for every full page. A price paid mid-conversation
    still shows in the reply ("DONE - 9C FOR THE LANTERN") and on the barter
    page's purse. OK, or do you want the purse back in the band's header?
11. **Two shared-file edits for the 60.** `render/framebuffer.cpp`
    (`fillRect` remembers its last blended pixel) and `render/hud.cpp` (the
    font lookup is a 256 table). Same bytes out -- the pixel-exact tests pass
    -- but they're outside this lane's files, so flagging them.

## 60 fps

Numbers are in `docs/frames/phase15plus/talk/README.md`. The pages cost 2-7 ms
of CPU a frame at 1920x1080 (93-207 fps worst case on the HUD alone) after the
two fixes above; before them the barter page was 32 ms. The whole frame on this
PC is 5-10 fps at 1920x1080 with or without a page of mine open -- the 3D
street on the Intel iGPU is the cost. Not this lane's to fix, but it's the
honest number.
