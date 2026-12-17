shader_type spatial;
// Clothes and headwear (PORTRAIT.md 5.3): wool, linen and felt, coloured from
// rig.json's wear colours. `weave` is the cloth's grain; `pattern` 1 is a
// kofte's: white lice over the body and a patterned band round the yoke.

uniform vec3 colour : source_color = vec3(0.6, 0.55, 0.5);
uniform vec3 pattern_colour : source_color = vec3(0.85, 0.82, 0.76);
uniform int pattern = 0;
uniform bool mask_pass = false; // M58: detaljmasken til malefilteret
uniform float weave = 0.08;
uniform float roughness = 0.9;
uniform float yoke = 0.615;     // where the kofte's band starts, height in metres
uniform vec3 wrap = vec3(0.25, 0.25, 0.25);
uniform vec3 bleed = vec3(0.16, 0.13, 0.1);   // warm light kept in a cast shadow, so it is not blue

varying vec3 rest;

void vertex() {
	rest = VERTEX;
}

float hash3(vec3 p) {
	vec3 q = fract(p * vec3(0.1031, 0.1030, 0.0973));
	q += dot(q, q.yzx + 33.33);
	return fract((q.x + q.y) * q.z);
}

void fragment() {
	vec3 c = colour * (1.0 - weave + weave * 2.0 * hash3(floor(rest * 900.0)));
	if (pattern == 1) {
		// glTF's y is up: the body's height is rest.y, across is rest.x
		vec2 p = vec2(atan(rest.x, rest.z) * 0.12, rest.y);
		if (rest.y > yoke) {
			vec2 q = fract(p * vec2(110.0, 110.0)) - 0.5;
			float star = step(abs(q.x) + abs(q.y), 0.32);
			c = mix(pattern_colour, c, star * step(0.5, fract(floor(p.y * 110.0) * 0.5)));
		} else {
			vec2 q = p * vec2(120.0, 120.0);
			q.x += 0.5 * mod(floor(q.y), 2.0);
			float louse = step(length(fract(q) - 0.5), 0.16);
			c = mix(c, pattern_colour, louse);
		}
	}
	ALBEDO = c;
	ROUGHNESS = roughness;
	SPECULAR = 0.2;
	if (mask_pass) {
		ALBEDO = vec3(0.0);
		SPECULAR = 0.0;
	}
}

void light() {
	float ndl = mask_pass ? -1.0 : dot(NORMAL, LIGHT);
	vec3 d = clamp((vec3(ndl) + wrap) / (1.0 + wrap), 0.0, 1.0);
	DIFFUSE_LIGHT += LIGHT_COLOR * d * (ATTENUATION + (1.0 - ATTENUATION) * bleed) / PI;
	vec3 h = normalize(LIGHT + VIEW);
	SPECULAR_LIGHT += LIGHT_COLOR * ATTENUATION * (1.0 - roughness) * 0.3
		* pow(max(dot(NORMAL, h), 0.0), 12.0) * max(ndl, 0.0);
}
