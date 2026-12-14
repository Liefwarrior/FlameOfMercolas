extends SceneTree
# Prints the node tree, transforms and mesh bounds of FBX files. Usage: --script tools/inspect_fbx.gd -- <res path>...
func _init() -> void:
	for p in OS.get_cmdline_user_args():
		var ps: PackedScene = load(p)
		if ps == null:
			print("FAILED ", p); continue
		var root := ps.instantiate()
		print("== ", p)
		_walk(root, 0)
		root.free()
	quit()

func _walk(n: Node, d: int) -> void:
	var line := "  ".repeat(d) + n.name + " [" + n.get_class() + "]"
	if n is Node3D:
		var t: Transform3D = n.transform
		line += " pos=%s rot=%s scale=%s" % [t.origin, n.rotation_degrees, n.scale]
	if n is MeshInstance3D and n.mesh:
		var a: AABB = n.mesh.get_aabb()
		line += " aabb=%s..%s surfaces=%d" % [a.position, a.end, n.mesh.get_surface_count()]
		for i in n.mesh.get_surface_count():
			var m: Material = n.mesh.surface_get_material(i)
			line += " mat%d=%s" % [i, m.resource_name if m else "null"]
	print(line)
	for c in n.get_children():
		_walk(c, d + 1)
