shader_type spatial;
// Hair and beards (PORTRAIT.md 5.3): sculpted shells, coloured from the look.
// Per point, from art/blender/portrait_wear.py:
//   COLOR = (front, crown, edge, 1). front and crown are tools/portrait/wear.py
//     recede_pattern: a man whose hair recedes by `recede` has lost it where
//     front < recede, and the crown thins where crown < `crown`, ragged as
//     thinning hair is; a beard's are 2, never lost. edge is 0 on the outline
//     and 1 a band inside: there the hair is thin and the skin shows through,
//     and it ends in tufts, not a drawn line.
//   UV = (flow.x, flow.y), UV2.x = flow.z: the way the strands lie, in
//     Blender's axes (z up, glTF's v turned over), for the fine strands and
//     the sheen along them (Kajiya-Kay), which is what makes hair read as hair.
// `curl` mottles the hair in larger tufts. On the scalp the hair lies in
// locks along the strands that rise and part, with shade between them, so
// even cropped hair is not a smooth cap in the card.

uniform vec3 hair : source_color = vec3(0.35, 0.24, 0.15);
uniform vec3 skin : source_color = vec3(0.86, 0.66, 0.55);
uniform float recede = 0.0;
uniform float crown = 0.0;
uniform float curl = 0.5;
uniform float thick = 0.5;      // look.hair_thick: how full the hair stands
uniform bool pressed = false;   // under a cap or a hat: the hair lies flat, or it would come through
uniform bool shell = true;      // hair on the scalp; false: a beard, a braid, a knot
uniform bool mask_pass = false; // M58: detaljmasken til malefilteret
uniform float sheen = 0.12;
uniform vec3 wrap = vec3(0.18, 0.18, 0.18);   // less than skin: hair has a lit side and a dark one
uniform vec3 bleed = vec3(0.16, 0.13, 0.1);

varying vec3 rest;
varying vec3 flow_m;      // model space
varying vec3 flow_v;      // view space, for the sheen
varying vec3 normal_m;
varying float shine;      // fragment -> light: this point's share of sheen
varying float soft;       // fragment -> light: 1 on a beard or braid, lit more softly
varying float thin_v;     // vertex -> fragment: 0 where the hair is lost, 1 a way from it
varying float lock_v;     // vertex -> fragment: 0 in the gap between two locks, 1 on top of one

float hash3(vec3 p) {
	vec3 q = fract(p * vec3(0.1031, 0.1030, 0.0973));
	q += dot(q, q.yzx + 33.33);
	return fract((q.x + q.y) * q.z);
}

float noise(vec3 p) {
	vec3 i = floor(p);
	vec3 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	float a = mix(mix(hash3(i), hash3(i + vec3(1, 0, 0)), f.x),
		mix(hash3(i + vec3(0, 1, 0)), hash3(i + vec3(1, 1, 0)), f.x), f.y);
	float b = mix(mix(hash3(i + vec3(0, 0, 1)), hash3(i + vec3(1, 0, 1)), f.x),
		mix(hash3(i + vec3(0, 1, 1)), hash3(i + vec3(1, 1, 1)), f.x), f.y);
	return mix(a, b, f.z);
}

// The frame on the surface: along the strands and across them, measured from
// the middle of the head so a turn of the frame moves little.
vec2 frame(vec3 p, vec3 t, vec3 n) {
	vec3 b = normalize(cross(n, t) + vec3(1e-4));
	vec3 q = p - vec3(0.0, 0.81, 0.0);
	return vec2(dot(q, t), dot(q, b));
}

// Locks: long along the strands, a finger wide across them, large enough to
// be seen in the card. The hair rises in them and parts between them, so the
// outline is never a smooth dome.
float locks_at(vec2 f) {
	return noise(vec3(f.y * 75.0, f.x * 7.0, 9.3)) * 0.7 + noise(vec3(f.y * 150.0, f.x * 14.0, 2.2)) * 0.3;
}

// How full the hair stands by the line where it is lost. The marks arrive at
// most 1, which means never lost: so the fade always ends at 1 or before, or
// the baldest would have thin hair at the sides and the nape too.
float thinned(float mark, float lost) {
	return lost > 0.0 ? smoothstep(lost, min(lost + 0.25, 1.0), mark) : 1.0;
}

