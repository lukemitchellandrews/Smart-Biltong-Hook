#ifndef ENCODER_EC11_H
#define ENCODER_EC11_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>

/* Structs ------------------------------------------------------------------*/
typedef struct {
    int32_t steps;
    bool    short_press;
    bool    long_press;
} Encoder_Event;

/* Driver Methods ------------------------------------------------------------------*/
HAL_StatusTypeDef SEESAW_Init(void);

int32_t encoder_GetDiff(void);

int32_t encoder_get_pos(void);

bool encoder_pressed(void);

void encoder_ReadIntFlags(void);

Encoder_Event encoder_poll(bool int_fired);

#ifdef __cplusplus
}
#endif

#endif
