shader_type canvas_item;
// Bjørkene i forgrunnen. Stammen (TEXTURE) står stille; greinene, hengekvistene og løvet svaier etter hvor
// bøyelige de er (boy.png fra build_title.py), mest ytterst. Bladknippene slipper ett for ett når `dropped`
// passerer nummeret deres i blad_id.png, og da synes den nakne kvisten bak.

uniform sampler2D twigs : filter_linear;
uniform sampler2D leaves : filter_linear;
uniform sampler2D leaves_sun : filter_linear;
uniform sampler2D leaf_id : filter_nearest;
uniform sampler2D bend_map : filter_linear;            // rødt = bøyelighet, grønt = stammen er foran
uniform sampler2D noise_map : filter_linear_mipmap, repeat_enable;
uniform float t = 0.0;
uniform float gust = 0.5;                              // vindstyrken nå, 0–1
uniform float dropped = 0.0;                           // andelen av løvet som har falt
uniform float sun = 0.0;

vec2 sway(vec2 uv) {
	// kvister som henger ved siden av hverandre, svinger i utakt
	vec4 own = texture(noise_map, uv * vec2(0.55, 0.10) + 0.37);
	float phase = own.b * 40.0;
	float swing = sin(t * 1.15 + phase) * 0.6 + sin(t * 1.93 + phase * 1.7) * 0.4;
	// vindkast som drar gjennom krona fra høyre mot venstre
	float wave = texture(noise_map, vec2(uv.x * 0.35 + t * 0.022, uv.y * 0.12 + 0.2)).b;
	float push = gust * smoothstep(0.25, 0.75, wave);
	float x = -0.0105 * push + swing * (0.0022 + 0.0052 * push);
	// bladene skjelver
	float shiver = sin(t * 7.3 + own.r * 60.0 + uv.y * 260.0) * (0.0002 + 0.0006 * push);
	return vec2(x + shiver, -abs(x) * 0.35 + shiver * 0.6);
}

vec4 over(vec4 back, vec4 front) {
	float a = front.a + back.a * (1.0 - front.a);
	return vec4((front.rgb * front.a + back.rgb * back.a * (1.0 - front.a)) / max(a, 0.0001), a);
}

void fragment() {
	vec4 stem = texture(TEXTURE, UV);
	vec2 b = texture(bend_map, UV).rg;
	vec2 s = sway(UV);
	// to steg: bøyeligheten der pikselen kom fra, ikke der den havner
	vec2 uv = UV - s * texture(bend_map, UV - s * b.r).r;
	vec4 twig = texture(twigs, uv);
	vec3 id = texture(leaf_id, uv).rgb;
	vec4 leaf = mix(texture(leaves, uv), texture(leaves_sun, uv), sun);
	float number = (floor(id.r * 255.0 + 0.5) * 256.0 + floor(id.g * 255.0 + 0.5)) / 65534.0;
	// lyset slipper til når krona blir glissen, så bladene som er igjen, står ikke i skygge
	float open = smoothstep(0.05, 0.6, dropped) * 0.75;
	float value = max(max(leaf.r, leaf.g), 0.02);
	leaf.rgb = mix(leaf.rgb, mix(leaf.rgb / value, vec3(1.0, 0.62, 0.16), 0.5) * max(value, 0.52), open);
	leaf.a *= step(dropped, number);
	vec3 tint = mix(vec3(1.0), vec3(0.92, 0.72, 0.60), sun);
	stem.rgb *= tint;
	twig.rgb *= tint;
	vec4 c = over(over(stem, twig), leaf);
	c = over(c, vec4(stem.rgb, stem.a * b.g));
	COLOR = c;
}
