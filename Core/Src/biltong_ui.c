#include "biltong_ui.h"
#include "drying.h"
#include <stdbool.h>
#include <math.h>

extern bool is_c;

// Constant Screen Defines
#define ROW1_Y   0
#define ROW2_Y  13
#define ROW3_Y  26
#define ROW4_Y  39
#define ROW5_Y  52

#define BAR_X    0
#define BAR_W   90
#define BAR_H   10
#define BAR_PAD  2
#define PCT_X   94
#define HUM_X   84

// Setting Screen Defines
#define NUM_OPTIONS 6
#define SET_BTN1_Y   0
#define SET_BTN2_Y  10
#define SET_BTN3_Y  20
#define SET_BTN4_Y  30
#define SET_BTN5_Y  40
#define SET_BTN6_Y  50

// Target Percentage Screen Defines
#define HEADER_Y 15
#define NUM_Y 40

char* options[] = {"Go Back", "Set Target %", "Reset Tare", "Start New Batch", "Swap Temp Unit", "Set Upright"};
uint8_t selected_option = Go_Back;

static uint8_t UI_ProgressPerc(const Biltong_Hook *hook) {
	if (hook->init_mass_g == 0 || hook->target_loss_pct == 0) {
		return 0;
	}

	// Probably won't happen, but putting this here as a just in case for overflow
	if (hook->curr_mass_g >= hook->init_mass_g) {
		return 0;
	}
	//uint32_t loss_pct = dryingGetProgress(hook->curr_mass_g);
	float progress = dryingGetProgress(hook->curr_mass_g);

	if(!isfinite(progress)){
		progress = 0;
	}

	//uint32_t loss_pct = 100 * (hook->init_mass_g - hook->curr_mass_g) / hook->init_mass_g;
	//uint32_t progress = loss_pct * 100 / hook->target_loss_pct;


	return (uint8_t)progress;
}

static void UI_FormatETA(char *buf, size_t len, int32_t eta_min) {
	if (eta_min < 0) {
		snprintf(buf, len, "ETA: learning...");
	} else if (eta_min == 0) {
		snprintf(buf, len, "ETA: DONE");
	} else if (eta_min < 60) {
		snprintf(buf, len, "ETA:%ld MIN", eta_min);
	} else if (eta_min < 24 * 60) {
		snprintf(buf, len, "ETA:%ld HRS", eta_min/60);
	} else {
		snprintf(buf, len, "ETA:%ld D,%ld HRS", eta_min/(60*24), (eta_min % (60*24))/60);
	}
}

void UI_DrawHome(const Biltong_Hook *hook, const char *status) {
    char buf[20];

    OLED_Fill_Screen(Black);

    // Row 1: Weight
    snprintf(buf, 20, "Weight: %ug", hook->curr_mass_g);
    OLED_Set_Cursor(0, ROW1_Y);
    OLED_Write_String(buf, White);

    // Row 2: Progress Bar
    uint8_t progress_perc = UI_ProgressPerc(hook);
    OLED_Draw_Rect(BAR_X, ROW2_Y, BAR_W, BAR_H, White);
    uint16_t fill_width = (BAR_W - 2 * BAR_PAD) * progress_perc / 100;
    OLED_Fill_Rect(BAR_X + BAR_PAD, ROW2_Y + BAR_PAD, fill_width,  BAR_H - 2*BAR_PAD, White);
    snprintf(buf, 20, "%u%%", progress_perc);
	OLED_Set_Cursor(PCT_X, ROW2_Y);
	OLED_Write_String(buf, White);

	// Row 3: ETA
	UI_FormatETA(buf, 20, hook->eta_min);
	OLED_Set_Cursor(0, ROW3_Y);
	OLED_Write_String(buf, White);

	// Row 4: Temp and Humidity
	snprintf(buf, 20, "%.0f", hook->temp_c);
	OLED_Set_Cursor(0, ROW4_Y);
	OLED_Write_String(buf, White);
	OLED_Draw_Degree(White);
	if (is_c){
		OLED_WriteChar('C', White);
	}
	else{
		OLED_WriteChar('F', White);
	}

	snprintf(buf, 20, "%.0f%%", hook->hum_pct);
	OLED_Set_Cursor(HUM_X, ROW4_Y);
	OLED_Write_String(buf, White);

	// Row 5: Status bar for when hook isn't stable
	if (status && status[0]) {
		OLED_Set_Cursor(0, ROW5_Y);
		OLED_Write_String(status, White);
	}

    OLED_Update_Screen();
}

// Settings Page Methods

void UI_DrawSettings(void) {

	OLED_Fill_Screen(Black);

	for (int i = Go_Back; i <= Set_Upright; i++) {
		if (i == selected_option) {
			OLED_Draw_Focus_Option(options[i], 0, 10 * i, White);
		} else {
			OLED_Draw_Option(options[i], 0, 10 * i, White);
		}
	}

    OLED_Update_Screen();
}

void UI_UpdateSelectedOption(int32_t selected_option_diff) {
	if (selected_option_diff < 0) {
		if ((-selected_option_diff) > selected_option) {
			selected_option = selected_option + (NUM_OPTIONS + selected_option_diff);
		} else {
			selected_option += selected_option_diff;
		}
	} else {
		selected_option = (selected_option + selected_option_diff) % NUM_OPTIONS;
	}

	UI_DrawSettings();
}

uint8_t UI_GetSelectedOption(void) {
	return selected_option;
}

// Target Percentage Page Methods
void UI_DrawTargetPercentage(uint32_t curr_target_percentage) {
	OLED_Fill_Screen(Black);

	OLED_Set_Cursor(0, HEADER_Y);
	OLED_Write_String("Draw Target %", White);

	char buf[5];
	OLED_Set_Cursor(50, NUM_Y);
	snprintf(buf, 5, "%ld", curr_target_percentage);
	OLED_Write_String(buf, White);

    OLED_Update_Screen();
}
