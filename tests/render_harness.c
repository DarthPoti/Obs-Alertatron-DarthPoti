/* Alertatron by DarthPoti - prueba de dibujo con libobs real (Linux, xvfb)
 * Carga text-freetype2 y Alertatron, lanza alertas de prueba, guarda
 * fotogramas en PPM y mide el tiempo de CPU por fotograma.
 * uso: render_harness carpeta_modulos_obs alertatron.so data_alertatron salida/ */
#include <obs.h>
#include <obs-module.h>
#include <util/platform.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>
#include <time.h>

static void log_handler(int lvl, const char *fmt, va_list args, void *p)
{
	char buf[4096];
	vsnprintf(buf, sizeof(buf), fmt, args);
	if (lvl <= LOG_WARNING || strstr(buf, "Alertatron"))
		printf("%s\n", buf);
}

static double cpu_ms(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
	return ts.tv_sec * 1e3 + ts.tv_nsec / 1e6;
}

static void save_ppm(gs_stagesurf_t *st, uint32_t w, uint32_t h, const char *path)
{
	uint8_t *data;
	uint32_t ls;
	if (!gs_stagesurface_map(st, &data, &ls))
		return;
	FILE *f = fopen(path, "wb");
	fprintf(f, "P6\n%u %u\n255\n", w, h);
	for (uint32_t y = 0; y < h; y++)
		for (uint32_t x = 0; x < w; x++) {
			uint8_t *px = data + y * ls + x * 4; /* RGBA sobre fondo de "juego" */
			float a = px[3] / 255.f;
			int gx = ((x / 40 + y / 40) & 1) ? 70 : 40; /* tablero para ver la transparencia */
			uint8_t out[3] = {(uint8_t)(px[0] + (1 - a) * gx), (uint8_t)(px[1] + (1 - a) * gx),
					  (uint8_t)(px[2] + (1 - a) * (gx + 10))};
			fwrite(out, 1, 3, f);
		}
	fclose(f);
	gs_stagesurface_unmap(st);
}

static obs_source_t *src;
static volatile float peak;
static void on_audio(void *p, size_t mix_idx, struct audio_data *d)
{
	(void)p; (void)mix_idx;
	const float *f = (const float *)d->data[0];
	for (uint32_t i = 0; f && i < d->frames; i++) {
		float v = f[i] < 0 ? -f[i] : f[i];
		if (v > peak)
			peak = v;
	}
}
static gs_texrender_t *tr;
static gs_stagesurf_t *st;

static double frame(float dt, const char *png)
{
	double t0 = cpu_ms();
	(void)dt; /* OBS hace el tick: la fuente esta en la salida 0 */
	obs_enter_graphics();
	gs_texrender_reset(tr);
	if (gs_texrender_begin(tr, 1920, 1080)) {
		struct vec4 clear;
		vec4_zero(&clear);
		gs_clear(GS_CLEAR_COLOR, &clear, 0.f, 0);
		gs_ortho(0.f, 1920.f, 0.f, 1080.f, -100.f, 100.f);
		obs_source_video_render(src);
		gs_texrender_end(tr);
	}
	if (png) {
		gs_stage_texture(st, gs_texrender_get_texture(tr));
	}
	obs_leave_graphics();
	double used = cpu_ms() - t0;
	if (png) {
		obs_enter_graphics();
		save_ppm(st, 1920, 1080, png);
		obs_leave_graphics();
	}
	return used;
}

