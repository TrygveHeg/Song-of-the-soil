// Folk (grafikk 1): én atlascelle per person fra INSTANCE_CUSTOM (MultiMesh med egendata).
// custom.x = kolonne (retning * 6 + bilde), custom.y = rad (type), custom.z = 1 for valgt person (gul kant og glød),
// custom.w = 1 for syk (M51: blek figur).
shader_type canvas_item;

uniform sampler2D atlas : filter_nearest;
uniform vec2 grid = vec2(48.0, 6.0);
uniform vec3 glow = vec3(1.0, 0.88, 0.3);

varying vec4 data;

void vertex() {
	data = INSTANCE_CUSTOM;
}

void fragment() {
	vec2 cell = vec2(floor(data.x + 0.5), floor(data.y + 0.5));
	vec2 uv = (cell + clamp(UV, vec2(0.001), vec2(0.999))) / grid;
	vec4 c = texture(atlas, uv);
	if (data.z > 0.5) {
		// Kant rundt figuren (ikke skyggen): tett nabopiksel der denne er åpen
		vec2 px = 1.0 / vec2(textureSize(atlas, 0));
		float near = 0.0;
		for (int i = 0; i < 4; i++) {
			vec2 o = vec2(i == 0 ? 1.0 : i == 1 ? -1.0 : 0.0, i == 2 ? 1.0 : i == 3 ? -1.0 : 0.0) * px;
			vec2 q = clamp((uv + o) * grid - cell, vec2(0.0), vec2(1.0));
			near = max(near, texture(atlas, (cell + q) / grid).a);
		}
		if (c.a < 0.8 && near >= 0.8) {
			c = vec4(glow, 1.0);
		} else if (c.a >= 0.8) {
			c.rgb = mix(c.rgb, glow, 0.25);
		}
	}
	if (data.w > 0.5 && c.a >= 0.8) {
		c.rgb = mix(c.rgb, vec3(0.82, 0.86, 0.74), 0.5);   // M51: syk og blek
	}
	COLOR = c;
}
