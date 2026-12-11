#ifndef BILTONG_UI_H
#define BILTONG_UI_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include "biltong_hook.h"
#include "oled_ssd1309.h"
#include <stdint.h>
#include <stdio.h>

typedef enum {
	Go_Back = 0x00,
    Set_Target_Percentage = 0x01,
	Reset_Tare = 0x02,
	Start_New_Batch = 0x03,
	Swap_Temp_Unit = 0x04,
	Set_Upright = 0x05,
} SETTINGS_OPTIONS;

typedef enum {
	Home_Page = 0x00,
    Settings_Page = 0x01,
	Target_Page = 0x02
} PAGES;

// Driver Methods
void UI_DrawHome(const Biltong_Hook *h, const char *status);

void UI_DrawSettings(void);

void UI_UpdateSelectedOption(int32_t selected_option);

uint8_t UI_GetSelectedOption(void);

void UI_DrawTargetPercentage(uint32_t curr_target_percentage);

#ifdef __cplusplus
}
#endif

#endif
