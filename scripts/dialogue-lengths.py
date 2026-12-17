"""How long people talk. See docs/design/DIALOGUE-VOICE.md.

Counts the words in every line somebody says out loud -- content/raws/dialogue/*.json and
content/raws/barks/*.json -- the way the player reads them: a {topic|surface} marker counts as
its surface, and a row in a _more, _short or _said file (dialogue or bark) stands in for the row it
rewrites. Then it checks them
against the caps in DIALOGUE-VOICE.md and says where a person's lines have gone flat.

    python scripts/dialogue-lengths.py                   # report; always exits 0
    python scripts/dialogue-lengths.py --strict          # exits 1 if a line breaks its cap
    python scripts/dialogue-lengths.py --write-baseline  # hold today's long lines where they are
    python scripts/dialogue-lengths.py --list            # every line over its cap, held or not

Lines written before the rules (2026-12-13) are held in dialogue-lengths.baseline.json at the
length they had: --strict lets them get shorter, never longer. Everything else has to fit.
Flat sets and a second long answer from one person are warnings, never failures.

Needs nothing but Python 3. It is a measuring tape, not part of the gate.
"""
import argparse
import glob
import json
import os
import re
import statistics
import sys

CAPS = {
    "greeting": 25,    # first words, greetings.json text
    "again": 12,       # greetings.json again
    "deflection": 15,  # deflections.json
    "general": 30,     # a topic's common talk
    "answer": 60,      # person, job, faction, a call's says, a quest's lines
    "voice": 16,       # street voice barks
    "bark": 35,        # every other bark table
}
LONG_ANSWER = 40       # over this, once a person
SHORT = 8              # a short line, for the swing
VOICE_PREFIXES = ("pass.", "overheard.", "farewell.", "react.", "watch.", "brawl.")
MARKER = re.compile(r"\{(?:[^}|]*\|)?([^}]*)\}")


def words(text):
    return len(MARKER.sub(r"\1", text).split())


def load(path):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def rows_of(doc, key):
    v = doc.get(key, [])
    return v if isinstance(v, list) else []


class Lines:
    def __init__(self):
        self.by_key = {}

    def put(self, key, kind, file, speaker, text):
        if isinstance(text, str) and text.strip():
            self.by_key[key] = dict(key=key, kind=kind, file=file, speaker=speaker,
                                    text=text, words=words(text))


