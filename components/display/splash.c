/*
 *  Muse Radio start-up splash: the pink radio drops onto a yellow screen, bounces, its knobs twist and sound waves
 *  pulse while "Muse Radio" types in. About 2.6 s, drawn in its own task so the start-up (audio, Wi-Fi) goes on.
 *  Status messages posted meanwhile are held and shown when it ends (displayer_status_hold).
 *
 *  Shapes use the coordinates of the drawing on the installer page (a 300x200 body) at half size, and are filled
 *  pixel by pixel (pixel centre inside the shape), so edges are hard like the rest of the screen.
 */

#include <math.h>
#include "sdkconfig.h"
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "esp_task.h"
#include "gds.h"
#include "gds_draw.h"
#include "gds_font.h"
#include "display.h"

#ifdef CONFIG_MUSE_RADIO

static const char *TAG = "splash";


// RGB565
#define C_YELLOW	0xFF09
#define C_BLACK		0x1082
#define C_PINK		0xFA74
#define C_PINK_HI	0xFD3A
#define C_WHITE		0xFFFF
#define C_GREEN		0x1D29
#define C_GREY		0x8C51
#define C_DARK		0x39C7

#define SPLASH_LEN	2.6f	// seconds
#define SPLASH_FPS	15
#define LAND		0.45f	// first touch-down
#define S			0.5f	// scale of the installer-page drawing

static int W, H;

/****************************************************************************************
 * Tiny rasterizer: fill every pixel whose centre is inside the shape
 */
static inline void put(int x, int y, int c) {
	if (x >= 0 && x < W && y >= 0 && y < H) GDS_DrawPixelFast(display, x, y, c);
}

static void rrect(float x, float y, float w, float h, float r, int c) {
	for (int py = floorf(y); py <= ceilf(y + h); py++) for (int px = floorf(x); px <= ceilf(x + w); px++) {
		float fx = px + .5f, fy = py + .5f;
		if (fx < x || fx > x + w || fy < y || fy > y + h) continue;
		float dx = fmaxf(fmaxf(x + r - fx, 0), fx - (x + w - r)), dy = fmaxf(fmaxf(y + r - fy, 0), fy - (y + h - r));
		if (dx * dx + dy * dy <= r * r) put(px, py, c);
	}
}

static void circle(float cx, float cy, float r, int c) {
	for (int py = floorf(cy - r); py <= ceilf(cy + r); py++) for (int px = floorf(cx - r); px <= ceilf(cx + r); px++) {
		float dx = px + .5f - cx, dy = py + .5f - cy;
		if (dx * dx + dy * dy <= r * r) put(px, py, c);
	}
}

static void line(float ax, float ay, float bx, float by, float w, int c) {
	float h = w / 2, vx = bx - ax, vy = by - ay, l2 = vx * vx + vy * vy;
	for (int py = floorf(fminf(ay, by) - h); py <= ceilf(fmaxf(ay, by) + h); py++)
		for (int px = floorf(fminf(ax, bx) - h); px <= ceilf(fmaxf(ax, bx) + h); px++) {
			float x = px + .5f, y = py + .5f;
			float t = l2 > 0 ? fmaxf(0, fminf(1, ((x - ax) * vx + (y - ay) * vy) / l2)) : 0;
			float dx = x - ax - t * vx, dy = y - ay - t * vy;
			if (dx * dx + dy * dy <= h * h) put(px, py, c);
		}
}

// ring section, angles in degrees (0 = right, counter-clockwise)
static void arc(float cx, float cy, float r, float w, float a0, float a1, int c) {
	float h = w / 2;
	for (int py = floorf(cy - r - h); py <= ceilf(cy + r + h); py++) for (int px = floorf(cx - r - h); px <= ceilf(cx + r + h); px++) {
		float x = px + .5f, y = py + .5f, d = hypotf(x - cx, y - cy);
		if (fabsf(d - r) > h) continue;
		float a = atan2f(cy - y, x - cx) * 180 / M_PI;
		if (a < 0) a += 360;
		if (a >= a0 && a <= a1) put(px, py, c);
	}
}

/****************************************************************************************
 * The scene
 */
static float lift(float t) {	// pixels above the resting place
	static const float hops[][2] = { { 16, .30f }, { 8, .22f }, { 3, .14f } };	// height, duration: each one smaller
	if (t < LAND) { float f = t / LAND; return 152 * (1 - f * f); }			// falls with gravity
	t -= LAND;
	for (int i = 0; i < 3; i++) {
		if (t < hops[i][1]) { float f = t / hops[i][1]; return 4 * hops[i][0] * f * (1 - f); }
		t -= hops[i][1];
	}
	return 0;
}

