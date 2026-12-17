shader_type spatial;
// M58: huden (SPEK-ANSIKTER 5.1). Fargen kommer fra look (portrait_rig.gd), maskene ligger i hodets punkter
// (tools/blender/portrait_head.py): COLOR = (bakt skygge, rødme, bryn, skjeggstubb), UV = (lepper, fregner).
// Lyset går litt forbi skillet mellom lys og skygge, mest i det røde; Forward+ legger til lys gjennom huden (SSS).

uniform vec3 skin : source_color = vec3(0.8, 0.66, 0.56);
uniform vec3 hair : source_color = vec3(0.35, 0.24, 0.15);
uniform vec3 ruddy_colour : source_color = vec3(0.73, 0.32, 0.29);
uniform float ruddiness = 0.0;
uniform float ruddy_strength = 0.4;
uniform vec3 lip_tint = vec3(0.86, 0.66, 0.64);
uniform float lip_strength = 0.5;
uniform vec3 freckle_tint = vec3(0.8, 0.64, 0.52);
uniform float freckles = 0.0;
uniform float freckle_cells = 420.0;  // per meter
uniform float freckle_share = 0.42;
uniform float brows = 1.0;
uniform float stubble = 0.0;
uniform float ao = 0.8;
uniform float ao_least = 0.45;        // øyekroken blir aldri svart (S2)
uniform float sss = 0.25;
uniform vec3 wrap = vec3(0.32, 0.28, 0.26);
uniform float shine = 0.05;
uniform vec3 bleed = vec3(0.24, 0.14, 0.1);
uniform bool mask_pass = false;       // detaljmasken til malefilteret: bryn, lepper, nesebor

varying vec3 rest;

void vertex() {
	rest = VERTEX;
}

float hash3(vec3 p) {
	vec3 q = fract(p * vec3(0.1031, 0.1030, 0.0973));
	q += dot(q, q.yzx + 33.33);
	return fract((q.x + q.y) * q.z);
}

float spots(vec3 p) {
	vec3 i = floor(p);
	vec3 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	float a = mix(mix(hash3(i), hash3(i + vec3(1, 0, 0)), f.x),
		mix(hash3(i + vec3(0, 1, 0)), hash3(i + vec3(1, 1, 0)), f.x), f.y);
	float b = mix(mix(hash3(i + vec3(0, 0, 1)), hash3(i + vec3(1, 0, 1)), f.x),
		mix(hash3(i + vec3(0, 1, 1)), hash3(i + vec3(1, 1, 1)), f.x), f.y);
	return mix(a, b, f.z);
}

void fragment() {
	vec2 m = vec2(UV.x, 1.0 - UV.y);      // (lepper, fregner); glTF snur v
	vec3 c = skin;
	c = mix(c, ruddy_colour, clamp(ruddiness * COLOR.g * ruddy_strength, 0.0, 1.0));
	c = mix(c, c * lip_tint, clamp(m.x * lip_strength, 0.0, 1.0));
	float t = 1.0 - clamp(freckles * m.y, 0.0, 1.0) * freckle_share;
	float f = smoothstep(t - 0.1, t + 0.15, spots(rest * freckle_cells));
	c = mix(c, c * freckle_tint, f);
	c = mix(c, c * mix(vec3(1.0), hair * 1.4, 0.6), clamp(COLOR.a * stubble, 0.0, 1.0));
	c = mix(c, hair * 0.8, clamp(COLOR.b * brows, 0.0, 1.0));
	ROUGHNESS = 0.75;
	if (mask_pass) {
		ALBEDO = vec3(0.0);
		SPECULAR = 0.0;
		float nostril = COLOR.g * smoothstep(0.6, 0.35, COLOR.r);
		EMISSION = vec3(max(max(COLOR.b * 0.8, smoothstep(0.1, 0.6, m.x)), nostril));
	} else {
		ALBEDO = c * mix(1.0, max(COLOR.r, ao_least), ao);
		SPECULAR = 0.3;
		SSS_STRENGTH = sss;
	}
}

void light() {
	if (!mask_pass) {
		float ndl = dot(NORMAL, LIGHT);
		vec3 d = clamp((vec3(ndl) + wrap) / (1.0 + wrap), 0.0, 1.0);
		DIFFUSE_LIGHT += LIGHT_COLOR * d * (ATTENUATION + (1.0 - ATTENUATION) * bleed) / PI;
		vec3 h = normalize(LIGHT + VIEW);
		SPECULAR_LIGHT += LIGHT_COLOR * ATTENUATION * shine * pow(max(dot(NORMAL, h), 0.0), 24.0) * max(ndl, 0.0);
	}
}
