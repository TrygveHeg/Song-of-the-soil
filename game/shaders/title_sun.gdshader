shader_type canvas_item;
render_mode blend_add;
// Sola rett over fjellet innerst: skive, glød, stjernestråler og brede lysstriper gjennom disen.
// Alt dempes når en sky går foran sola (tettheten måles én gang per hjørne, ikke per piksel).

#include "res://shaders/title_sky.gdshaderinc"

uniform sampler2D sky_mask : filter_linear;
uniform float sun = 0.0;
uniform float t = 0.0;

varying flat float power;

float hash1(float n) {
	return fract(sin(n * 127.1 + 3.7) * 43758.5);
}

void vertex() {
	vec2 q = sky_plane(sun_uv);
	float d = density(q, 2.0) * 0.5 + density(q + vec2(0.006, 0.0), 2.0) * 0.25 + density(q - vec2(0.006, 0.0), 2.0) * 0.25;
	power = sun * mix(0.10, 1.0, exp(-d * 5.0));
}

void fragment() {
	if (power < 0.004) {
		discard;
	}
	vec2 p = (UV - sun_uv) * vec2(1.7778, 1.0);
	float r = length(p);
	float ang = atan(p.y, p.x);
	float sky = texture(sky_mask, UV).r;
	float disc = smoothstep(0.021, 0.015, r) * sky;
	float core = exp(-r * 42.0);
	float halo = 0.36 * exp(-r * 10.0) + 0.09 * exp(-r * 2.8);
	// stjernestråler: 16 smale striper av ulik lengde som spisser seg ut og legger seg over fjellet
	float n = 16.0;
	float stp = 6.28319 / n;
	float k = floor(ang / stp + 0.5);
	float id = mod(k, n);
	float da = ang - k * stp;
	float len = 0.13 + 0.15 * hash1(id) + 0.012 * sin(t * 0.7 + id * 2.4);
	float along = clamp(1.0 - r / len, 0.0, 1.0);
	float star = smoothstep(0.0058 * along + 0.0006, 0.0, r * abs(sin(da))) * along * along * smoothstep(0.008, 0.03, r);
	// brede lysstriper: støy rundt sola, og bare så mye som slipper forbi fjellkammen
	float open = 0.0;
	for (int i = 1; i <= 8; i++) {
		open += texture(sky_mask, mix(sun_uv, UV, float(i) / 8.0 * min(1.0, 0.16 / max(r, 0.001)))).r;
	}
	open /= 8.0;
	float beams = texture(noise_map, vec2(ang * 0.32, t * 0.0011)).b * 0.6 + texture(noise_map, vec2(ang * 0.95, 0.5 - t * 0.0016)).b * 0.4;
	beams = smoothstep(0.44, 0.72, beams) * exp(-r * 2.4) * (0.35 + 0.65 * open) * smoothstep(0.02, 0.12, r);
	vec3 col = vec3(1.0, 0.95, 0.80) * (disc * 1.2 + core * 0.55);
	col += vec3(1.0, 0.52, 0.12) * halo;
	col += vec3(1.0, 0.80, 0.45) * star * 0.8 * sun;
	col += vec3(1.0, 0.62, 0.30) * beams * 0.24;
	COLOR = vec4(col * power, 1.0);
}
