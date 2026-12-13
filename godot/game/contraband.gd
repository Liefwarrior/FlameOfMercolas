class_name Contraband
extends Node
## The ward's thievery, past the hand in a coat (game/street.gd has that one): a box in a room
## that isn't yours, a lid stove in with somebody to hear it, a thing off a counter or a peg, the
## snug's bales, a rat's scalp and the Flame's mark on it, the fence, and leaning on somebody.
## The rules are the old build's, every number off the sim: crime.hpp's ledger (the heat, the
## loot, the fence's rate, the bale), contraband.hpp's sack (gdext_goods.cpp), DialogueDirector's
## noteCrime (the roofs warm to it and the skill gets a use), and its Fence and Lean answers.
##
## One per cell, made by attach(): it hangs off the scene, listens on Hooks.on.crime, offers its
## E's through Hooks.add_interact, its topics through Talk.provide and keeps what it's seen in the
## save's "thievery" part. Everything in here can be driven without a scene too (tools/thief_check.gd).

enum Good { SCALP, DUST, MOONSHINE, FLOWER, ARTIFACT }   # contraband.hpp's Contraband
enum Rule { STASH_DRAMS = 25, STASH_UNITS, BALE_PAY, BALE_UNITS, BALES_PER_NIGHT, STRONGBOX_COIN, LIFT_PIECES,
		PROBE_NOISE, BREAK_NOISE, FORCE_NOISE, FORCED_YIELD }   # goods_rules() past the five per good

const PART := "thievery"
const IDS := ["scalp", "dust", "moonshine", "flower", "artifact"]       # the items.json rows for them
const LABELS := ["SCALPS", "DUST", "QUAYFIRE", "FLOWER", "PIECES"]      # contrabandLabel
const BALE_GOODS := [Good.MOONSHINE, Good.DUST, Good.FLOWER]           # the boat's default hold, top of the stack last
const ROOFS := "skyrunners"
const TEMPLE := "temple"
const FENCE := "finch"           # who buys what you took: the roofs' contact (the sim's buysStolen)
const HOUSE := ["gilded_gull", "gull_rooms"]   # a bale's out of the house the moment you're anywhere else
const SNUG_CELL := "gilded_gull"
const SNUG := Vector3(-1.85, 0.0, 11.6)        # the stack of sacking at the back, past the snug settle's end
const SCALP_PAY := 5             # contracts.json's bounty_rats: payPerUnit
const STANDS := "items/stands_cells.json"
const BARKS := ["barks/roof_barks.json", "barks/contract_barks.json", "barks/flame_barks.json", "barks/topic_barks.json"]
const HANDS := "cracksmanship"   # social.hpp's kThieverySkill
const WITS := "streetwise"       # kHaggleSkill
const FIELD := "fieldcraft"      # what skinning a rat is
const SKILL := {Crimes.Act.LIFT: HANDS, Crimes.Act.BURGLE: HANDS, Crimes.Act.SMUGGLE: WITS, Crimes.Act.EXTORT: WITS}
const T_LEAN := "thief.lean"
const T_FENCE := "thief.fence"
const T_SIGN := "thief.sanction"
const T_SCALPS := "thief.scalps"

static var here: Contraband

var sim: Object
var trade: Trade
var crimes: Crimes
var ring: Ring
var standing: Standing
var sheet: Sheet
var street: Street
var search: Search
var lodging: Lodging
var ward: Ward
var steel: Steel
var people: Array = []        # the scene's, {node, tags, ...}
var cell := ""                # this cell's short name
var clock: Callable           # -> the street's hour count (Ward), for the snug's night
var rules := PackedInt32Array()

# what goes in the save
var burgled: Dictionary = {}  # hold key -> true: its burglary's on the ledger
var heard: Dictionary = {}    # hold key -> true: somebody heard the lid go
var taken: Dictionary = {}    # "cell/n" -> true: off its stand and gone
var skinned: Dictionary = {}  # "cell/i" -> true: that rat's had its scalp off
var marked := 0               # scalps in the sack the Flame has signed for
var snug := {"night": -1, "left": 0}
var bale_seen := false        # the last look anybody had at you with it, inside the house

