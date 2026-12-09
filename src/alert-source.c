/* Alertatron by DarthPoti - fuente "Alertatron · Alertas"
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Dibuja la alerta con el motor grafico de OBS (sin navegador). Sin alerta
 * en pantalla no dibuja nada. Animacion de prueba "Tron Escaner":
 * barrido de entrada, esquinas tacticas, barra de escaner, texto tipo
 * terminal con glitch y cierre en linea. */
#include <obs-module.h>
#include <graphics/vec4.h>
#include <util/dstr.h>
#include <util/platform.h>
#include <math.h>
#include <string.h>
#include "alerts.h"
#include "config.h"

struct alertsrc {
	obs_source_t *self;
	obs_source_t *title, *name, *msg;
	obs_source_t *sound; /* reproductor del sonido de la alerta */
	obs_source_t *image; /* imagen/GIF propia, si la hay */
	char image_path[512];
	uint32_t seq;
	size_t title_shown;
	struct dstr title_full;
	struct alt_event ev;
	struct alt_look look;
	float t, dur;
	bool on;
	int demo;
};

static const char *src_name(void *u)
{
	return obs_module_text("Fuente.Nombre");
}

static obs_source_t *make_text(const char *name, int size, uint32_t color, bool bold)
{
	obs_data_t *s = obs_data_create();
	obs_data_t *font = obs_data_create();
	obs_data_set_string(font, "face", "DejaVu Sans");
	obs_data_set_string(font, "style", bold ? "Bold" : "Book");
	obs_data_set_int(font, "size", size);
	obs_data_set_int(font, "flags", bold ? OBS_FONT_BOLD : 0);
	obs_data_set_obj(s, "font", font);
	obs_data_set_int(s, "color1", color);
	obs_data_set_int(s, "color2", color);
	obs_data_set_string(s, "text", " ");
	obs_source_t *src = obs_source_create_private("text_ft2_source_v2", name, s);
	obs_data_release(font);
	obs_data_release(s);
	return src;
}

static void set_text(obs_source_t *src, const char *text)
{
	if (!src)
		return;
	obs_data_t *s = obs_data_create();
	obs_data_set_string(s, "text", text && *text ? text : " ");
	obs_source_update(src, s);
	obs_data_release(s);
}

static void *src_create(obs_data_t *settings, obs_source_t *source)
{
	struct alertsrc *s = bzalloc(sizeof(*s));
	s->self = source;
	/* colores en formato ABGR: azul electrico apagado, blanco, gris */
	s->title = make_text("alertatron-titulo", 30, 0xFFE0A050, true);
	s->name = make_text("alertatron-nombre", 64, 0xFFFFFFFF, true);
	s->msg = make_text("alertatron-mensaje", 28, 0xFFC8C8C8, false);
	obs_data_t *ms = obs_data_create();
	obs_data_set_bool(ms, "is_local_file", true);
	obs_data_set_bool(ms, "restart_on_activate", false);
	obs_data_set_bool(ms, "close_when_inactive", false);
	obs_data_set_bool(ms, "hw_decode", false);
	s->sound = obs_source_create_private("ffmpeg_source", "alertatron-sonido", ms);
	obs_data_release(ms);
	if (s->sound)
		obs_source_add_active_child(source, s->sound);
	return s;
}

static void src_destroy(void *data)
{
	struct alertsrc *s = data;
	obs_source_release(s->title);
	obs_source_release(s->name);
	obs_source_release(s->msg);
	if (s->sound) {
		obs_source_remove_active_child(s->self, s->sound);
		obs_source_release(s->sound);
	}
	obs_source_release(s->image);
	dstr_free(&s->title_full);
	bfree(s);
}

static uint32_t canvas_w(void)
{
	struct obs_video_info ovi;
	return obs_get_video_info(&ovi) ? ovi.base_width : 1920;
}

static uint32_t canvas_h(void)
{
	struct obs_video_info ovi;
	return obs_get_video_info(&ovi) ? ovi.base_height : 1080;
}

static uint32_t src_width(void *d)
{
	return canvas_w();
}

static uint32_t src_height(void *d)
{
	return canvas_h();
}

