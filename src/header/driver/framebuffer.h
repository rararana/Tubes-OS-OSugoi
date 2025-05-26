#ifndef _FRAMEBUFFER_H
#define _FRAMEBUFFER_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#define FRAMEBUFFER_MEMORY_OFFSET ((uint8_t*) 0xC00B8000) // DIUPDATE untuk paging (higher half kernel)
#define CURSOR_PORT_CMD    0x03D4
#define CURSOR_PORT_DATA   0x03D5

// can be adjusted
#define TERMINAL_HEIGHT 25
#define TERMINAL_WIDTH 80

extern uint8_t cursor_col;
extern uint8_t cursor_row;

struct CursorPosition {
    uint8_t row;
    uint8_t col;
};

struct PutsAttribute {
    unsigned int count;           // Jumlah karakter yang akan dicetak
    uint8_t text_color_attribute; // Atribut warna: 4 bit BG tinggi, 4 bit FG rendah
};

/**
 * Terminal framebuffer
 * Resolution: 80x25
 * Starting at FRAMEBUFFER_MEMORY_OFFSET,
 * - Even number memory: Character, 8-bit
 * - Odd number memory:  Character color lower 4-bit, Background color upper 4-bit
*/

/**
 * Set framebuffer character and color with corresponding parameter values.
 * More details: https://en.wikipedia.org/wiki/BIOS_color_attributes
 *
 * @param row Vertical location (index start 0)
 * @param col Horizontal location (index start 0)
 * @param c   Character
 * @param fg  Foreground / Character color
 * @param bg  Background color
 */
void framebuffer_write(uint8_t row, uint8_t col, char c, uint8_t fg, uint8_t bg);

void framebuffer_write_string(uint8_t row, uint8_t col, const char* str, uint8_t fg, uint8_t bg);

/**
 * Set cursor to specified location. Row and column starts from 0
 * 
 * @param r row
 * @param c column
*/
void framebuffer_set_cursor(uint8_t r, uint8_t c);

/**
 * Set all cell in framebuffer character to 0x00 (empty character)
 * and color to 0x07 (gray character & black background)
 * Extra note: It's allowed to use different color palette for this
 *
 */
void framebuffer_clear(void);

// void framebuffer_puts(const char* buffer, unsigned int count, uint8_t attribute_byte);

static uint8_t _framebuffer_get_attribute_at(uint8_t r, uint8_t c);

static void _scroll_terminal_up(struct CursorPosition* cp_ref);

int8_t putchar(char char_to_print, uint8_t text_color_attribute, struct CursorPosition* cp);

int8_t puts(const char* buffer, struct PutsAttribute* pa, struct CursorPosition* cp);

#endif