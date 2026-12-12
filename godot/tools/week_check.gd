extends SceneTree
## Does being put down up top cost you a week? No cell, no art: which cells are under the ward,
## what a week is, and what a week does to the link meter.
##
##     godot --headless --path godot --script res://tools/week_check.gd
##
## Put down in the Outfall Dungeon and you come to where you came in, same as ever. Anywhere else
## a week goes by and the Mission's had you. Says "week check: ok" or what was wrong, exit 1 if
## anything was.

var wrong: PackedStringArray = []


func _init() -> void:
	_run.call_deferred()


func _run() -> void:
	if Rest.WEEK != 604800:
		wrong.append("a week's %d seconds" % Rest.WEEK)

	# every cell there is: the four under the ward keep you, the rest lose you a week
	var cells := DirAccess.get_files_at("res://cells")
	var seen := 0
	for f in cells:
		if not f.ends_with(".py"):
			continue
		var name := f.get_basename()
		seen += 1
		var under := Rest.UNDER.has(name)
		if Rest.loses_week(name) == under:
			wrong.append("%s %s a week and it shouldn't" % [name, "costs" if under else "doesn't cost"])
	if seen < 10:
		wrong.append("only %d cells to look at" % seen)
	for name in Rest.UNDER:
		if not cells.has(name + ".py"):
			wrong.append("there's no %s cell under the ward" % name)
	if Rest.loses_week("res://licensed/scenes/hanging_hall.json") or not Rest.loses_week("res://licensed/scenes/tarwalk_gull.json"):
		wrong.append("a cell's file isn't read the same as its name")
	if not cells.has(Rest.KEPT_CELL + ".py"):
		wrong.append("there's no %s cell to come to in" % Rest.KEPT_CELL)

	# a week off your feet and the meter's full
	var craft := Craft.new()
	craft.link = 0
	craft.rest(Rest.WEEK)
	if craft.link != craft.link_most:
		wrong.append("a week down and the meter's at %d of %d" % [craft.link, craft.link_most])

	if wrong.is_empty():
		print("week check: ok")
		quit(0)
	else:
		for w in wrong:
			print("week check: ", w)
		quit(1)
