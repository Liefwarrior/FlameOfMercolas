extends SceneTree
## Does the priest's bench hold (game/forge.gd, game/forge_panel.gd, game/grimoire_panel.gd)? No
## cell, no art: the sim's ForgeBench across the bridge (native/godot/gdext_forge.cpp), the shelf
## (game/craft.gd) and the Temple's ladder, with the game's own raws.
##
##     godot --headless --path godot --script res://tools/forge_check.gd
##
## A stranger's turned away from the bench and has no "Compose a crafting" on Maell's list. Sworn
## in and risen to the rung that opens it, the topic's there and E at the long table offers it
## (and doesn't from across the room). The bench comes up with its five questions; a composition
## the forge won't have is refused by name and the bench stays up; one it will have is struck, and
## then it's known, forged, on the bar, in hand if nothing was, and named for what it does. The
## same one struck twice is the same crafting. Onto a second cell's sim it goes back on the shelf
## at the same price. The grimoire lists what you know with yours marked, takes one in hand and
## moves it about the bar, and says what each does. And G is a key.

const MAELL := {"id": "maell_0", "who": "maell", "job": "clergy", "call": "Priest of the Flame", "name": "Father Maell",
		"teaches": true, "known": true}
const VENN := {"id": "venn_1", "who": "venn", "job": "trade", "call": "Landlord", "known": true}

var wrong: PackedStringArray = []


## Just enough of a cell: who's in the room.
class Cell extends Node:
	var _people: Array = []


func _init() -> void:
	_run.call_deferred()


func _run() -> void:
	Hooks.reset()
	var world := Node3D.new()
	root.add_child(world)
	var player := CharacterBody3D.new()
	world.add_child(player)
	var cam := Camera3D.new()
	player.add_child(cam)
	var steel := Steel.open(player, cam, func(_a: Variant = null) -> void: pass, "forge_check", "Forge check")
	if steel == null:
		print("forge check: no sim -- %s" % SimBridge.why)
		quit(1)
		return
	world.add_child(steel)
	var sim := steel.sim
	if not sim.has_method("forge_open"):
		print("forge check: the sim has no bench in it (rebuild the library)")
		quit(1)
		return
	var who := {"origin": "own", "calling": "dockhand", "homeland": "trojian"}
	var sheet := Sheet.new()
	sheet.start = who
	sheet.bind(sim)
	var standing := Standing.new()
	standing.start = who
	standing.sheet = sheet
	if not standing.bind(sim):
		wrong.append("the standings won't bind")
	var talk := Talk.new()
	talk.load_all()
	talk.standing = standing
	var craft := steel.craft
	craft.sheet = sheet
	craft.meter()
	talk.craft = craft
	var cell := Cell.new()
	world.add_child(cell)
	var priest := Node3D.new()
	cell.add_child(priest)
	cell._people = [{"tags": MAELL, "node": priest}, {"tags": VENN, "node": Node3D.new()}]

	var f := Forge.new()
	f.scene = cell
	f.bind(steel, standing, talk, "mission")
	cell.add_child(f)
	f.open_cell()
	if f.rule.size() < 8 or f.rule[Forge.Rule.FIELDS] != 5:
		wrong.append("the bench's rules came across as %s" % [f.rule])

	_stranger(f, talk)
	_rise(f, standing, sheet, craft)
	_table(f, player)
	_compose(f, craft)
	_second_cell(f, craft, world)
	_book(f, craft)
	_keys()
	_done()


func _stranger(f: Forge, talk: Talk) -> void:
	if f.opens_to(MAELL) or talk.topics_for(MAELL).has(Forge.TOPIC):
		wrong.append("the bench is open to a stranger")
	var got := f.open_bench(MAELL)
	if got["ok"] or String(got["text"]).is_empty() or f.up():
		wrong.append("a stranger sat down at the bench: %s" % [got])
	if f.opens_to(VENN):
		wrong.append("a landlord has a bench")


## Sworn to the Temple and up its ladder to the rung with the bench on it.
func _rise(f: Forge, standing: Standing, sheet: Sheet, craft: Craft) -> void:
	var got := standing.ask(Standing.JOIN, MAELL)
	if not got.get("ok", false) or not standing.member("temple"):
		wrong.append("Maell won't swear you in: %s" % [got])
		return
	for i in 4000:   # the rung wants hands as well as standing
		if sheet.level("linkcraft") >= 7:
			break
		sheet.use("linkcraft", 3)
	craft.meter()
	standing.add("temple", 90)
	for i in 4:
		if standing.unlocked("temple", "forge"):
			break
		standing.ask(Standing.RISE, MAELL)
	if not standing.unlocked("temple", "forge"):
		wrong.append("LINKCRAFT %d and the Temple at %d doesn't open the bench: %s" % [sheet.level("linkcraft"),
				standing.standing("temple"), standing.row("temple")])
	if not f.opens_to(MAELL):
		wrong.append("the rung's held and Maell still won't have you at the bench")
	if not f.topics_for(MAELL).has(Forge.TOPIC) or f.title_of(Forge.TOPIC, MAELL) != "Compose a crafting":
		wrong.append("no Compose a crafting on Maell's list: %s" % [f.topics_for(MAELL)])
	if not f.topics_for(VENN).is_empty():
		wrong.append("Venn offers the bench")


