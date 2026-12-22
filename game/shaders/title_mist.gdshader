shader_type canvas_item;
// Morgentåke som ligger i et bånd over fjorden og driver sakte innover dalen.

uniform float band_y = 0.5;        // midten av båndet (0–1 av skjermhøyden)
uniform float band_h = 0.06;       // halv høyde
uniform vec3 colour = vec3(0.86, 0.84, 0.86);
uniform float strength = 0.32;
uniform float speed = 0.006;
uniform float amount = 1.0;         // tåka letter når sola kommer fram

float hash(vec2 p) {
	return fract(sin(dot(p, vec2(41.3, 289.1))) * 17423.13);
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
	for (int i = 0; i < 4; i++) {
		s += a * noise(p);
		p *= 2.1;
		a *= 0.5;
	}
	return s;
}

void fragment() {
	vec2 sp = SCREEN_UV;
	float dy = (sp.y - band_y) / band_h;
	float band = exp(-dy * dy * 2.5);
	vec2 p = vec2(sp.x * 3.0 + TIME * speed * 8.0, sp.y * 14.0);
	float n = fbm(p + vec2(fbm(p * 0.5 + TIME * speed), 0.0));
	float a = band * smoothstep(0.35, 0.85, n) * strength * amount;
	COLOR = vec4(colour, a);
}
