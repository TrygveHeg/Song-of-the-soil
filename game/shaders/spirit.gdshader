shader_type canvas_item;
// M71: ånden som stiger opp fra en død i svart røyk. Flaten står med underkanten (UV.y = 1) ved den døde.
// t går fra 0 til 1; seed gir hver ånd sin egen røyk.
uniform float t = 0.0;
uniform float seed = 0.0;
uniform float aspect = 1.7;   // høyde / bredde

float hash(vec2 p) {
	p = fract(p * vec2(123.34, 456.21));
	p += dot(p, p + 45.32);
	return fract(p.x * p.y);
}

float noise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), f.x), mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), f.x), f.y);
}

float fbm(vec2 p) {
	float v = 0.0;
	float a = 0.5;
	for (int i = 0; i < 4; i++) {
		v += a * noise(p);
		p = p * 2.03 + 17.1;
		a *= 0.5;
	}
	return v;
}

float ellipse(vec2 p, vec2 r) {   // 1 inni, mykt ut til 0
	return 1.0 - smoothstep(0.75, 1.1, length(p / r));
}

void fragment() {
	// x: -0.5 … 0.5, y: 0 ved den døde og oppover, samme mål begge veier
	vec2 p = vec2(UV.x - 0.5, (1.0 - UV.y) * aspect);
	float secs = t * 6.0;
	float gone = smoothstep(0.62, 1.0, t);

	// Røyken: en søyle som vokser oppover, brer seg ut og løses opp
	float top = aspect * 0.95 * smoothstep(0.0, 0.55, t);
	vec2 q = p * vec2(5.0, 3.6) + vec2(seed * 7.3, -secs * 1.15 + seed);
	float n = fbm(q + 1.3 * vec2(fbm(q + 3.1), fbm(q + 8.7)));
	float bend = (fbm(vec2(p.y * 2.2 - secs * 0.5, seed * 3.0)) - 0.47) * 0.35 * smoothstep(0.0, 0.7, p.y);
	float wide = 0.15 + 0.27 * smoothstep(0.0, 1.3, p.y);
	float column = 1.0 - smoothstep(0.1, 1.0, abs(p.x - bend) / wide);
	column *= smoothstep(-0.02, 0.10, p.y) * (1.0 - smoothstep(top * 0.55, top + 0.01, p.y));
	float smoke = smoothstep(0.24 + 0.4 * gone, 0.72 + 0.3 * gone, column * (0.5 + 1.35 * n)) * (1.0 - gone);

	// Ånden: hode, skuldre og en hale som tynnes ut i røyken
	float gy = mix(0.12, aspect - 0.42, smoothstep(0.05, 1.0, t));
	float sway = 0.03 * sin(secs * 1.9 + seed * 6.0);
	vec2 g = p - vec2(bend * 0.6 + sway, gy);
	float head = ellipse(g - vec2(0.0, 0.125), vec2(0.056, 0.080));
	float down = clamp((0.10 - g.y) / 0.50, 0.0, 1.0);
	float half_w = mix(0.150, 0.012, pow(down, 0.8)) * mix(1.0, 0.42, smoothstep(0.01, 0.10, g.y));   // skuldre og hals
	float wave = 0.045 * down * sin(g.y * 16.0 + secs * 3.0);
	float body = 1.0 - smoothstep(0.55, 1.05, abs(g.x - wave) / max(half_w, 0.001));
	body *= step(g.y, 0.13) * (1.0 - smoothstep(0.55, 1.0, down));
	float ghost = max(head, body * (0.62 + 0.45 * n));
	float face = exp(-dot((g - vec2(0.0, 0.12)) / vec2(0.026, 0.036), (g - vec2(0.0, 0.12)) / vec2(0.026, 0.036)));   // antydet ansikt
	float glow = exp(-dot(g * vec2(1.0, 0.75), g * vec2(1.0, 0.75)) * 26.0);
	float shown = smoothstep(0.06, 0.22, t) * (1.0 - smoothstep(0.72, 0.98, t));
	ghost *= shown * (0.55 + 0.75 * n);

	vec3 pale = mix(vec3(0.66, 0.78, 0.88), vec3(0.96, 0.98, 1.0), head * 0.7 + 0.3 * n);
	pale = mix(pale, vec3(0.10, 0.12, 0.16), face * 0.28);
	float a = smoke * 0.88;
	vec3 col = mix(vec3(0.01), vec3(0.17, 0.16, 0.18), n * n * 1.3);
	col = mix(col, vec3(0.55, 0.68, 0.80), glow * shown * 0.35);
	a = max(a, glow * shown * 0.16);
	float ga = clamp(ghost * 0.9, 0.0, 1.0);
	col = mix(col, pale, ga);
	a = max(a, ga);
	// mykt ut mot kantene av flaten
	a *= smoothstep(0.5, 0.42, abs(UV.x - 0.5)) * smoothstep(0.0, 0.05, UV.y);
	COLOR = vec4(col, a);
}
