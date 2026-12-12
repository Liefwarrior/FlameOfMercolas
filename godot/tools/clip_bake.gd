extends SceneTree
## Puts the walk, idle and sit clips onto the kit's people.
##
## The clips were made on another rig: other bone names, other limb lengths, and it rests with its arms
## hanging where the kit's people rest with theirs straight out. So nothing copies across as is. For
## every frame this works out how far each of the clip rig's bones has turned from its own rest, in
## model space, and turns the matching kit bone the same way -- after first swinging the kit's limbs
## from where they rest to where the clip rig's rest. The travel of the hips is scaled by leg length,
## and a clip that walks off across the floor is pinned in place with its speed written down beside it
## (meta "ground_speed", metres a second), so whoever moves the body can keep the feet from skating.
##
##   godot --headless --path godot --script res://tools/clip_bake.gd -- [rig path under licensed/synty ...]
##
## With no rig named it bakes for every rig in licensed/kit/people.json. One library per rig lands in
## licensed/anims/baked/.

const ART_ROOT := "res://licensed/synty/"
const CLIP_DIR := "res://licensed/anims/"
const SOURCE_RIG := "res://licensed/anims/_Steve_v2.fbx"
const OUT_DIR := "res://licensed/anims/baked/"
const PEOPLE := "res://licensed/kit/people.json"
const FPS := 30.0

## what the game calls a clip -> the file it comes from, and whether it goes round
const CLIPS := {
	"idle": ["Idle_v2", true],
	"idle_look": ["Idle_Look", false],
	"idle_scratch": ["Idle_Scratch_Head", false],
	"idle_yawn": ["Idle_Yawn", false],
	"idle_kick": ["Idle_Kick_Dirt", false],
	"stand": ["S_Idle", true],
	"walk": ["S_Walk_F", true],
	"jog": ["S_Jog_F", true],
	"sprint": ["S_Sprint", true],
	"sit": ["S_Sit_Loop", true],
	"reach": ["S_Interact", false],
	"shake_hands": ["S_Shake_Hands", false],
	"pick_up": ["S_PickUp", false],
	"spear_guard": ["H_Spear_Idle", true],
	# a fight (game/foe.gd)
	"guard": ["Idle_Combat", true],
	"guard_walk": ["S_Strafe_Combat_Walk_N", true],
	"swing": ["Human_SwordOneHand_Right", false],
	"swing_back": ["Human_SwordOneHand_Left", false],
	"swing_hard": ["Human_SwordOneHand_SwipeUp", false],
	"stab": ["Human_SwordOneHand_Stab", false],
	"block": ["H_Block_Axe", false],
	"hit": ["H_Hit_Front", false],
	"hit_left": ["Hit_Left", false],
	"hit_right": ["Hit_Right", false],
	"die": ["H_Death1", false],
	"die_back": ["H_Death3", false],
}

## clip rig bone, kit bone, and for limbs the bone each one points at while at rest.
## A spine's shape is how somebody is built, not how they are standing, so the trunk only takes the turn.
const TRUNK := [
	["R_Pelvis", "Hips"], ["R_Spine", "Spine_01"], ["R_Spine1", "Spine_02"], ["R_Spine2", "Spine_03"],
	["R_Neck", "Neck"], ["R_Head", "Head"],
]
const LIMBS := [
	["R_%s Clavicle", "Clavicle_%s", "", ""],
	["R_%s UpperArm", "Shoulder_%s", "R_%s Forearm", "Elbow_%s"],
	["R_%s Forearm", "Elbow_%s", "R_%s Hand", "Hand_%s"],
	["R_%s Thigh", "UpperLeg_%s", "R_%s Calf", "LowerLeg_%s"],
	["R_%s Calf", "LowerLeg_%s", "R_%s Foot", "Ankle_%s"],
	["R_%s Foot", "Ankle_%s", "R_%s Toe0", "Ball_%s"],
	["R_%s Toe0", "Ball_%s", "", ""],
]
## clip rig finger chain -> the kit finger it drives (the kit has a thumb, a first finger and a mitten)
const FINGERS := [
	[["Finger0", "Finger01", "Finger02"], "Thumb_0"],
	[["Finger1", "Finger11", "Finger12"], "IndexFinger_0"],
	[["Finger3", "Finger31", "Finger32"], "Finger_0"],
]

