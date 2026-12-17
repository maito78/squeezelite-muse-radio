/*
   This example code is in the Public Domain (or CC0 licensed, at your option.)

   Unless required by applicable law or agreed to in writing, this
   software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
   CONDITIONS OF ANY KIND, either express or implied.
*/

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/timers.h"
#include "esp_system.h"
#include "esp_log.h"
#include "driver/adc.h"
#include "battery.h"
#include "platform_config.h"

/* 
 There is a bug in esp32 which causes a spurious interrupt on gpio 36/39 when
 using ADC, AMP and HALL sensor. Rather than making battery aware, we just ignore
 if as the interrupt lasts 80ns and should be debounced (and the ADC read does not
 happen very often)
*/ 

#define BATTERY_TIMER	(10*1000)

static const char *TAG = "battery";

static struct {
	int channel, unit;
	float sum, avg, scale;
	int count;
	int cells, attenuation;
	int icon;		// draw a battery icon on the LMS screen (1 = yes)
	TimerHandle_t timer;
} battery = { 
	.channel = -1,
	.unit = 1,
	.cells = 2,
	.icon = 1,
};	

void (*battery_handler_svc)(float value, int cells);

/****************************************************************************************
 * 
 */
float battery_value_svc(void) {
	return battery.avg;
 }
 
/****************************************************************************************
 * 
 */
uint8_t battery_level_svc(void) {
	// TODO: this is vastly incorrect
	int level = battery.avg ? (battery.avg - (3.0 * battery.cells)) / ((4.2 - 3.0) * battery.cells) * 100 : 0;
	return level < 100 ? level : 100;
}

/****************************************************************************************
 * Charge in percent from a Li-ion discharge curve (per cell, at rest), -1 without battery
 */
int battery_percent_svc(void) {
	static const float volts[] = { 3.40, 3.50, 3.60, 3.70, 3.75, 3.80, 3.85, 3.90, 3.95, 4.00, 4.10, 4.20 };
	static const int percent[] = {    0,    5,   12,   25,   35,   45,   55,   63,   72,   80,   92,  100 };
	if (battery.channel < 0 || battery.avg <= 0 || battery.cells <= 0) return -1;
	float v = battery.avg / battery.cells;
	int n = sizeof(volts) / sizeof(*volts);
	if (v <= volts[0]) return 0;
	if (v >= volts[n - 1]) return 100;
	for (int i = 1; i < n; i++) if (v < volts[i]) {
		return percent[i - 1] + (percent[i] - percent[i - 1]) * (v - volts[i - 1]) / (volts[i] - volts[i - 1]);
	}
	return 100;
}

/****************************************************************************************
 * Whether the battery icon shall be drawn (bat_config "icon=0" turns it off)
 */
bool battery_icon_svc(void) {
	return battery.icon && battery.channel >= 0;
}

/****************************************************************************************
 * 
 */
static int battery_read_raw(void) {
	int raw = -1;
	if (battery.unit == 2) {
		// ADC2 is shared with WiFi and may be busy: caller skips the sample then
		if (adc2_get_raw(battery.channel, ADC_WIDTH_BIT_12, &raw) != ESP_OK) raw = -1;
	} else {
		raw = adc1_get_raw(battery.channel);
	}
	return raw;
}

static void battery_callback(TimerHandle_t xTimer) {
	int raw = battery_read_raw();
	if (raw < 0) return;
	battery.sum += raw * battery.scale / 4095.0;
	if (++battery.count == 30) {
		battery.avg = battery.sum / battery.count;
		battery.sum = battery.count = 0;
		if (battery_handler_svc) (battery_handler_svc)(battery.avg, battery.cells);
		ESP_LOGI(TAG, "Voltage %.2fV", battery.avg);
	}	
}

/****************************************************************************************
 * 
 */
void battery_svc_init(void) {
	char *nvs_item = config_alloc_get_default(NVS_TYPE_STR, "bat_config", "", 0);
	
#ifdef CONFIG_BAT_LOCKED
	char *p = nvs_item;
	asprintf(&nvs_item, CONFIG_BAT_CONFIG ",%s", p);
	free(p);
#endif		

	if (nvs_item) {
		PARSE_PARAM(nvs_item, "channel", '=', battery.channel);
		PARSE_PARAM_FLOAT(nvs_item, "scale", '=', battery.scale);
		PARSE_PARAM(nvs_item, "atten", '=', battery.attenuation);
		PARSE_PARAM(nvs_item, "cells", '=', battery.cells);
		PARSE_PARAM(nvs_item, "unit", '=', battery.unit);
		PARSE_PARAM(nvs_item, "icon", '=', battery.icon);
		free(nvs_item);
	}	

	if (battery.channel != -1) {
		if (battery.unit == 2) {
			adc2_config_channel_atten(battery.channel, battery.attenuation);
		} else {
			adc1_config_width(ADC_WIDTH_BIT_12);
			adc1_config_channel_atten(battery.channel, battery.attenuation);
		}	

		int raw = battery_read_raw();
		battery.avg = raw > 0 ? raw * battery.scale / 4095.0 : 0;    
		battery.timer = xTimerCreate("battery", BATTERY_TIMER / portTICK_RATE_MS, pdTRUE, NULL, battery_callback);
		xTimerStart(battery.timer, portMAX_DELAY);
		
		ESP_LOGI(TAG, "Battery measure unit %d channel: %u, scale %f, atten %d, cells %u, avg %.2fV", battery.unit, battery.channel, battery.scale, battery.attenuation, battery.cells, battery.avg);		
	} else {
		ESP_LOGI(TAG, "No battery");
	}	
}
