/* SPDX-License-Identifier: GPL-2.0-or-later OR GPL-3.0-or-later */
#ifndef __RPP_POWER_UI_H
#define __RPP_POWER_UI_H

#include <stdbool.h>
#include <stdint.h>
#include "rpp_power_policy.h"

#define RPP_POWER_UI_MAX_LINES 12
#define RPP_POWER_UI_LINE_LENGTH 80

enum rpp_power_ui_state {
	RPP_UI_IDLE,
	RPP_UI_CHARGING,
	RPP_UI_SCREEN_OFF,
	RPP_UI_BOOT,
	RPP_UI_SHUTDOWN,
	RPP_UI_INHIBIT,
};

enum rpp_power_ui_event {
	RPP_UI_EVENT_POLL,
	RPP_UI_EVENT_TIMEOUT,
	RPP_UI_EVENT_WAKE,
	RPP_UI_EVENT_CHARGER_REMOVED,
	RPP_UI_EVENT_POWER_BUTTON,
};

struct rpp_power_ui {
	enum rpp_power_ui_state state;
	bool screen_timeout;
	bool charging_screen_active;
};

struct rpp_power_ui_frame {
	char lines[RPP_POWER_UI_MAX_LINES][RPP_POWER_UI_LINE_LENGTH];
	unsigned int line_count;
};

typedef void (*rpp_pixel_fn)(void *context, unsigned int x, unsigned int y,
			     rpp_u16 rgb565);

void rpp_power_ui_init(struct rpp_power_ui *ui);
enum rpp_power_ui_state rpp_power_ui_step(struct rpp_power_ui *ui,
					  enum rpp_power_action action,
					  enum rpp_power_ui_event event);
int rpp_power_ui_draw(rpp_pixel_fn pixel, void *context,
		      unsigned int width, unsigned int height,
		      enum rpp_power_ui_state state);
int rpp_power_ui_format_telemetry(const struct rpp_power_telemetry *telemetry,
				  struct rpp_power_ui_frame *frame);

#endif