## E at the Mission's long table, and not from across the room.
func _table(f: Forge, player: CharacterBody3D) -> void:
	var mid: Vector3 = Forge.BENCH["mission"][0]
	player.global_position = mid + Vector3(0.9, -0.78, 0.0)
	if f.prompt({"player": player}).is_empty():
		wrong.append("no E at the long table")
	player.global_position = mid + Vector3(6.0, -0.78, 0.0)
	if not f.prompt({"player": player}).is_empty():
		wrong.append("E reaches the bench from across the room")
	f.cell = "gull"
	player.global_position = mid + Vector3(0.9, -0.78, 0.0)
	if not f.prompt({"player": player}).is_empty():
		wrong.append("there's a bench in a cell that hasn't one")
	f.cell = "mission"


func _compose(f: Forge, craft: Craft) -> void:
	var got := f.open_bench(MAELL)
	if not got["ok"] or not f.up() or String(got["text"]).is_empty():
		wrong.append("the bench won't come up: %s" % [got])
		return
	var rows := f.rows()
	if rows.size() != 5 or rows.any(func(r: Dictionary) -> bool: return String(r["label"]).is_empty() or String(r["value"]).is_empty()):
		wrong.append("the five questions read %s" % [rows])
	if rows.filter(func(r: Dictionary) -> bool: return r["on"]).size() != 1:
		wrong.append("the cursor's on %d of the questions" % rows.filter(func(r: Dictionary) -> bool: return r["on"]).size())
	var at := f.bench[Forge.Bench.FIELD]
	f.move(1)
	if f.bench[Forge.Bench.FIELD] == at:
		wrong.append("S doesn't walk the questions")
	f.move(-1)
	if f.cost().y <= 0:
		wrong.append("these hands hold nothing tonight: %s" % [f.cost()])

	# nothing moved: the forge says no by name, and the bench stays up to be fixed
	var known := craft.known.size()
	f.lay(1, 0, 0, 0, 1)
	if f.problem().is_empty():
		wrong.append("a wound of nothing has nothing wrong with it")
	var no := f.commit()
	if no["ok"] or int(no["error"]) == Forge.Err.NONE or String(no["text"]).is_empty() or not f.up():
		wrong.append("a wound of nothing was struck: %s" % [no])
	if craft.known.size() != known or not craft.forged.is_empty():
		wrong.append("a refusal went on the shelf")

	# a small mend by touch: struck, and it's yours
	f.lay(1, 0, 1, 0, 1)
	if not f.problem().is_empty() or f.cost().x <= 0 or f.cost().x > f.cost().y:
		wrong.append("a mend of 1 by touch: %s, cost %s" % [f.problem(), f.cost()])
	var held := craft.held
	var yes := f.commit()
	if not yes["ok"] or not yes.get("new", false) or not Craft.is_forged(String(yes.get("id", ""))):
		wrong.append("a mend of 1 by touch wasn't struck: %s" % [yes])
		return
	var id := String(yes["id"])
	if not craft.known.has(id) or craft.forged.size() != 1 or craft.at(id) < 0 or craft.crafted() != 1:
		wrong.append("struck and not on the shelf: known %s, forged %s" % [craft.known, craft.forged])
	if craft.name_of(id) != "Mend 1, touch":
		wrong.append("it's called %s" % craft.name_of(id))
	if craft.quick.find(Quick.CRAFT + id) < 0:
		wrong.append("struck and not on the bar")
	if held.is_empty() and craft.held != id:
		wrong.append("nothing was in hand and it still isn't")
	if craft.cost(id) <= 0 or not craft.carries(id):
		wrong.append("yours costs %d to open and %s" % [craft.cost(id), craft.why_not(id)])
	if not String(yes["text"]).contains("MEND 1, TOUCH"):
		wrong.append("the bench didn't say what was made: %s" % yes["text"])
	if f.up():
		wrong.append("the bench is still up after a strike")

	# the same one again is the same crafting
	f.again()
	f.lay(1, 0, 1, 0, 1)
	var twice := f.commit()
	if not twice["ok"] or twice.get("new", true) or String(twice.get("id", "")) != id or craft.forged.size() != 1:
		wrong.append("the same composition twice: %s, %d on the shelf" % [twice, craft.forged.size()])

	# and a second one is a second
	f.again()
	f.lay(3, 2, 2, 60, 0)   # a light held on yourself
	if f.problem().is_empty():
		var lit := f.commit()
		if not lit["ok"] or craft.forged.size() != 2:
			wrong.append("a held light: %s" % [lit])
	if f.close() != "TOOLS DOWN." or f.up():
		wrong.append("the tools won't go down")
	if f._bench_page != null and f._bench_page.open:
		f._bench_page.end()
	paused = false


