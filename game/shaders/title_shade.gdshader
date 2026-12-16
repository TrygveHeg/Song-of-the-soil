shader_type canvas_item;
// Mørk toning bak menyen til venstre, så teksten kan leses over bildet, og svak mørkning nederst.

uniform float width = 0.42;        // hvor langt inn fra venstre toningen går (0–1)
uniform float darkness = 0.72;

void fragment() {
	float left = smoothstep(width, 0.0, SCREEN_UV.x);
	float bottom = smoothstep(0.75, 1.0, SCREEN_UV.y) * 0.35;
	COLOR = vec4(0.05, 0.04, 0.035, clamp(left * darkness + bottom, 0.0, 0.9));
}
