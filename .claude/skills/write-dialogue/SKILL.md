---
name: write-dialogue
description: Write or rewrite anything a person says out loud in the Docks (greetings, topic answers, brush-offs, barks, quest lines) under content/raws/dialogue or content/raws/barks. Keeps replies short, swinging in length, and guarded with strangers, then counts and lints them.
---

The rules live in `docs/design/DIALOGUE-VOICE.md`; read it first, it's short. Eli's ruling
(2026-12-13): less verbose, a much wider spread in how many words each reply has, and nobody
tells you their life story the moment you meet them.

## Steps

1. **Find the row's home.** Answers are keyed (topic, person), then (topic, job), then (topic,
   faction), then the topic's `general`, then a deflection (OBLIVION-PLAN 8.6). Greetings key by
   person, then `call`, then job. Read the rows already there for the same person so the new one
   fits their voice and doesn't repeat them.
2. **Write the line as an answer to one question.** One thing, then stop. A second fact becomes
   a `{topic|surface}` marker or a separate topic. A greeting is a name or a job plus one beat
   about now, and teaches at most one topic.
3. **Hold it to the caps.** First greeting 25 words (usually under 12), greeting again 12,
   brush-off 15, common talk 30, answer 60 and over 40 only once a person, street voice 16,
   other barks 35. Markers count as their surface text.
4. **Make the set swing.** List the person's lines with their word counts. Aim for about a third
   at 8 words or fewer, most in the middle, and at most one long one. If three sit within a few
   words of each other, make one short: a five-word whole sentence, a question back, one word.
4a. **Make the shapes swing.** Eli, 2026-12-17: "It's like every line has the same pattern. "Say
   a thing. Wow what a thing."" Don't write a label and then a quip on it. Most lines are whole
   sentences, they don't all open the same way, and the dry closer is Venn's. Each person has
   their own build (the table under "How a line is built" in the doc): write to it, and read the
   set down its left edge before you call it done.
5. **Strike the life-story tells.** A self-introduction stack, the scene described back to the
   player, unasked backstory, feelings explained, "ask and I'll tell you", a second and third
   fact. Backstory comes out only on the topic it belongs to, or on a later visit.
5a. **Make it sound said, with the ward's slang.** Contractions, concrete grit,
   and the words in the glossary under "How the ward talks" in `docs/design/DIALOGUE-VOICE.md`
   (brass, the spears, stiff, kip, sworn over...). Rough mouths may swear mildly, once a set;
   Maell, the Mission, Crell and Grieve stay clean. Read it aloud: if it sounds written, it is.
6. **Put it in the right file.** `content/` is add-only: a new line goes in a new file, a rewrite
   of an existing row goes in the page beside it with the same key, `_more`, `_short` or `_said`
   (the sim's `TopicCatalog::load` and Godot's `game/talk.gd` lay `_more`, then `_short`, then
   `_said`, over the original; a new rewrite goes in the last one). A bark rewrite goes in `content/raws/barks/<file>_short.json`: same table key, the
   whole row list, same row count; `BarkTables::load` lays it on last and it can't add a table.
   Keep every `{topic|...}` marker id the original had; the surface can change. Never edit an
   existing file under `content/`. Every row keeps `canon` and `provenance`.
7. **Check it.**
   - `python scripts/dialogue-lengths.py --strict` must exit 0. It reports flat sets and people
     with more than one long answer as warnings; fix those too when the lines are yours.
   - `granadad-lint-dialogue <repo>/content` (any native build) for markers, provenance and
     cross-refs.
   - If you added or removed a bark table, `native/tests/test_dialogue.cpp` pins the table count
     (`barks().tableCount()`); move it in the same commit.
8. **If you shortened lines that were held**, run `python scripts/dialogue-lengths.py
   --write-baseline` so the hold tightens to their new length, and commit the baseline with them.

## Don't

- Don't rewrite a line in someone else's voice or facts while shortening it. Eli asked for the
  existing lines to follow the rules (2026-12-13), and that pass is done; a fresh pass on old
  lines is still his call.
- Don't raise a cap or add to `scripts/dialogue-lengths.baseline.json` to make a new line pass.
  The baseline is empty: every line fits.
- Don't put "bloodletter" in anybody's mouth but a priest's or a well-studied person's
  (DECISIONS, 2026-09-02 diction rule).
- Don't make a person refuse to talk to stay brief. The Wielder gets answers
  (DOCKS-GAZETTEER 5.3); brief means they answer exactly what was asked.
