shader_type spatial;
// Harbour water. Opaque on purpose: that lets the screen-space reflections put the quay, the hulls and
// the lamps in it. Two ripple layers drift across each other; it goes paler and more mirror-like at a
// glancing angle.
render_mode cull_back;

uniform vec3 deep : source_color = vec3(0.016, 0.070, 0.085);
uniform vec3 shallow : source_color = vec3(0.070, 0.210, 0.215);
uniform sampler2D ripple_a : hint_normal, repeat_enable, filter_linear_mipmap;
uniform sampler2D ripple_b : hint_normal, repeat_enable, filter_linear_mipmap;
uniform float ripple : hint_range(0.0, 2.0) = 0.42;

void fragment() {
	vec2 uv = (INV_VIEW_MATRIX * vec4(VERTEX, 1.0)).xz;
	vec3 a = texture(ripple_a, uv * 0.085 + TIME * vec2(0.011, 0.007)).rgb;
	vec3 b = texture(ripple_b, uv * 0.027 - TIME * vec2(0.005, 0.009)).rgb;
	NORMAL_MAP = mix(a, b, 0.5);
	NORMAL_MAP_DEPTH = ripple;
	float glance = pow(1.0 - clamp(dot(NORMAL, VIEW), 0.0, 1.0), 3.0);
	ALBEDO = mix(deep, shallow, glance);
	ROUGHNESS = 0.07;
	METALLIC = 0.30;
	SPECULAR = 0.75;
}
