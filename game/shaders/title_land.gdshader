shader_type canvas_item;
// Landskapet: glir mellom bildet i gråvær og bildet i motlys, og lar solstripa glitre på fjorden.

uniform sampler2D sunny : filter_linear;
uniform sampler2D sky_mask : filter_linear;            // grønt = vann
uniform sampler2D noise_map : filter_linear_mipmap, repeat_enable;
uniform float sun = 0.0;
uniform float t = 0.0;
uniform vec2 sun_uv = vec2(0.4655, 0.312);

void fragment() {
	vec3 col = mix(texture(TEXTURE, UV).rgb, texture(sunny, UV).rgb, sun);
	float wet = texture(sky_mask, UV).g;
	if (sun > 0.01 && wet > 0.01) {
		float dy = max(UV.y - 0.425, 0.02);
		vec2 w = vec2((UV.x - sun_uv.x) / dy, 0.35 / dy);
		// to lag krusninger som driver mot hverandre: der begge er høye, blinker det
		float a = texture(noise_map, vec2(w.x * 0.42 + t * 0.004, w.y * 1.1 + t * 0.012)).g;
		float b = texture(noise_map, vec2(w.x * 0.55 - t * 0.006, w.y * 1.4 - t * 0.009)).g;
		float ripple = smoothstep(0.50, 0.78, a * 0.5 + b * 0.5);
		float width = 0.010 + dy * 0.16;
		float dx = (UV.x - sun_uv.x - 0.004) / width;
		float path = exp(-dx * dx);
		float wide = exp(-dx * dx * 0.08);
		col += vec3(1.0, 0.56, 0.16) * wet * sun * (path * (0.16 + 0.95 * ripple) + wide * ripple * 0.16);
	}
	COLOR = vec4(col, 1.0);
}