var stands: Array = []        # this cell's: {n, item, pos, owned, node}
var _barks: Dictionary = {}
var _look_at := 0.6         # a breath before the street's had its first look at who's about


static func _rows_of(file: String) -> Array:
	var doc: Variant = JSON.parse_string(FileAccess.get_file_as_string(Talk.raws().path_join(file)))
	return (doc as Dictionary).get("tables", []) if doc is Dictionary else []


func _init() -> void:
	for f: String in BARKS:
		for t: Variant in _rows_of(f):
			if t is Dictionary:
				_barks[String(t.get("key", ""))] = t.get("rows", [])


## Onto the scene's sim: the numbers come across once.
func bind(s: Object) -> bool:
	sim = s
	if sim == null or not sim.has_method("goods_rules"):
		return false
	rules = sim.call("goods_rules")
	return rules.size() > Rule.FORCED_YIELD


## The scene's own: every board it keeps, this cell's stands and the snug, and the E's and topics
## said where they're asked. synty_scene.gd calls this once its ledger, ring and standings are up.
static func attach(scene: Node) -> Contraband:
	here = null
	var c := Contraband.new()
	c.name = "Contraband"
	c.trade = scene.get("_trade")
	c.crimes = scene.get("_crimes")
	c.ring = scene.get("_ring")
	c.standing = scene.get("_standing")
	c.sheet = scene.get("_sheet")
	c.street = scene.get("_street")
	c.search = scene.get("_search")
	c.lodging = scene.get("_lodging")
	c.ward = scene.get("_ward")
	c.steel = scene.get("_steel")
	c.people = scene.get("_people")
	c.cell = String(scene.get("_here")).get_file().get_basename()
	c.clock = Callable(scene, "_ward_now")
	if c.steel == null or not c.bind(c.steel.sim):
		return null
	scene.add_child(c)
	c.open_cell()
	var picking: Variant = scene.get("_picking")
	if picking is LockPanel:
		(picking as LockPanel).heard = c.lid_heard
	return c


## This cell's boards: the save's part, the hooks, the topics, what's stood about.
func open_cell() -> void:
	here = self
	if search != null:
		search.thief = self
	Saves.part(PART, keep, take)
	Hooks.on.crime.connect(_on_crime)
	Hooks.add_interact(self, true)
	Talk.provide(self)
	_build_stands()
	_bale_home()


func keep() -> Dictionary:
	return {"burgled": burgled.duplicate(), "heard": heard.duplicate(), "taken": taken.duplicate(),
			"skinned": skinned.duplicate(), "marked": marked, "snug": snug.duplicate(), "bale_seen": bale_seen}


func take(d: Variant) -> void:
	if not d is Dictionary:
		return
	burgled = (d as Dictionary).get("burgled", {}).duplicate()
	heard = (d as Dictionary).get("heard", {}).duplicate()
	taken = (d as Dictionary).get("taken", {}).duplicate()
	skinned = (d as Dictionary).get("skinned", {}).duplicate()
	marked = int(d.get("marked", 0))
	snug = (d as Dictionary).get("snug", snug).duplicate()
	bale_seen = bool(d.get("bale_seen", false))
	for s: Dictionary in stands:
		if taken.has("%s/%d" % [cell, int(s["n"])]) and is_instance_valid(s["node"]):
			(s["node"] as Node3D).visible = false


# ---------------------------------------------------------------- the ledger's side of a crime
## Every act on your own name's ledger, the way DialogueDirector::noteCrime has it: the roofs warm
## to it (and the Watch cools, the mirror's own half), and the skill it is gets a use, two if
## nobody saw. A lift's use is the street's own already (game/street.gd), and a roof run is the
## roofs' package's to say.
func _on_crime(act: int, witnessed: bool, _heat: int) -> void:
	if act == Crimes.Act.ROOF_RUN:
		return
	if standing != null and crimes != null:
		standing.add(ROOFS, crimes.rule[Crimes.Rule.STANDING_LIFT + act])
	if sheet != null and SKILL.has(act) and act != Crimes.Act.LIFT:
		sheet.use(String(SKILL[act]), 1 if witnessed else 2)


