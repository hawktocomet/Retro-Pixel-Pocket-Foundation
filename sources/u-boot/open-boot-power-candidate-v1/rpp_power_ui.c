// SPDX-License-Identifier: GPL-2.0-or-later OR GPL-3.0-or-later
#include "rpp_power_ui.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

#define RGB565(r, g, b) ((((r) & 0xf8) << 8) | (((g) & 0xfc) << 3) | ((b) >> 3))
#define COLOR_BLACK RGB565(9, 12, 20)
#define COLOR_FRAME RGB565(92, 120, 145)
#define COLOR_GREEN RGB565(92, 220, 120)
#define COLOR_YELLOW RGB565(250, 198, 64)
#define COLOR_RED RGB565(235, 74, 74)
#define COLOR_WHITE RGB565(230, 239, 244)

static const char *charge_state_text(enum rpp_charge_state state)
{
	static const char *const names[] = {
		"OFF", "DEAD/PRECHARGE", "TRICKLE", "CC/CV", "DONE",
		"USB OVERVOLTAGE", "BATTERY TEMP FAULT", "TIMEOUT",
	};

	return state <= RPP_CHARGE_TIMEOUT ? names[state] : "INVALID";
}

int rpp_power_ui_format_telemetry(const struct rpp_power_telemetry *t,
				  struct rpp_power_ui_frame *frame)
{
	const char *source, *fault;
	rpp_s32 milliamps;
	unsigned int mv;

	if (!t || !frame || !t->valid)
		return -EINVAL;
	memset(frame, 0, sizeof(*frame));
	if (t->boot_from_power_button && t->boot_from_charger)
		source = "POWER BUTTON + USB";
	else if (t->boot_from_power_button)
		source = "POWER BUTTON";
	else if (t->boot_from_charger)
		source = "USB";
	else
		source = "UNKNOWN";
	if (t->battery_overvoltage)
		fault = "BATTERY OVP";
	else if (t->charge_state >= RPP_CHARGE_USB_OVERVOLTAGE)
		fault = charge_state_text(t->charge_state);
	else
		fault = "NONE REPORTED";
	mv = (unsigned int)t->voltage_uv / 1000;
	frame->line_count = 0;
	snprintf(frame->lines[frame->line_count++], RPP_POWER_UI_LINE_LENGTH,
		 "RPP RK817 DIAGNOSTIC - READ ONLY");
	snprintf(frame->lines[frame->line_count++], RPP_POWER_UI_LINE_LENGTH,
		 "Battery: %s", t->battery_present ? "PRESENT" : "ABSENT");
	snprintf(frame->lines[frame->line_count++], RPP_POWER_UI_LINE_LENGTH,
		 "Voltage: %u.%03u V", mv / 1000, mv % 1000);
	snprintf(frame->lines[frame->line_count++], RPP_POWER_UI_LINE_LENGTH,
		 "Current ADC: %d (0x%04x)", t->current_adc,
		 (rpp_u16)t->current_adc);
	if (t->current_valid) {
		milliamps = t->current_ua >= 0 ?
			(t->current_ua + 500) / 1000 :
			(t->current_ua - 500) / 1000;
		snprintf(frame->lines[frame->line_count++],
			 RPP_POWER_UI_LINE_LENGTH,
			 "Current est: %d mA* (10 mOhm DT)", milliamps);
	} else {
		snprintf(frame->lines[frame->line_count++],
			 RPP_POWER_UI_LINE_LENGTH, "Current estimate: UNAVAILABLE");
	}
	snprintf(frame->lines[frame->line_count++], RPP_POWER_UI_LINE_LENGTH,
		 "*Provisional; shunt is electrically unverified");
	snprintf(frame->lines[frame->line_count++], RPP_POWER_UI_LINE_LENGTH,
		 "Charger: %s", t->charger_present ? "PRESENT" : "ABSENT");
	snprintf(frame->lines[frame->line_count++], RPP_POWER_UI_LINE_LENGTH,
		 "Charge status: %s", charge_state_text(t->charge_state));
	snprintf(frame->lines[frame->line_count++], RPP_POWER_UI_LINE_LENGTH,
		 "Power-on source: %s", source);
	snprintf(frame->lines[frame->line_count++], RPP_POWER_UI_LINE_LENGTH,
		 "Power button: %s", t->power_button_pressed ? "PRESSED" : "RELEASED");
	snprintf(frame->lines[frame->line_count++], RPP_POWER_UI_LINE_LENGTH,
		 "Fault: %s", fault);
	return 0;
}

void rpp_power_ui_init(struct rpp_power_ui *ui)
{
	if (ui) {
		ui->state = RPP_UI_IDLE;
		ui->screen_timeout = false;
		ui->charging_screen_active = false;
	}
}

enum rpp_power_ui_state rpp_power_ui_step(struct rpp_power_ui *ui,
					  enum rpp_power_action action,
					  enum rpp_power_ui_event event)
{
	if (!ui)
		return RPP_UI_INHIBIT;
	if (action == RPP_POWER_INHIBIT) {
		ui->state = RPP_UI_INHIBIT;
		return ui->state;
	}
	if (action == RPP_POWER_BOOT) {
		ui->state = RPP_UI_BOOT;
		ui->charging_screen_active = false;
		return ui->state;
	}
	if (action == RPP_POWER_SHUTDOWN) {
		ui->state = RPP_UI_SHUTDOWN;
		ui->charging_screen_active = false;
		return ui->state;
	}
	if (action != RPP_POWER_CHARGE_SCREEN) {
		ui->state = RPP_UI_INHIBIT;
		return ui->state;
	}

