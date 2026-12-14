extends SceneTree
## Prints what is inside a rigged model: its skeleton's bones, its skinned meshes and its clips.
##   godot --headless --path godot --script res://tools/rig_probe.gd -- <model>... [--bones] [--pose] [--tracks]
## --bones lists every bone, --pose prints where each bone sits and points at rest (model space),
## --tracks sums up what each clip actually moves.


func _init() -> void:
	var args := OS.get_cmdline_user_args()
	for a in args:
		if a.begins_with("--"):
			continue
		var ps: PackedScene = load(a)
		if ps == null:
			print(a, ": could not load")
			continue
		var root := ps.instantiate()
		print("== ", a)
		_walk(root, root, args)
		root.free()
	quit()


func _to_root(n: Node3D, root: Node) -> Transform3D:
	var t := Transform3D.IDENTITY
	var at: Node = n
	while at != null and at != root:
		if at is Node3D:
			t = (at as Node3D).transform * t
		at = at.get_parent()
	if root is Node3D:
		t = (root as Node3D).transform * t
	return t


func _walk(n: Node, root: Node, args: PackedStringArray) -> void:
	if n is Skeleton3D:
		var sk := n as Skeleton3D
		var base := _to_root(sk, root)
		print("  skeleton ", root.get_path_to(n), "  bones ", sk.get_bone_count(), "  node at ", base.origin.snappedf(0.001), " rot ", base.basis.get_euler().snappedf(0.001), " scale ", base.basis.get_scale().snappedf(0.001))
		if args.has("--bones"):
			for i in sk.get_bone_count():
				var p := sk.get_bone_parent(i)
				print("    ", i, " ", sk.get_bone_name(i), "  <- ", sk.get_bone_name(p) if p >= 0 else "-", "  rest ", sk.get_bone_rest(i).origin.snappedf(0.001))
		if args.has("--pose"):
			for i in sk.get_bone_count():
				var g := base * sk.get_bone_global_rest(i)
				var kids := sk.get_bone_children(i)
				var dir := Vector3.ZERO
				if kids.size() > 0:
					dir = ((base * sk.get_bone_global_rest(kids[0])).origin - g.origin).normalized()
				print("    ", sk.get_bone_name(i), "  at ", g.origin.snappedf(0.001), "  points ", dir.snappedf(0.01))
		var meshes := []
		for c in n.get_children():
			if c is MeshInstance3D:
				meshes.append(c.name)
		print("  skinned meshes ", meshes.size(), ": ", ", ".join(meshes.slice(0, 40)))
	elif n is AnimationPlayer:
		var ap := n as AnimationPlayer
		for an in ap.get_animation_list():
			var anim := ap.get_animation(an)
			print("  clip ", an, "  ", snappedf(anim.length, 0.01), " s  tracks ", anim.get_track_count(), "  loop ", anim.loop_mode)
			if args.has("--tracks"):
				for t in anim.get_track_count():
					var kind := anim.track_get_type(t)
					var keys := anim.track_get_key_count(t)
					var note := ""
					if kind == Animation.TYPE_POSITION_3D and keys > 0:
						var lo := Vector3(INF, INF, INF)
						var hi := -lo
						for k in keys:
							var v: Vector3 = anim.track_get_key_value(t, k)
							lo = lo.min(v)
							hi = hi.max(v)
						note = "  from %s to %s" % [lo.snappedf(0.001), hi.snappedf(0.001)]
					elif kind == Animation.TYPE_ROTATION_3D and keys > 1:
						var first: Quaternion = anim.track_get_key_value(t, 0)
						var far := 0.0
						for k in keys:
							far = maxf(far, first.angle_to(anim.track_get_key_value(t, k)))
						note = "  swings %d deg" % int(rad_to_deg(far))
					print("    ", ["value", "pos", "rot", "scale", "blend", "method", "bezier", "audio", "anim"][kind], "  ", anim.track_get_path(t), "  keys ", keys, note)
	for c in n.get_children():
		_walk(c, root, args)
