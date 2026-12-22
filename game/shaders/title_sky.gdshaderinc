// Skydekket i tittelbildet: tetthet på et punkt i himmelen. Felles for title_clouds og title_sun, så sola
// dekkes av de samme skyene som tegnes. Støyen er ferdig laget (skystoy.png, sømløs):
// rødt = store, bulkete skyformer, grønt = fine kanter, blått = store, myke variasjoner.

uniform sampler2D noise_map : filter_linear_mipmap, repeat_enable;
uniform vec2 drift_shape = vec2(0.0);      // hvor langt skyene har drevet (0–1, går rundt)
uniform vec2 drift_edge = vec2(0.0);
uniform vec2 drift_wide = vec2(0.0);
uniform float cover = 0.6;                 // 0 = skyfritt, 1 = helt overskyet
uniform vec2 sun_uv = vec2(0.4655, 0.312);

const float HORIZON = 0.40;

// fra bildepunkt til skyplanet over dalen: tettere og flatere mot horisonten
vec2 sky_plane(vec2 uv) {
	float e = max(HORIZON - uv.y, 0.0) + 0.27;
	return vec2((uv.x - 0.5) * 1.7778, 1.0) / e * vec2(0.27, 0.165);
}

// jevn overgang mellom teksturens punkter (ellers synes rutenettet når teksturen forstørres)
vec4 smooth_tex(vec2 q, float lod) {
	vec2 s = q * 1024.0 + 0.5;
	vec2 i = floor(s);
	vec2 f = s - i;
	f = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
	return textureLod(noise_map, (i + f - 0.5) / 1024.0, lod);
}

float density(vec2 q, float lod) {
	float wide = textureLod(noise_map, q * 0.31 + drift_wide, 0.0).b;
	float shape = smooth_tex(q + drift_shape, lod).r;
	float edge = textureLod(noise_map, q * 3.7 + drift_edge, lod).g;
	float limit = 1.0 - cover + (wide - 0.5) * 0.55;
	float d = clamp((shape - limit) / 0.42, 0.0, 1.0);
	return clamp(d - (1.0 - edge) * 0.42 * (1.0 - d), 0.0, 1.0);
}
