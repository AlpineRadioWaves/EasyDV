// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 OE4JHW (EasyDV)
// A clock chip or block that runs on while the radio is off (CONFIG_SIDE_MENU with CONFIG_SATELLITE_TLE).
#ifndef HAL_RTC_H
#define HAL_RTC_H

#include <stdbool.h>
#include <stdint.h>

// UTC in seconds since 1970. get: false when the clock doesn't answer or was never set by hal_rtc_set. One task only
bool hal_rtc_get(uint32_t *utc_s);
bool hal_rtc_set(uint32_t utc_s);

#endif
