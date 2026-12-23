// Dalens bakke (grafikk 2): teksturer fra tools/blender/build_ground.py etter grunn og vegetasjon per rute.
// Lagene (FORMAT_RF, én teksel per rute): ground_map og veg_map er koder (sots::Ground/Vegetation),
// density_map er skogtetthet, height_map høyde i meter. For hvert piksel blandes de fire nærmeste rutene; punktet
// forskyves med støy først, så kantene blir ujevne i stedet for et rutenett. Skyggeleggingen er den samme som i
// render_valley (lys fra nordvest, sterk overdrivelse fordi 3 m-ruter er nesten flate).
shader_type canvas_item;

uniform sampler2D ground_map : filter_nearest;
uniform sampler2D veg_map : filter_nearest;
uniform sampler2D density_map : filter_nearest;
uniform sampler2D height_map : filter_linear;
uniform sampler2DArray ground_tex : filter_linear_mipmap, repeat_enable;
uniform float tiles_per_texture = 4.0;
uniform float tile_m = 3.0;
// v0.56: snødekket ved bygda (cm) og høyden der (m). Høyere opp ligger det mer snø, lavere mindre.
uniform float snow_cm = 0.0;
uniform float snow_base_h = 0.0;
uniform float ice = 0.0;   // M57: is på innsjøer og elver (ikke havet)
uniform sampler2D flow_map : filter_nearest;   // M57: elver med vannføring over ice_max_flow fryser ikke
uniform float ice_max_flow = 40.0;
uniform sampler2D track_map : filter_nearest;   // M60: 1 tråkk, 2 sti, 3 vei (R8)

// Lagindekser i ground_tex (samme rekkefølge som TEXTURES i build_ground.py)
const int ENG = 0;
const int BARSKOG = 1;
const int LOVSKOG = 2;
const int BERG = 3;
const int LYNGHEI = 4;
const int MYR = 5;
const int STRAND = 6;
const int GRUS = 7;
const int JORD = 8;
const int SNO = 9;
const int VANN = 10;

float hash(vec2 p) {
	vec3 p3 = fract(vec3(p.xyx) * 0.1031);
	p3 += dot(p3, p3.yzx + 33.33);
	return fract((p3.x + p3.y) * p3.z);
}

float vnoise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	vec2 u = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), u.x), mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), u.x), u.y);
}

// Lag for ruta (x = lag, y = andel eng som blandes inn for glissen skog)
vec2 layer_of(ivec2 t) {
	int g = int(texelFetch(ground_map, t, 0).r + 0.5);
	int v = int(texelFetch(veg_map, t, 0).r + 0.5);
	if (g <= 2) return vec2(float(VANN), 0.0);              // hav, innsjø, elv
	if (g == 10 || v == 7) return vec2(float(SNO), 0.0);     // isbre
	if (g == 9) return vec2(float(STRAND), 0.0);
	if (g == 8 || v == 6) return vec2(float(MYR), 0.0);
	if (v == 1 || v == 2 || v == 3) {                        // løv-, bar- og bjørkeskog
		float d = texelFetch(density_map, t, 0).r;
		return vec2(float(v == 2 ? BARSKOG : LOVSKOG), 1.0 - clamp(0.3 + d, 0.0, 1.0));
	}
	if (v == 4) return vec2(float(ENG), 0.0);
	if (v == 5) return vec2(float(LYNGHEI), 0.0);
	if (g == 3) return vec2(float(BERG), 0.0);
	if (g == 4 || g == 5) return vec2(float(GRUS), 0.0);
	if (g == 6 || g == 7) return vec2(float(JORD), 0.0);
	return vec2(float(ENG), 0.0);
}

// Lavfrekvent støy uten synlig rutenett: tre lag som er dreid i forhold til hverandre
float macro_noise(vec2 p) {
	mat2 r1 = mat2(vec2(0.8, 0.6), vec2(-0.6, 0.8));
	mat2 r2 = mat2(vec2(0.28, 0.96), vec2(-0.96, 0.28));
	return (vnoise(p) + vnoise(r1 * p * 1.7 + 5.2) * 0.6 + vnoise(r2 * p * 2.9 + 9.7) * 0.35) / 1.95;
}

float height_at(vec2 p, vec2 size) {
	return max(0.0, texture(height_map, p / size).r);   // havet regnes som flatt
}

// M60: hvor mye ruta er slitt ned (x), og hvor mye vei (y)
vec2 track_of(ivec2 t) {
	int k = int(texelFetch(track_map, t, 0).r * 255.0 + 0.5);
	return vec2(k == 1 ? 0.38 : (k == 2 ? 0.85 : (k == 3 ? 1.0 : 0.0)), k == 3 ? 1.0 : 0.0);
}

