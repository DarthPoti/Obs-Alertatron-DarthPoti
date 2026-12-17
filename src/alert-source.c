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
	/* plantillas prefabricadas: fondo animado (WebM sin textos) */
	obs_source_t *bg;
	char bg_id[32];
	int bg_phase; /* 0 reproduciendo, 1 en pausa (alerta larga), 2 salida */
	/* personaje: entrada, celebracion (bucle) y salida */
	obs_source_t *chr[3];
	char chr_id[32];
	float chr_len[3];
	int chr_phase;
	/* opacidad de cada texto (se aplica al color) */
	int alpha_q[3];
	uint32_t base_color[3];
	struct dstr name_full;
	int scramble_step;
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
	/* una fuente que exista en cada sistema (DejaVu no viene en Windows ni Mac) */
#if defined(_WIN32)
	obs_data_set_string(font, "face", "Segoe UI");
	obs_data_set_string(font, "style", bold ? "Bold" : "Regular");
#elif defined(__APPLE__)
	obs_data_set_string(font, "face", "Helvetica Neue");
	obs_data_set_string(font, "style", bold ? "Bold" : "Regular");
#else
	obs_data_set_string(font, "face", "DejaVu Sans");
	obs_data_set_string(font, "style", bold ? "Bold" : "Book");
#endif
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
	s->base_color[0] = 0x50A0E0;
	s->base_color[1] = 0xFFFFFF;
	s->base_color[2] = 0xC8C8C8;
	for (int i = 0; i < 3; i++)
		s->alpha_q[i] = 16;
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
	if (s->bg) {
		obs_source_remove_active_child(s->self, s->bg);
		obs_source_release(s->bg);
	}
	for (int i = 0; i < 3; i++)
		if (s->chr[i]) {
			obs_source_remove_active_child(s->self, s->chr[i]);
			obs_source_release(s->chr[i]);
		}
	dstr_free(&s->title_full);
	dstr_free(&s->name_full);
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

static bool is_escaner(const struct alertsrc *s)
{
	return !s->look.tpl[0] || !strcmp(s->look.tpl, "tron-escaner");
}

static obs_source_t *make_media(const char *name, const char *rel, bool loop)
{
	char *f = obs_module_file(rel);
	if (!f)
		return NULL;
	char *abs = os_get_abs_path_ptr(f);
	bfree(f);
	if (!abs)
		return NULL;
	obs_data_t *d = obs_data_create();
	obs_data_set_bool(d, "is_local_file", true);
	obs_data_set_string(d, "local_file", abs);
	obs_data_set_bool(d, "looping", loop);
	obs_data_set_bool(d, "restart_on_activate", false);
	obs_data_set_bool(d, "close_when_inactive", false);
	obs_data_set_bool(d, "clear_on_media_end", false);
	obs_data_set_bool(d, "hw_decode", false);
	obs_source_t *m = obs_source_create_private("ffmpeg_source", name, d);
	obs_data_release(d);
	bfree(abs);
	return m;
}

static void drop_child(struct alertsrc *s, obs_source_t **c)
{
	if (!*c)
		return;
	obs_source_remove_active_child(s->self, *c);
	obs_source_release(*c);
	*c = NULL;
}

/* Fondo animado de la plantilla (los textos los pone la fuente) */
static void load_bg(struct alertsrc *s)
{
	const char *id = is_escaner(s) ? "" : s->look.tpl;
	if (strcmp(s->bg_id, id) != 0) {
		snprintf(s->bg_id, sizeof(s->bg_id), "%s", id);
		drop_child(s, &s->bg);
		if (*id) {
			struct dstr rel = {0};
			dstr_printf(&rel, "plantillas/%s.webm", id);
			s->bg = make_media("alertatron-fondo", rel.array, false);
			dstr_free(&rel);
			if (s->bg)
				obs_source_add_active_child(s->self, s->bg);
		}
	}
	s->bg_phase = 0;
	if (s->bg)
		obs_source_media_restart(s->bg);
}

