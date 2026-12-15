// SPDX-License-Identifier: GPL-2.0-or-later OR GPL-3.0-or-later
#include "../sources/u-boot/open-boot-power-candidate-v1/rpp_power_hw.h"
#include "../sources/u-boot/open-boot-power-candidate-v1/rpp_power_policy.h"
#include "../sources/u-boot/open-boot-power-candidate-v1/rpp_power_ui.h"

#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>

struct fake_pmic {
	uint8_t regs[256];
	int fail_reg;
	unsigned int reads;
	unsigned int writes;
};

static int fake_read(void *context, uint8_t reg, uint8_t *value)
{
	struct fake_pmic *pmic = context;
	pmic->reads++;
	if (pmic->fail_reg == reg)
		return -EIO;
	*value = pmic->regs[reg];
	return 0;
}

static void set16(struct fake_pmic *pmic, uint8_t reg, uint16_t value)
{
	pmic->regs[reg] = value >> 8;
	pmic->regs[reg + 1] = value;
}

static struct fake_pmic fixture(void)
{
	struct fake_pmic p = { .fail_reg = -1 };
	p.regs[0xe4] = 0xa2;
	p.regs[0xe5] = 0xc8;
	p.regs[0xe6] = 0x40;
	p.regs[0xe8] = 0x00;
	p.regs[0xe9] = 0xff;
	p.regs[0xea] = 0x22;
	p.regs[0xeb] = 0x80;
	p.regs[0xed] = 0x81;
	p.regs[0xee] = 0x75;
	p.regs[0xf1] = 0x8c;
	p.regs[0xf2] = 0x20;
	p.regs[0xf0] = 0x82;
	p.regs[0xf5] = 0x80;
	set16(&p, 0x78, 0xdea6);
	set16(&p, 0x7a, 0xf80e);
	set16(&p, 0x93, 0x7ff9);
	set16(&p, 0x95, 0xdfb8);
	return p;
}

struct pixel_sink {
	unsigned int width;
	unsigned int height;
	unsigned int calls;
	unsigned int colored;
};

static void pixel(void *context, unsigned int x, unsigned int y, uint16_t color)
{
	struct pixel_sink *sink = context;
	assert(x < sink->width && y < sink->height);
	sink->calls++;
	if (color != 0x0862)
		sink->colored++;
}

static void test_register_telemetry(void)
{
	struct fake_pmic p = fixture();
	struct rpp_power_telemetry t;
	struct rpp_power_ui_frame frame;
	int ret = rpp_power_read_telemetry(fake_read, &p, 0, &t);
	assert(ret == 0 && t.valid);
	assert(t.battery_present && !t.charger_present);
	assert(t.charge_state == RPP_CHARGE_OFF);
	assert(!t.power_button_pressed && t.boot_from_power_button);
	assert(t.voltage_adc == 0xdea6 && t.vcalib0 == 0x7ff9 && t.vcalib1 == 0xdfb8);
	assert(t.voltage_uv > 3900000 && t.voltage_uv < 4100000);
	assert(t.current_adc == (int16_t)0xf80e && !t.current_valid);
	assert(t.charge_voltage_uv == 4200000 && t.charge_current_ua == 2000000);
	assert(t.usb_input_voltage_uv == 4400000 && t.usb_input_current_ua == 450000);
	assert(t.charger_enabled && !t.battery_ovp_enabled);
	assert(!t.charger_thermal_foldback_enabled);
	assert(t.temperature_high_threshold == 0 && t.temperature_low_threshold == 0xff);
	assert(!t.charge_timer_enabled && !t.trickle_timer_enabled);
	assert(p.writes == 0);
	assert(rpp_power_read_telemetry(fake_read, &p,
			RPP_POWER_CURRENT_DIVISOR_10MOHM, &t) == 0);
	assert(t.current_valid && t.current_ua == -349848);
	assert(rpp_power_ui_format_telemetry(&t, &frame) == 0);
	assert(frame.line_count == 11);
	assert(strstr(frame.lines[3], "-2034 (0xf80e)"));
	assert(strstr(frame.lines[4], "-350 mA*"));
	assert(strstr(frame.lines[5], "electrically unverified"));
	assert(strstr(frame.lines[8], "POWER BUTTON"));
	assert(strstr(frame.lines[9], "RELEASED"));
	for (unsigned int i = 0; i < frame.line_count; i++)
		assert(strlen(frame.lines[i]) < 60);

	p.regs[0xeb] = 0x83; /* Battery, USB present, USB effective. */
	p.regs[0xf0] = 0x40;
	assert(rpp_power_read_telemetry(fake_read, &p, 0, &t) == 0);
	assert(t.charger_present && t.usb_detected && t.usb_effective);
	assert(t.power_button_pressed);
	p.regs[0xeb] = 0x88; /* Battery present with battery OVP fault. */
	assert(rpp_power_read_telemetry(fake_read, &p, 0, &t) == 0);
	assert(t.battery_overvoltage);
	assert(rpp_power_read_telemetry(NULL, &p, 0, &t) == -EINVAL);
}

