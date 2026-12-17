shader_type canvas_item;
// M58: malefilteret (SPEK-ANSIKTER 5.2). src er studioet i `ss` ganger størrelsen, mask er detaljmasken (øyne, bryn,
// munn, nesebor) i samme størrelse, med omrisset i alfa. Kuwahara med full radius på hud og klær, radius 1 der masken er hvit, så blikket
// og munnen overlever. Konturen følger bare masken og omrisset.

uniform sampler2D src : filter_nearest;
uniform sampler2D mask : filter_nearest;
uniform bool use_mask = true;
uniform int ss = 2;
uniform int radius = 2;               // kvadrantens størrelse i ferdige piksler
uniform float vignette = 0.45;
uniform float edge = 0.55;
uniform float canvas = 1.0;

vec4 hi(ivec2 p) {
	ivec2 s = textureSize(src, 0);
	p = clamp(p, ivec2(0), s - 1);
	return vec4(texelFetch(src, p, 0).rgb, texelFetch(mask, p, 0).a);
}

vec4 lo(ivec2 p) {
	vec4 sum = vec4(0.0);
	for (int j = 0; j < ss; j++)
		for (int i = 0; i < ss; i++)
			sum += hi(p * ss + ivec2(i, j));
	return sum / float(ss * ss);
}

float mask_lo(ivec2 p) {
	ivec2 s = textureSize(mask, 0);
	float sum = 0.0;
	for (int j = 0; j < ss; j++)
		for (int i = 0; i < ss; i++)
			sum += texelFetch(mask, clamp(p * ss + ivec2(i, j), ivec2(0), s - 1), 0).r;
	return sum / float(ss * ss);
}

// Masken med en myk kant utover, så øyelokk og munnviker er med
float detail(ivec2 p) {
	if (!use_mask)
		return 0.0;
	float m = 0.0;
	int reach = max(1, radius);
	for (int j = -reach; j <= reach; j++)
		for (int i = -reach; i <= reach; i++) {
			float fall = 1.0 - 0.6 * length(vec2(float(i), float(j))) / (float(reach) * 1.42);
			m = max(m, mask_lo(p + ivec2(i, j)) * fall);
		}
	return smoothstep(0.2, 0.75, m);
}

// Kuwahara: snittet av den av de fire kvadrantene som varierer minst
vec4 kuwahara(ivec2 p, int r) {
	vec4 best = hi(p);
	float least = 1e9;
	for (int q = 0; q < 4; q++) {
		ivec2 d = ivec2(q % 2 == 0 ? -1 : 1, q < 2 ? -1 : 1);
		vec4 m = vec4(0.0);
		vec3 m2 = vec3(0.0);
		for (int j = 0; j <= r; j++)
			for (int i = 0; i <= r; i++) {
				vec4 c = hi(p + d * ivec2(i, j));
				m += c;
				m2 += c.rgb * c.rgb;
			}
		float n = float((r + 1) * (r + 1));
		m /= n;
		vec3 v = m2 / n - m.rgb * m.rgb;
		float spread = v.r + v.g + v.b;
		if (spread < least) {
			least = spread;
			best = m;
		}
	}
	return best;
}

vec4 painted(ivec2 p, int r) {
	vec4 sum = vec4(0.0);
	for (int j = 0; j < ss; j++)
		for (int i = 0; i < ss; i++)
			sum += kuwahara(p * ss + ivec2(i, j), r);
	return sum / float(ss * ss);
}

float lum(vec3 c) {
	return dot(c, vec3(0.299, 0.587, 0.114));
}

float hash(ivec2 p) {
	uint h = uint(p.x) * 374761393u + uint(p.y) * 668265263u;
	h = (h ^ (h >> 13u)) * 1274126177u;
	h = h ^ (h >> 16u);
	return float(h & 65535u) / 65535.0;
}

void fragment() {
	ivec2 p = ivec2(FRAGCOORD.xy);
	vec2 size = vec2(textureSize(src, 0) / ss);
	float d = detail(p);
	vec3 col = painted(p, radius * ss).rgb;
	if (d > 0.0)
		col = mix(col, painted(p, 1).rgb, d);

	// Tynn, myk kontur: sprang i lys der masken er, sprang i alfa langs omrisset
	vec2 light_step = vec2(0.0);
	vec2 shape_step = vec2(0.0);
	for (int j = -1; j <= 1; j++)
		for (int i = -1; i <= 1; i++) {
			vec4 s = lo(p + ivec2(i, j));
			vec2 w = vec2(float(i) * (j == 0 ? 2.0 : 1.0), float(j) * (i == 0 ? 2.0 : 1.0));
			light_step += lum(s.rgb) * w;
			shape_step += s.a * w;
		}
	float e = smoothstep(0.35, 1.1, length(light_step)) * (use_mask ? d : 1.0);
	e = max(e, smoothstep(0.5, 1.8, length(shape_step)));
	col *= 1.0 - edge * 0.5 * e;

	// Varmere i lyset, kjøligere i skyggen
	col *= mix(vec3(0.93, 0.97, 1.06), vec3(1.05, 1.0, 0.92), smoothstep(0.2, 0.7, lum(col)));

	vec2 uv = (vec2(p) + 0.5) / size - 0.5;
	col *= 1.0 - vignette * smoothstep(0.25, 0.75, length(uv * vec2(1.0, 0.85)));

	// Lerret: svak vev og korn
	float weave = sin(float(p.x + p.y) * 2.1) * sin(float(p.x - p.y) * 2.1);
	col *= 1.0 + canvas * (0.035 * (hash(p) - 0.5) + 0.02 * weave);
	COLOR = vec4(clamp(col, 0.0, 1.0), 1.0);
}