static void radio(float ox, float oy, float t, float knob1, float knob2) {
#define X(v) (ox + (v) * S)
#define Y(v) (oy + (v) * S)
#define R(v) ((v) * S)
	// feet
	line(X(60), Y(220), X(60), Y(236), R(8), C_BLACK);
	line(X(260), Y(220), X(260), Y(236), R(8), C_BLACK);
	// body: black outline, pink fill, light inner line
	rrect(X(10) - 1, Y(20) - 1, R(300) + 2, R(200) + 2, R(26) + 1, C_BLACK);
	rrect(X(10) + 2, Y(20) + 2, R(300) - 4, R(200) - 4, R(26) - 2, C_PINK);
	rrect(X(22), Y(32), R(276), R(176), R(18), C_PINK_HI);
	rrect(X(22) + 2, Y(32) + 2, R(276) - 4, R(176) - 4, R(18) - 2, C_PINK);
	// little screen with a bouncing VU meter
	rrect(X(34), Y(46), R(170), R(124), R(10), C_BLACK);
	for (int i = 0; i < 7; i++) {
		float lvl = t < 0 ? 0 : .25f + .75f * fabsf(sinf(t * 7 + i * 1.7f) * cosf(t * 3.1f + i));
		float bh = fmaxf(2, roundf(R(90) * lvl));
		rrect(X(48) + i * R(22), Y(160) - bh, R(14), bh, 0, C_GREEN);
	}
	// knobs, with an indicator that turns
	const float knobs[][3] = { { 82, C_WHITE, knob1 }, { 150, C_YELLOW, knob2 } };
	for (int i = 0; i < 2; i++) {
		float cy = knobs[i][0], a = (knobs[i][2] - 90) * M_PI / 180;
		circle(X(256), Y(cy), R(30) + 1.5f, C_BLACK);
		circle(X(256), Y(cy), R(30) - 1.5f, (int) knobs[i][1]);
		line(X(256) + cosf(a) * R(10), Y(cy) + sinf(a) * R(10), X(256) + cosf(a) * R(22), Y(cy) + sinf(a) * R(22), 3, C_BLACK);
	}
	// buttons 1 2 3 and ✓
	const int buttons[] = { 56, 98, 140, 182 };
	for (int i = 0; i < 4; i++) {
		circle(X(buttons[i]), Y(194), R(13) + 1, C_BLACK);
		circle(X(buttons[i]), Y(194), R(13) - 1, i == 3 ? C_GREEN : C_WHITE);
	}
#undef X
#undef Y
#undef R
}

static void frame(float t) {
	GDS_Clear(display, C_YELLOW);

	// radio drops in, lands at LAND, then three smaller and smaller hops
	float ox = (W - 320 * S) / 2, oy = 22 - roundf(lift(t));
	float k = t > LAND && t < LAND + .8f ? sinf((t - LAND) * M_PI / .8f) : 0;
	radio(ox, oy, t > LAND ? t - LAND : -1, k * 60, -k * 45);

	// sound waves from the top right corner
	if (t > LAND + .1f) {
		float p = fmodf((t - LAND - .1f) * 1.6f, 1);
		for (int i = 0; i < 3; i++) {
			float r = 7 + i * 7 + p * 7;
			if (r < 29) arc(ox + 300 * S, oy + 22 * S, r, 3, 15, 75, r > 23 ? C_GREY : C_BLACK);
		}
	}

	// "Muse Radio" starts typing when the radio lands, while it is still bouncing (bold: drawn twice, 1 px apart)
	if (t > LAND) {
		static const char title[] = "Muse Radio";
		char part[sizeof(title)];
		int n = (t - LAND) / .8f * (sizeof(title) - 1) + 1;
		if (n > sizeof(title) - 1) n = sizeof(title) - 1;
		memcpy(part, title, n); part[n] = '\0';
		GDS_SetFont(display, &Font_droid_sans_fallback_24x28);
		int x = (W - GDS_FontMeasureString(display, title) - 1) / 2;
		GDS_FontDrawString(display, x, 152, part, C_BLACK);
		GDS_FontDrawString(display, x + 1, 152, part, C_BLACK);
	}

	// "Squeezelite · v0.1.1"
	if (t > 1.5f) {
		GDS_SetFont(display, &Font_droid_sans_fallback_11x13);
		const char *left = "Squeezelite", *right = "v" MUSE_RADIO_VERSION;
		int wl = GDS_FontMeasureString(display, left), wr = GDS_FontMeasureString(display, right), gap = 12;
		int x = (W - wl - gap - wr) / 2, y = 190;
		GDS_FontDrawString(display, x, y, left, C_DARK);
		circle(x + wl + gap / 2.f, y + GDS_FontGetHeight(display) / 2.f, 1.5f, C_DARK);
		GDS_FontDrawString(display, x + wl + gap, y, right, C_DARK);
	}

	// loading dots: start-up goes on
	if (t > 1.8f) {
		int d = (int) ((t - 1.8f) * 6) % 4;
		for (int i = 0; i < 3; i++) circle(W / 2.f - 10 + i * 10, 218, 2.5f, i < d ? C_BLACK : C_GREY);
	}

	GDS_Update(display);
}

static void splash_task(void *args) {
	int64_t start = esp_timer_get_time();
	TickType_t wake = xTaskGetTickCount();
	float t = 0;

	while (t < SPLASH_LEN && !displayer_status_is_released()) {
		frame(t);
		vTaskDelayUntil(&wake, pdMS_TO_TICKS(1000 / SPLASH_FPS));
		// time comes from the clock: a slow frame skips ahead instead of slowing the animation
		t = (esp_timer_get_time() - start) / 1e6f;
	}

	ESP_LOGI(TAG, "done in %d ms", (int) ((esp_timer_get_time() - start) / 1000));
	displayer_status_hold(false);
	vTaskDelete(NULL);
}

void displayer_splash(void) {
	if (!display || GDS_GetDepth(display) != 16) return;
	W = GDS_GetWidth(display);
	H = GDS_GetHeight(display);
	if (W < 300 || H < 220) return;

	displayer_status_hold(true);
	if (xTaskCreate(splash_task, "splash", 4096, NULL, ESP_TASK_PRIO_MIN + 2, NULL) != pdPASS) displayer_status_hold(false);
}

#else

void displayer_splash(void) { }

#endif