void fragment() {
	vec2 size = vec2(textureSize(ground_map, 0));
	vec2 p = UV * size;                          // posisjon i ruter
	vec2 uv = p / tiles_per_texture;
	vec2 wave = vec2(TIME * 0.012, TIME * 0.007);
	// Ujevne kanter: punktet som avgjør blandingen, flyttes litt med støy
	vec2 q = p + (vec2(vnoise(p * 0.9), vnoise(p * 0.9 + 17.3)) - 0.5) * 0.9;
	vec2 b = floor(q - 0.5);
	vec2 f = smoothstep(0.2, 0.8, fract(q - 0.5));
	vec3 land = vec3(0.0);
	vec3 water = vec3(0.0);
	float wl = 0.0;
	float ww = 0.0;
	vec2 tr = vec2(0.0);   // M60: slitasje og vei i punktet
	float bridge = 0.0;    // vei over vann
	for (int k = 0; k < 4; k++) {
		vec2 o = vec2(float(k & 1), float(k >> 1));
		vec2 w2 = mix(1.0 - f, f, o);
		float w = w2.x * w2.y;
		ivec2 t = clamp(ivec2(b + o), ivec2(0), ivec2(size) - 1);
		vec2 l = layer_of(t);
		vec2 tk = track_of(t);
		tr += tk * w;
		if (tk.y > 0.5 && int(l.x) == VANN) bridge += w;
		if (int(l.x) == VANN) {
			vec3 c = texture(ground_tex, vec3(uv + wave, l.x)).rgb;
			float depth = clamp(-texelFetch(height_map, t, 0).r / 40.0, 0.0, 1.0);
			vec3 wc = mix(c, c * vec3(0.45, 0.55, 0.7), depth);
			int g = int(texelFetch(ground_map, t, 0).r + 0.5);
			if (ice > 0.0 && (g == 1 || (g == 2 && texelFetch(flow_map, t, 0).r <= ice_max_flow))) {   // M57: lys blågrå is med sprekker, snø oppå når det har snødd
				float crack = smoothstep(0.47, 0.5, vnoise(p * 1.7)) * (1.0 - smoothstep(0.5, 0.53, vnoise(p * 1.7)));
				vec3 ic = vec3(0.74, 0.82, 0.88) * (0.92 + 0.12 * vnoise(p * 0.6)) - crack * 0.12;
				float sn = smoothstep(2.0, 25.0, snow_cm + (vnoise(p * 0.4) - 0.5) * 10.0);
				wc = mix(ic, vec3(0.93, 0.95, 0.97), sn * 0.85);
			}
			water += wc * w;
			ww += w;
		} else {
			vec3 c = texture(ground_tex, vec3(uv, l.x)).rgb;
			if (l.y > 0.0) c = mix(c, texture(ground_tex, vec3(uv, float(ENG))).rgb, l.y);
			land += c * w;
			wl += w;
		}
	}
	// Skyggelegging som render_valley (az 315°, høyde 40°)
	float gx = (height_at(p + vec2(1.0, 0.0), size) - height_at(p - vec2(1.0, 0.0), size)) / (2.0 * tile_m) * 2.5;
	float gy = (height_at(p + vec2(0.0, 1.0), size) - height_at(p - vec2(0.0, 1.0), size)) / (2.0 * tile_m) * 2.5;
	float sl = 1.5707963 - atan(length(vec2(gx, gy)));
	float as = atan(-gx, gy);
	float az = radians(315.0);
	float alt = radians(40.0);
	float hs = sin(alt) * sin(sl) + cos(alt) * cos(sl) * cos(az - as);
	float shade = 0.55 + 0.6 * clamp(hs, 0.0, 1.0);
	// Lavfrekvent variasjon så gjentakelsen ikke synes
	float macro = 0.88 + 0.24 * macro_noise(p * 0.05);
	// v0.56: snø på bakken – tynt lag gir flekker, fra ca. 20 cm er alt hvitt (ikke på vannet)
	if (snow_cm > 0.0 && wl > 0.0) {
		float h = height_at(p, size);
		float local = snow_cm * max(0.0, 1.0 + (h - snow_base_h) / 400.0);
		float cover = smoothstep(1.0, 22.0, local + (macro_noise(p * 0.21) - 0.5) * 14.0);
		vec3 sn = texture(ground_tex, vec3(uv, float(SNO))).rgb;
		land = mix(land, sn * wl, cover);
	}
	// M60–M61: stier som nedslitt jord, veier som grus med hjulspor; snøen blir tråkket ned
	if (tr.x > 0.02) {
		vec3 soil = mix(texture(ground_tex, vec3(uv, float(JORD))).rgb, vec3(0.50, 0.40, 0.28), 0.35);
		vec3 gravel = mix(texture(ground_tex, vec3(uv * 1.7, float(GRUS))).rgb, vec3(0.66, 0.60, 0.48), 0.5);
		float white = snow_cm > 0.0 ? smoothstep(4.0, 30.0, snow_cm) * 0.55 : 0.0;
		float path = smoothstep(0.12, 0.75, tr.x + (vnoise(p * 2.3) - 0.5) * 0.22) * mix(0.75, 1.0, tr.y);
		float road = smoothstep(0.35, 0.6, tr.y);
		vec3 tc = mix(mix(soil, gravel, road), vec3(0.86, 0.88, 0.90), white);
		land = mix(land, tc * wl, path * (tr.x < 0.45 ? 0.6 : 1.0));
	}
	vec3 col = land * shade * macro + water;
	if (bridge > 0.0) {   // bru: planker på tvers av vannet
		float plank = 0.82 + 0.18 * step(0.12, fract((p.x + p.y) * 2.2));
		col = mix(col, vec3(0.52, 0.40, 0.26) * plank * (0.9 + 0.2 * vnoise(p * 6.0)), smoothstep(0.3, 0.5, bridge));
	}
	COLOR = vec4(col, 1.0);
}
