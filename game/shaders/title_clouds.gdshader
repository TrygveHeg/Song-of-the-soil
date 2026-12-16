shader_type canvas_item;
// Skyer som driver sakte over himmelen i tittelbildet. Tegnes over bakgrunnen, men bare der
// himmelmasken (himmel.png fra build_title.py) er hvit, så skyene ligger bak fjellene.
// Lyset kommer fra venstre (morgensola), så kanten mot venstre er varm og undersiden kjølig.

uniform sampler2D sky_mask : filter_linear;
uniform vec4 mask_rect = vec4(0.0, 0.0, 1.0, 1.0);   // maskens del av skjermen: x, y, bredde, høyde (0–1)
uniform vec2 screen_size = vec2(1920.0, 1080.0);
uniform float speed = 0.004;
uniform vec3 lit = vec3(1.0, 0.86, 0.70);
uniform vec3 shade = vec3(0.58, 0.58, 0.66);
uniform float cover = 0.48;        // høyere = mer skyer
uniform float strength = 0.85;

float hash(vec2 p) {
	return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

float noise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	vec2 u = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), u.x),
	           mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), u.x), u.y);
}

float fbm(vec2 p) {
	float s = 0.0;
	float a = 0.5;
	for (int i = 0; i < 5; i++) {
		s += a * noise(p);
		p = p * 2.03 + vec2(17.3, 9.1);
		a *= 0.5;
	}
	return s;
}

void fragment() {
	vec2 sp = SCREEN_UV;
	vec2 muv = (sp - mask_rect.xy) / mask_rect.zw;
	float sky = texture(sky_mask, clamp(muv, 0.0, 1.0)).r;
	// skyene er flate og strukket på tvers, mindre mot horisonten (perspektiv)
	float persp = mix(0.35, 1.0, clamp(1.0 - sp.y * 1.6, 0.0, 1.0));
	vec2 p = vec2(sp.x * screen_size.x / screen_size.y, sp.y * 3.2) * vec2(2.2, 1.0) / persp;
	p.x += TIME * speed * 10.0;
	float d = fbm(p + vec2(fbm(p * 0.6 + TIME * speed * 3.0) * 0.8, 0.0));
	float c = smoothstep(cover, cover + 0.22, d);
	// lys fra venstre: prøv litt til venstre for å finne kanten som vender mot sola
	float d2 = fbm(p + vec2(-0.06, 0.03) + vec2(fbm(p * 0.6 + TIME * speed * 3.0) * 0.8, 0.0));
	float edge = clamp((d - d2) * 6.0 + 0.5, 0.0, 1.0);
	vec3 col = mix(shade, lit, edge);
	float fade = smoothstep(0.62, 0.15, sp.y);
	COLOR = vec4(col, c * sky * fade * strength);
}
