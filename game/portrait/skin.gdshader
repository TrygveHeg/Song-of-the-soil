shader_type spatial;
// M58: huden. Fargen kommer fra look, porer, rynker og lepper fra hudteksturen (nøytral: 0,4 = snittet), blandet
// mellom to aldre. COLOR = (bakt skygge, rødme, overkroppen, skjeggstubb), UV2 = (lepper, fregner).

uniform sampler2D tex_a : source_color, filter_linear_mipmap;
uniform sampler2D tex_b : source_color, filter_linear_mipmap;
uniform float tex_mix = 0.0;
uniform float tex_strength = 1.0;     // hvor mye av teksturens egne farger som beholdes
uniform vec3 skin : source_color = vec3(0.8, 0.66, 0.56);
uniform vec3 hair : source_color = vec3(0.35, 0.24, 0.15);
uniform vec3 ruddy_colour : source_color = vec3(0.73, 0.32, 0.29);
uniform float ruddiness = 0.0;
uniform float ruddy_strength = 0.4;
uniform vec3 lip_tint = vec3(0.86, 0.66, 0.64);
uniform float lip_strength = 0.3;
uniform vec3 freckle_tint = vec3(0.72, 0.52, 0.4);
uniform float freckles = 0.0;
uniform float freckle_cells = 420.0;  // per meter
uniform float freckle_share = 0.42;
uniform float stubble = 0.0;
uniform float flush = 0.0;            // kulde eller gråt: rød nese og rødt rundt øynene
uniform float pale = 0.0;             // sykdom, sult
uniform float bump = 0.35;
uniform float ao = 0.75;
uniform float ao_least = 0.4;
uniform float sss = 0.2;
uniform float tuck = 0.0;             // meter: overkroppen trekkes inn under klærne
uniform vec3 wrap = vec3(0.3, 0.22, 0.2);
uniform vec3 bleed = vec3(0.2, 0.1, 0.07);

uniform float above = 9.0;            // høyden (m) der et hodeplagg dekker: skallen trekkes inn under det
uniform float tilt = 0.0;
uniform float scalp = 0.9;            // over denne høyden er hudteksturen dempet (issen)

varying vec3 rest;

void vertex() {
	rest = VERTEX;
	VERTEX -= NORMAL * (tuck * COLOR.b + 0.022 * smoothstep(above, above + 0.02, rest.y + rest.z * tilt));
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

vec3 pores(vec2 uv) {
	return mix(texture(tex_a, uv).rgb, texture(tex_b, uv).rgb, tex_mix) * 2.5;
}

void fragment() {
	vec2 m = vec2(UV2.x, 1.0 - UV2.y);      // (lepper, fregner); glTF snur v
	vec3 t = pores(UV);
	vec3 c = skin * mix(vec3(1.0), t, tex_strength * mix(1.0, 0.25, smoothstep(scalp - 0.03, scalp, rest.y)));
	c = mix(c, c * ruddy_colour / max(0.3, skin.r), clamp((ruddiness + flush) * COLOR.g * ruddy_strength, 0.0, 1.0));
	c = mix(c, c * lip_tint, clamp(m.x * lip_strength, 0.0, 1.0));
	float edge = 1.0 - clamp(freckles * m.y, 0.0, 1.0) * freckle_share;
	c = mix(c, c * freckle_tint, smoothstep(edge - 0.06, edge + 0.1, spots(rest * freckle_cells)));
	c = mix(c, c * mix(vec3(0.75), hair * 1.2, 0.5), clamp(COLOR.a * stubble, 0.0, 1.0));
	float grey = dot(c, vec3(0.3, 0.5, 0.2));
	c = mix(c, vec3(grey) * vec3(0.98, 1.0, 0.94), pale * 0.45);
	ALBEDO = c * mix(1.0, max(COLOR.r, ao_least), ao);
	// Rynker og porer som ujevnheter i lyset: stigningen i teksturens lyshet
	float h = dot(t, vec3(0.33));
	vec3 dx = dFdx(VERTEX), dy = dFdy(VERTEX);
	vec3 rx = cross(dy, NORMAL), ry = cross(NORMAL, dx);
	float det = dot(dx, rx);
	vec3 grad = sign(det) * (dFdx(h) * rx + dFdy(h) * ry);
	NORMAL = normalize(abs(det) * NORMAL - bump * 0.004 * grad);
	ROUGHNESS = mix(0.62, 0.45, m.x);
	SPECULAR = 0.35;
	SSS_STRENGTH = sss;
}

void light() {
	float ndl = dot(NORMAL, LIGHT);
	vec3 d = clamp((vec3(ndl) + wrap) / (1.0 + wrap), 0.0, 1.0);
	DIFFUSE_LIGHT += LIGHT_COLOR * d * (ATTENUATION + (1.0 - ATTENUATION) * bleed) / PI;
	vec3 h = normalize(LIGHT + VIEW);
	float nh = max(dot(NORMAL, h), 0.0);
	SPECULAR_LIGHT += LIGHT_COLOR * ATTENUATION * (0.05 * pow(nh, 18.0) + 0.04 * pow(nh, 70.0)) * smoothstep(0.0, 0.2, ndl);
}
