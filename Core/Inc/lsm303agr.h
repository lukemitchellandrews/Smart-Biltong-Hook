#ifndef LSM303AGR_H
#define LSM303AGR_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include <stdint.h>

typedef struct {
    float X;
    float Y;
    float Z;
} Accel_Reading;

// Driver Methods
HAL_StatusTypeDef LSM_303AGR_Init(void);

HAL_StatusTypeDef LSM_303AGR_ReadXYZ(Accel_Reading* Reading);

void accel_update(void);

uint8_t is_accel_still(void);

uint8_t is_accel_upright(void);

void recalibrate_upright(void);

#ifdef __cplusplus
}
#endif

#endif