int main(int argc, char **argv)
{
	if (argc < 5) {
		fprintf(stderr, "uso: %s modulos_obs alertatron.so data salida\n", argv[0]);
		return 2;
	}
	base_set_log_handler(log_handler, NULL);
	/* argv[5] opcional: carpeta de ajustes (alertatron/alertas.json) para probar plantillas */
	if (!obs_startup("es-ES", argc > 5 ? argv[5] : NULL, NULL))
		return 3;
	struct obs_video_info ovi = {0};
	ovi.graphics_module = "libobs-opengl";
	ovi.fps_num = 60;
	ovi.fps_den = 1;
	ovi.base_width = ovi.output_width = 1920;
	ovi.base_height = ovi.output_height = 1080;
	ovi.output_format = VIDEO_FORMAT_NV12;
	ovi.colorspace = VIDEO_CS_709;
	ovi.range = VIDEO_RANGE_PARTIAL;
	ovi.scale_type = OBS_SCALE_BICUBIC;
	ovi.gpu_conversion = true;
	if (obs_reset_video(&ovi) != OBS_VIDEO_SUCCESS) {
		printf("sin video\n");
		return 4;
	}
	struct obs_audio_info oai = {48000, SPEAKERS_STEREO};
	obs_reset_audio(&oai);
	char path[1024];
	obs_module_t *m = NULL;
	snprintf(path, sizeof(path), "%s/text-freetype2.so", argv[1]);
	if (obs_open_module(&m, path, "/usr/share/obs/obs-plugins/text-freetype2") == MODULE_SUCCESS)
		obs_init_module(m);
	const char *more[] = {"obs-ffmpeg", "image-source"};
	for (int i = 0; i < 2; i++) {
		char dp[512];
		snprintf(path, sizeof(path), "%s/%s.so", argv[1], more[i]);
		snprintf(dp, sizeof(dp), "/usr/share/obs/obs-plugins/%s", more[i]);
		if (obs_open_module(&m, path, dp) == MODULE_SUCCESS)
			obs_init_module(m);
	}
	if (obs_open_module(&m, argv[2], argv[3]) != MODULE_SUCCESS || !obs_init_module(m)) {
		printf("no carga alertatron\n");
		return 5;
	}
	obs_post_load_modules();
	src = obs_source_create("alertatron_alerts", "Alertatron · Alertas", NULL, NULL);
	printf("fuente: %s (%ux%u)\n", src ? obs_source_get_name(src) : "NULA", obs_source_get_width(src),
	       obs_source_get_height(src));
	obs_set_output_source(0, src);
	struct audio_convert_info aci = {48000, AUDIO_FORMAT_FLOAT_PLANAR, SPEAKERS_STEREO};
	obs_add_raw_audio_callback(0, &aci, on_audio, NULL);
	obs_enter_graphics();
	tr = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
	st = gs_stagesurface_create(1920, 1080, GS_RGBA);
	obs_leave_graphics();

	/* reposo: sin alerta no debe gastar */
	double idle = 0;
	for (int i = 0; i < 120; i++)
		idle += frame(1 / 60.f, NULL);
	printf("REPOSO: %.4f ms CPU por fotograma\n", idle / 120);

	obs_properties_t *props = obs_source_properties(src);
	obs_property_t *btn = obs_properties_get(props, "probar");
	obs_property_button_clicked(btn, src); /* seguidor */
	for (int i = 0; i < 90; i++)
		frame(1 / 60.f, NULL), os_sleep_ms(16);
	struct sonido_q { int n; } q = {0};
	(void)q;
	printf("AUDIO pico en la mezcla de OBS: %.3f\n", peak);
	/* fotogramas en momentos clave de la animacion (6 s) */
	float marks[] = {0.20f, 0.70f, 1.10f, 1.60f, 3.0f, 5.60f};
	double busy = 0;
	int n = 0, k = 0;
	uint64_t start = os_gettime_ns();
	while (k < 6) {
		float t = (os_gettime_ns() - start) / 1e9f;
		char png[1100] = "";
		bool snap = t >= marks[k];
		if (snap)
			snprintf(png, sizeof(png), "%s/f%d.ppm", argv[4], k++);
		double c = frame(1 / 60.f, snap ? png : NULL);
		if (!snap) {
			busy += c;
			n++;
		}
		os_sleep_ms(16);
	}
	printf("ALERTA: %.4f ms CPU por fotograma (%d fotogramas)\n", busy / n, n);
	obs_properties_destroy(props);
	obs_set_output_source(0, NULL);
	obs_source_release(src);
	obs_enter_graphics();
	gs_texrender_destroy(tr);
	gs_stagesurface_destroy(st);
	obs_leave_graphics();
	obs_shutdown();
	return 0;
}