## Who'd make you out now, the noise `din` over your feet: the street's own rule. Not `but`.
func _eyes(din: int, but: int = -1) -> Array:
	if street == null:
		return []
	return street.made_out(din).filter(func(e: int) -> bool: return e != but)


func _seer(eyes: Array) -> int:
	if street == null:
		return Ring.Seer.STRANGER
	for e: int in eyes:
		if street._is_priest(e):
			return Ring.Seer.PRIEST
	return street._seer


func _judge(v: Dictionary) -> void:
	if street != null and street.steel != null:
		street._judged(v)


## A crime that goes down on the ledger, through whatever face is up: {seen, heat}.
func _commit(what: int, crime: int, eyes: Array) -> Dictionary:
	var seen := not eyes.is_empty()
	if crimes != null:
		crimes.seers = eyes   # who'll remember it (game/social.gd)
	if ring == null:
		if crimes != null:
			crimes.note(crime, seen)
		return {"seen": seen}
	var v := ring.act(what, crimes.heat_of(crime) if seen else 0, seen, _seer(eyes), crime)
	if seen:
		_judge(v)
	return {"seen": seen, "heat": v.get("heat", 0)}


func _bark(key: String, turn: int = 0) -> String:
	var rows: Array = _barks.get(key, [])
	return String(rows[absi(turn) % rows.size()]) if not rows.is_empty() else ""


# ---------------------------------------------------------------- the sack
func sack() -> PackedInt32Array:
	return sim.call("sack") if sim != null else PackedInt32Array()


func held(good: int) -> int:
	var s := sack()
	return s[good] if s.size() > good else 0


static func good_of(id: String) -> int:
	return IDS.find(id)


## Out of a box and into the sack (Search.take, for a sack good): {done, line}.
func into_sack(id: String, name: String) -> Dictionary:
	var g := good_of(id)
	if g < 0 or sim == null:
		return {"done": false, "line": "THAT STAYS WHERE IT IS."}
	if int(sim.call("sack_add", g, 1)) != 1:
		var s := sack()
		return {"done": false, "line": "THE SACK'S FULL. %d OF %d DRAMS." % [s[6], rules[Rule.STASH_DRAMS]]}
	var s := sack()
	return {"done": true, "line": "TAKEN - %s. INTO THE SACK. %d/%d." % [name.to_upper(), s[6], rules[Rule.STASH_DRAMS]]}


## The search page's word on it, beside your load.
func sack_said() -> String:
	var s := sack()
	if s.size() < 7:
		return ""
	var b := bale()
	return "SACK %d/%d%s" % [s[6], rules[Rule.STASH_DRAMS], "  BALE" if b.size() > 0 and b[0] == 1 else ""]


## What a watchman's hand in it would find: the sim's own read (the Watch's GOODS cause, and the
## heat it'd put on you). Whoever does the frisking reads this; the seizure's the bench's.
func illicit() -> Dictionary:
	var s := sack()
	return {"units": s[7], "drams": s[8], "heat": s[9]} if s.size() > 9 else {"units": 0, "drams": 0, "heat": 0}


# ---------------------------------------------------------------- a box that isn't yours
## The stash record a hold key was made from, here.
func _rec_of(key: String) -> Dictionary:
	if search == null:
		return {}
	for rec: Dictionary in search.stashes(cell):
		if "%s/stash:%s" % [cell, rec["name"]] == key:
			return rec
	return {}


## Whether a hold is somebody's: a box with a room on it, or a lock on it. Your own room's isn't.
func owned_box(key: String) -> bool:
	var rec := _rec_of(key)
	if rec.is_empty() or not (rec.has("room") or rec.has("lock")):
		return false
	return lodging == null or not lodging.yours(String(rec.get("room", "")))