static void play_sound(struct alertsrc *s)
{
	if (!s->sound)
		return;
	char *path = NULL;
	if (s->look.sound[0] && os_file_exists(s->look.sound))
		path = bstrdup(s->look.sound);
	else
		path = obs_module_file(alt_default_sound(s->ev.kind));
	if (!path)
		return;
	obs_data_t *ms = obs_data_create();
	obs_data_set_string(ms, "local_file", path);
	obs_source_update(s->sound, ms);
	obs_data_release(ms);
	obs_source_set_volume(s->sound, (float)s->look.volume / 100.f);
	obs_source_media_restart(s->sound);
	bfree(path);
}

static void load_image(struct alertsrc *s)
{
	if (strcmp(s->image_path, s->look.image) == 0)
		return;
	snprintf(s->image_path, sizeof(s->image_path), "%s", s->look.image);
	obs_source_release(s->image);
	s->image = NULL;
	if (!s->look.image[0] || !os_file_exists(s->look.image))
		return;
	const char *ext = strrchr(s->look.image, '.');
	bool video = ext && (!astrcmpi(ext, ".webm") || !astrcmpi(ext, ".mov") || !astrcmpi(ext, ".mp4"));
	obs_data_t *d = obs_data_create();
	if (video) {
		obs_data_set_bool(d, "is_local_file", true);
		obs_data_set_string(d, "local_file", s->look.image);
		obs_data_set_bool(d, "looping", true);
		s->image = obs_source_create_private("ffmpeg_source", "alertatron-video", d);
	} else {
		obs_data_set_string(d, "file", s->look.image);
		s->image = obs_source_create_private("image_source", "alertatron-imagen", d);
	}
	obs_data_release(d);
}

static void build_texts(struct alertsrc *s)
{
	char *title = alt_format(s->look.title, &s->ev);
	char *line = alt_format(s->look.text, &s->ev);
	dstr_printf(&s->title_full, "> %s", title);
	s->title_shown = (size_t)-1;
	set_text(s->title, " ");
	set_text(s->name, line);
	set_text(s->msg, s->ev.message);
	bfree(title);
	bfree(line);
	load_image(s);
	if (s->image && obs_source_media_get_state(s->image) != OBS_MEDIA_STATE_NONE)
		obs_source_media_restart(s->image);
	play_sound(s);
}

static void src_tick(void *data, float seconds)
{
	struct alertsrc *s = data;
	uint32_t seq = 0;
	s->on = alt_alerts_current(os_gettime_ns(), &s->ev, &s->look, &s->t, &seq);
	s->dur = (float)s->look.duration_ms / 1000.f;
	if (!s->on)
		return;
	if (seq != s->seq) {
		s->seq = seq;
		build_texts(s);
	}
	/* Titulo tipo terminal: una letra cada 25 ms desde los 0,3 s, cortando
	 * siempre en un limite de caracter UTF-8 */
	size_t full = s->title_full.len;
	size_t want = s->t < 0.3f ? 0 : (size_t)((s->t - 0.3f) / 0.025f);
	if (want > full)
		want = full;
	while (want < full && ((unsigned char)s->title_full.array[want] & 0xC0) == 0x80)
		want++;
	if (want != s->title_shown) {
		s->title_shown = want;
		struct dstr part = {0};
		dstr_ncopy(&part, s->title_full.array, want);
		if (want < full && fmodf(s->t, 0.3f) < 0.15f)
			dstr_cat(&part, "_");
		set_text(s->title, part.array);
		dstr_free(&part);
	}
}

static float clampf(float v)
{
	return v < 0.f ? 0.f : (v > 1.f ? 1.f : v);
}

static float ease_out(float x)
{
	x = clampf(x);
	return 1.f - (1.f - x) * (1.f - x) * (1.f - x);
}

static void rect(gs_eparam_t *col, float x, float y, float w, float h, float r, float g, float b, float a)
{
	if (w < 1.f || h < 1.f || a <= 0.f)
		return;
	struct vec4 c;
	vec4_set(&c, r, g, b, a);
	gs_effect_set_vec4(col, &c);
	gs_matrix_push();
	gs_matrix_translate3f(x, y, 0.f);
	gs_draw_sprite(NULL, 0, (uint32_t)(w + 0.5f), (uint32_t)(h + 0.5f));
	gs_matrix_pop();
}

