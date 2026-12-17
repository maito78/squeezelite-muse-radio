/* 
 *  (c) Philippe G. 2019, philippe_44@outlook.com
 *
 *  This software is released under the MIT License.
 *  https://opensource.org/licenses/MIT
 *
 */

#pragma once

#include "gds.h"


/* 
 The displayer is not thread-safe and the caller must ensure use its own 
 mutexes if it wants something better. Especially, text() line() and draw()
 are not protected against each other.
 In text mode (text/line) when using DISPLAY_SUSPEND, the displayer will 
 refreshed line 2 one last time before suspending itself. As a result if it
 is in a long sleep (scrolling pause), the refresh will happen after wakeup. 
 So it can conflict with other display direct writes that have been made during
 sleep. Note that if DISPLAY_SHUTDOWN has been called meanwhile, it (almost) 
 never happens
 The display_bus() shall be subscribed by other displayers so that at least
 when this one (the main) wants to take control over display, it can signal
 that to others
*/ 
extern struct GDS_Device *display;
  
enum displayer_cmd_e 	{ DISPLAYER_SHUTDOWN, DISPLAYER_ACTIVATE, DISPLAYER_SUSPEND, DISPLAYER_TIMER_PAUSE, DISPLAYER_TIMER_RUN };
enum displayer_time_e 	{ DISPLAYER_ELAPSED, DISPLAYER_REMAINING };

enum display_bus_cmd_e { DISPLAY_BUS_TAKE, DISPLAY_BUS_GIVE };
bool (*display_bus)(void *from, enum display_bus_cmd_e cmd);
const char *display_conf_get_driver_name(const char * driver);
bool display_is_valid_driver(const char * driver);

void displayer_scroll(char *string, int speed, int pause);
void displayer_control(enum displayer_cmd_e cmd, ...);
void displayer_metadata(char *artist, char *album, char *title);
void displayer_artwork(uint8_t *data);
void displayer_timer(enum displayer_time_e mode, int elapsed, int duration);
bool displayer_can_artwork(void);
char * display_get_supported_drivers(void);

/* Status screen shown until a music server (LMS) or a sink (AirPlay/Spotify) takes the
   display: a header naming the firmware, a colored heading and a few lines of text.
   <body> may hold '\n' and is word-wrapped. Ignored on displays smaller than 128x64. */
enum displayer_status_e { DISPLAYER_STATUS_INFO, DISPLAYER_STATUS_OK, DISPLAYER_STATUS_WAIT, DISPLAYER_STATUS_ERROR };
void displayer_status(enum displayer_status_e level, const char *heading, const char *body, ...);
void displayer_status_release(void);
void displayer_status_title(const char *title);	// NULL restores the default
void displayer_status_hold(bool hold);			// true: keep the latest message for later; false: show it now
bool displayer_status_is_released(void);

/* Muse Radio start-up animation (color screens of at least 300x220), in its own task:
   status messages posted while it runs are shown when it ends. */
#define MUSE_RADIO_VERSION "0.1.1"
void displayer_splash(void);

/* Screen calibration: the radio restarts with the whole panel as framebuffer, the user moves
   each edge with the knob, then the visible area is saved in display_config.
   NVS "display_calib" holds the config to restore while a calibration is pending. */
char *display_config_with_area(const char *config, int width, int height, int x, int y);
bool display_calibration_pending(void);
void display_calibration_request(void);		// saves state and restarts
