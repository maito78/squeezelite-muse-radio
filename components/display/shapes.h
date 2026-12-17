/*
 *  Filled shapes for color screens: every pixel whose centre is inside the shape is set, so edges are hard.
 *  Used by the Muse Radio splash and status screens. Coordinates are floats so shapes can be scaled.
 */
#pragma once

void shape_rrect(float x, float y, float w, float h, float r, int color);	// rounded rectangle (r = 0: plain)
void shape_circle(float cx, float cy, float r, int color);
void shape_line(float ax, float ay, float bx, float by, float width, int color);
void shape_arc(float cx, float cy, float r, float width, float a0, float a1, int color);	// degrees, 0 = right, counter-clockwise