var _src_rest: Dictionary = {}   # clip rig bone -> Transform3D at rest, model space


func _init() -> void:
	var rigs: Array = []
	for a in OS.get_cmdline_user_args():
		if not a.begins_with("--"):
			rigs.append(a)
	if rigs.is_empty():
		var doc: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(PEOPLE))
		for who in doc["people"].values():
			if not rigs.has(who["rig"]):
				rigs.append(who["rig"])
		rigs.sort()
	if not _read_source_rest():
		quit(1)
		return
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT_DIR))
	for rel in rigs:
		_bake_rig(rel)
	quit()


func _read_source_rest() -> bool:
	var ps: PackedScene = load(SOURCE_RIG)
	if ps == null:
		print("clip_bake: the clip rig is missing: ", SOURCE_RIG)
		return false
	var root := ps.instantiate()
	for sk: Skeleton3D in root.find_children("*", "Skeleton3D", true, false):
		var base := _to_root(sk, root)
		for i in sk.get_bone_count():
			_src_rest[sk.get_bone_name(i)] = base * sk.get_bone_global_rest(i)
	root.free()
	return not _src_rest.is_empty()


func _to_root(n: Node3D, root: Node) -> Transform3D:
	var t := Transform3D.IDENTITY
	var at: Node = n
	while at != null:
		if at is Node3D:
			t = (at as Node3D).transform * t
		if at == root:
			break
		at = at.get_parent()
	return t


func _rot(t: Transform3D) -> Quaternion:
	return t.basis.orthonormalized().get_rotation_quaternion()


func _child(sk: Skeleton3D, parent: int, prefix: String) -> int:
	for c in sk.get_bone_children(parent):
		if sk.get_bone_name(c).begins_with(prefix):
			return c
	return -1


## Rotation that carries the kit's resting limb onto the clip rig's resting limb.
func _swing(from_dir: Vector3, to_dir: Vector3) -> Quaternion:
	if from_dir.length() < 1e-5 or to_dir.length() < 1e-5:
		return Quaternion.IDENTITY
	return Quaternion(from_dir.normalized(), to_dir.normalized())


func _frame(dir: Vector3, across: Vector3) -> Basis:
	var x := dir.normalized()
	var z := x.cross(across).normalized()
	return Basis(x, z.cross(x), z)