/* Personaje: lee la duracion de cada clip de su manifest.json */
static void load_character(struct alertsrc *s)
{
	if (strcmp(s->chr_id, s->look.character) != 0) {
		snprintf(s->chr_id, sizeof(s->chr_id), "%s", s->look.character);
		for (int i = 0; i < 3; i++)
			drop_child(s, &s->chr[i]);
		if (s->chr_id[0]) {
			static const char *clips[] = {"entrada", "celebracion", "salida"};
			static const float defs[] = {1.4f, 2.f, 1.f};
			struct dstr rel = {0};
			dstr_printf(&rel, "personajes/%s/manifest.json", s->chr_id);
			char *mf = obs_module_file(rel.array);
			obs_data_t *m = mf ? obs_data_create_from_json_file(mf) : NULL;
			bfree(mf);
			obs_data_t *cl = m ? obs_data_get_obj(m, "clips") : NULL;
			for (int i = 0; i < 3; i++) {
				obs_data_t *c = cl ? obs_data_get_obj(cl, clips[i]) : NULL;
				long long ms = c ? obs_data_get_int(c, "duracion_ms") : 0;
				s->chr_len[i] = ms > 0 ? (float)ms / 1000.f : defs[i];
				obs_data_release(c);
				dstr_printf(&rel, "personajes/%s/%s.webm", s->chr_id, clips[i]);
				s->chr[i] = make_media("alertatron-personaje", rel.array, i == 1);
				if (s->chr[i])
					obs_source_add_active_child(s->self, s->chr[i]);
			}
			obs_data_release(cl);
			obs_data_release(m);
			dstr_free(&rel);
		}
	}
	s->chr_phase = -1;
}

/* Opacidad de un texto: va en el alfa del color (en pasos de 1/16 para no
 * redibujar el texto en cada fotograma) */
static void text_alpha(struct alertsrc *s, int i, float a)
{
	obs_source_t *src = i == 0 ? s->title : i == 1 ? s->name : s->msg;
	int q = (int)(a * 16.f + 0.5f);
	q = q < 0 ? 0 : (q > 16 ? 16 : q);
	if (!src || q == s->alpha_q[i])
		return;
	s->alpha_q[i] = q;
	uint32_t al = (uint32_t)(q * 255 / 16);
	uint32_t c = s->base_color[i];
	/* text_ft2 usa ABGR */
	uint32_t abgr = (al << 24) | ((c & 0xFF) << 16) | (c & 0xFF00) | ((c >> 16) & 0xFF);
	obs_data_t *d = obs_data_create();
	obs_data_set_int(d, "color1", abgr);
	obs_data_set_int(d, "color2", abgr);
	obs_source_update(src, d);
	obs_data_release(d);
}

/* Colores de los textos (RGB) segun la plantilla: Hex Oro va en la paleta
 * dorada de CodePoti; el resto, azul electrico apagado, blanco y gris */
static void text_colors(struct alertsrc *s)
{
	bool oro = !strcmp(s->look.tpl, "hex-oro");
	const uint32_t c[3] = {oro ? 0xE2BD55u : 0x50A0E0u, oro ? 0xFBF3DEu : 0xFFFFFFu, oro ? 0xE9DCC0u : 0xC8C8C8u};
	for (int i = 0; i < 3; i++) {
		if (s->base_color[i] != c[i]) {
			s->base_color[i] = c[i];
			s->alpha_q[i] = -1; /* obliga a repintar el color */
		}
	}
}

static void build_texts(struct alertsrc *s)
{
	text_colors(s);
	char *title = alt_format(s->look.title, &s->ev);
	char *line = alt_format(s->look.text, &s->ev);
	if (is_escaner(s))
		dstr_printf(&s->title_full, "> %s", title);
	else if (!strcmp(s->look.tpl, "senal"))
		dstr_printf(&s->title_full, "\xE2\x96\xB2 %s", title);
	else
		dstr_copy(&s->title_full, title);
	dstr_copy(&s->name_full, line);
	s->scramble_step = -1;
	s->title_shown = (size_t)-1;
	set_text(s->title, is_escaner(s) ? " " : s->title_full.array);
	set_text(s->name, line);
	set_text(s->msg, s->ev.message);
	bfree(title);
	bfree(line);
	load_bg(s);
	load_character(s);
	if (is_escaner(s))
		for (int i = 0; i < 3; i++)
			text_alpha(s, i, 1.f);
	load_image(s);
	if (s->image && obs_source_media_get_state(s->image) != OBS_MEDIA_STATE_NONE)
		obs_source_media_restart(s->image);
	play_sound(s);
}

/* Tiempo de la animacion prefabricada (ms, 0-6000): la entrada se ve
 * entera, si la alerta dura mas se queda quieta y el ultimo segundo es
 * siempre la salida. */
static float anim_ms(float t, float dur)
{
	float out_start = dur - 1.f;
	if (t < out_start)
		return 1000.f * (t < 5.f ? t : 5.f);
	return 5000.f + 1000.f * (t - out_start);
}

