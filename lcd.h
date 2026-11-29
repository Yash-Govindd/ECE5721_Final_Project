
#ifndef LCD_H
#define LCD_H

#include <stdint.h>

// Initialize the LCD hardware
void LCD_Init(void);

// Clear the LCD display
void LCD_Clear(void);

// Position cursor (row 0-1, column 0-15)
void LCD_SetCursor(uint8_t row, uint8_t col);

// Display a text string
void LCD_Print(const char *text);

// Display two lines of status information
void LCD_ShowStatus(const char *line1, const char *line2);

#endif
