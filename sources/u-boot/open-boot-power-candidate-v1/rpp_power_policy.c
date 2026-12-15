// SPDX-License-Identifier: GPL-2.0-or-later OR GPL-3.0-or-later
#include "rpp_power_policy.h"

static bool limits_are_valid(const struct rpp_power_limits *limits)
{
	return limits && limits->validated && limits->boot_min_voltage_uv > 0 &&
	       limits->charge_screen_min_voltage_uv > 0 &&
	       limits->charge_screen_min_voltage_uv <=
		       limits->boot_min_voltage_uv &&
	       limits->maximum_battery_voltage_uv >
		       limits->boot_min_voltage_uv &&
	       limits->maximum_battery_voltage_uv >
		       limits->charge_screen_min_voltage_uv;
}

static bool charging_fault(const struct rpp_power_reading *reading)
{
	if (reading->battery_overvoltage)
		return true;

	switch (reading->charge_state) {
	case RPP_CHARGE_USB_OVERVOLTAGE:
	case RPP_CHARGE_BATTERY_TEMPERATURE_FAULT:
	case RPP_CHARGE_TIMEOUT:
		return true;
	default:
		return false;
	}
}

enum rpp_power_action rpp_power_decide(const struct rpp_power_reading *reading,
					      const struct rpp_power_limits *limits,
					      bool charging_screen_active)
{
	if (!reading || !limits_are_valid(limits))
		return RPP_POWER_INHIBIT;

	if (!reading->pmic_valid || !reading->battery_presence_valid ||
	    !reading->charger_presence_valid || !reading->voltage_valid ||
	    !reading->charge_state_valid || !reading->battery_present ||
	    reading->charge_state < RPP_CHARGE_OFF ||
	    reading->charge_state > RPP_CHARGE_TIMEOUT ||
	    reading->battery_voltage_uv <= 0 ||
	    reading->battery_voltage_uv > limits->maximum_battery_voltage_uv)
		return RPP_POWER_INHIBIT;

	if (charging_fault(reading))
		return RPP_POWER_INHIBIT;

	if (charging_screen_active && !reading->charger_present)
		return RPP_POWER_SHUTDOWN;

	if (reading->charger_present) {
		if (reading->battery_voltage_uv <
		    limits->charge_screen_min_voltage_uv)
			return RPP_POWER_INHIBIT;
		if (reading->power_button_pressed &&
		    reading->battery_voltage_uv >= limits->boot_min_voltage_uv)
			return RPP_POWER_BOOT;
		return RPP_POWER_CHARGE_SCREEN;
	}

	if (reading->battery_voltage_uv < limits->boot_min_voltage_uv)
		return RPP_POWER_SHUTDOWN;

	return RPP_POWER_BOOT;
}