static void draw_child(obs_source_t *c, float x, float y, float alpha)
{
	if (!c || alpha <= 0.01f)
		return;
	gs_matrix_push();
	gs_matrix_translate3f(x, y, 0.f);
	obs_source_video_render(c);
	gs_matrix_pop();
}

static void src_render(void *data, gs_effect_t *effect)
{
	struct alertsrc *s = data;
	if (!s->on)
		return;
	const float W = (float)canvas_w(), H = (float)canvas_h();
	const float pw = 820.f, ph = 190.f;
	const float cx = W / 2.f, py = H * 0.10f;
	float t = s->t, dur = s->dur;
	float in = ease_out(t / 0.35f);
	float out = ease_out((dur - t) / 0.4f);
	float w = pw * in;
	float h = ph * (out < 1.f ? (out < 0.02f ? 0.02f : out) : 1.f);
	float x = cx - w / 2.f, y = py + (ph - h) / 2.f;

	gs_blend_state_push();
	gs_blend_function(GS_BLEND_SRCALPHA, GS_BLEND_INVSRCALPHA);
	gs_effect_t *solid = obs_get_base_effect(OBS_EFFECT_SOLID);
	gs_eparam_t *col = gs_effect_get_param_by_name(solid, "color");
	while (gs_effect_loop(solid, "Solid")) {
		/* panel oscuro */
		rect(col, x, y, w, h, 0.067f, 0.086f, 0.114f, 0.90f);
		/* lineas de escaneo suaves */
		for (float ly = y + 2.f; ly < y + h; ly += 4.f)
			rect(col, x, ly, w, 1.f, 0.30f, 0.50f, 0.82f, 0.05f);
		/* bordes azul apagado arriba y abajo, barra roja a la izquierda */
		rect(col, x, y, w, 2.f, 0.31f, 0.50f, 0.82f, 0.95f);
		rect(col, x, y + h - 2.f, w, 2.f, 0.31f, 0.50f, 0.82f, 0.95f);
		rect(col, x, y, 8.f * in, h, 0.77f, 0.23f, 0.23f, 0.95f);
		/* esquinas tacticas por fuera del panel */
		float L = 26.f * in, T = 3.f, o = 8.f;
		float x0 = x - o, x1 = x + w + o, y0 = y - o, y1 = y + h + o;
		rect(col, x0, y0, L, T, 0.31f, 0.50f, 0.82f, 1.f);
		rect(col, x0, y0, T, L, 0.31f, 0.50f, 0.82f, 1.f);
		rect(col, x1 - L, y0, L, T, 0.31f, 0.50f, 0.82f, 1.f);
		rect(col, x1 - T, y0, T, L, 0.31f, 0.50f, 0.82f, 1.f);
		rect(col, x0, y1 - T, L, T, 0.31f, 0.50f, 0.82f, 1.f);
		rect(col, x0, y1 - L, T, L, 0.31f, 0.50f, 0.82f, 1.f);
		rect(col, x1 - L, y1 - T, L, T, 0.31f, 0.50f, 0.82f, 1.f);
		rect(col, x1 - T, y1 - L, T, L, 0.31f, 0.50f, 0.82f, 1.f);
		/* barra de escaner que cruza el panel tras abrirse */
		if (t > 0.35f && t < 1.15f) {
			float k = (t - 0.35f) / 0.8f;
			float bx = x + (w - 70.f) * k;
			rect(col, bx, y, 70.f, h, 0.40f, 0.62f, 0.95f, 0.22f * (1.f - k * 0.5f));
			rect(col, bx + 66.f, y, 4.f, h, 0.55f, 0.75f, 1.f, 0.65f);
		}
		/* destello rojo de salida */
		if (dur - t < 0.4f)
			rect(col, x, y + h / 2.f - 1.f, w, 2.f, 0.77f, 0.23f, 0.23f, out);
	}
	/* imagen o video propio encima del panel */
	if (s->image && in > 0.97f && out > 0.97f) {
		uint32_t iw = obs_source_get_width(s->image), ih = obs_source_get_height(s->image);
		if (iw && ih) {
			float sc = ih > 300 ? 300.f / (float)ih : 1.f;
			gs_matrix_push();
			gs_matrix_translate3f(cx - iw * sc / 2.f, y - ih * sc - 16.f, 0.f);
			gs_matrix_scale3f(sc, sc, 1.f);
			obs_source_video_render(s->image);
			gs_matrix_pop();
		}
	}
	/* textos: solo con el panel abierto; glitch horizontal al aparecer */
	if (in > 0.97f && out > 0.97f) {
		float gx = 0.f;
		if (t > 0.35f && t < 0.75f)
			gx = sinf(t * 97.f) * 7.f + sinf(t * 41.f) * 4.f;
		draw_child(s->title, x + 40.f, y + 24.f, 1.f);
		draw_child(s->name, x + 40.f + gx, y + 64.f, 1.f);
		if (s->ev.message[0])
			draw_child(s->msg, x + 40.f, y + 142.f, 1.f);
	}
	gs_blend_state_pop();
}

