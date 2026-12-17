// Overleggene i farger: gråtonebildet fra get_layer_preview (0–1) slås opp i en fargeskala, eller, for kodelag
// (biomer, regioner, grunntyper …), i én farge per kategori. M22: ressurslagene vises bare i kjente celler.
shader_type canvas_item;

uniform sampler2D palette : filter_linear, repeat_disable;   // fargeskala (bredde 256) eller én piksel per kategori
uniform int categories = 0;          // > 0: kodelag med så mange kategorier (verdi 0–1 = kode / (antall − 1))
uniform bool use_mask = false;       // M22: skyggelegg ukjent land
uniform sampler2D explored : filter_nearest;
uniform vec2 cells_uv = vec2(1.0);
uniform vec4 unknown_color : source_color = vec4(0.04, 0.04, 0.07, 0.8);

void fragment() {
	vec4 src = texture(TEXTURE, UV);
	float v = clamp(src.r, 0.0, 1.0);
	vec4 c;
	if (categories > 0) {
		int idx = clamp(int(floor(v * float(categories - 1) + 0.5)), 0, categories - 1);
		c = texelFetch(palette, ivec2(idx, 0), 0);
	} else {
		c = texture(palette, vec2(v * (255.0 / 256.0) + 0.5 / 256.0, 0.5));
	}
	if (use_mask && texture(explored, UV * cells_uv).r < 0.5) c = unknown_color;
	c.a *= src.a;   // kodelag uten havkategori: havet er gjennomsiktig
	COLOR = c;
}
