#ifndef OLED_SSD1309_H
#define OLED_SSD1309_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include <stdint.h>
#include <stddef.h>

typedef enum {
    Black = 0x00,
    White = 0x01
} SSD1309_COLOR;

typedef struct {
    uint16_t CurrentX;
    uint16_t CurrentY;
    uint8_t  Initialized;
    uint8_t  DisplayOn;
} SSD1309_t;

void OLED_Write_Command(uint8_t cmd);
void OLED_Write_Data(uint8_t *buffer, size_t buff_size);
void OLED_Reset(void);
void OLED_Power_On(void);
void OLED_Update_Screen(void);
void OLED_Fill_Screen(SSD1309_COLOR color);
void OLED_Draw_Pixel(uint8_t x, uint8_t y, SSD1309_COLOR color);
char OLED_WriteChar(char ch, SSD1309_COLOR color);
char OLED_Write_String(const char *str, SSD1309_COLOR color);
void OLED_Set_Cursor(uint8_t x, uint8_t y);

void OLED_Draw_Degree(SSD1309_COLOR color);
void OLED_Draw_Rect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, SSD1309_COLOR color);
void OLED_Fill_Rect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, SSD1309_COLOR color);
void OLED_Draw_Option(const char* str, uint8_t x, uint8_t y, SSD1309_COLOR color);
void OLED_Draw_Focus_Option(const char* str, uint8_t x, uint8_t y, SSD1309_COLOR color);

#ifdef __cplusplus
}
#endif

#endif /* OLED_SSD1309_H */
