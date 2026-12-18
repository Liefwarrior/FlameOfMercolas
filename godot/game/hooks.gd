class_name Hooks
extends RefCounted
## Where the street's goings-on are said out loud, so a new thing can listen in without the scene
## knowing it's there. scenes/synty_scene.gd says them; anything that wants them connects to
## Hooks.on. Every cell starts a new one (reset()), so nothing hangs on to a cell that's gone.
##
##   struck(target, damage, downed)   your blow landed: {node, i (-1 if it's not one of the
##                                     street's people), at}, what it took, whether they went down
##   crime(act, witnessed, heat)      an act on your own name's ledger (game/crimes.gd): Crimes.Act,
##                                     whether it was seen, the heat on you after
##   arrested(charge)                 the Watch has you: {act, heat, by}
##   defeated(top, bottom)            the steel's last fight's over, the way game/steel.gd's fell
##                                     says it
##
## And E. Something that wants an E-prompt of its own, and to be what E does, adds itself with
## add_interact(). It's any object with
##
##   prompt(at: Dictionary) -> String   what the prompt says ("" if it's got nothing here)
##   interact(at: Dictionary) -> bool   E pressed on it: true if it took it
##
## `at` is where you stand: {hit (the look ray's hit, maybe empty), collider, player, camera,
## crouched, people, cell, scene}. A provider added `first` is asked before anything of the
## scene's own -- a face, a door, a bed; the rest only when there's nothing else in front of you.
##
## And the feet. Something that moves you its own way -- up a wall, along a roof -- adds itself
## with add_mover(). It's any object with
##
##   move(at: Dictionary, delta: float) -> bool   true if it moved you this frame
##
## asked every physics frame you're free to move, in the order they were added, and the first to
## say true has the frame: the scene's own walk and jump stand aside. `at` is {player, camera, wish
## (where the keys or the stick want you, in the world), speed, run, crouched, jump (held), cell,
## scene}.

class Bus extends RefCounted:
	signal struck(target: Dictionary, damage: int, downed: bool)
	signal crime(act: int, witnessed: bool, heat: int)
	signal arrested(charge: Dictionary)
	signal defeated(top: String, bottom: String)
	signal opened(cell: String, stash: String)   # a stash's lid is up: its cell, and its name in searches.json


static var on := Bus.new()
static var _first: Array = []
static var _after: Array = []
static var _movers: Array = []


## A new cell: nobody's listening and nothing's offering, and the cell's other boards go clean.
static func reset() -> void:
	on = Bus.new()
	_first.clear()
	_after.clear()
	_movers.clear()
	Crimes.here = null
	Saves.forget_parts()
	Talk.forget_providers()


static func add_interact(provider: Object, first: bool = false) -> void:
	remove_interact(provider)
	(_first if first else _after).append(provider)


static func remove_interact(provider: Object) -> void:
	_first.erase(provider)
	_after.erase(provider)


## The first provider with something to say here: [provider, prompt], or [] if none has. `first`
## asks the ones that go before the scene's own, else the ones that go after.
static func offer(at: Dictionary, first: bool) -> Array:
	for p: Object in (_first if first else _after):
		if not is_instance_valid(p):
			continue
		var said := String(p.call("prompt", at))
		if not said.is_empty():
			return [p, said]
	return []


## E on what offer() gave: true if it took it.
static func interact(provider: Object, at: Dictionary) -> bool:
	return is_instance_valid(provider) and bool(provider.call("interact", at))


static func add_mover(provider: Object) -> void:
	if not _movers.has(provider):
		_movers.append(provider)


static func remove_mover(provider: Object) -> void:
	_movers.erase(provider)


## Anything there to ask, so a frame with nobody to ask costs nothing.
static func moving() -> bool:
	return not _movers.is_empty()


## This frame's feet: true if a mover took them.
static func move(at: Dictionary, delta: float) -> bool:
	for p: Object in _movers:
		if is_instance_valid(p) and bool(p.call("move", at, delta)):
			return true
	return false
