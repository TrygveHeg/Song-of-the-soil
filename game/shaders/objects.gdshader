// Trær og steinblokker i dalkartet (M3). object_map (samme bilde som spritens tekstur) er objektgridet som FORMAT_R8:
// én byte per rute, type << 4 | størrelse (core/include/sots/objects.hpp). 1 teksel = 1 rute.
// detail = 1: sprites fra atlaset (én atlascelle dekker 3×3 ruter, så store kroner når inn i naborutene).
// detail = 0: flat farge per type når man har zoomet langt ut.
shader_type canvas_item;

uniform sampler2D atlas : filter_nearest;
uniform sampler2D object_map : filter_nearest;
uniform float detail = 1.0;

const vec4 FLAT[5] = vec4[](
	vec4(0.0), vec4(0.33, 0.45, 0.22, 1.0), vec4(0.16, 0.29, 0.19, 1.0),
	vec4(0.52, 0.57, 0.30, 1.0), vec4(0.50, 0.50, 0.47, 1.0));

int object_at(ivec2 t, ivec2 size) {
	if (t.x < 0 || t.y < 0 || t.x >= size.x || t.y >= size.y) return 0;
	return int(texelFetch(object_map, t, 0).r * 255.0 + 0.5);
}

void fragment() {
	ivec2 size = textureSize(object_map, 0);
	vec2 p = UV * vec2(size);          // posisjon i ruter
	ivec2 tile = ivec2(floor(p));
	if (detail < 0.5) {
		int o = object_at(tile, size);
		int kind = o >> 4;
		COLOR = kind > 0 ? vec4(FLAT[kind].rgb, 0.35 + 0.4 * float(o & 15) / 15.0) : vec4(0.0);
	} else {
		// Nord før sør, vest før øst: sørlige kroner legges over nordlige
		vec4 col = vec4(0.0);
		for (int dy = -1; dy <= 1; dy++) {
			for (int dx = -1; dx <= 1; dx++) {
				ivec2 n = tile + ivec2(dx, dy);
				int o = object_at(n, size);
				int kind = o >> 4;
				if (kind == 0) continue;
				int row = (o & 15) >> 2;
				vec2 local = (p - (vec2(n) + 0.5)) / 3.0 + 0.5;
				if (any(lessThan(local, vec2(0.0))) || any(greaterThan(local, vec2(1.0)))) continue;
				vec4 s = texture(atlas, (vec2(float(kind - 1), float(row)) + local) / 4.0);
				col = vec4(s.rgb * s.a + col.rgb * (1.0 - s.a), s.a + col.a * (1.0 - s.a));  // premultiplisert «over»
			}
		}
		COLOR = col.a > 0.0 ? vec4(col.rgb / col.a, col.a) : vec4(0.0);
	}
}
