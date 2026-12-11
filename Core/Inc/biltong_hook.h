#ifndef BILTONG_HOOK_H
#define BILTONG_HOOK_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include <stdint.h>

typedef struct {
    uint16_t init_mass_g;      
    uint16_t curr_mass_g;      
    uint8_t  target_loss_pct;  
    int32_t  eta_min;         
    float    temp_c;
    float    hum_pct;
} Biltong_Hook;

#ifdef __cplusplus
}
#endif

#endif