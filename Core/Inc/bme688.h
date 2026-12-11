#ifndef BME688_H
#define B688_H

#include "stm32l4xx_hal.h"

int bme688_init(void);
int bme688_read(float *temperature, float *humidity);

#endif
