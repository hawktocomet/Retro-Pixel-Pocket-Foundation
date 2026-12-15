// SPDX-License-Identifier: GPL-2.0-or-later OR GPL-3.0-or-later
#include "rpp_power_hw.h"

#include <errno.h>
#include <stddef.h>
#include <string.h>

#define REG_BAT_VOL_H 0x78
#define REG_BAT_CUR_H 0x7a
#define REG_VCALIB0_H 0x93
#define REG_VCALIB1_H 0x95
#define REG_CHRG_OUT 0xe4
#define REG_CHRG_IN 0xe5
#define REG_CHRG_TERM 0xe6
#define REG_BAT_TEMP_HIGH 0xe8
#define REG_BAT_TEMP_LOW 0xe9
#define REG_CHRG_TIMER 0xea
#define REG_CHRG_STATUS 0xeb
#define REG_CHIP_NAME 0xed
#define REG_CHIP_VERSION 0xee
#define REG_SYS_STATUS 0xf0
#define REG_SYS_CONFIG0 0xf1
#define REG_SYS_CONFIG1 0xf2
#define REG_ON_SOURCE 0xf5

#define CHRG_OUT_VOLT_MASK (7U << 4)
#define CHRG_OUT_CUR_MASK 7U
#define CHRG_IN_VLIMIT_EN (1U << 7)
#define CHRG_IN_VLIMIT_MASK (7U << 4)
#define CHRG_IN_ILIMIT_EN (1U << 3)
#define CHRG_IN_ILIMIT_MASK 7U
#define CHRG_EN (1U << 6)
#define CHRG_THERMAL_FOLDBACK_EN (1U << 3)
#define CHRG_BAT_OVP_EN (1U << 3)
#define CHRG_STATUS_BAT_PRESENT (1U << 7)
#define CHRG_STATUS_STATE_MASK (7U << 4)
#define CHRG_STATUS_BAT_OVP (1U << 3)
#define CHRG_STATUS_CLAMP (1U << 2)
#define CHRG_STATUS_USB_PRESENT (1U << 1)
#define CHRG_STATUS_USB_EFFECTIVE (1U << 0)
#define SYS_STATUS_POWER_BUTTON_RELEASED (1U << 7)
#define SYS_STATUS_USB_INSERTED (1U << 6)
#define SOURCE_POWER_BUTTON (1U << 7)
#define SOURCE_USB (1U << 6)
#define TIMER_TRICKLE_EN (1U << 7)
#define TIMER_CC_CV_EN (1U << 3)

static int read8(rpp_power_reg_read_fn read_reg, void *context, rpp_u8 reg,
		 rpp_u8 *value)
{
	return read_reg(context, reg, value);
}

static int read_be16(rpp_power_reg_read_fn read_reg, void *context,
		     rpp_u8 reg, rpp_u16 *value)
{
	rpp_u8 high, low;
	int ret;

	ret = read8(read_reg, context, reg, &high);
	if (ret)
		return ret;
	ret = read8(read_reg, context, reg + 1, &low);
	if (ret)
		return ret;
	*value = ((rpp_u16)high << 8) | low;
	return 0;
}

int rpp_power_convert_voltage(rpp_u16 adc, rpp_u16 vcalib0,
			      rpp_u16 vcalib1, rpp_s32 *voltage_uv)
{
	rpp_s64 k, value;

	if (!voltage_uv || vcalib1 <= vcalib0)
		return -EINVAL;

	/* Same documented BSP-derived two-point transform used by Linux. */
	k = ((rpp_s64)(4025 - 2300) * 1000) / (vcalib1 - vcalib0);
	value = k * adc + (rpp_s64)4025000 - k * vcalib1;
	if (value < 2000000 || value > 6000000)
		return -ERANGE;
	*voltage_uv = (rpp_s32)value;
	return 0;
}

int rpp_power_convert_current(rpp_s16 adc, rpp_u32 divisor,
			      rpp_s32 *current_ua)
{
	rpp_s64 value;

	if (!current_ua || !divisor)
		return -EINVAL;
	value = (rpp_s64)adc * 172 / divisor;
	if (value < -10000000 || value > 10000000)
		return -ERANGE;
	*current_ua = (rpp_s32)value;
	return 0;
}

int rpp_power_decode_charge_status(rpp_u8 reg,
				   enum rpp_charge_state *state)
{
	if (!state)
		return -EINVAL;
	*state = (enum rpp_charge_state)((reg & CHRG_STATUS_STATE_MASK) >> 4);
	return 0;
}

static int decode_charge_output(rpp_u8 reg, rpp_s32 *voltage_uv,
				rpp_s32 *current_ua)
{
	static const int currents_ua[] = {
		1000000, 1500000, 2000000, 2500000,
		2750000, 3000000, 3500000, 500000,
	};

	*voltage_uv = 4100000 + ((reg & CHRG_OUT_VOLT_MASK) >> 4) * 50000;
	*current_ua = currents_ua[reg & CHRG_OUT_CUR_MASK];
	return 0;
}