## The first hand into somebody's box (Search.take): the burglary goes down, once a box
## (Tavern::crackStrongbox). Seen if anybody makes you out at it now, or heard the lid go. The
## anonymous loot a fence buys by the handful goes by with it. The word for the take line.
func took_from(key: String) -> String:
	if not owned_box(key):
		return ""
	if burgled.has(key):
		return "THEIRS"
	burgled[key] = true
	var eyes := _eyes(0)
	if heard.has(key) and eyes.is_empty() and street != null and not street._sight.is_empty():
		eyes = [street._sight[0]]   # they heard the boot; they come and look
	var forced := bool(search.holds.get(key, {}).get("forced", false)) if search != null else false
	var craft := sheet.level(HANDS) if sheet != null else 0
	var hands := 100
	if crimes != null and crimes.live():
		hands = int(crimes.state()[Crimes.State.TAKE_PERCENT])
	var pieces := maxi(1, (1 + craft / 20) * hands / 100)
	if search != null and search.holds.has(key):
		# the coin's crackStrongbox's: what's in it and a cracksman's eye for the rest, at what your
		# hands still manage, and a stove-in lid spills the half of the eye's share too
		var eye := craft / 4 * (rules[Rule.FORCED_YIELD] if forced and rules.size() > Rule.FORCED_YIELD else 100) / 100
		search.holds[key]["coin"] = (int(search.holds[key]["coin"]) + eye) * hands / 100
	if crimes != null:
		crimes.loot(pieces)
	var r := _commit(Ring.Act.BURGLE, Crimes.Act.BURGLE, eyes)
	var said := "THEIRS. CRACKED IT - %d %s%s" % [pieces, "PIECE" if pieces == 1 else "PIECES",
			", AND SEEN" if r["seen"] else ""]
	if forced:
		said += ", AND IT SHOWS"
	return said


## The boot through the lid (LockPanel._force): the sim's kForceNoise, and whoever's near enough
## hears it. Somebody did: it goes down the way a seen wire does, and " SEEN." for the line.
func lid_heard(key: String) -> String:
	if search != null and search.holds.has(key):
		search.holds[key]["forced"] = true
	var eyes := _eyes(rules[Rule.FORCE_NOISE] if rules.size() > Rule.FORCE_NOISE else 88)
	if eyes.is_empty():
		return ""
	heard[key] = true
	if ring != null:
		_judge(ring.act(Ring.Act.PICK, ring.rule[Ring.Rule.OFFENCE_HEAT], true, _seer(eyes)))
	return " SEEN."


# ---------------------------------------------------------------- a lift that went wrong
## The scene's hand in a coat came back (Street.lift): caught, and their guild has it against you
## (DialogueDirector's PickPocket: Deed::Robbed on the speaker's faction).
func lifted(tags: Dictionary, r: Dictionary) -> int:
	if not bool(r.get("caught", false)) or standing == null:
		return 0
	var g := standing.faction_of(tags)
	return standing.deed(g, Standing.Deed.ROBBED) if not g.is_empty() else 0


# ---------------------------------------------------------------- things stood about
func _build_stands() -> void:
	stands.clear()
	var doc: Variant = JSON.parse_string(FileAccess.get_file_as_string(Talk.raws().path_join(STANDS)))
	if not doc is Dictionary:
		return
	var n := 0
	for s: Variant in (doc as Dictionary).get("cells", {}).get(cell, []):
		if not s is Dictionary:
			continue
		var p: Array = s.get("pos", [0, 0, 0])
		var rec := {"n": n, "item": String(s.get("item", "")), "pos": Vector3(p[0], p[1], p[2]),
				"owned": bool(s.get("owned", true)), "yaw": float(s.get("yaw", 0.0)), "hang": bool(s.get("hang", false)),
				"node": null}
		n += 1
		if taken.has("%s/%d" % [cell, int(rec["n"])]):
			stands.append(rec)
			continue
		rec["node"] = _stand_look(rec)
		stands.append(rec)


func _stand_look(rec: Dictionary) -> Node3D:
	if not is_inside_tree() and get_parent() == null:
		return null
	var node: Node3D = Ground.look(String(rec["item"]), bool(rec["hang"]), get_parent())
	if node == null:
		return null
	add_child(node)
	node.global_transform = Transform3D(Basis(Vector3.UP, deg_to_rad(float(rec["yaw"]))), rec["pos"])
	return node


