/* SPDX-License-Identifier: GPL-2.0-or-later OR GPL-3.0-or-later */
#ifndef __RPP_POWER_POLICY_H
#define __RPP_POWER_POLICY_H

#include <stdbool.h>
#include "rpp_power_hw.h"

enum rpp_power_action {
	RPP_POWER_BOOT,
	RPP_POWER_CHARGE_SCREEN,
	RPP_POWER_SHUTDOWN,
	RPP_POWER_INHIBIT,
};

struct rpp_power_reading {
	bool pmic_valid;
	bool battery_presence_valid;
	bool battery_present;
	bool charger_presence_valid;
	bool charger_present;
	bool voltage_valid;
	int battery_voltage_uv;
	bool charge_state_valid;
	enum rpp_charge_state charge_state;
	bool battery_overvoltage;
	bool power_button_pressed;
};

struct rpp_power_limits {
	bool validated;
	int boot_min_voltage_uv;
	int charge_screen_min_voltage_uv;
	int maximum_battery_voltage_uv;
};

enum rpp_power_action rpp_power_decide(const struct rpp_power_reading *reading,
				       const struct rpp_power_limits *limits,
				       bool charging_screen_active);

#endif
