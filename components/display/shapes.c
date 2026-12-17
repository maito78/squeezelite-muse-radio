#include <math.h>
#include "gds.h"
#include "gds_draw.h"
#include "display.h"
#include "shapes.h"

static inline void put(int x, int y, int c) {
	if (x >= 0 && x < GDS_GetWidth(display) && y >= 0 && y < GDS_GetHeight(display)) GDS_DrawPixelFast(display, x, y, c);
}

void shape_rrect(float x, float y, float w, float h, float r, int c) {
	for (int py = floorf(y); py <= ceilf(y + h); py++) for (int px = floorf(x); px <= ceilf(x + w); px++) {
		float fx = px + .5f, fy = py + .5f;
		if (fx < x || fx > x + w || fy < y || fy > y + h) continue;
		float dx = fmaxf(fmaxf(x + r - fx, 0), fx - (x + w - r)), dy = fmaxf(fmaxf(y + r - fy, 0), fy - (y + h - r));
		if (dx * dx + dy * dy <= r * r) put(px, py, c);
	}
}

void shape_circle(float cx, float cy, float r, int c) {
	for (int py = floorf(cy - r); py <= ceilf(cy + r); py++) for (int px = floorf(cx - r); px <= ceilf(cx + r); px++) {
		float dx = px + .5f - cx, dy = py + .5f - cy;
		if (dx * dx + dy * dy <= r * r) put(px, py, c);
	}
}

void shape_line(float ax, float ay, float bx, float by, float w, int c) {
	float h = w / 2, vx = bx - ax, vy = by - ay, l2 = vx * vx + vy * vy;
	for (int py = floorf(fminf(ay, by) - h); py <= ceilf(fmaxf(ay, by) + h); py++)
		for (int px = floorf(fminf(ax, bx) - h); px <= ceilf(fmaxf(ax, bx) + h); px++) {
			float x = px + .5f, y = py + .5f;
			float t = l2 > 0 ? fmaxf(0, fminf(1, ((x - ax) * vx + (y - ay) * vy) / l2)) : 0;
			float dx = x - ax - t * vx, dy = y - ay - t * vy;
			if (dx * dx + dy * dy <= h * h) put(px, py, c);
		}
}

void shape_arc(float cx, float cy, float r, float w, float a0, float a1, int c) {
	float h = w / 2;
	for (int py = floorf(cy - r - h); py <= ceilf(cy + r + h); py++) for (int px = floorf(cx - r - h); px <= ceilf(cx + r + h); px++) {
		float x = px + .5f, y = py + .5f, d = hypotf(x - cx, y - cy);
		if (fabsf(d - r) > h) continue;
		float a = atan2f(cy - y, x - cx) * 180 / M_PI;
		if (a < 0) a += 360;
		if (a >= a0 && a <= a1) put(px, py, c);
	}
}
