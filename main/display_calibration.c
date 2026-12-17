/*
 * Screen calibration menu: find the panel area that the case frame leaves visible.
 *
 * Runs at boot, before network and audio, when display_calibration_pending(): the display
 * then uses the whole 320x240 panel. The lower knob (rotary_config) moves one edge at a time:
 * turn = move the line, click = next edge, hold = cancel. A test screen shows the result,
 * click saves it into display_config and restarts.
 */
#include <string.h>
#include <stdlib.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "esp_log.h"
#include "esp_system.h"
#include "platform_config.h"
#include "display.h"
#include "gds.h"
#include "gds_draw.h"
#include "gds_font.h"
#include "buttons.h"

static const char *TAG = "calibration";

#define WHITE   GDS_COLOR_WHITE
#define GREY    0x8410
#define YELLOW  0xFFE0
#define CYAN    0x07FF
#define RED     0xF800
#define GREEN   0x07E0
#define BLUE    0x001F

enum { EV_LEFT, EV_RIGHT, EV_CLICK, EV_HOLD };
static QueueHandle_t queue;

static void knob_handler(void *id, rotary_event_e event, bool long_press) {
	int ev = -1;
	if (event == ROTARY_LEFT) ev = EV_LEFT;
	else if (event == ROTARY_RIGHT) ev = EV_RIGHT;
	else if (event == ROTARY_PRESSED) ev = long_press ? EV_HOLD : EV_CLICK;
	if (ev >= 0) xQueueSend(queue, &ev, 0);
}

static void text(int x, int y, const struct GDS_FontDef *font, int color, const char *s) {
	GDS_SetFont(display, font);
	GDS_FontDrawString(display, x, y, s, color);
}

static void centered(int y, const struct GDS_FontDef *font, int color, const char *s) {
	GDS_SetFont(display, font);
	int w = GDS_FontMeasureString(display, s);
	GDS_FontDrawString(display, (GDS_GetWidth(display) - w) / 2, y, s, color);
}

/* GDS_DrawBox/HLine skip the last pixel and draw nothing when 1 pixel wide: draw ourselves,
   l..r and t..b inclusive */
static void fill(int l, int t, int r, int b, int color) {
	for (int y = t; y <= b; y++) for (int x = l; x <= r; x++) GDS_DrawPixel(display, x, y, color);
}

#define fill_box(l, t, r, b, color, filled) fill(l, t, r, b, color)

static void rect(int l, int t, int r, int b, int color) {
	fill(l, t, r, t, color);
	fill(l, b, r, b, color);
	fill(l, t, l, b, color);
	fill(r, t, r, b, color);
}

/* one edge: edge[0..3] = top, bottom, left, right (rows / columns of the panel) */
static void draw_edge(int *edge, int step) {
	static const char *names[] = { "TOP edge", "BOTTOM edge", "LEFT edge", "RIGHT edge" };
	char info[48];
	int w = GDS_GetWidth(display), h = GDS_GetHeight(display);

	GDS_Clear(display, GDS_COLOR_BLACK);
	// edges already set in grey; outside of the moving edge in red, the edge itself in white
	rect(edge[2], edge[0], edge[3], edge[1], GREY);
	switch (step) {
	case 0: fill(0, 0, w - 1, edge[0] - 1, RED); fill(0, edge[0], w - 1, edge[0], WHITE); break;
	case 1: fill(0, edge[1] + 1, w - 1, h - 1, RED); fill(0, edge[1], w - 1, edge[1], WHITE); break;
	case 2: fill(0, 0, edge[2] - 1, h - 1, RED); fill(edge[2], 0, edge[2], h - 1, WHITE); break;
	case 3: fill(edge[3] + 1, 0, w - 1, h - 1, RED); fill(edge[3], 0, edge[3], h - 1, WHITE); break;
	}

	centered(64, &Font_droid_sans_fallback_24x28, YELLOW, names[step]);
	centered(100, &Font_droid_sans_fallback_15x17, WHITE, "Turn the lower knob until");
	centered(120, &Font_droid_sans_fallback_15x17, WHITE, "no RED is left, but the");
	centered(140, &Font_droid_sans_fallback_15x17, WHITE, "WHITE line is still visible.");
	snprintf(info, sizeof(info), "%s %d", step < 2 ? "row" : "column", edge[step]);
	centered(166, &Font_droid_sans_fallback_15x17, CYAN, info);
	centered(190, &Font_droid_sans_fallback_11x13, GREY, "click = next      hold = cancel");
	GDS_Update(display);
}

