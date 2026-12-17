/*
 * Browser drawn by the radio itself: lists fetched from LMS (JSON-RPC), shown in color,
 * navigated with the knob. While open, LMS's own screen drawing is paused.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef enum { BROWSER_FAVORITES, BROWSER_UP, BROWSER_DOWN, BROWSER_SELECT, BROWSER_PLAY, BROWSER_BACK, BROWSER_CLOSE } browser_event_e;

// returns true when the browser consumed the event (always for BROWSER_FAVORITES)
bool browser_event(browser_event_e event, bool pressed);
bool browser_active(void);

// provided by controls.c: current LMS server and player id; false when no server yet
bool lms_server_info(uint32_t *ip, uint16_t *hport, uint8_t mac[6]);

// provided by displayer.c: stop LMS drawing (true) or give the screen back and redraw LMS's last frame
void displayer_lms_pause(bool pause);
