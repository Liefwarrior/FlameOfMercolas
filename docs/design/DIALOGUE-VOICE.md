# How people talk in the Docks

The rules for every line somebody says out loud: greetings, answers, brush-offs, barks. They
bind every line in `content/raws/dialogue/` and `content/raws/barks/`, old and new: on
2026-12-13 Eli said they apply to the lines already written too.

The ruling behind this page (Eli, 2026-12-13, verbatim): *"I'd like it to be a bit less verbose
and with a larger variance in the number of words that each reply has. It sometimes feels like
this person is telling me their whole life story and I just met them."* That settles the open
question in `OBLIVION-PLAN.md` 8.1 item 5: replies are short, and the keywords carry the rest.

## The five rules

1. **Answer the question, then stop.** One thing per reply. Anything more goes behind a
   `{keyword}` for the player to ask about. If a second fact is good, it's a second topic.
2. **A stranger gives you a greeting, not an introduction.** Their name or their job, and one
   beat about now. No history, no feelings, no scene the player can already see.
3. **Lengths swing.** A person's lines should not all land within a few words of each other.
   Some are one word. Most are a sentence or two. Now and then one runs long.
4. **Long is earned.** A long answer belongs to somebody who is a party to the story, on the
   topic the player asked, who has a reason to have been waiting to say it. One per person.
5. **People are busy.** They have something in their hands, a tide to make, a reason to want you
   gone. Short is the default and silence is fine.

None of this is refusal. People still tell the Wielder things (DOCKS-GAZETTEER 5.3, DECISIONS
"Talking is a list of topics"). Guarded means they answer exactly what was asked and no more,
the way Crell does. The player gets the rest by asking the right person the right topic.

## How long

Words are counted on what the player reads: a `{topic|surface}` marker counts as its surface.

| Line | Usually | Never more than |
|---|---|---|
| First greeting (`greetings.json` `text`) | 1-12 words | 25 |
| Greeting again (`again`) | 1-6 words | 12 |
| Brush-off (`deflections.json`) | 1-10 words | 15 |
| Common talk (`general` on a topic) | 5-20 words | 30 |
| Answer (person, job, faction, a call's `says`, a `quest.` bark) | 3-30 words | 60, and over 40 at most once a person |
| Street voice (`pass.` `overheard.` `farewell.` `react.` `watch.` `brawl.` barks) | 1-10 words | 16 |
| Any other bark (gossip, rumor, quest) | 4-20 words | 35 |

**The swing.** Across one person's lines, aim for something like a third short (8 words or
fewer), half middling (9-25), and the odd long one (26 and up). A set where every line sits
between 15 and 25 words is flat even if nothing breaks a cap. Read the counts after you write
a set: if three in a row land close together, cut one of them to a fragment.

## What to cut

These are the tells of a life story. Strike them on sight.

- **The self-introduction stack.** "I am Maell. I keep this house and its lamp." Pick one: a
  name or a job. The panel already says who they are once you know.
- **Setting the scene.** "You find the house as it is at this hour: two masters arguing over a
  chart..." The player is standing in the room. They can see it.
- **Unasked backstory.** Husbands, letters that went unanswered, how long they've kept the
  shop. It comes out when the player asks the topic it belongs to, or not at all.
