// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 OE4JHW (EasyDV)
// The HR_C7000's own clock (docs/spec/hardware-dm32.md 3.3): behind the internal I2C2, with the coin cell's supply. Every
// wait ends after WAIT_US, so a clock that doesn't answer only means that there is none.
#include "config.h"
#if CONFIG_SIDE_MENU && CONFIG_SATELLITE_TLE
#include "platform.h"
#include "hal_rtc.h"
#include "hal_time.h"

#define I2C2(o)		REG32(0x14080000u + (o))
#define I2C_CON		0x00u
#define I2C_TAR		0x04u
#define I2C_DATA_CMD	0x10u
#define I2C_SCL_HCNT	0x1Cu
#define I2C_SCL_LCNT	0x20u
#define I2C_INTR_MASK	0x30u
#define I2C_RX_TL	0x38u
#define I2C_TX_TL	0x3Cu
#define I2C_CLR_INTR	0x40u
#define I2C_ENABLE	0x6Cu
#define I2C_STATUS	0x70u
#define I2C_EN_STATUS	0x9Cu
#define I2C_START	0xA0u
#define ST_RX		0x08u	// a byte received
#define RTC_ADDR	0x70u
#define WAIT_US		2000u

enum { RTC_SEC = 0x00, RTC_MIN, RTC_HOUR, RTC_DAY_L, RTC_DAY_H, RTC_LOAD = 0x0C, RTC_CCR = 0x11, RTC_VSTAT = 0x12 };
#define CCR_RUN_LOAD	0x07u

// The day count that is written: days since 1970 and this. Other firmware counts from epochs of its own and in local
// time; its counts stay below it and are not taken for ours
#define DAY_MARK	40000u
#define DAY_FIRST	(DAY_MARK + 20454u)	// 2026-01-01
#define DAY_LAST	(DAY_MARK + 25000u)

static bool wait(uint32_t reg, uint32_t mask, uint32_t want)
{
	uint32_t t0 = hal_micros();
	while ((I2C2(reg) & mask) != want)
		if (hal_micros() - t0 > WAIT_US)
			return false;
	return true;
}

static void open_bus(void)
{
	I2C2(I2C_ENABLE) = 0;
	I2C2(I2C_CON) = 0x65u;
	I2C2(I2C_INTR_MASK) = 0x40u;
	I2C2(I2C_SCL_HCNT) = 0x61u;
	I2C2(I2C_SCL_LCNT) = 0x68u;
	I2C2(I2C_TX_TL) = 6u;
	I2C2(I2C_RX_TL) = 6u;
}

static void begin(uint8_t reg)
{
	I2C2(I2C_ENABLE) = 0;
	(void)I2C2(I2C_CLR_INTR);
	I2C2(I2C_TAR) = RTC_ADDR;
	I2C2(I2C_ENABLE) = 1u;
	I2C2(I2C_DATA_CMD) = reg;
}

static bool end(bool ok)
{
	I2C2(I2C_START) = 0;
	I2C2(I2C_ENABLE) = 0;
	return wait(I2C_EN_STATUS, 1u, 0) && ok;
}

static bool put(uint8_t reg, uint8_t v)
{
	begin(reg);
	I2C2(I2C_DATA_CMD) = v;
	I2C2(I2C_START) = 1u;
	return end(wait(I2C_STATUS, 0x05u, 0x04u));
}

static bool get(uint8_t reg, uint8_t *v)
{
	for (int i = 0; i < 16 && (I2C2(I2C_STATUS) & ST_RX); i++)
		(void)I2C2(I2C_DATA_CMD);
	begin(reg);
	I2C2(I2C_DATA_CMD) = 0x100u;
	I2C2(I2C_START) = 1u;
	bool ok = wait(I2C_STATUS, ST_RX, ST_RX);
	if (ok)
		*v = (uint8_t)I2C2(I2C_DATA_CMD);
	return end(ok);
}

bool hal_rtc_get(uint32_t *utc_s)
{
	uint8_t r[5], again = 0;
	open_bus();
	for (int n = 0; n < 3; n++) {
		for (uint8_t i = 0; i < 5; i++)
			if (!get((uint8_t)(RTC_SEC + i), &r[i]))
				return false;
		if (!get(RTC_SEC, &again))
			return false;
		if (again < r[0])
			continue;	// a minute began in between
		uint32_t day = r[3] | (uint32_t)r[4] << 8;
		if (r[0] > 59u || r[1] > 59u || r[2] > 23u || day < DAY_FIRST || day > DAY_LAST)
			return false;
		*utc_s = (day - DAY_MARK) * 86400u + r[2] * 3600u + r[1] * 60u + r[0];
		return true;
	}
	return false;
}

bool hal_rtc_set(uint32_t utc_s)
{
	uint32_t day = utc_s / 86400u + DAY_MARK, s = utc_s % 86400u;
	if (day < DAY_FIRST || day > DAY_LAST)
		return false;
	const uint8_t v[5] = { (uint8_t)(s % 60u), (uint8_t)(s / 60u % 60u), (uint8_t)(s / 3600u), (uint8_t)day, (uint8_t)(day >> 8) };
	open_bus();
	bool ok = put(RTC_VSTAT, 0);
	for (uint8_t i = 0; ok && i < 5; i++)
		ok = put((uint8_t)(RTC_LOAD + i), v[i]);
	return ok && put(RTC_VSTAT, 1u) && put(RTC_CCR, CCR_RUN_LOAD);
}
#endif