func _bake_rig(rel: String) -> void:
	var ps: PackedScene = load(ART_ROOT + rel)
	if ps == null:
		print("clip_bake: no such rig ", rel)
		return
	var root := ps.instantiate()
	var sk: Skeleton3D = null
	for n in root.find_children("*", "Skeleton3D", true, false):
		sk = n
		break
	if sk == null or sk.find_bone("Hips") < 0 or sk.find_bone("UpperLeg_L") < 0:
		root.free()
		return   # a tent or a flag line: skinned cloth, nobody to animate
	var base := _to_root(sk, root)
	var count := sk.get_bone_count()
	var rest_g: Array = []   # model-space rest of every kit bone
	var rest_l: Array = []
	for i in count:
		rest_g.append(base * sk.get_bone_global_rest(i))
		rest_l.append(sk.get_bone_rest(i).basis.orthonormalized().get_rotation_quaternion())

	# pair the bones up: [kit bone, clip rig bone, the swing between their rests]
	var pairs: Array = []
	for row in TRUNK:
		var b := sk.find_bone(row[1])
		if b >= 0 and _src_rest.has(row[0]):
			pairs.append([b, row[0], Quaternion.IDENTITY])
	for side in ["L", "R"]:
		for row in LIMBS:
			var s: String = row[0] % side
			var b := sk.find_bone(row[1] % side)
			if b < 0 or not _src_rest.has(s):
				continue
			var swing := Quaternion.IDENTITY
			if row[2] != "":
				var aim := sk.find_bone(row[3] % side)
				swing = _swing(rest_g[aim].origin - rest_g[b].origin,
						_src_rest[row[2] % side].origin - _src_rest[s].origin)
			pairs.append([b, s, swing])
		# the hand: line it up by where the knuckles sit, so the palm faces the way the clip's palm does
		var hand := sk.find_bone("Hand_%s" % side)
		var s_hand := "R_%s Hand" % side
		if hand < 0 or not _src_rest.has(s_hand):
			continue
		var first := _child(sk, hand, "IndexFinger_01")
		var mitt := _child(sk, hand, "Finger_01")
		var hand_swing := Quaternion.IDENTITY
		if first >= 0 and mitt >= 0:
			var k_dir: Vector3 = (rest_g[first].origin + rest_g[mitt].origin) * 0.5 - rest_g[hand].origin
			var k_across: Vector3 = rest_g[mitt].origin - rest_g[first].origin
			var s_mid := Vector3.ZERO
			for f in ["1", "2", "3", "4"]:
				s_mid += _src_rest["R_%s Finger%s" % [side, f]].origin * 0.25
			var s_dir: Vector3 = s_mid - _src_rest[s_hand].origin
			var s_across: Vector3 = _src_rest["R_%s Finger4" % side].origin - _src_rest["R_%s Finger1" % side].origin
			hand_swing = (_frame(s_dir, s_across) * _frame(k_dir, k_across).inverse()).get_rotation_quaternion()
		pairs.append([hand, s_hand, hand_swing])
		for chain in FINGERS:
			var at := hand
			var swing := hand_swing
			for j in 3:
				var b := _child(sk, at, "%s%d" % [chain[1], j + 1])
				var s := "R_%s %s" % [side, chain[0][j]]
				if b < 0 or not _src_rest.has(s):
					break
				var nxt := _child(sk, b, "%s%d" % [chain[1], j + 2])
				if nxt >= 0 and j < 2:
					swing = _swing(rest_g[nxt].origin - rest_g[b].origin,
							_src_rest["R_%s %s" % [side, chain[0][j + 1]]].origin - _src_rest[s].origin)
				pairs.append([b, s, swing])
				at = b

	var mapped: Dictionary = {}   # kit bone -> index into pairs
	for i in pairs.size():
		mapped[pairs[i][0]] = i

	# legs set how far the hips travel
	var hips := sk.find_bone("Hips")
	var k_leg: float = _leg(rest_g[sk.find_bone("UpperLeg_L")].origin, rest_g[sk.find_bone("LowerLeg_L")].origin,
			rest_g[sk.find_bone("Ankle_L")].origin)
	var s_leg: float = _leg(_src_rest["R_L Thigh"].origin, _src_rest["R_L Calf"].origin, _src_rest["R_L Foot"].origin)
	var scale := k_leg / s_leg
	var hips_parent := sk.get_bone_parent(hips)
	var hips_frame: Transform3D = rest_g[hips_parent] if hips_parent >= 0 else base

	var lib := AnimationLibrary.new()
	var notes: Array = []
	for clip_name in CLIPS:
		var cps: PackedScene = load(CLIP_DIR + String(CLIPS[clip_name][0]) + ".fbx")
		if cps == null:
			continue
		var croot := cps.instantiate()
		var ap: AnimationPlayer = null
		for n in croot.find_children("*", "AnimationPlayer", true, false):
			ap = n
			break
		if ap == null or ap.get_animation_list().is_empty():
			croot.free()
			continue
		var src: Animation = ap.get_animation(ap.get_animation_list()[0])
		var anim_root: Node = ap.get_node(ap.root_node)
		var chain := _as_chain(croot)
		var tracks: Dictionary = {}   # node -> { "pos": track, "rot": track }
		for t in src.get_track_count():
			var path := src.track_get_path(t)
			var n := anim_root.get_node_or_null(NodePath(String(path.get_concatenated_names())))
			if n is Skeleton3D and path.get_subname_count() > 0:
				n = chain.get(String(path.get_subname(0)))
			if n == null:
				continue
			if not tracks.has(n):
				tracks[n] = {}
			if src.track_get_type(t) == Animation.TYPE_POSITION_3D:
				tracks[n]["pos"] = t
			elif src.track_get_type(t) == Animation.TYPE_ROTATION_3D:
				tracks[n]["rot"] = t
		var nodes: Dictionary = {}
		for p in pairs:
			nodes[p[1]] = croot.find_child(p[1], true, false)
		var pelvis: Node3D = nodes.get("R_Pelvis")
		if pelvis == null:
			croot.free()
			continue

		var out := Animation.new()
		out.length = src.length
		out.loop_mode = Animation.LOOP_LINEAR if CLIPS[clip_name][1] else Animation.LOOP_NONE
		var rot_track: Dictionary = {}
		for p in pairs:
			var ti := out.add_track(Animation.TYPE_ROTATION_3D)
			out.track_set_path(ti, NodePath("Skeleton3D:" + sk.get_bone_name(p[0])))
			rot_track[p[0]] = ti
		var pos_track := out.add_track(Animation.TYPE_POSITION_3D)
		out.track_set_path(pos_track, NodePath("Skeleton3D:Hips"))

		# a clip that travels gets pinned: take the straight-line drift out, keep the sway
		var start := _global(pelvis, 0.0, src, tracks, {}).origin
		var travel := _global(pelvis, src.length, src, tracks, {}).origin - start
		travel.y = 0.0
		if travel.length() < 0.3:
			travel = Vector3.ZERO
		else:
			out.set_meta("ground_speed", travel.length() / src.length * scale)

		var frames := int(ceil(src.length * FPS))
		for f in frames + 1:
			var time := minf(f / FPS, src.length)
			var memo: Dictionary = {}
			var want: Array = []   # model-space turn of every paired kit bone this frame
			for p in pairs:
				var n: Node3D = nodes[p[1]]
				if n == null:
					want.append(_rot(rest_g[p[0]]))
					continue
				var turned := _rot(_global(n, time, src, tracks, memo)) * _rot(_src_rest[p[1]]).inverse()
				want.append(turned * p[2] * _rot(rest_g[p[0]]))
			var glob: Array = []
			glob.resize(count)
			for b in count:
				var parent := sk.get_bone_parent(b)
				var above: Quaternion = glob[parent] if parent >= 0 else _rot(base)
				if mapped.has(b):
					glob[b] = want[mapped[b]]
					out.rotation_track_insert_key(rot_track[b], time, (above.inverse() * glob[b]).normalized())
				else:
					glob[b] = above * rest_l[b]
			var at := _global(pelvis, time, src, tracks, memo).origin - travel * (time / src.length)
			var model: Vector3 = rest_g[hips].origin + (at - _src_rest["R_Pelvis"].origin) * scale
			out.position_track_insert_key(pos_track, time, hips_frame.affine_inverse() * model)
		lib.add_animation(clip_name, out)
		notes.append("%s %.2fs%s" % [clip_name, out.length,
				(" (%.2f m/s)" % out.get_meta("ground_speed")) if out.has_meta("ground_speed") else ""])
		croot.free()

	var path := OUT_DIR + rel.get_basename().replace("/", "__") + ".res"
	var err := ResourceSaver.save(lib, path)
	print("clip_bake: ", rel, " -> ", path, "  (", pairs.size(), " bones, travel x", snappedf(scale, 0.001),
			", err ", err, ")\n    ", ", ".join(notes))
	root.free()


