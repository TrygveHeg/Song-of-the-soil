shader_type spatial;
render_mode cull_disabled;
// M58: skjegget er huden i mange lag (layer 0..1 per lag, satt i portrait_rig.gd), skjøvet utover og nedover. Hvert lag viser tverrsnittet av
// stråene, som blir tynnere og færre utover. COLOR.rgb = feltene kjeve, overleppe, kinnskjegg (0,5 ved kanten).

uniform float layer = 0.0;
uniform vec3 hair : source_color = vec3(0.35, 0.24, 0.15);
uniform vec3 grey : source_color = vec3(0.82, 0.82, 0.8);
uniform float grey_mix = 0.0;
uniform vec3 parts = vec3(1.0, 1.0, 0.0);   // hvilke felt som er med
uniform float reach = 0.02;                 // stråenes lengde i meter
uniform float density = 1.0;
uniform vec3 wrap = vec3(0.4, 0.34, 0.3);
uniform vec3 bleed = vec3(0.14, 0.1, 0.07);

varying vec3 root;

float part_field(vec3 f) {
	vec3 d = mix(vec3(-1.0), (f - 0.5) * 0.04, step(0.5, parts));
	return max(d.x, max(d.y, d.z));
}

void vertex() {
	root = VERTEX;
	float f = part_field(COLOR.rgb);
	float lip = parts.y * smoothstep(0.494, 0.52, COLOR.g);
	float len = reach * smoothstep(-0.002, 0.012, f) * mix(1.0, 0.6, lip);
	vec3 fall = mix(vec3(sign(VERTEX.x) * 0.1, -1.0, 0.25), vec3(sign(VERTEX.x) * 0.9, -0.75, 0.15), lip);
	VERTEX += NORMAL * len * (layer * 0.62) + fall * len * layer * layer * 0.75;
	NORMAL = normalize(NORMAL + fall * 0.25 * layer);
}

vec3 hash3(vec3 p) {
	p = vec3(dot(p, vec3(127.1, 311.7, 74.7)), dot(p, vec3(269.5, 183.3, 246.1)), dot(p, vec3(113.5, 271.9, 124.6)));
	return fract(sin(p) * 43758.5453);
}

void fragment() {
	float f = part_field(COLOR.rgb);
	// Stråene samler seg i lokker utover
	vec3 lock = (hash3(floor(root * 260.0)) - 0.5) * 0.0022 * layer;
	vec3 p = (root + lock) * 1300.0;
	vec3 cell = floor(p);
	vec3 h = hash3(cell);
	float d = length(fract(p) - 0.5 - (h - 0.5) * 0.35);
	float lip = parts.y * smoothstep(0.494, 0.52, COLOR.g);      // barten er smal: full tetthet nærmere kanten
	float edge = smoothstep(-0.002, mix(0.007, 0.002, lip), f + (h.x - 0.5) * 0.003);
	float len = mix(mix(0.45, 0.7, lip), 1.0, h.y);
	if (d > mix(0.62, 0.8, lip) * (1.0 - 0.7 * layer / len) || layer > len || h.z > edge * density) {
		discard;
	}
	float g = step(1.0 - grey_mix, hash3(cell + 3.0).x * 0.98 + 0.01);
	ALBEDO = mix(hair, grey, max(g, smoothstep(0.6, 1.0, grey_mix))) * mix(0.6, 1.45, sqrt(layer)) * mix(0.8, 1.2, h.x);
	ROUGHNESS = 0.7;
	SPECULAR = 0.2;
}

void light() {
	float ndl = dot(NORMAL, LIGHT);
	vec3 d = clamp((vec3(ndl) + wrap) / (1.0 + wrap), 0.0, 1.0);
	DIFFUSE_LIGHT += LIGHT_COLOR * d * (ATTENUATION + (1.0 - ATTENUATION) * bleed) / PI;
}
