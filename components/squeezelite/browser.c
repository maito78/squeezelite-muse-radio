/*
 * Browser drawn by the radio itself (Muse Radio, step 1: Favorites).
 *
 * LMS only offers one item per screen to "classic" players. Here the radio asks LMS for the
 * list (JSON-RPC "favorites items") and draws it as a scrolling color list:
 *   lower knob turn = move, click = open folder / play, hold = play, back key = up a level.
 * LMS's own drawing is paused while the list is shown and comes back when it closes.
 */
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_log.h"
#include "esp_task.h"
#include "esp_http_client.h"
#include "lwip/inet.h"
#include "cJSON.h"
#include "display.h"
#include "gds.h"
#include "gds_draw.h"
#include "gds_font.h"
#include "browser.h"

static const char *TAG = "browser";

#define IDLE_CLOSE_MS	30000
#define MAX_ITEMS		200
#define MAX_DEPTH		8
#define MAX_RESPONSE	(256 * 1024)

#define BLACK		0x0000
#define WHITE		0xFFFF
#define GREY		0x8410
#define DARK		0x2945
#define ACCENT		0xFD20		// orange selection bar
#define GREEN		0x07E0
#define RED			0xF800

#define TITLE_H		26
#define ROW_H		22

typedef struct {
	char *id, *name;
	bool audio, folder;
} item_t;

typedef struct {
	char *title, *item_id;
	item_t *items;
	int count, total, sel, top;
} level_t;

static struct {
	QueueHandle_t queue;
	volatile bool active;
	level_t stack[MAX_DEPTH];
	int depth;
	char player[18];
	char url[48];
} browser;

/****************************************************************************************
 * Text helpers: LMS sends UTF-8, the fonts are Latin-1
 */
static char *to_latin1(const char *s) {
	char *out = malloc(strlen(s) + 1), *p = out;
	const unsigned char *u = (const unsigned char *) s;
	while (*u) {
		if (*u < 0x80) *p++ = *u++;
		else if ((*u & 0xE0) == 0xC0 && (u[1] & 0xC0) == 0x80) {
			int c = ((u[0] & 0x1F) << 6) | (u[1] & 0x3F);
			*p++ = c < 0x100 ? c : '?';
			u += 2;
		} else {
			// longer sequences (symbols, emoji): one '?' for the whole character
			*p++ = '?';
			u++;
			while ((*u & 0xC0) == 0x80) u++;
		}
	}
	*p = '\0';
	return out;
}

static void fill(int l, int t, int r, int b, int color) {
	for (int y = t; y <= b; y++) for (int x = l; x <= r; x++) GDS_DrawPixel(display, x, y, color);
}

// draw text cut to max_w pixels, with "..." when it does not fit
static void text_fit(int x, int y, const struct GDS_FontDef *font, int color, const char *s, int max_w) {
	char buf[128];
	GDS_SetFont(display, font);
	strncpy(buf, s, sizeof(buf) - 1);
	buf[sizeof(buf) - 1] = '\0';
	if (GDS_FontMeasureString(display, buf) > max_w) {
		int dots = GDS_FontMeasureString(display, "...");
		int len = strlen(buf);
		while (len > 0 && GDS_FontMeasureString(display, buf) + dots > max_w) buf[--len] = '\0';
		strcat(buf, "...");
	}
	GDS_FontDrawString(display, x, y, buf, color);
}

static void centered(int y, const struct GDS_FontDef *font, int color, const char *s) {
	GDS_SetFont(display, font);
	int w = GDS_FontMeasureString(display, s);
	GDS_FontDrawString(display, (GDS_GetWidth(display) - w) / 2, y, s, color);
}

/****************************************************************************************
 * Drawing
 */
static int visible_rows(void) {
	return (GDS_GetHeight(display) - TITLE_H - 2) / ROW_H;
}

