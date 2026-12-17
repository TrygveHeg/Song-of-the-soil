shader_type spatial;
// M58: øyet (SPEK-ANSIKTER 4.3). Hvitt, iris og pupill tegnes fra øyeeplets UV, som er forsiden (høyre, opp) delt på
// radien (tools/blender/portrait_head.py). Irisen har stråler fra pupillen, lys ring rundt den (gylden hos brunøyde)
// og en lysere ring ytterst med mørk kant, så brune øyne ikke blir klatter. Glanspunktet står fast, mot hovedlyset.

uniform vec3 white : source_color = vec3(0.89, 0.87, 0.82);
uniform vec3 iris : source_color = vec3(0.3, 0.42, 0.55);
uniform vec3 pupil : source_color = vec3(0.08, 0.07, 0.06);
uniform vec3 gold : source_color = vec3(0.72, 0.47, 0.2);
uniform float brown = 0.0;           // 0 blå, 1 brun: hvor gylden den indre ringen er
uniform float iris_r = 0.5;
uniform float pupil_r = 0.2;
uniform float ao = 0.3;
uniform float ao_least = 0.45;       // ytterkroken blir aldri svart
uniform vec2 glint_at = vec2(-0.2, 0.22);
uniform float glint_r = 0.15;
uniform vec3 wrap = vec3(0.3, 0.3, 0.3);
uniform vec3 bleed = vec3(0.45, 0.4, 0.36);
uniform bool mask_pass = false;      // detaljmasken til malefilteret

void fragment() {
	vec2 uv = vec2(UV.x, 1.0 - UV.y);     // glTF snur v
	float r = length(uv);
	float a = atan(uv.y, uv.x);
	float aa = fwidth(r) + 0.01;
	float fibres = 0.86 + 0.1 * sin(a * 23.0) + 0.08 * sin(a * 41.0 + 1.7);
	float inner = 1.0 - smoothstep(pupil_r, mix(pupil_r, iris_r, 0.7), r);
	vec3 col = iris * fibres;
	col = mix(col, mix(iris * 1.45, gold, brown), inner * 0.65);
	col *= mix(1.0, 1.18, smoothstep(iris_r - 0.14, iris_r - 0.05, r));
	col *= mix(1.0, 0.45, smoothstep(iris_r - 0.1, iris_r, r));     // mørk kant mot det hvite
	vec3 c = mix(col, white, smoothstep(iris_r - aa, iris_r + aa, r));
	c = mix(pupil, c, smoothstep(pupil_r - aa, pupil_r + aa, r));
	float glint = 1.0 - smoothstep(glint_r - aa, glint_r + aa, length(uv - glint_at));
	float shade = mix(1.0, max(COLOR.r, ao_least), ao);
	ROUGHNESS = 0.25;
	if (mask_pass) {
		ALBEDO = vec3(0.0);
		SPECULAR = 0.0;
		EMISSION = vec3(1.0);
	} else {
		ALBEDO = c * shade * (1.0 - glint);
		SPECULAR = 0.3;
		EMISSION = vec3(0.9, 0.88, 0.84) * glint;
	}
}

void light() {
	if (!mask_pass) {
		float ndl = dot(NORMAL, LIGHT);
		vec3 d = clamp((vec3(ndl) + wrap) / (1.0 + wrap), 0.0, 1.0);
		DIFFUSE_LIGHT += LIGHT_COLOR * d * (ATTENUATION + (1.0 - ATTENUATION) * bleed) / PI;
	}
}