def gather(content):
    lines = Lines()
    d = os.path.join(content, "raws", "dialogue")
    b = os.path.join(content, "raws", "barks")
    known = set()

    def pair(name):
        out = []
        for n in (name, name.replace(".json", "_more.json"), name.replace(".json", "_short.json"),
                  name.replace(".json", "_said.json")):
            p = os.path.join(d, n)
            known.add(n)
            if os.path.exists(p):
                out.append((n, load(p)))
        return out  # base, then _more, then _short, then _said: the later page lands on top

    for n, doc in pair("answers_person.json"):
        for r in rows_of(doc, "answers"):
            lines.put("person|%s|%s" % (r.get("topic"), r.get("person")), "answer", n,
                      r.get("person"), r.get("text"))
    for n, doc in pair("answers_job.json"):
        for r in rows_of(doc, "answers"):
            lines.put("job|%s|%s" % (r.get("topic"), r.get("job")), "answer", n,
                      "job:%s" % r.get("job"), r.get("text"))
    for n, doc in pair("answers_faction.json"):
        for r in rows_of(doc, "answers"):
            lines.put("faction|%s|%s|%s" % (r.get("topic"), r.get("faction"), r.get("minAttitude")),
                      "answer", n, "faction:%s" % r.get("faction"), r.get("text"))
    for n, doc in pair("topics.json"):
        for r in rows_of(doc, "topics"):
            if "general" in r:
                lines.put("general|%s" % r.get("id"), "general", n, None, r.get("general"))
    for n, doc in pair("deflections.json"):
        for r in rows_of(doc, "deflections"):
            lines.put("deflect|%s|%s|%s" % (r.get("attitude"), r.get("tone"), r.get("family")),
                      "deflection", n, None, r.get("text"))
    for n, doc in pair("greetings.json"):
        for r in rows_of(doc, "greetings"):
            who = r.get("person") or r.get("call") or ("job:%s" % r.get("job"))
            lines.put("greet|%s" % who, "greeting", n, who, r.get("text"))
            lines.put("again|%s" % who, "again", n, who, r.get("again"))
            for topic, text in (r.get("says") or {}).items():
                lines.put("says|%s|%s" % (who, topic), "answer", n, who, text)

    # A dialogue file nobody told this script about: count its rows as answers.
    for p in sorted(glob.glob(os.path.join(d, "*.json"))):
        n = os.path.basename(p)
        if n in known:
            continue
        for list_key, rows in load(p).items():
            if not isinstance(rows, list):
                continue
            for i, r in enumerate(rows):
                if isinstance(r, dict) and isinstance(r.get("text"), str):
                    who = r.get("person") or r.get("call") or r.get("job")
                    lines.put("%s|%s|%d" % (n, list_key, i), "answer", n, who, r["text"])

    # A bark page (X_more.json, then X_short.json) takes the place of X.json's table with the
    # same key, whole, the way BarkTables::load lays it on top. X.json sorts before its pages.
    for p in sorted(glob.glob(os.path.join(b, "*.json"))):
        base = os.path.basename(p)
        n = base.replace("_short.json", ".json").replace("_more.json", ".json")
        page = n != base and os.path.exists(os.path.join(b, n))
        if not page:
            n = base
        for t in rows_of(load(p), "tables"):
            tk = t.get("key", "")
            if page:
                head = "bark|%s|%s|" % (n, tk)
                for k in [k for k in lines.by_key if k.startswith(head)]:
                    del lines.by_key[k]
            kind = ("voice" if tk.startswith(VOICE_PREFIXES)
                    else "answer" if tk.startswith("quest.") else "bark")
            for i, r in enumerate(t.get("rows", [])):
                text = r if isinstance(r, str) else (r.get("text") if isinstance(r, dict) else None)
                lines.put("bark|%s|%s|%d" % (n, tk, i), kind, n, None, text)
    return list(lines.by_key.values())


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--content", default=os.path.join(here, "..", "content"))
    ap.add_argument("--baseline", default=os.path.join(here, "dialogue-lengths.baseline.json"))
    ap.add_argument("--strict", action="store_true", help="exit 1 if a line breaks its cap")
    ap.add_argument("--write-baseline", action="store_true",
                    help="hold every line now over its cap at the length it has")
    ap.add_argument("--list", action="store_true", help="print every line over its cap")
    a = ap.parse_args()

    lines = gather(a.content)
    over = [l for l in lines if l["words"] > CAPS[l["kind"]]]

    if a.write_baseline:
        held = {l["key"]: l["words"] for l in sorted(over, key=lambda l: l["key"])}
        with open(a.baseline, "w", encoding="utf-8", newline="\n") as f:
            json.dump({"note": "Lines over their cap in docs/design/DIALOGUE-VOICE.md, held at "
                               "this length. They may get shorter, never longer. Rewrite with "
                               "python scripts/dialogue-lengths.py --write-baseline.",
                       "held": held}, f, indent=2)
            f.write("\n")
        print("held %d lines in %s" % (len(held), os.path.relpath(a.baseline)))
        return 0

    held = load(a.baseline).get("held", {}) if os.path.exists(a.baseline) else {}
    broken = [l for l in over if l["words"] > held.get(l["key"], -1)]

    # Per file, as the player hears it.
    files = {}
    for l in lines:
        files.setdefault(l["file"], []).append(l["words"])
    print("%-28s %5s %5s %5s %5s %6s %6s %6s %5s" %
          ("file", "lines", "min", "med", "max", "short", "mid", "long", "over"))
    for n in sorted(files):
        w = files[n]
        o = sum(1 for l in over if l["file"] == n)
        print("%-28s %5d %5d %5.0f %5d %5.0f%% %5.0f%% %5.0f%% %5d" % (
            n, len(w), min(w), statistics.median(w), max(w),
            100.0 * sum(x <= SHORT for x in w) / len(w),
            100.0 * sum(SHORT < x <= 25 for x in w) / len(w),
            100.0 * sum(x > 25 for x in w) / len(w), o))

    # Per person: the swing, and the one long answer.
    people = {}
    for l in lines:
        if l["speaker"] and l["kind"] in ("greeting", "answer"):
            people.setdefault(l["speaker"], []).append(l)
    flat, talkers = [], []
    for who, ls in sorted(people.items()):
        w = [l["words"] for l in ls]
        if len(w) >= 4 and (min(w) > SHORT or max(w) - min(w) < 10):
            flat.append("%s %s" % (who, sorted(w)))
        longs = [l for l in ls if l["kind"] == "answer" and l["words"] > LONG_ANSWER]
        if len(longs) > 1:
            talkers.append("%s has %d answers over %d words" % (who, len(longs), LONG_ANSWER))

    print("\n%d lines, %d over their cap (%d held from before the rules, %d not)." %
          (len(lines), len(over), len(over) - len(broken), len(broken)))
    for l in sorted(broken, key=lambda l: -l["words"]):
        print("  OVER  %3d > %-3d %s  [%s]" % (l["words"], CAPS[l["kind"]], l["key"], l["file"]))
    if a.list:
        for l in sorted(over, key=lambda l: -l["words"]):
            if l not in broken:
                print("  held  %3d > %-3d %s  [%s]" % (l["words"], CAPS[l["kind"]], l["key"], l["file"]))
    if flat:
        print("\nFlat (4+ lines, none of %d words or fewer, or all within 10 of each other):" % SHORT)
        for f in flat:
            print("  " + f)
    if talkers:
        print("\nMore than one long answer:")
        for t in talkers:
            print("  " + t)

    if a.strict and broken:
        print("\nFAILED: %d line(s) over their cap. See docs/design/DIALOGUE-VOICE.md." % len(broken))
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