## The stand you're looking straight at, in reach: its place in `stands`, or -1.
func stand_at(at: Dictionary) -> int:
	var player: Node3D = at.get("player")
	if player == null or steel == null:
		return -1
	var best := -1
	var near := 1.7
	for k in stands.size():
		var s: Dictionary = stands[k]
		if taken.has("%s/%d" % [cell, int(s["n"])]):
			continue
		var pos: Vector3 = s["pos"]
		var d := Vector2(pos.x - player.global_position.x, pos.z - player.global_position.z).length()
		if d > near or absf(pos.y - player.global_position.y) > 2.2:
			continue
		if not steel.on_dot(pos + Vector3(0, 0.05, 0), 0.22):
			continue
		near = d
		best = k
	return best


## Off a stand and into the pack (Tavern::takeGroundItem): somebody's is THEIRS, and a lift under
## whatever face is up if it was seen. {done, line}.
func take_stand(k: int, crouched: bool) -> Dictionary:
	var s: Dictionary = stands[k]
	var id := String(s["item"])
	var i := trade.info(id)
	if i.is_empty():
		return {"done": false, "line": "NOTHING THERE."}
	if bool(i.get("fixed", false)):
		return {"done": false, "line": "THE %s DOES NOT TRAVEL." % String(i["name"]).to_upper()}
	var owned := bool(s["owned"])
	if not trade.give(id, 1, owned):
		var l := trade.weight()
		return {"done": false, "line": "TOO MUCH ON YOU ALREADY. %d OF %d DRAMS." % [l.x, l.y]}
	taken["%s/%d" % [cell, int(s["n"])]] = true
	if is_instance_valid(s["node"]):
		(s["node"] as Node3D).queue_free()
	s["node"] = null
	var l := trade.weight()
	var name := String(i.get("name", id)).to_upper()
	if not owned:
		return {"done": true, "line": "TAKEN - %s. %d %s. %d/%d." % [name, int(i["drams"]),
				"DRAM" if int(i["drams"]) == 1 else "DRAMS", l.x, l.y]}
	# crouched is the quiet take: the noise is the feet's, and the street reads it as it is
	var r := _commit(Ring.Act.LIFT, Crimes.Act.LIFT, _eyes(0))
	return {"done": true, "line": "TAKEN - %s. THEIRS%s %d/%d." % [name,
			", AND SEEN." if r["seen"] else ". NOBODY SAW.", l.x, l.y], "seen": r["seen"], "quiet": crouched}


# ---------------------------------------------------------------- the snug's bales
func bale() -> PackedInt32Array:
	return sim.call("bale") if sim != null else PackedInt32Array()


func carrying() -> bool:
	var b := bale()
	return b.size() > 0 and b[0] == 1


func _night() -> int:
	# the doors open at noon: a night runs from one noon to the next
	var h := int(clock.call()) if clock.is_valid() else 0
	return (h - 12) / 24 if h >= 12 else -1


## Three a night, restocked when the doors open.
func bales_left() -> int:
	var night := _night()
	if int(snug["night"]) != night:
		snug = {"night": night, "left": rules[Rule.BALES_PER_NIGHT] if rules.size() > Rule.BALES_PER_NIGHT else 3}
	return int(snug["left"])


## E at the snug's stack (Tavern::handleBale). {done, line}.
func handle_bale() -> Dictionary:
	if carrying():
		sim.call("bale_drop")
		snug["left"] = mini(rules[Rule.BALES_PER_NIGHT], bales_left() + 1)
		_bale_look()
		return {"done": true, "line": "PUT IT DOWN."}
	if standing == null or not standing.member(ROOFS):
		return {"done": false, "line": "IT IS NOT YOURS TO PICK UP."}
	var left := bales_left()
	if left <= 0:
		return {"done": false, "line": "THE SNUG IS EMPTY TONIGHT."}
	snug["left"] = left - 1
	var good: int = BALE_GOODS[clampi(left - 1, 0, BALE_GOODS.size() - 1)]
	sim.call("bale_take", good, rules[Rule.BALE_UNITS])
	bale_seen = false
	_bale_look()
	return {"done": true, "line": "A BALE OF %s - %d IN IT." % [LABELS[good], rules[Rule.BALE_UNITS]]}


