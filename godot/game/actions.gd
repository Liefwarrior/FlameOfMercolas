class_name Actions
extends RefCounted
## The keys, by what they do. Every key, button and pad button the game reads is one of the
## actions in project.godot's [input], with the old build's names where it had one
## (render/controls.cpp's actionKey: forward, attack, interact, menu ...). Nothing reads a key by
## its code any more, so a rebinding page only has to change InputMap and everything follows.
##
## Two sets. WORLD is what you do stood in the street; PAGE is what a page takes while it's up
## (the mouse is loose). A pad button means whatever the set it's in says: game/pad.gd looks the
## button up here and presses the first key or mouse button that action has, so everything that
## takes a key takes the pad too. A button in neither set does nothing. The sticks, the triggers
## and L3 are read straight off (pad.gd's move(), look(), running; attack and block have the
## triggers in InputMap with the old trigger deadzone).
##
## Only a key or a mouse button counts as pressing an action here (pressed()). A pad button never
## does on its own -- it gets in through the key pad.gd presses for it -- so a page or the scene
## that sees the raw button first doesn't take it twice.

## In the world, in the order a pad button's looked up in.
const WORLD := [&"interact", &"crouch", &"vertical", &"ring", &"cast", &"pack", &"sheet", &"menu",
		&"map", &"wait", &"pause", &"quick_prev", &"quick_next",
		&"forward", &"back", &"strafe_left", &"strafe_right", &"sprint", &"attack", &"block",
		&"craft_next", &"fullscreen",
		&"quick_1", &"quick_2", &"quick_3", &"quick_4", &"quick_5", &"quick_6", &"quick_7", &"quick_8",
		&"quick_9", &"quick_0",
		&"turn_left", &"turn_right", &"look_up", &"look_down", &"quick_radial", &"screenshot"]
## On a page, the same.
const PAGE := [&"page_take", &"page_back", &"page_alt", &"page_up", &"page_down", &"page_left",
		&"page_right", &"page_tab", &"page_erase", &"page_drop", &"page_all", &"page_force",
		&"page_read_up", &"page_read_down"]
## The number row, slot 1 to slot 10.
const QUICK := [&"quick_1", &"quick_2", &"quick_3", &"quick_4", &"quick_5", &"quick_6", &"quick_7",
		&"quick_8", &"quick_9", &"quick_0"]


## A key or a mouse button, down, and one of this action's. `echo`: a held key going again counts.
static func pressed(event: InputEvent, action: StringName, echo: bool = false) -> bool:
	if not (event is InputEventKey or event is InputEventMouseButton):
		return false
	return InputMap.has_action(action) and event.is_action_pressed(action, echo)


## Held down right now, by anything bound to it (the pad's trigger as much as the mouse).
static func held(action: StringName) -> bool:
	return InputMap.has_action(action) and Input.is_action_pressed(action)


## Which quick slot a key is, 0 to 9, or -1.
static func slot(event: InputEvent) -> int:
	for i in QUICK.size():
		if pressed(event, QUICK[i]):
			return i
	return -1


## The first key an action's on, KEY_NONE if it's only on a mouse button or the pad.
static func key(action: StringName) -> Key:
	for e: InputEvent in events(action):
		if e is InputEventKey:
			return (e as InputEventKey).physical_keycode
	return KEY_NONE


static func events(action: StringName) -> Array[InputEvent]:
	return InputMap.action_get_events(action) if InputMap.has_action(action) else ([] as Array[InputEvent])


## The action a pad button stands for, in the world or on a page: &"" if none.
static func of_button(b: JoyButton, paged: bool) -> StringName:
	for a: StringName in (PAGE if paged else WORLD):
		for e: InputEvent in events(a):
			if e is InputEventJoypadButton and (e as InputEventJoypadButton).button_index == b:
				return a
	return &""


## The pad button an action's on in the world, or -1.
static func button(action: StringName) -> int:
	for e: InputEvent in events(action):
		if e is InputEventJoypadButton:
			return (e as InputEventJoypadButton).button_index
	return -1


## What a pad button presses in its stead: a copy of the action's first key or mouse button, null
## if it has neither.
static func stand_in(action: StringName) -> InputEvent:
	for e: InputEvent in events(action):
		if e is InputEventKey:
			var k := InputEventKey.new()
			k.keycode = (e as InputEventKey).physical_keycode
			k.physical_keycode = (e as InputEventKey).physical_keycode
			return k
		if e is InputEventMouseButton:
			var m := InputEventMouseButton.new()
			m.button_index = (e as InputEventMouseButton).button_index
			return m
	return null
