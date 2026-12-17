shader_type spatial;
// M58: øyet. Hvitt, iris og pupill tegnes fra UV, som er øyeeplets forside (høyre, opp) delt på radien
// (tools/blender/build_portrait.py). Stråler fra pupillen, lys indre ring (gylden hos brunøyde), mørk kant mot det
// hvite, og et fast glanspunkt mot hovedlyset.

uniform vec3 white : source_color = vec3(0.89, 0.87, 0.82);
uniform vec3 iris : source_color = vec3(0.3, 0.42, 0.55);
uniform vec3 pupil : source_color = vec3(0.08, 0.07, 0.06);
uniform vec3 gold : source_color = vec3(0.72, 0.47, 0.2);
uniform vec3 red : source_color = vec3(0.85, 0.5, 0.45);
uniform float redness = 0.0;         // gråt og sykdom
uniform float brown = 0.0;
uniform float iris_r = 0.5;
uniform float pupil_r = 0.2;
uniform float ao = 0.5;
uniform float ao_least = 0.4;
uniform vec2 glint_at = vec2(-0.2, 0.22);
uniform float glint_r = 0.1;
uniform vec3 wrap = vec3(0.3, 0.3, 0.3);
uniform vec3 bleed = vec3(0.45, 0.4, 0.36);

void fragment() {
	vec2 uv = vec2(UV.x, 1.0 - UV.y);     // glTF snur v
	float r = length(uv);
	float a = atan(uv.y, uv.x);
	float aa = fwidth(r) + 0.01;
	float fibres = 0.84 + 0.12 * sin(a * 23.0 + r * 3.0) + 0.1 * sin(a * 41.0 + 1.7);
	float inner = 1.0 - smoothstep(pupil_r, mix(pupil_r, iris_r, 0.75), r);
	vec3 col = iris * fibres;
	col = mix(col, mix(iris * 1.4, gold, brown), inner * 0.6);
	col *= mix(1.0, 0.35, smoothstep(iris_r - 0.13, iris_r, r));
	vec3 w = mix(white, red, redness * (0.25 + 0.5 * smoothstep(iris_r, 1.1, r)));
	vec3 c = mix(col, w, smoothstep(iris_r - aa, iris_r + aa, r));
	c = mix(pupil, c, smoothstep(pupil_r - aa, pupil_r + aa, r));
	float glint = 1.0 - smoothstep(glint_r - aa, glint_r + aa, length(uv - glint_at));
	// Skyggen fra øvre øyelokk
	float lid = mix(0.55, 1.0, smoothstep(0.5, -0.1, uv.y));
	ALBEDO = c * mix(1.0, max(COLOR.r, ao_least), ao) * lid * (1.0 - glint);
	EMISSION = vec3(0.85, 0.83, 0.8) * glint;
	ROUGHNESS = 0.15;
	SPECULAR = 0.4;
}

void light() {
	float ndl = dot(NORMAL, LIGHT);
	vec3 d = clamp((vec3(ndl) + wrap) / (1.0 + wrap), 0.0, 1.0);
	DIFFUSE_LIGHT += LIGHT_COLOR * d * (ATTENUATION + (1.0 - ATTENUATION) * bleed) / PI;
}