## Out of the house with one on your shoulder: the boat's buyer at the corner takes it, and the
## run's the ledger's (Tavern's threshold). Seen if anybody had you with it on the way out.
func deliver(seen_out: bool) -> Dictionary:
	if not carrying():
		return {}
	var eyes := _eyes(0)
	var seen := seen_out or bale_seen or not eyes.is_empty()
	if seen and eyes.is_empty() and street != null and not street._sight.is_empty():
		eyes = [street._sight[0]]
	var pay := int(sim.call("bale_deliver", 1))
	trade.add_coin(pay)
	var r := _commit(Ring.Act.SMUGGLE, Crimes.Act.SMUGGLE, eyes if seen else [])
	bale_seen = false
	return {"pay": pay, "seen": r["seen"], "line": "THE BALE'S GONE TO THE BUYER - %dC%s" % [pay, ", AND SEEN." if r["seen"] else "."]}


var _stack: Node3D
var _home_said := false


func _bale_home() -> void:
	if cell == SNUG_CELL:
		_bale_look()


func _bale_look() -> void:
	if cell != SNUG_CELL or get_parent() == null:
		return
	if is_instance_valid(_stack):
		_stack.queue_free()
	_stack = Ground.bales(bales_left())
	add_child(_stack)
	_stack.global_position = SNUG


func _process(delta: float) -> void:
	if sim == null or not carrying():
		return
	_look_at -= delta
	if _look_at > 0.0:
		return
	_look_at = 0.3
	if HOUSE.has(cell):
		bale_seen = not _eyes(0).is_empty()   # the last look before the threshold is the one that counts
	elif not _home_said:
		_home_said = true   # a frame in, the street's had its look at who's about
		var r := deliver(false)
		if not r.is_empty() and steel != null:
			steel.say(String(r["line"]), 3.2)


# ---------------------------------------------------------------- the rats
## A dead rat in reach, on the dot: its place in the steel's foes, or -1.
func rat_at(at: Dictionary) -> int:
	if steel == null or at.get("player") == null:
		return -1
	var from: Vector3 = (at["player"] as Node3D).global_position
	for k in steel.foes.size():
		var f: Dictionary = steel.foes[k]
		if String(f.get("kind", "")) != "rat" or not f["dead"] or not is_instance_valid(f["node"]):
			continue
		var to: Vector3 = (f["node"] as Node3D).global_position - from
		if absf(to.y) > 1.2 or Vector2(to.x, to.z).length() > 1.7:
			continue
		if steel.on_dot((f["node"] as Node3D).global_position + Vector3(0, 0.1, 0), 0.5):
			return k
	return -1


## Tavern::takeScalp: one to a rat, into the sack, and it's fieldcraft. Not a crime.
func skin(k: int) -> Dictionary:
	if k < 0 or k >= steel.foes.size():
		return {"done": false, "line": "NOTHING HERE TO SKIN."}
	var at := "%s/%d" % [cell, int(steel.foes[k].get("i", k))]
	if skinned.has(at):
		return {"done": false, "line": "ALREADY TAKEN."}
	if int(sim.call("sack_add", Good.SCALP, 1)) != 1:
		return {"done": false, "line": "YOU CANNOT CARRY ANOTHER THING."}
	skinned[at] = true
	var rose := sheet.use(FIELD) if sheet != null else ""
	return {"done": true, "line": "ONE SCALP. THE WARD PAYS FOR THESE." + ("  " + rose if not rose.is_empty() else "")}


# ---------------------------------------------------------------- E (Hooks)
func prompt(at: Dictionary) -> String:
	if steel == null or steel.down:
		return ""
	var k := stand_at(at)
	if k >= 0:
		var s: Dictionary = stands[k]
		return "%s  --  %s%s" % ["Take quietly" if bool(at.get("crouched", false)) else "Take",
				trade.name_of(String(s["item"])).capitalize(), "  --  theirs" if bool(s["owned"]) else ""]
	if cell == SNUG_CELL and _at_snug(at):
		return "Put the bale down" if carrying() else "Take a bale  --  %d left" % bales_left()
	if rat_at(at) >= 0:
		return "Skin  --  a rat"
	return ""