- **Feelings explained.** "I am slow; I have not been sleeping." Show it in a short line ("No.
  I'm awake.") and let the player notice.
- **Invitations to ask.** "Ask, and I will tell it the way it went." The topic list is the
  invitation.
- **The second and third fact.** If a reply has two places, two people and a date in it, it is
  two or three replies.
- **Marker stacking in a greeting.** A greeting teaches at most one topic. The list carries the
  rest.

Keep: fragments, one-word answers ("Ask." "Oil." "No."), people talking past the question, a
line that stops before it's finished. Rhythm is voice. Length is one dial of it, not the only
one.

## Who says how much

Voice still differs person to person, inside the caps. From `godot/README.md`: Venn is smooth
and the closest thing the Docks has to a talker, and he still stops well short of a speech.
Crell answers exactly what you asked, in as few words as it takes. Vess is plain and glad to be
rid of it. A serf says six words and leaves. The Watch is curt by trade, priests may run a
sentence longer, and the frightened talk in bursts and then go quiet.

Warming up is how a person says more. Their second visit, their disposition, and asking them
the topic that is theirs all open them up. A first meeting never does.

## How the ward talks

The second ruling (Eli, 2026-12-13, verbatim, after the first shortening pass): *"the language
should still contain lots of slang but it should be more natural and gritty"*. Short is not
enough; it has to sound said, by somebody tired, on a wet quay.

- **Talk, don't write.** Contractions everywhere but the priests' mouths, and even Maell says
  "isn't". Drop the subject when a dockhand would ("Never saw him." "Ratted it every spring.").
  Lists of three, tidy clauses and "which" belong in Crell's ledger, not in anybody's mouth.
- **Slang carries the place.** Use the ward's words below before plain English, and use them the
  way the speaker would: a mudlark's grammar is wrong ("It come off too easy", "I ain't took
  nothing"), a shipwright says "the grain tub", a sergeant says "the job".
- **Gritty is concrete.** A dead rat's open mouth, a boot with its laces cut, oak thick as a
  thumb. Feelings show in what people do or won't do, never in what they say about themselves.
- **Mild swearing is fine** in rough mouths: "bloody", "arse", "piss". It's seasoning; one in a
  person's set is plenty. Priests, the Harbormaster and the Bondsman never swear.
- **Who stays clean.** Maell and the Mission talk plainly and kindly. Crell is exact and dry.
  Grieve is formal and frightened. Everybody else is the street.
- **The rules above still win.** Slang never turns a short line into a long one, and every
  `{keyword}` stays.

The ward's words (add to this list rather than inventing a synonym for one already here):

| Say | Means |
|---|---|
| brass, coppers | money; "put your brass away" |
| hush-brass | a bribe |
| the spears | the Watch, its men |
| the Rise | Saltgate Rise and the Watch post on it |
| stiff, cold one | a corpse |
| the drain, the grate | the Outfall |
| Maell's, Maell's lot | the Mission and its people |
| the Duke | your Den Duke |
| sworn over | gone bondsworn for missed ground pennies |
| linen, linen-folk | the rich inside the wall |
| the slates, the roof lot | the rooftops; the Skyrunners |
| kip | sleep, or where you sleep |
| scran | food |
| a jar | a drink |
| flog, nick, lift | sell, steal, pick a pocket |
| bilge | nonsense ("Bilge.") |
| tub | any ship, said fondly or not |
| mudlark | a shore scavenger |
| put the wind up | frighten |
| sling your hook | go away |
| Flame keep you | the ward's blessing, and its curse said through teeth |

## Before and after

These three are in the game now. On 2026-12-13 Eli asked for the rules to apply to the lines
already written too ("yeah it should apply to existing lines"), so every greeting and answer
over its cap, and enough of the rest to give each person some short lines, was rewritten. The
rewrites sit in `content/raws/dialogue/*_short.json`, laid over the originals.

**A greeting** (Venn, `greetings.json`, 93 words):

> Before: Wielder. You find the house as it is at this hour: two masters arguing over a chart,
> a factor who has been about to leave since last night, and myself. I am Venn. The Gull is
> mine, and most of what is said in it comes round to me by closing. The carters swore the dead
> man would fetch somebody, and I put a penny against it. So that is a penny gone. Stand where
> you like and ask what you came to ask; I keep nothing under this counter but the cloth.
>
> After (12 words): Wielder. I had a penny on you turning up. {gilded-gull|The Gull}'s mine.

**A greeting** (Onna, 41 words):

> Before: You are the one for him. Good. I am Onna. I keep the night pot and the night door. You
> must forgive me, I am slow; I have not been sleeping. Ask, and I will tell it the way it went.
>
> After (9 words): You're the one for him. Good. I'm Onna.

**A long answer, earned** (Tolley on `drowned-hold`, 181 words). He sleeps in the Hold and has
waited two months for someone to believe him, so this is his one long one, and it still halves:

> After (46 words): I sleep in the dry corner, through that door. Two months of nights: a lamp under
> the inner doors. Men. A cart. Four nights back, something that wasn't men, working at a box
> from inside. The spears wrote nothing down. Ask the dogs on {kennel-row|Kennel Row}.

**Shorter, then natural** (Dagny on `the-outfall`). The first pass cut it to length; the second
made it sound like her:

> First pass: Rusted shut, says the sergeant. Then tell me how a boot with its laces cut comes out
> through bars a rat turns sideways for.
>
> Now: Rusted shut, says the sergeant. Then how'd a boot with its laces cut come out through bars
> a rat goes sideways for? Bilge.

**A flat set made to swing** (one person, four topics):

> Before: 22, 20, 24 and 19 words. Every answer the same shape: a fact, a clause about it, a
> pointer to somebody else.
>
> After: "No." (1) / "Grain coaster. Three nights, then gone." (6) / the one they were waiting
> to tell (38) / "Ask the Bond. They seal everything." (6)

## Writing and checking a line

New lines go in new files, never edits to an existing one (`content/` is add-only). A rewrite
of an existing row goes in a page beside it with the same key: `<name>_more.json`, then
`<name>_short.json` (the 2026-12-13 shortening). The sim's `TopicCatalog::load` and the Godot
`talk.gd` lay the pages over the original in that order, field by field, so a later page wins and
the fields it leaves out (`canon` among them) stay as they were. Greetings match on `person`,
`call` or `job` and merge `says` topic by topic; deflections match on attitude, tone and family.
Barks take a `<name>_short.json` page too, laid on after any `<name>_more.json`. It is not a table file: the bark loader still keeps
the first file that names a table, so no new file can take a key over, and the page is laid on
last. Each table in it replaces the rows of the loaded table with the same key, row for row, and a
key that never loaded is ignored. Keep the row count the same, so code that picks a row by number
still lands on a line. Every row keeps its
`canon` and `provenance`. The diction rule still holds: "bloodletter" belongs to priests and the
well-studied, and nobody else says it.

Then count and lint:

    python scripts/dialogue-lengths.py            # the report: caps, flat sets, the swing
    python scripts/dialogue-lengths.py --strict   # exits 1 if a line breaks a cap
    granadad-lint-dialogue <repo>/content         # markers, provenance, cross-refs

After the 2026-12-13 shortening, every line fits its cap and the baseline
(`scripts/dialogue-lengths.baseline.json`) is empty. A line held there could only get shorter;
nothing new goes in it.

The skill for this is `.claude/skills/write-dialogue/SKILL.md`.