static void test_errors_and_conversions(void)
{
	struct fake_pmic p = fixture();
	struct rpp_power_telemetry t;
	int32_t value;
	unsigned int state;

	assert(rpp_power_convert_voltage(0xdea6, 0x7ff9, 0xdfb8, &value) == 0);
	assert(value > 3900000 && value < 4100000);
	assert(rpp_power_convert_voltage(20, 10, 10, &value) == -EINVAL);
	assert(rpp_power_convert_voltage(20, 30, 10, &value) == -EINVAL);
	assert(rpp_power_convert_current(-2034, 1, &value) == 0);
	assert(value == -349848);
	assert(rpp_power_convert_current(2034, 0, &value) == -EINVAL);
	for (state = 0; state < 8; state++) {
		enum rpp_charge_state decoded;
		assert(rpp_power_decode_charge_status(state << 4, &decoded) == 0);
		assert(decoded == (enum rpp_charge_state)state);
	}
	p.fail_reg = 0x78;
	assert(rpp_power_read_telemetry(fake_read, &p, 1, &t) == -EIO);
	assert(!t.valid && !t.battery_present && p.writes == 0);
	assert(rpp_power_read_telemetry(fake_read, &p, 0, &t) != 0);
	p.fail_reg = -1;
	p.regs[0xed] = 0x71;
	assert(rpp_power_read_telemetry(fake_read, &p, 1, &t) == -ENODEV);
	assert(!t.valid && t.chip_name == 0);
	p.regs[0xed] = 0x82;
	assert(rpp_power_read_telemetry(fake_read, &p, 1, &t) == -ENODEV);
	assert(!t.valid && t.chip_name == 0);
	p.regs[0xed] = 0x81;
	set16(&p, 0x95, 0x7ff9);
	assert(rpp_power_read_telemetry(fake_read, &p, 1, &t) == -EINVAL);
	assert(!t.valid && t.voltage_adc == 0);
	assert(rpp_power_read_telemetry(NULL, &p, 1, &t) == -EINVAL);
	assert(!t.valid && t.voltage_adc == 0);
}

static struct rpp_power_reading reading(void)
{
	return (struct rpp_power_reading) {
		.pmic_valid = true,
		.battery_presence_valid = true,
		.battery_present = true,
		.charger_presence_valid = true,
		.voltage_valid = true,
		.battery_voltage_uv = 3800000,
		.charge_state_valid = true,
		.charge_state = RPP_CHARGE_CC_CV,
	};
}

static void test_policy_and_ui(void)
{
	struct rpp_power_limits limits = {
		.validated = true,
		.boot_min_voltage_uv = 3300000,
		.charge_screen_min_voltage_uv = 3200000,
		.maximum_battery_voltage_uv = 4300000,
	};
	struct rpp_power_reading r = reading();
	struct rpp_power_ui ui;
	struct pixel_sink sink = { .width = 480, .height = 854 };

	assert(rpp_power_decide(&r, &limits, false) == RPP_POWER_BOOT);
	r.charger_present = true;
	assert(rpp_power_decide(&r, &limits, false) == RPP_POWER_CHARGE_SCREEN);
	r.power_button_pressed = true;
	assert(rpp_power_decide(&r, &limits, false) == RPP_POWER_BOOT);
	r.power_button_pressed = false;
	r.battery_voltage_uv = 3100000;
	assert(rpp_power_decide(&r, &limits, false) == RPP_POWER_INHIBIT);
	r = reading();
	r.charge_state = RPP_CHARGE_BATTERY_TEMPERATURE_FAULT;
	assert(rpp_power_decide(&r, &limits, false) == RPP_POWER_INHIBIT);
	r = reading();
	r.battery_overvoltage = true;
	assert(rpp_power_decide(&r, &limits, false) == RPP_POWER_INHIBIT);
	r = reading();
	r.charger_present = false;
	assert(rpp_power_decide(&r, &limits, true) == RPP_POWER_SHUTDOWN);
	limits.validated = false;
	assert(rpp_power_decide(&r, &limits, false) == RPP_POWER_INHIBIT);

	rpp_power_ui_init(&ui);
	assert(rpp_power_ui_step(&ui, RPP_POWER_CHARGE_SCREEN,
				 RPP_UI_EVENT_POLL) == RPP_UI_CHARGING);
	assert(rpp_power_ui_step(&ui, RPP_POWER_CHARGE_SCREEN,
				 RPP_UI_EVENT_TIMEOUT) == RPP_UI_SCREEN_OFF);
	assert(rpp_power_ui_step(&ui, RPP_POWER_CHARGE_SCREEN,
				 RPP_UI_EVENT_WAKE) == RPP_UI_CHARGING);
	assert(rpp_power_ui_step(&ui, RPP_POWER_SHUTDOWN,
				 RPP_UI_EVENT_CHARGER_REMOVED) == RPP_UI_SHUTDOWN);
	assert(rpp_power_ui_step(&ui, RPP_POWER_BOOT,
				 RPP_UI_EVENT_POWER_BUTTON) == RPP_UI_BOOT);
	assert(rpp_power_ui_step(&ui, RPP_POWER_INHIBIT,
				 RPP_UI_EVENT_POLL) == RPP_UI_INHIBIT);
	assert(rpp_power_ui_draw(pixel, &sink, sink.width, sink.height,
				 RPP_UI_CHARGING) == 0);
	assert(sink.calls >= sink.width * sink.height && sink.colored > 100);
	assert(rpp_power_ui_draw(NULL, &sink, 0, 0, RPP_UI_IDLE) == -EINVAL);
}

int main(void)
{
	test_register_telemetry();
	test_errors_and_conversions();
	test_policy_and_ui();
	puts("RPP RK817 telemetry, policy and UI tests: PASS");
	return 0;
}