static void draw_title(const char *title, const char *right) {
	int w = GDS_GetWidth(display);
	fill(0, 0, w - 1, TITLE_H - 1, DARK);
	int rw = 0;
	if (right) {
		GDS_SetFont(display, &Font_droid_sans_fallback_11x13);
		rw = GDS_FontMeasureString(display, right);
		GDS_FontDrawString(display, w - rw - 6, 7, right, GREY);
	}
	text_fit(6, 4, &Font_droid_sans_fallback_15x17, WHITE, title, w - rw - 18);
}

static void draw_message(const char *title, int color, const char *line1, const char *line2) {
	int h = GDS_GetHeight(display);
	GDS_Clear(display, BLACK);
	draw_title(title, NULL);
	centered(h / 2 - 14, &Font_droid_sans_fallback_15x17, color, line1);
	if (line2) centered(h / 2 + 10, &Font_droid_sans_fallback_11x13, GREY, line2);
	GDS_Update(display);
}

static void draw_list(void) {
	level_t *level = browser.stack + browser.depth - 1;
	int w = GDS_GetWidth(display), h = GDS_GetHeight(display), rows = visible_rows();
	char pos[16];

	if (!level->count) {
		draw_message(level->title, WHITE, "This list is empty", browser.depth == 1 ? "Hold button 3 during a song to add it" : NULL);
		return;
	}

	// keep the selection in view
	if (level->sel < level->top) level->top = level->sel;
	if (level->sel >= level->top + rows) level->top = level->sel - rows + 1;

	GDS_Clear(display, BLACK);
	snprintf(pos, sizeof(pos), "%d/%d", level->sel + 1, level->count);
	draw_title(level->title, pos);

	bool scroll = level->count > rows;
	int right = w - 1 - (scroll ? 6 : 0);

	for (int r = 0; r < rows && level->top + r < level->count; r++) {
		item_t *item = level->items + level->top + r;
		int y = TITLE_H + 2 + r * ROW_H;
		bool sel = level->top + r == level->sel;
		if (sel) fill(0, y, right, y + ROW_H - 1, ACCENT);
		text_fit(8, y + 3, &Font_droid_sans_fallback_15x17, sel ? BLACK : WHITE, item->name, right - 8 - (item->folder ? 20 : 4));
		if (item->folder) {
			GDS_SetFont(display, &Font_droid_sans_fallback_15x17);
			GDS_FontDrawString(display, right - 14, y + 3, ">", sel ? BLACK : GREY);
		}
	}

	if (scroll) {
		int track = h - TITLE_H - 4;
		int thumb = track * rows / level->count;
		if (thumb < 8) thumb = 8;
		int y = TITLE_H + 2 + (track - thumb) * level->top / (level->count - rows);
		fill(w - 4, TITLE_H + 2, w - 2, h - 3, DARK);
		fill(w - 4, y, w - 2, y + thumb, GREY);
	}

	GDS_Update(display);
}

/****************************************************************************************
 * LMS JSON-RPC: params is the command array, e.g. ["favorites","items",0,200]
 */
static cJSON *lms_request(cJSON *command) {
	cJSON *body = cJSON_CreateObject(), *params = cJSON_CreateArray(), *result = NULL;
	cJSON_AddNumberToObject(body, "id", 1);
	cJSON_AddStringToObject(body, "method", "slim.request");
	cJSON_AddItemToArray(params, cJSON_CreateString(browser.player));
	cJSON_AddItemToArray(params, command);
	cJSON_AddItemToObject(body, "params", params);
	char *post = cJSON_PrintUnformatted(body);
	cJSON_Delete(body);

	esp_http_client_config_t config = { .url = browser.url, .method = HTTP_METHOD_POST, .timeout_ms = 8000 };
	esp_http_client_handle_t client = esp_http_client_init(&config);
	char *data = NULL;
	int len = 0;

	esp_http_client_set_header(client, "Content-Type", "application/json");
	if (esp_http_client_open(client, strlen(post)) == ESP_OK && esp_http_client_write(client, post, strlen(post)) >= 0) {
		esp_http_client_fetch_headers(client);
		int size = 4096, n;
		data = malloc(size);
		while (data && (n = esp_http_client_read(client, data + len, size - len - 1)) > 0) {
			len += n;
			if (size - len < 1024 && size < MAX_RESPONSE) data = realloc(data, size *= 2);
			else if (size - len <= 1) break;
		}
		if (esp_http_client_get_status_code(client) != 200) len = 0;
	}
	esp_http_client_close(client);
	esp_http_client_cleanup(client);
	free(post);

	if (data && len) {
		data[len] = '\0';
		cJSON *root = cJSON_Parse(data);
		if (root) {
			result = cJSON_DetachItemFromObject(root, "result");
			cJSON_Delete(root);
		}
	}
	free(data);
	if (!result) ESP_LOGW(TAG, "LMS request failed (%d bytes)", len);
	return result;
}

