/* SPDX-License-Identifier: GPL-2.0-or-later OR GPL-3.0-or-later */
#ifndef __RPP_POWER_HW_H
#define __RPP_POWER_HW_H

#include <stdbool.h>

typedef unsigned char rpp_u8;
typedef unsigned short rpp_u16;
typedef unsigned int rpp_u32;
typedef signed short rpp_s16;
typedef signed int rpp_s32;
typedef signed long long rpp_s64;

/* Upstream divisor for the stock RPP DT's provisional 10 mOhm shunt. */
#define RPP_POWER_CURRENT_DIVISOR_10MOHM 1U

typedef int (*rpp_power_reg_read_fn)(void *context, rpp_u8 reg,
				     rpp_u8 *value);

enum rpp_charge_state {
	RPP_CHARGE_OFF = 0,
	RPP_CHARGE_DEAD,
	RPP_CHARGE_TRICKLE,
	RPP_CHARGE_CC_CV,
	RPP_CHARGE_DONE,
	RPP_CHARGE_USB_OVERVOLTAGE,
	RPP_CHARGE_BATTERY_TEMPERATURE_FAULT,
	RPP_CHARGE_TIMEOUT,
};

struct rpp_power_telemetry {
	bool valid;
	bool current_valid;
	bool battery_present;
	bool charger_present;
	bool power_button_pressed;
	bool battery_overvoltage;
	bool input_clamped;
	bool usb_detected;
	bool usb_effective;
	bool charger_enabled;
	bool charger_thermal_foldback_enabled;
	bool battery_ovp_enabled;
	bool temperature_limits_configured;
	bool charge_timer_enabled;
	bool trickle_timer_enabled;
	bool boot_from_charger;
	bool boot_from_power_button;
	enum rpp_charge_state charge_state;
	rpp_u8 charge_out_reg;
	rpp_u8 charge_in_reg;
	rpp_u8 charge_term_reg;
	rpp_u8 charge_timer_reg;
	rpp_u8 temperature_high_threshold;
	rpp_u8 temperature_low_threshold;
	rpp_u8 system_status_reg;
	rpp_u8 system_config0_reg;
	rpp_u8 system_config1_reg;
	rpp_u8 on_source_reg;
	rpp_u8 chip_name;
	rpp_u8 chip_version;
	rpp_u16 voltage_adc;
	rpp_u16 vcalib0;
	rpp_u16 vcalib1;
	rpp_s16 current_adc;
	rpp_s32 voltage_uv;
	rpp_s32 current_ua;
	rpp_s32 charge_voltage_uv;
	rpp_s32 charge_current_ua;
	rpp_s32 usb_input_voltage_uv;
	rpp_s32 usb_input_current_ua;
};

int rpp_power_read_telemetry(rpp_power_reg_read_fn read_reg, void *context,
			     rpp_u32 current_divisor,
			     struct rpp_power_telemetry *telemetry);
int rpp_power_convert_voltage(rpp_u16 adc, rpp_u16 vcalib0,
			      rpp_u16 vcalib1, rpp_s32 *voltage_uv);
int rpp_power_convert_current(rpp_s16 adc, rpp_u32 divisor,
			      rpp_s32 *current_ua);
int rpp_power_decode_charge_status(rpp_u8 reg,
				   enum rpp_charge_state *state);

#endif