static void tick_media(struct alertsrc *s)
{
	float t = s->t, dur = s->dur;
	if (s->bg) {
		if (s->bg_phase == 0 && t >= 5.f && t < dur - 1.f) {
			obs_source_media_play_pause(s->bg, true);
			s->bg_phase = 1;
		}
		if (s->bg_phase < 2 && t >= dur - 1.f) {
			if (s->bg_phase == 1 || t < 5.f || t > 5.2f)
				obs_source_media_set_time(s->bg, 5000);
			obs_source_media_play_pause(s->bg, false);
			s->bg_phase = 2;
		}
	}
	if (s->chr[0]) {
		int ph = t < s->chr_len[0] ? 0 : (t >= dur - s->chr_len[2] ? 2 : 1);
		if (ph != s->chr_phase) {
			s->chr_phase = ph;
			if (s->chr[ph])
				obs_source_media_restart(s->chr[ph]);
		}
	}
}

/* Radar: el nombre se descifra caracter a caracter (cada 45 ms) */
static void tick_scramble(struct alertsrc *s)
{
	if (strcmp(s->look.tpl, "radar") != 0 || !s->name_full.array)
		return;
	float ms = anim_ms(s->t, s->dur);
	float k = (ms - 700.f) / 700.f;
	int step = k >= 1.f ? 100000 : (int)(ms / 45.f);
	if (step == s->scramble_step)
		return;
	s->scramble_step = step;
	if (k >= 1.f) {
		set_text(s->name, s->name_full.array);
		return;
	}
	static const char chars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789#$%&@";
	struct dstr o = {0};
	dstr_copy(&o, s->name_full.array);
	size_t n = o.len, keep = (size_t)((k < 0.f ? 0.f : k) * (float)n);
	for (size_t i = keep; i < n; i++) {
		unsigned char c = (unsigned char)o.array[i];
		if (c == ' ' || c >= 0x80)
			continue; /* las letras con tilde se quedan */
		unsigned h = (unsigned)(i * 7 + (size_t)step * 13) * 2654435761u;
		o.array[i] = chars[(h >> 16) % (sizeof(chars) - 1)];
	}
	set_text(s->name, o.array);
	dstr_free(&o);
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
	tick_media(s);
	if (!is_escaner(s)) {
		tick_scramble(s);
		return;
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

static float seg(float t, float a, float b)
{
	return clampf((t - a) / (b - a));
}
static float eo3(float x)
{
	return 1.f - powf(1.f - clampf(x), 3.f);
}
static float ei3(float x)
{
	x = clampf(x);
	return x * x * x;
}
static float eio3(float x)
{
	x = clampf(x);
	return x < 0.5f ? 4.f * x * x * x : 1.f - powf(-2.f * x + 2.f, 3.f) / 2.f;
}
static float eback(float x)
{
	const float c1 = 1.70158f, c3 = c1 + 1.f;
	x = clampf(x);
	return 1.f + c3 * powf(x - 1.f, 3.f) + c1 * powf(x - 1.f, 2.f);
}
static float lerpf(float a, float b, float k)
{
	return a + (b - a) * k;
}

/* Personaje anclado abajo al centro (320,600 del clip de 640), a la
 * izquierda del panel; px,by = esquina inferior izquierda del panel */
static void render_character(struct alertsrc *s, float px, float by)
{
	if (s->chr_phase < 0 || !s->chr[s->chr_phase])
		return;
	obs_source_t *c = s->chr[s->chr_phase];
	if (!obs_source_get_width(c))
		return;
	const float sc = 0.6f;
	gs_blend_state_push();
	gs_blend_function(GS_BLEND_ONE, GS_BLEND_INVSRCALPHA);
	gs_matrix_push();
	gs_matrix_translate3f(px - 110.f - 320.f * sc, by + 10.f - 600.f * sc, 0.f);
	gs_matrix_scale3f(sc, sc, 1.f);
	obs_source_video_render(c);
	gs_matrix_pop();
	gs_blend_state_pop();
}

/* Plantillas de Patricia: fondo WebM (900x260 con el panel en 40,35) y
 * encima los textos con la animacion de cada estilo (misma matematica que
 * su alertas.js). px,py = esquina del panel 820x190. */
static void render_prefab(struct alertsrc *s, float px, float py)
{
	const float D = 6000.f, t = anim_ms(s->t, s->dur);
	const char *id = s->look.tpl;
	float tx = 200.f, ty = 24.f, nx = 200.f, ny = 64.f;
	float at = 1.f, an = 1.f, am = 1.f, dy = 0.f, ndx = 0.f, up = 0.f;
	bool show = true;

	if (!strcmp(id, "radar")) {
		float a = seg(t, 650, 900) * (1.f - seg(t, D - 700, D - 550));
		at = an = a;
		am = a * seg(t, 1300, 1700);
		ny = 60.f;
	} else if (!strcmp(id, "expediente")) {
		float drop = seg(t, 0, 520), out = seg(t, D - 500, D);
		dy = lerpf(-260.f, 0.f, eback(drop)) + lerpf(0.f, -40.f, ei3(out));
		at = an = drop > 0.f ? 1.f - out : 0.f;
		am = at * seg(t, 1300, 1700);
		tx = nx = 40.f;
	} else if (!strcmp(id, "senal")) {
		float inn = seg(t, 0, 600), out = seg(t, D - 450, D - 150);
		bool burst = (t > 2600 && t < 2760) || (t > 4100 && t < 4220);
		float gl = (1.f - eo3(inn)) + (burst ? 0.5f : 0.f);
		if (gl > 0.02f)
			ndx = sinf(t * 0.37f) * 60.f * gl;
		at = an = am = (1.f - out) * (t < 450 && ((int)(t / 50) % 3) == 0 ? 0.35f : 1.f);
		show = t < D - 150;
		tx = nx = 40.f;
	} else if (!strcmp(id, "hex") || !strcmp(id, "hex-oro")) {
		float fa = seg(t, 500, 800) * (1.f - seg(t, D - 800, D - 550));
		up = (1.f - eo3(seg(t, 600, 1100))) * 24.f;
		at = an = fa * seg(t, 600, 1000);
		am = fa * seg(t, 950, 1300);
	} else if (!strcmp(id, "objetivo")) {
		float pa = seg(t, 380, 600) * (1.f - seg(t, D - 450, D - 200));
		at = pa;
		ndx = (1.f - eo3(seg(t, 600, 1000))) * 60.f;
		an = pa * seg(t, 600, 900);
		am = pa * seg(t, 1000, 1400);
		ny = 60.f;
	}

	gs_blend_state_push();
	/* el fondo de ffmpeg viene con alfa premultiplicado */
	gs_blend_function(GS_BLEND_ONE, GS_BLEND_INVSRCALPHA);
	if (s->bg && obs_source_get_width(s->bg)) {
		gs_matrix_push();
		gs_matrix_translate3f(px - 40.f, py - 35.f, 0.f);
		obs_source_video_render(s->bg);
		gs_matrix_pop();
	}
	gs_blend_function(GS_BLEND_SRCALPHA, GS_BLEND_INVSRCALPHA);
	/* imagen o video propio encima del panel */
	if (s->image && show && an > 0.5f) {
		uint32_t iw = obs_source_get_width(s->image), ih = obs_source_get_height(s->image);
		if (iw && ih) {
			float sc = ih > 300 ? 300.f / (float)ih : 1.f;
			gs_matrix_push();
			gs_matrix_translate3f(px + 410.f - iw * sc / 2.f, py + dy - ih * sc - 16.f, 0.f);
			gs_matrix_scale3f(sc, sc, 1.f);
			obs_source_video_render(s->image);
			gs_matrix_pop();
		}
	}
	text_alpha(s, 0, show ? at : 0.f);
	text_alpha(s, 1, show ? an : 0.f);
	text_alpha(s, 2, show ? am : 0.f);
	if (show) {
		draw_child(s->title, px + tx, py + ty + dy + up, at);
		draw_child(s->name, px + nx + ndx, py + ny + dy + up, an);
		if (s->ev.message[0])
			draw_child(s->msg, px + nx, py + 142.f + dy, am);
	}
	/* expediente: tachon negro que se retira y descubre el nombre */
	if (!strcmp(id, "expediente") && show) {
		float rv = eio3(seg(t, 900, 1350));
		float nw = (float)obs_source_get_width(s->name);
		if (rv < 1.f && nw > 0.f) {
			gs_effect_t *solid = obs_get_base_effect(OBS_EFFECT_SOLID);
			gs_eparam_t *col = gs_effect_get_param_by_name(solid, "color");
			while (gs_effect_loop(solid, "Solid"))
				rect(col, px + 36.f + nw * rv, py + 62.f + dy, (nw + 8.f) * (1.f - rv), 74.f, 0.02f, 0.027f,
				     0.04f, at);
		}
	}
	gs_blend_state_pop();
}

static void src_render(void *data, gs_effect_t *effect)
{
	struct alertsrc *s = data;
	if (!s->on)
		return;
	const float W = (float)canvas_w(), H = (float)canvas_h();
	const float pw = 820.f, ph = 190.f;
	/* con personaje, el panel baja y se aparta para dejarle sitio */
	const bool chr = s->chr[0] != NULL;
	const float cx = W / 2.f + (chr ? 120.f : 0.f), py = H * 0.10f + (chr ? 200.f : 0.f);
	if (!is_escaner(s)) {
		render_prefab(s, cx - pw / 2.f, py);
		render_character(s, cx - pw / 2.f, py + ph);
		return;
	}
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
	render_character(s, cx - pw / 2.f, py + ph);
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
	if (s->bg)
		cb(s->self, s->bg, param);
	for (int i = 0; i < 3; i++)
		if (s->chr[i])
			cb(s->self, s->chr[i], param);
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
