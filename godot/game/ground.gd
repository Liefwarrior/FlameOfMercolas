class_name Ground
extends RefCounted
## What a thing stood about looks like: on a counter, a table, a peg or the cobbles, and the snug's
## stack of bales. The kit's own piece where the scene has one for it (synty_scene.gd's _arm_for),
## else a plain shape that reads as the thing at arm's length -- till the kit has a piece for it,
## the way game/steel.gd's bundle stands in for anything you put down.

const CLOTH := Color(0.42, 0.33, 0.22)
const KIT := ["knife", "dagger", "sleeve_knife", "cudgel"]   # the ones the scene's LOOKS has a kit piece for


static func _mat(c: Color, rough := 0.9, glow := 0.0) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = c
	m.roughness = rough
	if glow > 0.0:
		m.emission_enabled = true
		m.emission = c
		m.emission_energy_multiplier = glow
	return m


static func _part(mesh: Mesh, mat: Material, at: Vector3, parent: Node3D) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	mi.mesh = mesh
	mi.material_override = mat
	mi.position = at
	parent.add_child(mi)
	return mi


static func _box(size: Vector3) -> BoxMesh:
	var b := BoxMesh.new()
	b.size = size
	return b


static func _can(r: float, tall: float, top := -1.0) -> CylinderMesh:
	var c := CylinderMesh.new()
	c.bottom_radius = r
	c.top_radius = r if top < 0.0 else top
	c.height = tall
	c.radial_segments = 10
	return c


## A thing by its item id. `hang` is off a peg: it hangs down from where it's put. `scene` is
## asked for the kit's own piece first.
static func look(id: String, hang: bool, scene: Object = null) -> Node3D:
	var n := Node3D.new()
	n.name = "stand_" + id
	if scene != null and scene.has_method("_arm_for") and KIT.has(id):
		var arm: Variant = scene.call("_arm_for", id)
		if arm is Node3D and (arm as Node3D).get_child_count() > 0:
			(arm as Node3D).rotation = Vector3(PI * 0.5, 0.0, 1.1)   # laid flat
			(arm as Node3D).position.y = 0.02
			n.add_child(arm)
			return n
		if arm is Node:
			(arm as Node).queue_free()
	match id:
		"bottle":
			_part(_can(0.035, 0.2), _mat(Color(0.16, 0.30, 0.18), 0.2), Vector3(0, 0.1, 0), n)
			_part(_can(0.012, 0.07), _mat(Color(0.16, 0.30, 0.18), 0.2), Vector3(0, 0.235, 0), n)
		"lantern":
			_part(_box(Vector3(0.12, 0.02, 0.12)), _mat(Color(0.12, 0.10, 0.08), 0.5), Vector3(0, 0.01, 0), n)
			_part(_box(Vector3(0.1, 0.14, 0.1)), _mat(Color(1.0, 0.7, 0.35), 0.4, 0.6), Vector3(0, 0.09, 0), n)
			_part(_box(Vector3(0.12, 0.02, 0.12)), _mat(Color(0.12, 0.10, 0.08), 0.5), Vector3(0, 0.17, 0), n)
			var ring := TorusMesh.new()
			ring.inner_radius = 0.025
			ring.outer_radius = 0.035
			_part(ring, _mat(Color(0.12, 0.10, 0.08), 0.5), Vector3(0, 0.2, 0), n).rotation.x = PI * 0.5
		"coat":
			_part(_box(Vector3(0.36, 0.78, 0.08)), _mat(Color(0.20, 0.17, 0.14)), Vector3(0, -0.39 if hang else 0.04, 0), n)
		"hood":
			_part(_box(Vector3(0.24, 0.30, 0.1)), _mat(Color(0.26, 0.22, 0.18)), Vector3(0, -0.15 if hang else 0.05, 0), n)
		"rope":
			var coil := TorusMesh.new()
			coil.inner_radius = 0.1
			coil.outer_radius = 0.17
			_part(coil, _mat(Color(0.55, 0.45, 0.3)), Vector3(0, 0.035, 0), n)
			_part(coil, _mat(Color(0.5, 0.41, 0.27)), Vector3(0, 0.08, 0), n)
		"boots":
			for x: float in [-0.07, 0.07]:
				_part(_box(Vector3(0.1, 0.06, 0.26)), _mat(Color(0.18, 0.12, 0.08), 0.7), Vector3(x, 0.03, 0.03), n)
				_part(_box(Vector3(0.1, 0.2, 0.1)), _mat(Color(0.18, 0.12, 0.08), 0.7), Vector3(x, 0.15, -0.05), n)
		"cudgel":
			_part(_can(0.025, 0.55, 0.04), _mat(Color(0.30, 0.20, 0.12), 0.8), Vector3(0, 0.03, 0), n).rotation.z = PI * 0.5
		"knife":
			_part(_box(Vector3(0.18, 0.012, 0.025)), _mat(Color(0.7, 0.7, 0.72), 0.25), Vector3(0.05, 0.006, 0), n)
			_part(_box(Vector3(0.09, 0.02, 0.03)), _mat(Color(0.2, 0.13, 0.08)), Vector3(-0.08, 0.01, 0), n)
		_:
			_part(_can(0.07, 0.16, 0.10), _mat(CLOTH, 0.95), Vector3(0, 0.08, 0), n)
	return n


## The snug's stack: what's left of the night's three, tied up in sacking.
static func bales(left: int) -> Node3D:
	var n := Node3D.new()
	n.name = "bales"
	var cloth := _mat(Color(0.47, 0.38, 0.25), 0.95)
	var rope := _mat(Color(0.3, 0.24, 0.15), 0.9)
	var spots := [Vector3(-0.28, 0.17, 0.0), Vector3(0.28, 0.17, 0.02), Vector3(0.0, 0.5, 0.01)]
	for k in clampi(left, 0, spots.size()):
		var b := _part(_box(Vector3(0.52, 0.34, 0.4)), cloth, spots[k], n)
		b.rotation.y = deg_to_rad(4.0 - 7.0 * k)
		_part(_box(Vector3(0.04, 0.35, 0.41)), rope, Vector3(-0.12, 0, 0), b)
		_part(_box(Vector3(0.04, 0.35, 0.41)), rope, Vector3(0.12, 0, 0), b)
	return n
