// M22: ressursoverlegg vises bare i kjente celler; ukjent land skyggelegges.
// explored har én piksel per celle (hvit = kjent); cells_uv skalerer dalens UV til cellebildet.
shader_type canvas_item;

uniform sampler2D explored : filter_nearest;
uniform vec2 cells_uv = vec2(1.0);
uniform vec4 unknown_color : source_color = vec4(0.04, 0.04, 0.07, 0.8);

void fragment() {
	vec4 c = texture(TEXTURE, UV);
	float known = texture(explored, UV * cells_uv).r;
	COLOR = known > 0.5 ? c : unknown_color;
}
