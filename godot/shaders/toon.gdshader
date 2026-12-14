shader_type spatial;
// Banded light for the flat-colour Synty atlases: one clean step between lit and shade, the shade
// colour left to the sky and the bounce. No specular -- these are painted swatches, not metal.
render_mode specular_disabled;

uniform sampler2D albedo_tex : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform vec3 tint : source_color = vec3(1.0);
uniform float band_edge : hint_range(0.0, 1.0) = 0.46;
uniform float band_soft : hint_range(0.001, 0.5) = 0.035;
uniform float rim : hint_range(0.0, 1.0) = 0.18;

void fragment() {
	ALBEDO = texture(albedo_tex, UV).rgb * tint;
	ROUGHNESS = 1.0;
	METALLIC = 0.0;
}

void light() {
	float wrap = dot(NORMAL, LIGHT) * 0.5 + 0.5;
	float lit = smoothstep(band_edge - band_soft, band_edge + band_soft, wrap);
	float shade = LIGHT_IS_DIRECTIONAL ? smoothstep(0.30, 0.70, ATTENUATION) : ATTENUATION;
	float edge = pow(1.0 - clamp(dot(NORMAL, VIEW), 0.0, 1.0), 4.0) * rim * lit;
	DIFFUSE_LIGHT += (lit * shade + edge * shade) * LIGHT_COLOR / PI;
}