func _at_snug(at: Dictionary) -> bool:
	var player: Node3D = at.get("player")
	if player == null:
		return false
	var d := Vector2(SNUG.x - player.global_position.x, SNUG.z - player.global_position.z).length()
	return d <= 1.6 and steel.on_dot(SNUG + Vector3(0, 0.35, 0), 0.5)


func interact(at: Dictionary) -> bool:
	var got := {}
	var k := stand_at(at)
	if k >= 0:
		got = take_stand(k, bool(at.get("crouched", false)))
		if got["done"]:
			Sound.play("ClothRustle", 0.5)
	elif cell == SNUG_CELL and _at_snug(at):
		got = handle_bale()
		if got["done"]:
			Sound.play("ThudMedium")
	else:
		var r := rat_at(at)
		if r < 0:
			return false
		got = skin(r)
	if steel != null:
		steel.say(String(got.get("line", "")), 3.0)
	return true


# ---------------------------------------------------------------- talk (Talk.provide)
func _index_of(tags: Dictionary) -> int:
	for i in people.size():
		if (people[i] as Dictionary).get("tags") == tags:
			return i
	return -1


func _is_watch(tags: Dictionary) -> bool:
	return String(tags.get("job", "")) == "watch"


## What's in their coat: what the street says, else what pockets.json gives them.
func purse_of(tags: Dictionary) -> int:
	if ward != null:
		var b := ward.body(Ward.key_of(cell, tags))
		if not b.is_empty():
			return int(b["coin"])
	return search.purse(tags) if search != null else 0


## Leaned on: anybody with a purse who isn't the Watch, the house's muscle or the fence.
func leanable(tags: Dictionary) -> bool:
	if _is_watch(tags) or String(tags.get("who", "")) == FENCE or String(tags.get("call", "")).to_lower().contains("bouncer"):
		return false
	return purse_of(tags) > 0


## Stolen things in the pack a fence would take: whole rows of somebody's, not worn.
func stolen_rows() -> Array:
	var out: Array = []
	if trade == null:
		return out
	for c: Dictionary in trade.carried():
		if int(c["count"]) > 0 and int(c["stolen"]) >= int(c["count"]) and not bool(c["worn"]):
			out.append(c)
	return out


func _for_sale() -> int:
	var n := crimes.loot() if crimes != null else 0
	for c: Dictionary in stolen_rows():
		n += int(c["count"])
	return n


func topics_for(tags: Dictionary) -> Array:
	var out: Array = []
	if leanable(tags):
		out.append(T_LEAN)
	if String(tags.get("who", "")) == FENCE:
		out.append(T_FENCE)
	if String(tags.get("job", "")) == "clergy" and held(Good.SCALP) > marked:
		out.append(T_SIGN)
	if _is_watch(tags) and held(Good.SCALP) > 0:
		out.append(T_SCALPS)
	return out


func title_of(topic: String, _tags: Dictionary) -> String:
	match topic:
		T_LEAN:
			return "Lean on them"
		T_FENCE:
			return "Sell what you took (%d)" % _for_sale()
		T_SIGN:
			return "Ask the Flame to sign"
		T_SCALPS:
			return "Turn in the scalps (%d)" % held(Good.SCALP)
	return ""


func is_new(_topic: String, _tags: Dictionary) -> bool:
	return false


func answer(topic: String, tags: Dictionary) -> Variant:
	match topic:
		T_LEAN:
			return lean(tags)
		T_FENCE:
			return fence(tags)
		T_SIGN:
			return sanction()
		T_SCALPS:
			return redeem()
	return ""


