shader_type canvas_item;
// Forgrunnens bjørker vaier litt i vinden: toppen beveger seg, foten står stille.

uniform float amount = 0.0035;     // største utslag i teksturens bredde
uniform float speed = 0.7;

void fragment() {
	float top = clamp(1.0 - UV.y * 1.15, 0.0, 1.0);
	float sway = sin(TIME * speed + UV.y * 3.0) * 0.7 + sin(TIME * speed * 2.3 + UV.x * 9.0) * 0.3;
	vec2 uv = UV + vec2(sway * amount * top * top, 0.0);
	COLOR = texture(TEXTURE, uv);
}