## Some clip files come in as a skeleton and the rest as a plain chain of nodes, one a bone. The
## bake reads chains, so a skeleton gets stood up as one: a node for every bone, at its rest, under
## the bone above it. Bone name -> its node.
func _as_chain(croot: Node) -> Dictionary:
	var made: Dictionary = {}
	for sk: Skeleton3D in croot.find_children("*", "Skeleton3D", true, false):
		for i in sk.get_bone_count():
			var n := Node3D.new()
			n.name = sk.get_bone_name(i)
			n.transform = sk.get_bone_rest(i)
			var above := sk.get_bone_parent(i)
			var under: Node = made.get(String(sk.get_bone_name(above))) if above >= 0 else sk
			(under if under != null else sk).add_child(n)
			made[String(sk.get_bone_name(i))] = n
	return made


func _leg(hip: Vector3, knee: Vector3, ankle: Vector3) -> float:
	return hip.distance_to(knee) + knee.distance_to(ankle)


## Where a clip rig bone is at a moment of the clip, in model space.
func _global(n: Node3D, time: float, src: Animation, tracks: Dictionary, memo: Dictionary) -> Transform3D:
	if memo.has(n):
		return memo[n]
	var tr: Dictionary = tracks.get(n, {})
	var pos: Vector3 = src.position_track_interpolate(tr["pos"], time) if tr.has("pos") else n.position
	var rot: Quaternion = src.rotation_track_interpolate(tr["rot"], time) if tr.has("rot") else n.quaternion
	var local := Transform3D(Basis(rot), pos)
	var parent := n.get_parent()
	var out := (_global(parent, time, src, tracks, memo) * local) if parent is Node3D else local
	memo[n] = out
	return out
