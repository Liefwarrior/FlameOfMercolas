class_name Voices
extends RefCounted
## What people say when nobody's asked them anything. The old build's street voice
## (native/src/render/street_voice.cpp) had four of these and the street here had the Watch's
## already. These are the other three, on the old clocks:
##
##   IN PASSING. Walk by somebody close enough and one of them says a line to you: the nearest
##   mouth that hasn't spoken to you lately, from its own trade's cell, then its family's, then
##   anybody's. Indoors it's the room's own cells, never the quay's.
##   OVERHEARD. Two people stood together, in earshot and in sight, talking between themselves.
##   You hear one side of it. Nobody turns round.
##   WHAT THEY SAW. Hit somebody, or put them down, in front of people and the nearest one who saw
##   it says so. A blow with a blade in your hand is seen as the blade.
##
## The lines are content/raws/barks/voice_barks.json as written, with voice_barks_more.json over it. Which row comes is the mouth's
## own (who it is), moved on one every ten seconds, and a row anybody's said in the last two
## minutes is skipped: a crowd that's had its say goes quiet before it repeats itself.

enum Channel { OVERHEARD, PASS, REACT }

const FILE := "barks/voice_barks.json"
const MORE := "barks/voice_barks_more.json"   # content/ only gets new files: what's been rewritten since
# street_voice.hpp's steps, at sixty a second
const HOLD_MIN := 4.0             # kVoiceHoldMinSteps 240
const HOLD_MAX := 9.0             # kVoiceHoldMaxSteps 540
const HOLD_PER := 4.0 / 60.0      # kVoiceHoldPerGlyphSteps
const ROW_MEMORY := 120.0         # kRowMemorySteps 7200
const ROW_MEMORY_ROWS := 32       # kRowMemoryRows
const BUCKET := 10.0              # a mouth's next row comes every 600 steps
const AFTER_EVENT := 8.0          # kAmbientAfterEventSteps 480: the street's chatter waits on anything said to you
const QUEUE := 4.0                # kReactQueueSteps 240: what was seen goes stale
## channel -> [the channel's own gap, one mouth's gap]
const GAPS := {
	Channel.OVERHEARD: [24.0, 90.0],   # kOverheardCooldownSteps 1440, kOverheardSpeakerCooldownSteps 5400
	Channel.PASS: [12.0, 120.0],       # kPassCooldownSteps 720, kPassSpeakerCooldownSteps 7200
	Channel.REACT: [4.0, 15.0],        # kReactCooldownSteps 240, kReactSpeakerCooldownSteps 900
}
# reaches, in tiles (kPassReachTiles, kOverheardEarshotTiles, kOverheardPairTiles)
const PASS_TILES := 2
const EARSHOT_TILES := 6
const PAIR_TILES := 1
## The trades with a cell of their own under their family's (ward_voice.hpp's wardVoiceKey),
## and the word in what a cell calls somebody that says which one they are.
const TYPES := ["urchin", "thief", "fisher", "sailor", "carter", "disciple", "priest", "shopkeeper", "keeper"]

var rows: Dictionary = {}       # key -> rows
var _owner: Dictionary = {}     # a row that's somebody's own -> whose (pass.who.<name>)
var _said: Array = []           # [text, when], newest last
var _free: Dictionary = {}      # channel -> when it's free again
var _mouth: Dictionary = {}     # "channel/mouth" -> when that mouth's free again on it
var _type_re: RegEx


func load_all() -> bool:
	var doc = JSON.parse_string(FileAccess.get_file_as_string(Talk.raws().path_join(FILE)))
	if not (doc is Dictionary):
		return false
	# voice_barks_more.json after it, the native loader's rule: a key it has takes the table's place
	# whole, a new key goes on the end
	var tables: Array = doc.get("tables", [])
	var more_text := FileAccess.get_file_as_string(Talk.raws().path_join(MORE))
	var more = JSON.parse_string(more_text) if not more_text.is_empty() else null
	if more is Dictionary:
		tables = tables + (more.get("tables", []) as Array)
	for t: Dictionary in tables:
		var key := String(t.get("key", ""))
		var got: Array = []
		for r in t.get("rows", []):
			got.append(String(r))
		rows[key] = got
	for key: String in rows:
		var at := key.find(".who.")
		if at >= 0:
			for r: String in rows[key]:
				_owner[r] = key.substr(at + 5)
	return not rows.is_empty()


## A trade's own word for itself, out of what the cell calls somebody, or "".
func type_of(call: String) -> String:
	if _type_re == null:
		_type_re = RegEx.create_from_string("(?i)\\b(%s)" % "|".join(TYPES))
	var m := _type_re.search(call)
	return "" if m == null else m.get_string(1).to_lower()


## The rungs to try, best first (barks.cpp's voiceChain with nobody minded either way: the bare
## cells are the everyday register). A trade that is its family only repeats the family's rung.
static func chain(prefix: String, type: String, family: String) -> Array:
	var out: Array = []
	if not type.is_empty() and type != family:
		out.append("%s.%s" % [prefix, type])
	if not family.is_empty():
		out.append("%s.%s" % [prefix, family])
	out.append(prefix)
	return out


## "Petra Barnacre" -> pass.who.petra_barnacre: somebody with lines of their own says those first.
static func own_key(prefix: String, name: String) -> String:
	return "" if name.is_empty() else "%s.who.%s" % [prefix, name.to_lower().replace(" ", "_")]


func open(channel: int, now: float) -> bool:
	return now >= float(_free.get(channel, -1.0e9))


func mouth_free(channel: int, mouth: String, now: float) -> bool:
	return now >= float(_mouth.get("%d/%s" % [channel, mouth], -1.0e9))


## Somebody said `text` on `channel`: the channel and the mouth both rest.
func spoke(channel: int, mouth: String, text: String, now: float) -> void:
	_free[channel] = now + float(GAPS[channel][0])
	_mouth["%d/%s" % [channel, mouth]] = now + float(GAPS[channel][1])
	_said.append([text, now])
	while _said.size() > ROW_MEMORY_ROWS:
		_said.pop_front()


func said_lately(text: String, now: float) -> bool:
	for s: Array in _said:
		if String(s[0]) == text and now - float(s[1]) < ROW_MEMORY:
			return true
	return false


## The line this mouth has for the chain right now, or "" if every rung's spent. `victim` fills
## <victim>; a row that wants one with nobody to name is passed over. `skip` is a test for the
## rows that won't do for who they're said to (a "he" said to a woman), passed over the same.
func pick(chain_keys: Array, mouth: String, name: String, now: float, victim: String = "",
		skip: Callable = Callable()) -> String:
	var offset := absi(hash(mouth)) & 0x0FFFFFFF
	var own := name.to_lower().replace(" ", "_")
	for key: String in chain_keys:
		var got: Array = rows.get(key, [])
		var n := got.size()
		for k in n:
			var text := String(got[(offset + int(now / BUCKET) + k) % n])
			if text.contains("<victim>"):
				if victim.is_empty():
					continue
				text = text.replace("<victim>", victim)
			if said_lately(text, now):
				continue
			if _owner.has(text) and String(_owner[text]) != own:
				continue   # somebody else's line isn't this mouth's
			if skip.is_valid() and bool(skip.call(text)):
				continue
			return text
	return ""


## How long a line stays up: four seconds at the least, nine at the most, longer the longer it is.
static func hold(text: String) -> float:
	return clampf(HOLD_MIN + text.length() * HOLD_PER, HOLD_MIN, HOLD_MAX)