static bool lms_connect(void) {
	uint32_t ip;
	uint16_t hport;
	uint8_t mac[6];
	if (!lms_server_info(&ip, &hport, mac) || !ip) return false;
	struct in_addr addr = { .s_addr = ip };
	snprintf(browser.url, sizeof(browser.url), "http://%s:%hu/jsonrpc.js", inet_ntoa(addr), hport);
	snprintf(browser.player, sizeof(browser.player), "%02x:%02x:%02x:%02x:%02x:%02x", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
	return true;
}

/****************************************************************************************
 * Levels
 */
static void free_level(level_t *level) {
	for (int i = 0; i < level->count; i++) {
		free(level->items[i].id);
		free(level->items[i].name);
	}
	free(level->items);
	free(level->title);
	free(level->item_id);
	memset(level, 0, sizeof(level_t));
}

static bool push_level(const char *item_id, const char *title) {
	if (browser.depth == MAX_DEPTH) return false;

	draw_message(title, GREY, "Loading...", NULL);

	cJSON *command = cJSON_CreateArray();
	cJSON_AddItemToArray(command, cJSON_CreateString("favorites"));
	cJSON_AddItemToArray(command, cJSON_CreateString("items"));
	cJSON_AddItemToArray(command, cJSON_CreateNumber(0));
	cJSON_AddItemToArray(command, cJSON_CreateNumber(MAX_ITEMS));
	if (item_id) {
		char tag[80];
		snprintf(tag, sizeof(tag), "item_id:%s", item_id);
		cJSON_AddItemToArray(command, cJSON_CreateString(tag));
	}

	cJSON *result = lms_request(command);
	if (!result) {
		draw_message(title, RED, "Cannot reach the music server", "Is LMS running?");
		vTaskDelay(pdMS_TO_TICKS(2500));
		return false;
	}

	level_t *level = browser.stack + browser.depth;
	cJSON *loop = cJSON_GetObjectItem(result, "loop_loop"), *entry;
	cJSON *total = cJSON_GetObjectItem(result, "count");
	int n = cJSON_GetArraySize(loop);

	level->title = to_latin1(title);
	level->item_id = item_id ? strdup(item_id) : NULL;
	level->total = cJSON_IsNumber(total) ? total->valueint : n;
	level->items = calloc(n ? n : 1, sizeof(item_t));

	cJSON_ArrayForEach(entry, loop) {
		cJSON *id = cJSON_GetObjectItem(entry, "id"), *name = cJSON_GetObjectItem(entry, "name");
		cJSON *audio = cJSON_GetObjectItem(entry, "isaudio"), *items = cJSON_GetObjectItem(entry, "hasitems");
		if (!cJSON_IsString(id) || !cJSON_IsString(name)) continue;
		item_t *item = level->items + level->count++;
		item->id = strdup(id->valuestring);
		item->name = to_latin1(name->valuestring);
		item->audio = cJSON_IsNumber(audio) && audio->valueint;
		item->folder = cJSON_IsNumber(items) && items->valueint;
	}
	cJSON_Delete(result);

	ESP_LOGI(TAG, "%s: %d items (of %d)", level->title, level->count, level->total);
	browser.depth++;
	return true;
}

static void close_browser(void) {
	while (browser.depth) free_level(browser.stack + --browser.depth);
	displayer_lms_pause(false);
	browser.active = false;
	ESP_LOGI(TAG, "closed");
}

static void play(item_t *item) {
	char tag[80];
	cJSON *command = cJSON_CreateArray();
	cJSON_AddItemToArray(command, cJSON_CreateString("favorites"));
	cJSON_AddItemToArray(command, cJSON_CreateString("playlist"));
	cJSON_AddItemToArray(command, cJSON_CreateString("play"));
	snprintf(tag, sizeof(tag), "item_id:%s", item->id);
	cJSON_AddItemToArray(command, cJSON_CreateString(tag));

	ESP_LOGI(TAG, "play %s (%s)", item->name, item->id);
	cJSON *result = lms_request(command);
	if (result) {
		draw_message("Playing", GREEN, item->name, NULL);
		cJSON_Delete(result);
	} else {
		draw_message("Playing", RED, "The server did not answer", item->name);
	}
	vTaskDelay(pdMS_TO_TICKS(1200));
}

/****************************************************************************************
 * Task: all network and drawing work happens here, events come from the controls
 */
static void browser_task(void *arg) {
	browser_event_e event;

	while (1) {
		bool got = xQueueReceive(browser.queue, &event, browser.active ? pdMS_TO_TICKS(IDLE_CLOSE_MS) : portMAX_DELAY);

		if (!got) {
			if (browser.active) close_browser();
			continue;
		}

		if (event == BROWSER_FAVORITES) {
			// (re)open at the top of the favorites
			while (browser.depth) free_level(browser.stack + --browser.depth);
			displayer_lms_pause(true);
			if (!lms_connect()) {
				draw_message("Favorites", RED, "No music server yet", "Wait for LMS to connect");
				vTaskDelay(pdMS_TO_TICKS(2500));
				close_browser();
			} else if (!push_level(NULL, "Favorites")) {
				close_browser();
			}
		} else if (event == BROWSER_CLOSE) {
			close_browser();
		} else if (browser.depth) {
			level_t *level = browser.stack + browser.depth - 1;
			item_t *item = level->count ? level->items + level->sel : NULL;

			switch (event) {
			case BROWSER_UP:
				if (level->sel > 0) level->sel--;
				break;
			case BROWSER_DOWN:
				if (level->sel < level->count - 1) level->sel++;
				break;
			case BROWSER_BACK:
				if (browser.depth == 1) {
					close_browser();
					continue;
				}
				free_level(level);
				browser.depth--;
				break;
			case BROWSER_SELECT:
				if (item && item->folder) {
					push_level(item->id, item->name);
					break;
				}
				if (!item || !item->audio) break;
				// an audio item plays on click
				__attribute__((fallthrough));
			case BROWSER_PLAY:
				if (item && (item->audio || item->folder)) {
					play(item);
					close_browser();
					continue;
				}
				break;
			default:
				break;
			}
		}

		// draw once the knob stops: fast turns queue several moves
		if (browser.active && browser.depth && !uxQueueMessagesWaiting(browser.queue)) draw_list();
	}
}

/****************************************************************************************
 * Called from the controls (button/knob task): only queue the work
 */
bool browser_active(void) {
	return browser.active;
}

bool browser_event(browser_event_e event, bool pressed) {
	if (!display) return false;
	if (event != BROWSER_FAVORITES && !browser.active) return false;
	// consume the release too, act on the press only
	if (!pressed) return true;

	if (!browser.queue) {
		browser.queue = xQueueCreate(16, sizeof(browser_event_e));
		xTaskCreate(browser_task, "browser", 8192, NULL, ESP_TASK_PRIO_MIN + 2, NULL);
	}

	if (event == BROWSER_FAVORITES) browser.active = true;
	xQueueSend(browser.queue, &event, 0);
	return true;
}
