#ifndef LOADCELL_H
#define LOADCELL_H

#include "stm32l4xx_hal.h"

// functions for reading the load cell through the HX711
void loadCellInit(void);
HAL_StatusTypeDef loadCellRead(int32_t *value);

HAL_StatusTypeDef loadCellTare(void);
HAL_StatusTypeDef loadCellCalibrate(float known_weight);
float loadCellGetWeight(void);

#endif