## Through a door: the next cell has a sim of its own and the shelf on it is only the raws'.
func _second_cell(f: Forge, craft: Craft, world: Node3D) -> void:
	if craft.forged.is_empty():
		return
	var id := String(craft.forged[0]["id"])
	var cost := craft.cost(id)
	var kept := craft.keep()
	var player := CharacterBody3D.new()
	world.add_child(player)
	var cam := Camera3D.new()
	player.add_child(cam)
	var next := Steel.open(player, cam, func(_a: Variant = null) -> void: pass, "forge_check_2", "Forge check")
	if next == null:
		wrong.append("no second sim -- %s" % SimBridge.why)
		return
	world.add_child(next)
	var there := next.craft
	there.sheet = craft.sheet
	there.take(kept)
	there.bind(next.sim)
	there.meter()
	if there.forged.size() != craft.forged.size() or there.at(id) < 0 or not there.known.has(id):
		wrong.append("yours didn't come through the door: forged %s, at %d" % [there.forged, there.at(id)])
	elif there.cost(id) != cost or there.name_of(id) != craft.name_of(id) or not there.carries(id):
		wrong.append("yours came through as %s at %d (was %s at %d)" % [there.name_of(id), there.cost(id),
				craft.name_of(id), cost])
	if there.quick.find(Quick.CRAFT + id) != craft.quick.find(Quick.CRAFT + id):
		wrong.append("it changed slots on the way through")
	f.bind(f.steel, f.standing, f.talk, "mission")   # the bench back on the first cell's sim


func _book(f: Forge, craft: Craft) -> void:
	var book: GrimoirePanel = f._book
	if book == null:
		wrong.append("no grimoire on the bench")
		return
	var rows := book.rows()
	if rows.size() != craft.known.size() or rows.is_empty():
		wrong.append("the grimoire has %d rows for %d craftings" % [rows.size(), craft.known.size()])
		return
	if rows.filter(func(r: Dictionary) -> bool: return r["yours"]).size() != craft.crafted():
		wrong.append("the grimoire marks %d as yours of %d" % [rows.filter(func(r: Dictionary) -> bool: return r["yours"]).size(),
				craft.crafted()])
	if rows.filter(func(r: Dictionary) -> bool: return r["held"]).size() != 1:
		wrong.append("the grimoire has %d in hand" % rows.filter(func(r: Dictionary) -> bool: return r["held"]).size())
	f.open_grimoire()
	if not book.open or rows[book.cursor]["id"] != craft.held:
		wrong.append("the grimoire doesn't open on the one in hand")
	for i in rows.size():
		book.cursor = i
		var id := String(rows[i]["id"])
		var what := book.describe(id)
		if not what.contains("MOVES ") or not what.contains("ACROSS "):
			wrong.append("%s reads: %s" % [id, what])
		if not GrimoirePanel.line(rows[i]).begins_with(craft.name_of(id).to_upper()):
			wrong.append("%s's row reads: %s" % [id, GrimoirePanel.line(rows[i])])
	book.cursor = rows.size() - 1
	var last := String(rows[-1]["id"])
	if book.take() != last or craft.held != last:
		wrong.append("Enter doesn't take it in hand")
	if not book.put(7) or craft.quick.slots[7] != Quick.CRAFT + last:
		wrong.append("8 doesn't put it on the eighth slot: %s" % [craft.quick.slots])
	if craft.quick.slots.count(Quick.CRAFT + last) != 1:
		wrong.append("it's on the bar %d times" % craft.quick.slots.count(Quick.CRAFT + last))
	if book.put(7) or craft.quick.find(Quick.CRAFT + last) >= 0:
		wrong.append("8 again doesn't take it off")
	book.put(7)
	book.step(1)
	if book.cursor != 0:
		wrong.append("S off the last row lands on %d" % book.cursor)
	book.end()
	if book.open or paused:
		wrong.append("the book's shut and the world hasn't started again")
	paused = false


func _keys() -> void:
	if not InputMap.has_action(&"grimoire") or Actions.key(&"grimoire") != KEY_G:
		wrong.append("the grimoire isn't on G")
	for a: StringName in Actions.WORLD:
		if a != &"grimoire" and Actions.key(a) == KEY_G:
			wrong.append("G is %s as well" % a)
	if not Controls.ROWS.any(func(r: Array) -> bool: return r[0] == &"grimoire"):
		wrong.append("the controls page has no row for the grimoire")


func _done() -> void:
	if wrong.is_empty():
		print("forge check: ok")
		quit(0)
	else:
		for w in wrong:
			print("forge check: ", w)
		quit(1)