static bool cswap;

/* LMS sends 8-pixel-high byte columns and the ST77xx driver compares 2 pixels at a time:
   height must be a multiple of 8 and width even. Shrink (never grow) and center the area. */
static void align(const int *edge, int *area) {
	int w = edge[3] - edge[2] + 1, h = edge[1] - edge[0] + 1;
	int aw = w & ~1, ah = h & ~7;
	area[2] = edge[2] + (w - aw) / 2;
	area[3] = area[2] + aw - 1;
	area[0] = edge[0] + (h - ah) / 2;
	area[1] = area[0] + ah - 1;
}

/* red/blue order of the panel: MADCTL BGR bit, "cswap" in display_config */
static void apply_layout(const char *config) {
	struct GDS_Layout layout = {
		.HFlip = strcasestr(config, "HFlip"), .VFlip = strcasestr(config, "VFlip"),
		.Rotate = strcasestr(config, "rotate"), .Invert = strcasestr(config, "invert"),
		.ColorSwap = cswap,
	};
	GDS_SetLayout(display, &layout);
}

/* test screen of the chosen area, as it will be saved */
static void draw_test(int *edge) {
	int area[4];
	align(edge, area);
	int t = area[0], b = area[1], l = area[2], r = area[3];
	int cx = (l + r) / 2, cy = (t + b) / 2;
	char info[48];

	GDS_Clear(display, GDS_COLOR_BLACK);
	rect(l, t, r, b, WHITE);
	rect(l + 4, t + 4, r - 4, b - 4, GREY);
	// corner blocks and center cross
	fill_box(l + 1, t + 1, l + 8, t + 8, CYAN, true);
	fill_box(r - 8, t + 1, r - 1, t + 8, CYAN, true);
	fill_box(l + 1, b - 8, l + 8, b - 1, CYAN, true);
	fill_box(r - 8, b - 8, r - 1, b - 1, CYAN, true);
	fill_box(cx - 10, cy, cx + 10, cy, WHITE, true);
	fill_box(cx, cy - 10, cx, cy + 10, WHITE, true);
	// color bars, to check the panel's color order
	int bw = (r - l - 40) / 3, by = t + 18;
	fill_box(l + 20, by, l + 20 + bw - 4, by + 24, RED, true);
	fill_box(l + 20 + bw, by, l + 20 + 2 * bw - 4, by + 24, GREEN, true);
	fill_box(l + 20 + 2 * bw, by, l + 20 + 3 * bw - 4, by + 24, BLUE, true);
	text(l + 20, by + 28, &Font_droid_sans_fallback_11x13, WHITE, "red");
	text(l + 20 + bw, by + 28, &Font_droid_sans_fallback_11x13, WHITE, "green");
	text(l + 20 + 2 * bw, by + 28, &Font_droid_sans_fallback_11x13, WHITE, "blue");

	text(l + 20, by + 44, &Font_droid_sans_fallback_11x13, YELLOW, "Colors wrong? Turn the knob.");

	snprintf(info, sizeof(info), "visible area %d x %d", r - l + 1, b - t + 1);
	centered(cy + 22, &Font_droid_sans_fallback_15x17, CYAN, info);
	centered(cy + 44, &Font_droid_sans_fallback_15x17, WHITE, "All 4 white edges visible?");
	centered(b - 26, &Font_droid_sans_fallback_11x13, GREY, "click = save      hold = cancel");
	GDS_Update(display);
}