void vertex() {
	rest = VERTEX;
	normal_m = NORMAL;
	// Blender (x, y, z) is Godot (x, z, -y); glTF stored v as 1 - y
	vec3 f = vec3(UV.x, UV2.x, UV.y - 1.0);
	flow_m = length(f) > 0.01 ? normalize(f) : vec3(0.0, -1.0, 0.0);
	// the lift off the skin (UV2.y): thick hair stands further out, thin
	// hair lies closer; curly hair rises and falls in locks
	float lift = 1.0 - UV2.y;     // glTF stored v as 1 - lift
	float fuller = mix(0.6, 1.45, clamp(thick, 0.0, 1.0)) - 1.0;
	float locks = (noise(rest * 85.0) - 0.5) * 2.0;
	float curls = smoothstep(0.35, 1.0, curl) * 0.006 * min(1.0, lift / 0.006) * locks;
	lock_v = locks_at(frame(rest, flow_m, NORMAL));
	// on the scalp the hair rises in locks: 0.3 of its lift either way, and at
	// least 2 mm where it is cut short
	float rise = shell ? (lock_v - 0.5) * max(0.6 * lift, min(lift, 0.002) * 2.0) : 0.0;
	// where a man has lost his hair, what is left thins out to the scalp
	// rather than ending in a slab that stands off it
	thin_v = min(thinned(COLOR.r, recede), thinned(COLOR.g, crown));
	float kept = mix(0.15, 1.0, thin_v);
	float out_by = lift * (kept * (1.0 + fuller) - 1.0) + (curls + rise) * kept;
	if (pressed && shell) {
		// above the brow only: what hangs below the cap keeps its fullness
		out_by = mix(out_by, min(out_by, -0.6 * lift), smoothstep(0.81, 0.86, rest.y));
	}
	VERTEX += NORMAL * out_by;
	flow_v = normalize((MODELVIEW_MATRIX * vec4(flow_m, 0.0)).xyz);
}

void fragment() {
	float ragged = (noise(rest * 260.0) - 0.5) * 0.08;
	if ((recede > 0.0 && COLOR.r < recede + ragged) || (crown > 0.0 && COLOR.g < crown + ragged)) {
		discard;
	}
	vec2 fr = frame(rest, flow_m, normal_m);
	float along = fr.x;
	float across = fr.y;
	// the outline in tufts: combed out along the strands, narrow across
	float tufts = noise(vec3(across * 170.0, along * 35.0, 1.7));
	float edge = COLOR.b;
	if (edge < 0.55 * tufts) {
		discard;
	}
	// fine strands only where a pixel can hold them, then locks in streaks
	float fine = across * 300.0;
	float sharp = clamp(1.5 - fwidth(fine), 0.0, 1.0);
	float strands = 1.0 + 0.2 * sharp * (noise(vec3(fine, along * 30.0, 0.3)) - 0.5);
	float streaks = 0.92 + 0.18 * noise(vec3(across * 90.0, along * 12.0, 5.1));
	float locks = mix(1.0, 0.84 + 0.3 * noise(rest * 110.0), curl) * streaks;
	// the mass of the hair: darker underneath and at the nape, the top
	// lighter where the sun has had it, so it reads as a shape, not a cap
	// (the scalp only: a beard, a braid or a knot has its own light and shade)
	float height = smoothstep(0.78, 0.93, rest.y);
	soft = shell ? 0.0 : 1.0;
	float mass = mix(mix(0.72, 1.08, height), 0.95, soft);
	// the gaps between the locks lie in shade, their tops catch the light.
	// Strongly where the head is small (the card), where they are all there is
	// to see; softly where it is large and the strands show, or the painting
	// turns them into patches.
	float small = smoothstep(0.06, 0.14, fwidth(across * 75.0));
	float depth = mix(0.45, 1.0, small) * (1.0 - soft);
	float gaps = 1.0 + depth * (mix(0.78, 1.07, smoothstep(0.2, 0.8, lock_v)) - 1.0);
	vec3 c = hair * strands * locks * mass * gaps;
	// thin by the edge: the skin shows through
	float cover = smoothstep(0.0, 0.85, edge) * mix(0.4, 1.0, thin_v);
	ALBEDO = mix(skin, c, 0.65 + 0.35 * cover);
	shine = cover * smoothstep(0.9, 1.1, streaks) * mix(1.0, smoothstep(0.35, 0.8, lock_v), depth);       // in streaks, not a polished cap
	ROUGHNESS = 0.6;
	SPECULAR = 0.3;
	if (mask_pass) {       // hair hides what lies behind it, and is painted with the full brush
		ALBEDO = vec3(0.0);
		SPECULAR = 0.0;
	}
}

void light() {
	float ndl = mask_pass ? -1.0 : dot(NORMAL, LIGHT);
	// a beard lies in the jaw's shade and under the nose: wrapped as the skin is
	vec3 w = mix(wrap, vec3(0.34, 0.3, 0.28), soft);
	vec3 d = clamp((vec3(ndl) + w) / (1.0 + w), 0.0, 1.0);
	DIFFUSE_LIGHT += LIGHT_COLOR * d * (ATTENUATION + (1.0 - ATTENUATION) * mix(bleed, vec3(0.3, 0.24, 0.2), soft)) / PI;
	// Kajiya-Kay: a band of sheen across the strands, a little of the hair's colour
	vec3 h = normalize(LIGHT + VIEW);
	float th = dot(flow_v, h);
	float sin_th = sqrt(max(0.0, 1.0 - th * th));
	float band = pow(sin_th, 90.0);
	// only where the surface turns to the light as well: strands that hang
	// straight down a face towards the light would else all shine at once
	float facing = pow(max(dot(NORMAL, h), 0.0), 6.0);
	SPECULAR_LIGHT += LIGHT_COLOR * ATTENUATION * sheen * shine * band * facing
		* smoothstep(0.0, 0.25, ndl) * mix(vec3(1.0), ALBEDO, 0.8);
}
