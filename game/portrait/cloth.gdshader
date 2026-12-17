shader_type spatial;
render_mode cull_disabled;
// M58: klær og hodeplagg. Teksturen er nøytral (0,4 = snittet) og farges; vevens korn legges på der den mangler.
// patched gir lapper i en annen tone (husmenn).

uniform sampler2D tex : source_color, filter_linear_mipmap, hint_default_white;
uniform sampler2D normal_tex : hint_normal, filter_linear_mipmap;
uniform bool has_tex = false;
uniform vec3 colour : source_color = vec3(0.6, 0.55, 0.5);
uniform vec3 patch_colour : source_color = vec3(0.4, 0.36, 0.3);
uniform float patched = 0.0;
uniform float weave = 0.1;
uniform bool scarf = false;           // skautet: klippes der COLOR.r er 0,5, med fald og folder
uniform float normal_depth = 1.0;
uniform vec3 wrap = vec3(0.2, 0.2, 0.2);
uniform vec3 bleed = vec3(0.14, 0.11, 0.09);

varying vec3 rest;

void vertex() {
	rest = VERTEX;
}

float hash2(vec2 p) {
	return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

void fragment() {
	vec3 c = colour;
	// Lapper: noen få skjeve ruter på brystet med sting rundt
	if (patched > 0.0) {
		vec2 q = rest.xy * vec2(11.0, 12.0) + vec2(0.35, 0.2);
		vec2 cell = floor(q);
		float turn = 0.5 * (hash2(cell + 7.0) - 0.5);
		vec2 l = fract(q) - 0.5;
		vec2 f = abs(mat2(vec2(cos(turn), sin(turn)), vec2(-sin(turn), cos(turn))) * l) * vec2(1.0, 0.85 + 0.5 * hash2(cell + 3.0));
		float inside = max(f.x, f.y);
		if (hash2(cell) < patched && inside < 0.24 && abs(rest.x) > 0.06) {
			c = patch_colour;
			if (inside > 0.215)
				c *= 0.55 + 0.45 * step(0.5, fract((f.x + f.y) * 26.0));
		}
	}
	vec2 w = rest.xy * 1400.0;
	float grain = sin(w.x) * sin(w.y) * 0.5 + (hash2(floor(w * 0.5)) - 0.5);
	c *= 1.0 + weave * grain;
	if (has_tex) {
		c *= texture(tex, UV).r * 2.5;
		NORMAL_MAP = texture(normal_tex, UV).rgb;
		NORMAL_MAP_DEPTH = normal_depth;
	}
	if (scarf) {
		float f = (COLOR.r - 0.5) * 0.04;
		if (f < 0.0) {
			discard;
		}
		// Folder som samler seg mot knuten i nakken, og falden langs kanten
		vec3 k = rest - vec3(0.0, 0.77, -0.06);
		float a = atan(k.y, k.z) * 7.0 + k.x * 22.0;
		float fold = sin(a * 2.0 + 2.0 * sin(a * 0.7)) * smoothstep(0.004, 0.03, f);
		NORMAL = normalize(NORMAL + (VIEW_MATRIX * vec4(0.0, 0.10, 0.10, 0.0)).xyz * fold);
		c *= 1.0 + 0.05 * fold;
		c *= mix(0.72, 1.0, smoothstep(0.0, 0.0012, abs(f - 0.005)));
	}
	ALBEDO = c;
	ROUGHNESS = 0.92;
	SPECULAR = 0.15;
}

void light() {
	float ndl = dot(NORMAL, LIGHT);
	vec3 d = clamp((vec3(ndl) + wrap) / (1.0 + wrap), 0.0, 1.0);
	DIFFUSE_LIGHT += LIGHT_COLOR * d * (ATTENUATION + (1.0 - ATTENUATION) * bleed) / PI;
}