## The fence (DialogueDirector's Fence): a Cutpurse's rung opens it, and the rate's your rung and
## what the roofs think of you. Everything you took goes: the loot a box gave up, and whole rows
## of somebody's out of the pack at their worth at the same rate.
func fence(tags: Dictionary) -> Dictionary:
	if standing == null or not standing.unlocked(ROOFS, "fence"):
		var no := _bark("faction.skyrunners.blocked", hash(cell))
		return {"text": no if not no.is_empty() else "NOT TO YOU.", "ok": false}
	var loot := crimes.loot()
	var rows := stolen_rows()
	if loot <= 0 and rows.is_empty():
		return {"text": "YOU HAVE NOTHING TO SELL.", "ok": false}
	var r := standing.row(ROOFS)
	var rate := crimes.fence_rate(int(r.get("rank", 0)), int(r.get("standing", 0)))
	var paid := crimes.sell_loot(loot, rate) if loot > 0 else 0
	var pieces := loot
	for c: Dictionary in rows:
		var n := int(c["count"])
		if trade.drop(String(c["id"]), n) != n:
			continue
		paid += int(trade.info(String(c["id"])).get("royals", 0)) * n * rate / 100
		pieces += n
	trade.add_coin(paid)
	_commit(Ring.Act.FENCE, Crimes.Act.FENCE, _eyes(0, _index_of(tags)))
	var said := _bark("crime.fence", rate)
	return {"text": "%s (%d AT %d PERCENT - %dC)" % [said if not said.is_empty() else "TAKEN.", pieces, rate, paid],
			"ok": true, "coin": paid, "rate": rate}


## Leaning on somebody (DialogueDirector's Lean): not a roll, what they know of you against their
## nerve. Their guild has it against you either way, and it's an extortion whichever way it goes.
func lean(tags: Dictionary) -> Dictionary:
	var nerve := search.wits(tags) if search != null else 0
	var rank := int(standing.row(ROOFS).get("rank", 0)) if standing != null else 0
	var menace := rank * 7 + maxi(0, -Social.reputation()) / 2 + crimes.heat() / 8 + (6 if crimes.warrant() else 0)
	if standing != null:
		var g := standing.faction_of(tags)
		if not g.is_empty():
			standing.deed(g, Standing.Deed.ROBBED)
	var i := _index_of(tags)
	crimes.victim = i   # they'll remember it (game/social.gd)
	var eyes := [i] if i >= 0 else []
	eyes.append_array(_eyes(0, i))
	var name := String(tags.get("name", tags.get("call", "THEY"))).to_upper()
	if menace <= nerve:
		_commit(Ring.Act.EXTORT, Crimes.Act.EXTORT, eyes)
		return {"text": "%s LOOKS AT YOU AND WAITS. (%d AGAINST %d)" % [name, menace, nerve], "ok": false,
				"menace": menace, "nerve": nerve}
	var purse := purse_of(tags)
	var paid := 1 + purse / 3
	if ward != null and not ward.body(Ward.key_of(cell, tags)).is_empty():
		paid = ward.take(Ward.key_of(cell, tags), paid)
	trade.add_coin(paid)
	_commit(Ring.Act.EXTORT, Crimes.Act.EXTORT, eyes)
	var said := _bark("crime.lean", menace)
	return {"text": "%s (%dC)" % [said if not said.is_empty() else "THEY PAY.", paid], "ok": true, "coin": paid,
			"menace": menace, "nerve": nerve}


## The Flame's mark on what you've skinned: the Temple remembers a priest who signs for blood money.
func sanction() -> Dictionary:
	var fresh := held(Good.SCALP) - marked
	if fresh <= 0:
		var no := _bark("contract.sanction.refused")
		return {"text": no if not no.is_empty() else "NOTHING TO WEIGH.", "ok": false}
	marked += fresh
	if standing != null:
		standing.add(TEMPLE, 1)
	var said := _bark("contract.sanction", marked)
	return {"text": said if not said.is_empty() else "MARKED.", "ok": true, "marked": fresh}


## The ward's bounty, at a watchman: the marked ones paid by the scalp, the rest handed back.
func redeem() -> Dictionary:
	var n := mini(marked, held(Good.SCALP))
	if n <= 0:
		var no := _bark("thing.a_scalp.watch")
		return {"text": no if not no.is_empty() else "NOT WITHOUT THE FLAME'S MARK.", "ok": false}
	var out := int(sim.call("sack_take", Good.SCALP, n))
	marked -= out
	var pay := out * SCALP_PAY
	trade.add_coin(pay)
	var said := _bark("contract.paid.cull", out)
	return {"text": "%s (%d AT %dC - %dC)" % [said if not said.is_empty() else "PAID.", out, SCALP_PAY, pay],
			"ok": true, "coin": pay}
