shader_type spatial;
render_mode cull_back, specular_disabled;

uniform vec4 albedo_color : source_color = vec4(1.0);
uniform sampler2D albedo_texture : source_color, filter_nearest;
uniform bool use_texture = false;

void fragment() {
	vec3 tex = use_texture ? texture(albedo_texture, UV).rgb : vec3(1.0);
	ALBEDO = albedo_color.rgb * tex;
	ROUGHNESS = 1.0;
	SPECULAR = 0.0;
}

void light() {
	float ndl = clamp(dot(NORMAL, LIGHT), 0.0, 1.0);
	float band = 0.18 + 0.52 * smoothstep(0.18, 0.24, ndl) + 0.30 * smoothstep(0.62, 0.68, ndl);
	DIFFUSE_LIGHT += ALBEDO * LIGHT_COLOR * ATTENUATION * band;
}
