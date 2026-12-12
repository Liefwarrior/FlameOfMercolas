class_name Rat
extends Node3D
## A sewer rat. The kit hasn't got one, so it's seven shapes: two for the body, a snout, ears, a
## tail. It scurries while something's moving it and sits when nothing is, and it ends on its side.
## Its nose is +z, the same way everybody else in a cell faces.

const FUR := Color(0.21, 0.175, 0.15)
const SKIN := Color(0.40, 0.25, 0.23)
const SHINE := Color(0.95, 0.52, 0.20)

var dead := false

var _all: Node3D
var _tail: Node3D
var _head: Node3D
var _was := Vector3.ZERO
var _t := 0.0
var _run := 0.0
var _hop := 0.0
var _off := 0.0


func _ready() -> void:
	_off = float(get_index()) * 1.7
	_all = Node3D.new()
	add_child(_all)
	var fur := _stuff(FUR)
	var skin := _stuff(SKIN)
	_ball(_all, Vector3(0.0, 0.105, 0.02), Vector3(0.17, 0.15, 0.36), fur)        # the barrel of it
	_ball(_all, Vector3(0.0, 0.115, -0.10), Vector3(0.20, 0.18, 0.24), fur)       # and the haunch
	_head = Node3D.new()
	_head.position = Vector3(0.0, 0.11, 0.17)
	_all.add_child(_head)
	var snout := CylinderMesh.new()
	snout.top_radius = 0.012
	snout.bottom_radius = 0.066
	snout.height = 0.19
	snout.radial_segments = 6
	snout.rings = 1
	var nose := _mesh(_head, snout, fur)
	nose.rotation.x = PI * 0.5
	nose.position = Vector3(0.0, -0.005, 0.075)
	for side in [-1.0, 1.0]:
		_ball(_head, Vector3(0.052 * side, 0.062, 0.0), Vector3(0.062, 0.066, 0.02), skin)
		var eye := _ball(_head, Vector3(0.034 * side, 0.026, 0.075), Vector3(0.016, 0.016, 0.016), null)
		var lit := StandardMaterial3D.new()
		lit.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		lit.albedo_color = SHINE
		eye.material_override = lit
	_tail = Node3D.new()
	_tail.position = Vector3(0.0, 0.07, -0.20)
	_all.add_child(_tail)
	var whip := CylinderMesh.new()
	whip.top_radius = 0.004
	whip.bottom_radius = 0.015
	whip.height = 0.40
	whip.radial_segments = 5
	whip.rings = 1
	var lash := _mesh(_tail, whip, skin)
	lash.rotation.x = -PI * 0.5
	lash.position = Vector3(0.0, -0.02, -0.20)
	_was = global_position


func _stuff(colour: Color) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = colour
	m.roughness = 0.92
	return m


func _mesh(on: Node3D, shape: Mesh, stuff: Material) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	mi.mesh = shape
	if stuff != null:
		mi.material_override = stuff
	on.add_child(mi)
	return mi


func _ball(on: Node3D, at: Vector3, size: Vector3, stuff: Material) -> MeshInstance3D:
	var ball := SphereMesh.new()
	ball.radius = 0.5
	ball.height = 1.0
	ball.radial_segments = 7
	ball.rings = 4
	var mi := _mesh(on, ball, stuff)
	mi.position = at
	mi.scale = size
	return mi


## What steel would have asked a body with clips for: going down, going for you, being hit.
func pose(clip: String) -> void:
	if clip.begins_with("die"):
		dead = true
		_all.rotation = Vector3(0.0, 0.0, PI * 0.5)
		_all.position = Vector3(0.09, 0.085, 0.0)
		_tail.rotation = Vector3(0.0, 0.5, 0.0)
	elif not dead and (clip.contains("swing") or clip.contains("attack") or clip.contains("strike")):
		_hop = 1.0


func _process(delta: float) -> void:
	if dead:
		return
	_t += delta
	var moved := (global_position - _was).length() / maxf(delta, 0.0001)
	_was = global_position
	_run = lerpf(_run, clampf(moved / 1.5, 0.0, 1.0), minf(1.0, delta * 10.0))
	_hop = maxf(0.0, _hop - delta * 3.2)
	var t := _t + _off
	var up := sin(_hop * PI) * 0.16
	_all.position = Vector3(0.0, absf(sin(t * 26.0)) * 0.018 * _run + up, sin(_hop * PI) * 0.12)
	_all.rotation.x = -sin(_hop * PI) * 0.5
	_tail.rotation.y = sin(t * (3.0 + 14.0 * _run)) * (0.25 + 0.3 * _run)
	# sat still it has its nose up, working
	_head.rotation.x = (-0.28 + sin(t * 9.0) * 0.07) * (1.0 - _run)
