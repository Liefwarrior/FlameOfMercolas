extends SceneTree
## Do the boats and the carts go by the old build's rules (R14)? The fares and the hours off
## stages.json, the refusals in the old order with the old lines, and every stand standing on a place
## its cell really has. No sim, no art: the raws and the cells' own files.
##
##     godot --headless --path godot --script res://tools/passage_check.gd
##
## Says "passage check: ok" or what was wrong, exit 1 if anything was.

var wrong: PackedStringArray = []


func _init() -> void:
	_run.call_deferred()


func _run() -> void:
	var p := Passage.new()
	if not p.load_all():
		print("passage check: no stages.json")
		quit(1)
		return
	var at := {}
	for i in p.stages.size():
		at[String(p.stages[i]["id"])] = i
	for id: String in Passage.STANDS:
		if not at.has(id):
			wrong.append("%s stands somewhere but isn't a stage" % id)
	var quay: int = at.get("long_quay_stair", -1)
	var merle: int = at.get("merles_stair", -1)
	var strand: int = at.get("strand_shingle", -1)
	var bond: int = at.get("kings_bond_dock", -1)
	var weigh: int = at.get("weighhouse_dock", -1)
	var store: int = at.get("long_store_dispatch", -1)

	# the fares and the hours: base + tiles / per, truncated
	_leg(p, quay, strand, 122, 6, 2)     # 3 + 122/40, 1 + 122/90
	_leg(p, merle, quay, 74, 4, 1)       # 3 + 74/40, 1 + 74/90
	_leg(p, weigh, bond, 16, 2, 1)       # 2 + 16/40, 1 + 16/60
	if p.quote(quay, bond)["exists"] or p.quote(quay, quay)["exists"]:
		wrong.append("a boat quoted to a cart stop, or to itself")

	# built is stood in a cell; the rest nobody offers
	if p.built(store):
		wrong.append("the Long Store's built and it isn't")
	if p.onward(quay) != [merle, strand]:
		wrong.append("from the Long Quay a boat goes to %s" % [p.onward(quay)])
	if p.onward(bond) != [weigh]:
		wrong.append("from the Bond a cart goes to %s" % [p.onward(bond)])
	if p.in_cell("tarwalk_gull") != [merle, quay, weigh] and p.in_cell("tarwalk_gull") != [quay, merle, weigh]:
		wrong.append("the Tarwalk's stands are %s" % [p.in_cell("tarwalk_gull")])

	# the one order
	var N := Passage.No
	_no(p.refusal(quay, strand, 0, true, true, true, false), N.UNDERGROUND, "under the ward")
	_no(p.refusal(quay, strand, 0, false, true, true, false), N.IN_COMBAT, "in a fight")
	_no(p.refusal(quay, strand, 0, false, false, true, false), N.GUISE, "the Watch's face")
	_no(p.refusal(quay, -1, 0, false, false, false, false), N.NOT_A_STAGE, "nowhere")
	_no(p.refusal(-1, strand, 0, false, false, false, false), N.NO_STAGE_HERE, "from the street")
	_no(p.refusal(quay, quay, 0, false, false, false, false), N.ALREADY_HERE, "to where you are")
	_no(p.refusal(quay, bond, 0, false, false, false, false), N.WRONG_MODE, "a boat to a cart stop")
	_no(p.refusal(quay, strand, 0, false, false, false, false), N.UNKNOWN, "somewhere you've never stood")
	_no(p.refusal(quay, strand, 5, false, false, false, true), N.BROKE, "five coin for a six-coin fare")
	_no(p.refusal(quay, strand, 6, false, false, false, true), N.NONE, "the fare to the coin")

	# the old lines
	var lines := {
		Passage.line(N.GUISE, "boat"): "NO WATERMAN ROWS THE WATCH.",
		Passage.line(N.GUISE, "cart"): "NO CARTER HAULS THE WATCH.",
		Passage.line(N.NO_STAGE_HERE, "cart", "The King's Bond"): "CARTS LEAVE FROM THE KING'S BOND.",
		Passage.line(N.BROKE, "boat"): "THE WATERMAN WANTS COIN YOU HAVEN'T GOT.",
		Passage.line(N.UNKNOWN, "cart"): "YOU DON'T KNOW IT TO ASK FOR IT.",
		Passage.hours_text(1) + " " + Passage.hours_text(3): "1 HOUR 3 HOURS",
		Passage.landed("boat", "The Beaching Strand", 14): "THE WATERMAN PUTS YOU ASHORE AT THE BEACHING STRAND. 14:00.",
	}
	for got: String in lines:
		if got != lines[got]:
			wrong.append("says \"%s\", the old build said \"%s\"" % [got, lines[got]])

	# every stand on a place its cell has
	for id: String in Passage.STANDS:
		var st: Dictionary = Passage.STANDS[id]
		var src := FileAccess.get_file_as_string("res://cells/%s.py" % String(st["cell"]))
		for k in ["at", "down"]:
			if st.has(k) and not src.contains("c.place(\"%s\"" % String(st[k])):
				wrong.append("%s's %s, %s, isn't a place in %s" % [id, k, st[k], st["cell"]])

	if wrong.is_empty():
		print("passage check: ok")
		quit(0)
	else:
		for w in wrong:
			print("passage check: ", w)
		quit(1)


func _leg(p: Passage, a: int, b: int, tiles: int, fare: int, hours: int) -> void:
	var q := p.quote(a, b)
	if not q["exists"] or q["tiles"] != tiles or q["fare"] != fare or q["hours"] != hours:
		wrong.append("%s to %s: %s, wants %d tiles, %d C, %d hours" % [a, b, q, tiles, fare, hours])


func _no(got: Passage.No, want: Passage.No, what: String) -> void:
	if got != want:
		wrong.append("%s: refused %d, wants %d" % [what, got, want])