static void src_enum_active(void *data, obs_source_enum_proc_t cb, void *param)
{
	struct alertsrc *s = data;
	if (s->sound)
		cb(s->self, s->sound, param);
	if (s->image)
		cb(s->self, s->image, param);
}

/* El sonido es una fuente hija: su audio se mezcla aqui, como hace OBS con
 * las transiciones. */
static bool src_audio_render(void *data, uint64_t *ts_out, struct obs_source_audio_mix *out, uint32_t mixers,
			     size_t channels, size_t sample_rate)
{
	struct alertsrc *s = data;
	obs_source_t *c = s->sound;
	if (!c || obs_source_audio_pending(c))
		return false;
	uint64_t ts = obs_source_get_audio_timestamp(c);
	if (!ts)
		return false;
	struct obs_source_audio_mix child;
	obs_source_get_audio_mix(c, &child);
	for (size_t mix = 0; mix < MAX_AUDIO_MIXES; mix++) {
		if ((mixers & (1 << mix)) == 0)
			continue;
		for (size_t ch = 0; ch < channels; ch++)
			memcpy(out->output[mix].data[ch], child.output[mix].data[ch], AUDIO_OUTPUT_FRAMES * sizeof(float));
	}
	*ts_out = ts;
	return true;
}

static bool demo_clicked(obs_properties_t *props, obs_property_t *p, void *data)
{
	struct alertsrc *s = data;
	static const char *names[] = {"DarthPoti", "Patricia", "Pepe", "Elisa", "Luck"};
	struct alt_event ev = {0};
	ev.platform = ALT_TWITCH;
	ev.kind = (enum alt_kind)(s->demo % ALT_KIND_COUNT);
	snprintf(ev.user, sizeof(ev.user), "%s", names[s->demo % 5]);
	ev.amount = ev.kind == ALT_BITS ? 1000 : ev.kind == ALT_RAID ? 37 : 5;
	ev.months = 12;
	ev.tier = 1;
	snprintf(ev.detail, sizeof(ev.detail), "Hidratarse");
	if (ev.kind == ALT_BITS || ev.kind == ALT_RESUB)
		snprintf(ev.message, sizeof(ev.message), "Alerta de prueba de Alertatron");
	ev.replay = true;
	s->demo++;
	alt_alerts_push(&ev);
	return false;
}

static obs_properties_t *src_props(void *data)
{
	obs_properties_t *p = obs_properties_create();
	obs_properties_add_button(p, "probar", obs_module_text("Fuente.Probar"), demo_clicked);
	return p;
}

struct obs_source_info alertatron_source_info = {
	.id = "alertatron_alerts",
	.type = OBS_SOURCE_TYPE_INPUT,
	.output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_COMPOSITE | OBS_SOURCE_CUSTOM_DRAW,
	.enum_active_sources = src_enum_active,
	.audio_render = src_audio_render,
	.get_name = src_name,
	.create = src_create,
	.destroy = src_destroy,
	.get_width = src_width,
	.get_height = src_height,
	.video_tick = src_tick,
	.video_render = src_render,
	.get_properties = src_props,
	.icon_type = OBS_ICON_TYPE_TEXT,
};
