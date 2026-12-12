extends SceneTree
# Measures every staged model so cells can be laid out by the numbers:
#   godot --headless --path godot --script tools/kit_catalog.gd
# writes res://licensed/catalog.json -- { "<pack>/Models/<file>.fbx": { "min": [x,y,z], "max": [x,y,z], "meshes": n } }

func _init() -> void:
	var out := {}
	_scan("res://licensed/synty", out)
	var f := FileAccess.open("res://licensed/catalog.json", FileAccess.WRITE)
	f.store_string(JSON.stringify(out))
	f.close()
	print("catalogued %d models" % out.size())
	quit()


func _scan(dir: String, out: Dictionary) -> void:
	var d := DirAccess.open(dir)
	if d == null:
		return
	for sub in d.get_directories():
		_scan(dir + "/" + sub, out)
	for file in d.get_files():
		if not file.to_lower().ends_with(".fbx"):
			continue
		var ps: PackedScene = load(dir + "/" + file)
		if ps == null:
			continue
		var root := ps.instantiate()
		var box := AABB()
		var first := true
		var n := 0
		for mi in root.find_children("*", "MeshInstance3D", true, false) + ([root] if root is MeshInstance3D else []):
			if mi.mesh == null or String(mi.name).contains("_LOD") and not String(mi.name).ends_with("_LOD0"):
				continue
			var a: AABB = mi.mesh.get_aabb()
			box = a if first else box.merge(a)
			first = false
			n += 1
		root.free()
		if n > 0:
			var p := box.position
			var e := box.end
			out[(dir + "/" + file).trim_prefix("res://licensed/synty/")] = {
				"min": [snappedf(p.x, 0.001), snappedf(p.y, 0.001), snappedf(p.z, 0.001)],
				"max": [snappedf(e.x, 0.001), snappedf(e.y, 0.001), snappedf(e.z, 0.001)], "meshes": n}