	ui->charging_screen_active = true;
	switch (event) {
	case RPP_UI_EVENT_TIMEOUT:
		ui->screen_timeout = true;
		ui->state = RPP_UI_SCREEN_OFF;
		break;
	case RPP_UI_EVENT_WAKE:
	case RPP_UI_EVENT_POWER_BUTTON:
		ui->screen_timeout = false;
		ui->state = RPP_UI_CHARGING;
		break;
	case RPP_UI_EVENT_CHARGER_REMOVED:
		ui->state = RPP_UI_SHUTDOWN;
		ui->charging_screen_active = false;
		break;
	case RPP_UI_EVENT_POLL:
	default:
		if (!ui->screen_timeout)
			ui->state = RPP_UI_CHARGING;
		break;
	}
	return ui->state;
}

static void rect(rpp_pixel_fn pixel, void *ctx, unsigned int w, unsigned int h,
		 unsigned int x, unsigned int y, unsigned int rw, unsigned int rh,
		 rpp_u16 color)
{
	unsigned int xx, yy;

	for (yy = y; yy < y + rh && yy < h; yy++)
		for (xx = x; xx < x + rw && xx < w; xx++)
			pixel(ctx, xx, yy, color);
}

static void line(rpp_pixel_fn pixel, void *ctx, unsigned int w, unsigned int h,
		 unsigned int x0, unsigned int y0, unsigned int x1,
		 unsigned int y1, rpp_u16 color)
{
	int x = x0, y = y0;
	int dx = x1 >= x0 ? x1 - x0 : x0 - x1;
	int dy = -(int)(y1 >= y0 ? y1 - y0 : y0 - y1);
	int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
	int err = dx + dy;

	for (;;) {
		if (x >= 0 && y >= 0 && (unsigned int)x < w && (unsigned int)y < h)
			pixel(ctx, x, y, color);
		if (x == (int)x1 && y == (int)y1)
			break;
		{
			int twice_err = 2 * err;
			if (twice_err >= dy) { err += dy; x += sx; }
			if (twice_err <= dx) { err += dx; y += sy; }
		}
	}
}

int rpp_power_ui_draw(rpp_pixel_fn pixel, void *context,
		      unsigned int width, unsigned int height,
		      enum rpp_power_ui_state state)
{
	unsigned int i, cx, cy, scale;
	rpp_u16 accent;

	if (!pixel || !width || !height)
		return -EINVAL;
	for (i = 0; i < width * height; i++)
		pixel(context, i % width, i / width, COLOR_BLACK);
	if (state == RPP_UI_SCREEN_OFF)
		return 0;
	accent = state == RPP_UI_INHIBIT ? COLOR_RED :
		 state == RPP_UI_BOOT ? COLOR_WHITE :
		 state == RPP_UI_CHARGING ? COLOR_GREEN : COLOR_YELLOW;
	scale = (width < height ? width / 160 : height / 120);
	if (!scale)
		scale = 1;
	cx = width / 2;
	cy = height / 2;

	/* Original RPP pixel-art battery and lightning mark. */
	rect(pixel, context, width, height, cx - 31 * scale, cy - 25 * scale,
	     62 * scale, 50 * scale, COLOR_FRAME);
	rect(pixel, context, width, height, cx - 27 * scale, cy - 21 * scale,
	     54 * scale, 42 * scale, COLOR_BLACK);
	rect(pixel, context, width, height, cx - 9 * scale, cy - 31 * scale,
	     18 * scale, 6 * scale, COLOR_FRAME);
	rect(pixel, context, width, height, cx - 20 * scale, cy - 13 * scale,
	     40 * scale, 6 * scale, accent);
	rect(pixel, context, width, height, cx - 20 * scale, cy - 3 * scale,
	     40 * scale, 6 * scale, accent);
	line(pixel, context, width, height, cx + 4 * scale, cy - 17 * scale,
	     cx - 7 * scale, cy + 1 * scale, COLOR_YELLOW);
	line(pixel, context, width, height, cx - 7 * scale, cy + 1 * scale,
	     cx + 1 * scale, cy + 1 * scale, COLOR_YELLOW);
	line(pixel, context, width, height, cx + 1 * scale, cy + 1 * scale,
	     cx - 4 * scale, cy + 17 * scale, COLOR_YELLOW);
	line(pixel, context, width, height, cx - 4 * scale, cy + 17 * scale,
	     cx + 8 * scale, cy - 2 * scale, COLOR_YELLOW);
	line(pixel, context, width, height, cx + 8 * scale, cy - 2 * scale,
	     cx + 1 * scale, cy - 2 * scale, COLOR_YELLOW);
	line(pixel, context, width, height, cx + 1 * scale, cy - 2 * scale,
	     cx + 4 * scale, cy - 17 * scale, COLOR_YELLOW);
	return 0;
}