static void finish(const char *config) {
	config_set_value(NVS_TYPE_STR, "display_config", config);
	config_set_value(NVS_TYPE_STR, "display_calib", "");
	wait_for_commit();
	ESP_LOGI(TAG, "display_config = %s, restarting", config);
	esp_restart();
}

void display_calibration_run(void) {
	char *saved = config_alloc_get_default(NVS_TYPE_STR, "display_calib", "", 0);
	char *rotary = config_alloc_get_default(NVS_TYPE_STR, "rotary_config", "", 0);
	int A = -1, B = -1, SW = -1;
	int w = 320, h = 240, x = 0, y = 0;

	if (rotary) {
		PARSE_PARAM(rotary, "A", '=', A);
		PARSE_PARAM(rotary, "B", '=', B);
		PARSE_PARAM(rotary, "SW", '=', SW);
	}
	// start from the previous visible area
	PARSE_PARAM(saved, "width", '=', w);
	PARSE_PARAM(saved, "height", '=', h);
	char *driver = strcasestr(saved, "driver=");
	if (driver) {
		char *p;
		if ((p = strstr(driver, ":x=")) != NULL) x = atoi(p + 3);
		if ((p = strstr(driver, ":y=")) != NULL) y = atoi(p + 3);
	}

	if (!display || A < 0 || B < 0 || SW < 0) {
		ESP_LOGE(TAG, "no display or no knob with a switch (rotary_config), restoring");
		finish(saved);
	}

	cswap = strcasestr(saved, "cswap") != NULL;
	queue = xQueueCreate(16, sizeof(int));
	create_rotary(NULL, A, B, SW, 800, knob_handler);
	ESP_LOGI(TAG, "starting with %dx%d at row %d column %d", w, h, x, y);

	int edge[4] = { x, x + h - 1, y, y + w - 1 };
	int max[4] = { 239, 239, 319, 319 };

	for (int step = 0; step <= 4; ) {
		if (step < 4) draw_edge(edge, step);
		else draw_test(edge);

		int ev;
		xQueueReceive(queue, &ev, portMAX_DELAY);
		if (ev == EV_HOLD) {
			GDS_Clear(display, GDS_COLOR_BLACK);
			centered(110, &Font_droid_sans_fallback_15x17, WHITE, "Cancelled");
			GDS_Update(display);
			finish(saved);
		} else if (ev == EV_CLICK) {
			if (step++ == 4) {
				int area[4];
				align(edge, area);
				char *config = display_config_with_area(saved, area[3] - area[2] + 1, area[1] - area[0] + 1, area[0], area[2]);
				// set or remove the color swap flag
				char *p = strcasestr(config, ",cswap");
				if (p) memmove(p, p + 6, strlen(p + 6) + 1);
				if (cswap) {
					config = realloc(config, strlen(config) + 8);
					strcat(config, ",cswap");
				}
				GDS_Clear(display, GDS_COLOR_BLACK);
				centered(110, &Font_droid_sans_fallback_15x17, GREEN, "Saved, restarting");
				GDS_Update(display);
				finish(config);
			}
		} else if (step == 4) {
			// turning on the test screen swaps red and blue
			cswap = !cswap;
			apply_layout(saved);
		} else if (step < 4) {
			int v = edge[step] + (ev == EV_RIGHT ? 1 : -1);
			// keep at least 64 pixels between opposite edges
			int lo = step == 1 ? edge[0] + 64 : step == 3 ? edge[2] + 64 : 0;
			int hi = step == 0 ? edge[1] - 64 : step == 2 ? edge[3] - 64 : max[step];
			if (v >= lo && v <= hi) edge[step] = v;
		}
	}
}
