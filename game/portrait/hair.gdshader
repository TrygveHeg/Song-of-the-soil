shader_type spatial;
render_mode cull_disabled, depth_prepass_alpha;
// M58: hår, skjegg, bryn og vipper. Teksturen har strå i lyshet (0,4 = snittet) og dekning i alfa; fargen er look sin.
// COLOR.r = hårfestet: der verdien er under recede, har mannen mistet håret.

uniform sampler2D tex : source_color, filter_linear_mipmap_anisotropic;
uniform vec3 hair : source_color = vec3(0.35, 0.24, 0.15);
uniform float recede = 0.0;
uniform float strength = 1.0;        // bryn og vipper kan dempes
uniform float contrast = 1.0;
uniform float shine = 0.16;
uniform float grey_mix = 0.0;        // grå strå mellom de andre
uniform vec3 grey : source_color = vec3(0.82, 0.82, 0.8);
uniform float folds = 0.0;           // fletter: COLOR.g er skyggen mellom strengene
uniform float above = 9.0;           // høyde (m) der et hodeplagg tar over: håret over er borte
uniform float tilt = 0.0;            // hodeplaggets helning bakover
uniform vec3 wrap = vec3(0.35, 0.3, 0.26);
uniform vec3 bleed = vec3(0.14, 0.1, 0.07);

varying vec3 rest;

void vertex() {
	rest = VERTEX;
	// Håret klemmes inn mot hodet like under et hodeplagg
	float near = smoothstep(above - 0.03, above, VERTEX.y + VERTEX.z * tilt);
	// … og ved vikene, så kanten ligger inntil skallen og ikke står ut som et flak
	near = max(near, recede > 0.0 ? 1.0 - smoothstep(recede, recede + 0.12, COLOR.r) : 0.0);
	VERTEX.xz = mix(VERTEX.xz, vec2(0.0, 0.03) + (VERTEX.xz - vec2(0.0, 0.03)) * 0.95, near);
}

float hash2(vec2 p) {
	return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

void fragment() {
	vec4 t = texture(tex, UV);
	float a = t.a;
	// Vikene tynnes strå for strå: de lyse stråene i teksturen holder lengst
	a *= recede > 0.0 ? smoothstep(recede - 0.03, recede + 0.1, COLOR.r + 0.05 * (t.r * 2.5 - 1.0)) : 1.0;
	if (rest.y + rest.z * tilt > above) {
		discard;
	}
	float y = t.r * 2.5;
	// De lyse stråene blir grå først
	float g = smoothstep(0.0, 0.5, grey_mix * 1.5 - 0.5 + 0.55 * (y - 1.0) + 0.25 * grey_mix);
	vec3 c = mix(hair, grey, g * step(0.01, grey_mix));
	ALBEDO = c * mix(1.0, y, contrast);
	if (folds > 0.0 && COLOR.b > 0.5) {                        // teksturen er jevn der flettene henter den: strå på langs av strengen
		vec2 p = vec2(UV.x * 620.0 + sin(UV.y * 60.0) * 0.8, UV.y * 26.0);
		vec2 i = floor(p), f = smoothstep(vec2(0.0), vec2(1.0), fract(p));
		float n = mix(mix(hash2(i), hash2(i + vec2(1.0, 0.0)), f.x), mix(hash2(i + vec2(0.0, 1.0)), hash2(i + vec2(1.0, 1.0)), f.x), f.y);
		ALBEDO *= (1.0 - folds * COLOR.g) * mix(0.55, 1.4, n);
	}
	// Der vikene eller et hodeplagg har tatt det ytre laget, ses baksiden av det indre: den ligger i skygge
	if (!FRONT_FACING && (recede > 0.0 || above < 5.0)) {
		ALBEDO *= 0.45;
	}
	ALPHA = a * strength;
	ROUGHNESS = 0.55;
	SPECULAR = 0.3;
	if (!FRONT_FACING) {         // ellers speiler baksiden bakgrunnen og blir blåhvit
		SPECULAR = 0.0;
		ROUGHNESS = 1.0;
	}
}

void light() {
	float ndl = dot(NORMAL, LIGHT);
	vec3 d = clamp((vec3(ndl) + wrap) / (1.0 + wrap), 0.0, 1.0);
	DIFFUSE_LIGHT += LIGHT_COLOR * d * (ATTENUATION + (1.0 - ATTENUATION) * bleed) / PI;
	vec3 h = normalize(LIGHT + VIEW);
	SPECULAR_LIGHT += LIGHT_COLOR * ATTENUATION * shine * pow(max(dot(NORMAL, h), 0.0), 9.0) * ALBEDO * 2.0 * smoothstep(0.0, 0.2, ndl);
}
