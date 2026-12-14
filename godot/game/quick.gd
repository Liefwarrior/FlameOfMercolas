class_name Quick
extends RefCounted
## The quick bar: ten slots off the number row, 1 through 0, and the mouse wheel walks them.
##
## The old build's bar (native/src/render/session_menus.cpp, selectQuickSlot and cycleQuick). A
## slot holds a crafting or a thing you carry, by its id with what it is in front ("craft:wisp",
## "item:cudgel"), and pressing its number does what the slot holds -- a crafting goes to hand,
## a weapon goes to hand, something you eat or drink gets eaten or drunk. An empty slot says so out
## loud, and so does one naming a thing you're not carrying any more, because a key that silently
## does nothing is a key you read as broken.
##
## A crafting goes on the first free slot the moment the priest hands it over. Things go on from the
## pack page (I): pick the row, press the number. The same number on the same row takes it off.
##
## It rides on the shelf (game/craft.gd keeps one), so it goes through doors and into saves with it.

const COUNT := 10
const CRAFT := "craft:"
const ITEM := "item:"

var slots: Array = []   # COUNT of them, "" for empty
var sel := 0            # the one last picked, which the strip shows inverted


func _init() -> void:
	slots.resize(COUNT)
	slots.fill("")


## The key a slot sits on: 1..9, then 0.
static func digit(n: int) -> String:
	return str((n + 1) % COUNT)


## Which slot a key is, or -1: quick_1's key (1) is slot 0, quick_0's (0) is slot 9. A key press
## goes through Actions.slot() instead.
static func slot_of(key: int) -> int:
	for i in Actions.QUICK.size():
		if Actions.key(Actions.QUICK[i]) == key:
			return i
	return -1


static func is_craft(what: String) -> bool:
	return what.begins_with(CRAFT)


static func id_of(what: String) -> String:
	return what.substr(CRAFT.length()) if is_craft(what) else what.substr(ITEM.length())


## Where it already sits, or -1.
func find(what: String) -> int:
	return slots.find(what)


## Put it on the first free slot, if it isn't on one already. Returns where it is, -1 if the bar's
## full.
func fill(what: String) -> int:
	var at := find(what)
	if at >= 0:
		return at
	at = slots.find("")
	if at >= 0:
		slots[at] = what
	return at


## Put it on slot n. It comes off wherever else it was; whatever was on n comes off the bar. The
## same thing on the same slot again takes it off. True if it's on the bar after.
func bind(n: int, what: String) -> bool:
	if n < 0 or n >= COUNT:
		return false
	if slots[n] == what:
		slots[n] = ""
		return false
	var was := find(what)
	if was >= 0:
		slots[was] = ""
	slots[n] = what
	return true


## One step along, wrapping. Returns the slot it lands on.
func step(way: int) -> int:
	sel = posmod(sel + (-1 if way < 0 else 1), COUNT)
	return sel


## Do what slot n holds. A crafting goes to hand; a thing for the hand goes in it; a thing you eat
## or drink gets eaten or drunk, through the pack's own act so it's the same as E on its row. An
## empty slot and a thing you've put down say so. Returns the line to say, "" for none (a crafting
## going to hand is the strip's to answer: the number inverts and the name's on it).
static func pick(n: int, steel: Steel, trade: Trade, pack: PackPanel) -> String:
	var q := steel.craft.quick
	q.sel = n
	var what := String(q.slots[n])
	var id := id_of(what)
	if what.is_empty():
		Sound.play("UiTick")
		return "SLOT %s - EMPTY. THE PACK BINDS." % digit(n)
	if is_craft(what):
		if steel.craft.known.has(id) and steel.craft.held != id:
			steel.craft.held = id
			Sound.play("UiConfirm")
		return ""
	if trade == null or pack == null:
		return ""
	if not trade.carried().any(func(r: Dictionary) -> bool: return r["id"] == id):
		Sound.play("UiTick")
		return "SLOT %s - %s. NOT ON YOU." % [digit(n), trade.name_of(id).to_upper()]
	if not PackPanel.usable(trade.info(id)) and String(trade.worn()[Trade.Slot.HAND]) == id:
		return ""   # already in hand
	var got := pack.apply(id)
	Sound.play("UiConfirm" if got["done"] else "UiTick")
	return String(got["line"])


func keep() -> Dictionary:
	return {"slots": slots.duplicate(), "sel": sel}


func take(d: Dictionary) -> void:
	var s: Array = d.get("slots", [])
	for n in COUNT:
		slots[n] = String(s[n]) if n < s.size() else ""
	sel = clampi(int(d.get("sel", 0)), 0, COUNT - 1)
