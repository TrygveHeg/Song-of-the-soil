shader_type canvas_item;
// Skyer som driver sakte over himmelen i tittelbildet, bare der himmelmasken er rød (bak fjellene).
// Hver sky får lys og skygge ved å måle hvor mye sky det er mellom punktet og sola.

#include "res://shaders/title_sky.gdshaderinc"

uniform sampler2D sky_mask : filter_linear;
uniform float sun = 0.0;                   // 0 = gråvær, 1 = sola er framme

void fragment() {
	float sky = smoothstep(0.0, 0.45, texture(sky_mask, UV).r);      // helt inn til fjellkanten
	if (sky < 0.004) {
		discard;
	}
	vec2 q = sky_plane(UV);
	float far = clamp((UV.y - 0.10) / 0.24, 0.0, 1.0);
	float d = density(q, far * 1.0);
	// lyset: mot sola i klarvær, ovenfra til venstre i gråvær
	vec2 to_sun = sky_plane(sun_uv) - q;
	vec2 dir = normalize(mix(vec2(-0.8, -0.6), to_sun / (length(to_sun) + 0.001), sun));
	float between = 0.0;
	float stp = 0.007;
	for (int i = 0; i < 5; i++) {
		q += dir * stp;
		between += density(q, 1.0 + float(i) * 0.5) * stp;
		stp *= 1.5;
	}
	float light = exp(-between * 17.0);
	vec2 p = (UV - sun_uv) * vec2(1.7778, 1.0);
	float near = exp(-dot(p, p) * 9.0);
	float rim = exp(-d * 4.5);
	// gråvær: kjølig underside, dempet varm overside
	vec3 grey = mix(vec3(0.44, 0.45, 0.51), vec3(0.90, 0.85, 0.80), light);
	// motlys: gylne kanter nær sola, rosa og blågrå lenger unna
	vec3 lit = mix(vec3(0.97, 0.72, 0.60), vec3(1.0, 0.76, 0.36), near);
	vec3 dark = mix(vec3(0.42, 0.37, 0.46), vec3(0.66, 0.36, 0.22), near);
	vec3 gold = mix(dark, lit, light * 0.75 + 0.25 * rim) + vec3(0.55, 0.36, 0.12) * near * rim;
	vec3 col = mix(grey, gold, sun);
	// bulkene i undersida: litt lysere der skyen er tynn
	float relief = textureLod(noise_map, sky_plane(UV) * 1.9 + drift_edge * 0.5, 0.5).g;
	col *= mix(1.0, 0.72 + 0.34 * relief, d);
	// luftperspektiv: skyene lengst inne går i ett med disen
	vec3 haze = mix(vec3(0.74, 0.70, 0.67), vec3(0.93, 0.68, 0.45), sun);
	col = mix(col, haze, far * 0.45);
	float a = (1.0 - exp(-d * 5.5)) * mix(0.96, 0.70, far);
	// litt korn, så de glatte overgangene ikke får striper
	col += (fract(sin(dot(FRAGCOORD.xy, vec2(12.99, 78.23))) * 43758.5) - 0.5) / 160.0;
	COLOR = vec4(col, a * sky);
}
