// SPDX-License-Identifier: GPL-2.0-or-later OR GPL-3.0-or-later
#include "../sources/u-boot/open-boot-power-candidate-v1/rpp_power_policy.h"

#include <assert.h>
#include <stdio.h>

static struct rpp_power_limits limits = {
	.validated = true,
	.boot_min_voltage_uv = 3300000,
	.charge_screen_min_voltage_uv = 3200000,
	.maximum_battery_voltage_uv = 4300000,
};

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

int main(void)
{
	struct rpp_power_reading r = reading();
	struct rpp_power_limits unvalidated = { 0 };
	struct rpp_power_limits inconsistent = limits;

	assert(rpp_power_decide(&r, &unvalidated, false) == RPP_POWER_INHIBIT);
	inconsistent.charge_screen_min_voltage_uv = 3400000;
	assert(rpp_power_decide(&r, &inconsistent, false) == RPP_POWER_INHIBIT);
	r.pmic_valid = false;
	assert(rpp_power_decide(&r, &limits, false) == RPP_POWER_INHIBIT);
	r = reading();
	r.battery_presence_valid = false;
	assert(rpp_power_decide(&r, &limits, false) == RPP_POWER_INHIBIT);
	r = reading();
	r.battery_present = false;
	assert(rpp_power_decide(&r, &limits, false) == RPP_POWER_INHIBIT);
	r = reading();
	r.charger_presence_valid = false;
	assert(rpp_power_decide(&r, &limits, false) == RPP_POWER_INHIBIT);
	r = reading();
	r.voltage_valid = false;
	assert(rpp_power_decide(&r, &limits, false) == RPP_POWER_INHIBIT);
	r = reading();
	r.battery_voltage_uv = -1;
	assert(rpp_power_decide(&r, &limits, false) == RPP_POWER_INHIBIT);
	r = reading();
	r.battery_voltage_uv = 4400000;
	assert(rpp_power_decide(&r, &limits, false) == RPP_POWER_INHIBIT);
	r = reading();
	r.charge_state_valid = false;
	assert(rpp_power_decide(&r, &limits, false) == RPP_POWER_INHIBIT);
	r = reading();
	r.charge_state = (enum rpp_charge_state)8;
	assert(rpp_power_decide(&r, &limits, false) == RPP_POWER_INHIBIT);
	r = reading();
	r.charger_present = true;
	assert(rpp_power_decide(&r, &limits, false) == RPP_POWER_CHARGE_SCREEN);
	r.power_button_pressed = true;
	assert(rpp_power_decide(&r, &limits, true) == RPP_POWER_BOOT);
	r.battery_voltage_uv = 3299999;
	assert(rpp_power_decide(&r, &limits, true) == RPP_POWER_CHARGE_SCREEN);
	r.battery_voltage_uv = 3199999;
	assert(rpp_power_decide(&r, &limits, true) == RPP_POWER_INHIBIT);
	r = reading();
	r.battery_voltage_uv = 3299999;
	assert(rpp_power_decide(&r, &limits, false) == RPP_POWER_SHUTDOWN);
	r = reading();
	r.charger_present = false;
	assert(rpp_power_decide(&r, &limits, true) == RPP_POWER_SHUTDOWN);
	r = reading();
	r.charge_state = RPP_CHARGE_USB_OVERVOLTAGE;
	assert(rpp_power_decide(&r, &limits, false) == RPP_POWER_INHIBIT);
	r.charger_present = true;
	assert(rpp_power_decide(&r, &limits, false) == RPP_POWER_INHIBIT);
	r.charge_state = RPP_CHARGE_BATTERY_TEMPERATURE_FAULT;
	assert(rpp_power_decide(&r, &limits, false) == RPP_POWER_INHIBIT);
	r.charge_state = RPP_CHARGE_TIMEOUT;
	assert(rpp_power_decide(&r, &limits, false) == RPP_POWER_INHIBIT);
	r.charge_state = RPP_CHARGE_CC_CV;
	r.battery_overvoltage = true;
	assert(rpp_power_decide(&r, &limits, false) == RPP_POWER_INHIBIT);
	r = reading();
	assert(rpp_power_decide(&r, &limits, false) == RPP_POWER_BOOT);

	puts("RPP power policy host cases: PASS");
	return 0;
}