static int decode_usb_input(rpp_u8 reg, rpp_s32 *voltage_uv,
			    rpp_s32 *current_ua)
{
	static const int voltages_uv[] = {
		4000000, 4100000, 4200000, 4300000,
		4400000, 4500000, 4600000, 4700000,
	};
	static const int currents_ua[] = {
		450000, 80000, 850000, 1500000,
		1750000, 2000000, 2500000, 3000000,
	};

	*voltage_uv = voltages_uv[(reg & CHRG_IN_VLIMIT_MASK) >> 4];
	*current_ua = currents_ua[reg & CHRG_IN_ILIMIT_MASK];
	return 0;
}

int rpp_power_read_telemetry(rpp_power_reg_read_fn read_reg, void *context,
			     rpp_u32 current_divisor,
			     struct rpp_power_telemetry *t)
{
	rpp_u8 status, version;
	rpp_u16 current_bits;
	int ret;

	if (!t)
		return -EINVAL;
	memset(t, 0, sizeof(*t));
	if (!read_reg)
		return -EINVAL;
#define READ_FIELD(reg, field) do { \
	ret = read8(read_reg, context, (reg), &t->field); \
	if (ret) goto fail; \
} while (0)
	READ_FIELD(REG_CHRG_OUT, charge_out_reg);
	READ_FIELD(REG_CHRG_IN, charge_in_reg);
	READ_FIELD(REG_CHRG_TERM, charge_term_reg);
	READ_FIELD(REG_BAT_TEMP_HIGH, temperature_high_threshold);
	READ_FIELD(REG_BAT_TEMP_LOW, temperature_low_threshold);
	READ_FIELD(REG_CHRG_TIMER, charge_timer_reg);
	READ_FIELD(REG_SYS_STATUS, system_status_reg);
	READ_FIELD(REG_SYS_CONFIG0, system_config0_reg);
	READ_FIELD(REG_SYS_CONFIG1, system_config1_reg);
	READ_FIELD(REG_ON_SOURCE, on_source_reg);
	READ_FIELD(REG_CHIP_NAME, chip_name);
	ret = read8(read_reg, context, REG_CHIP_VERSION, &version);
	if (ret)
		goto fail;
	t->chip_version = version;
	ret = read8(read_reg, context, REG_CHRG_STATUS, &status);
	if (ret)
		goto fail;
	ret = read_be16(read_reg, context, REG_BAT_VOL_H, &t->voltage_adc);
	if (ret)
		goto fail;
	ret = read_be16(read_reg, context, REG_BAT_CUR_H, &current_bits);
	if (ret)
		goto fail;
	t->current_adc = current_bits & 0x8000 ?
		(rpp_s16)((rpp_s32)current_bits - 0x10000) :
		(rpp_s16)current_bits;
	ret = read_be16(read_reg, context, REG_VCALIB0_H, &t->vcalib0);
	if (ret)
		goto fail;
	ret = read_be16(read_reg, context, REG_VCALIB1_H, &t->vcalib1);
	if (ret)
		goto fail;

	if (t->chip_name != 0x81) {
		ret = -ENODEV;
		goto fail;
	}
	t->battery_present = !!(status & CHRG_STATUS_BAT_PRESENT);
	t->charger_present = !!((t->system_status_reg & SYS_STATUS_USB_INSERTED) ||
				 (status & CHRG_STATUS_USB_PRESENT));
	t->power_button_pressed = !(t->system_status_reg & SYS_STATUS_POWER_BUTTON_RELEASED);
	t->battery_overvoltage = !!(status & CHRG_STATUS_BAT_OVP);
	t->input_clamped = !!(status & CHRG_STATUS_CLAMP);
	t->usb_detected = !!(status & CHRG_STATUS_USB_PRESENT);
	t->usb_effective = !!(status & CHRG_STATUS_USB_EFFECTIVE);
	t->charger_enabled = !!(t->charge_term_reg & CHRG_EN);
	t->charger_thermal_foldback_enabled =
		!!(t->charge_out_reg & CHRG_THERMAL_FOLDBACK_EN);
	t->battery_ovp_enabled = !!(t->charge_term_reg & CHRG_BAT_OVP_EN);
	t->temperature_limits_configured =
		t->temperature_high_threshold < t->temperature_low_threshold;
	t->charge_timer_enabled = !!(t->charge_timer_reg & TIMER_CC_CV_EN);
	t->trickle_timer_enabled = !!(t->charge_timer_reg & TIMER_TRICKLE_EN);
	t->boot_from_charger = !!(t->on_source_reg & SOURCE_USB);
	t->boot_from_power_button = !!(t->on_source_reg & SOURCE_POWER_BUTTON);
	rpp_power_decode_charge_status(status, &t->charge_state);
	decode_charge_output(t->charge_out_reg, &t->charge_voltage_uv,
			     &t->charge_current_ua);
	decode_usb_input(t->charge_in_reg, &t->usb_input_voltage_uv,
			 &t->usb_input_current_ua);
	ret = rpp_power_convert_voltage(t->voltage_adc, t->vcalib0,
					t->vcalib1, &t->voltage_uv);
	if (ret)
		goto fail;
	if (current_divisor) {
		ret = rpp_power_convert_current(t->current_adc, current_divisor,
						&t->current_ua);
		if (ret)
			goto fail;
		t->current_valid = true;
	}
	t->valid = true;
	return 0;
fail:
	memset(t, 0, sizeof(*t));
	return ret;
#undef READ_FIELD
}
