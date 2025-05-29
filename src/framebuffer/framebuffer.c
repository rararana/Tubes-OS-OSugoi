#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "../stdlib/string.h"
#include "../framebuffer/framebuffer.h"
#include "../framebuffer/portio.h"

#define TERMINAL_WIDTH 80


uint8_t cursor_row = 0;
uint8_t cursor_col = 0;

void framebuffer_set_cursor(uint8_t r, uint8_t c) {
    // TODO : Implement
    uint16_t pos = r * TERMINAL_WIDTH + c;

	out(CURSOR_PORT_CMD, 0x0F);
	out(CURSOR_PORT_DATA, (uint8_t) (pos & 0xFF));
	out(CURSOR_PORT_CMD, 0x0E);
	out(CURSOR_PORT_DATA, (uint8_t) ((pos >> 8) & 0xFF));

    cursor_row = r; // changed dulu gk ada
    cursor_col = c;
}

void framebuffer_write(uint8_t row, uint8_t col, char c, uint8_t fg, uint8_t bg) {
    // TODO : Implement
    uint16_t attrib = (bg << 4) | (fg & 0x0F);
    volatile uint16_t * where;
    where = (volatile uint16_t *)FRAMEBUFFER_MEMORY_OFFSET + (row * TERMINAL_WIDTH + col) ;
    *where = ((uint16_t) c) | (((uint16_t) attrib) << 8); // changed
}

void framebuffer_write_string(uint8_t row, uint8_t col, const char* str, uint8_t fg, uint8_t bg) {
    uint8_t current_row = row;
    uint8_t current_col = col;
    
    for (int i = 0; str[i] != '\0'; i++) {
        if (str[i] == '\n') {
            current_row++;
            current_col = 0;
        } else {
            framebuffer_write(current_row, current_col, str[i], fg, bg);
            current_col++;
            
            // Handle line wrapping
            if (current_col >= TERMINAL_WIDTH) {
                current_col = 0;
                current_row++;
            }
        }
        
        // Handle screen overflow (optional - you might want to scroll instead)
        if (current_row >= TERMINAL_HEIGHT) {
            break;
        }
    }
}

void framebuffer_clear(void) {
    // TODO : Implement
    uint16_t* framebuffer = (uint16_t*) FRAMEBUFFER_MEMORY_OFFSET;
    uint16_t empty_cell = ((uint16_t) 0x00 | ((uint16_t) 0x07 << 8));  // 0x00 (empty character) and 0x07 (light gray text on black background)

    // Clear the screen by setting each framebuffer cell to empty with the default color
    for (int i = 0; i < 80 * 25; i++) {  // 80 columns x 25 rows = 2000 cells
        framebuffer[i] = empty_cell;  // Set all cells to empty with default color
    }

    framebuffer_set_cursor(0, 0); // changed dulu gk ada
}

uint16_t framebuffer_get_cursor_position(void) {
    uint16_t pos = 0;
    out(CURSOR_PORT_CMD, 0x0F);
    pos |= in(CURSOR_PORT_DATA);
    out(CURSOR_PORT_CMD, 0x0E);
    pos |= ((uint16_t)in(CURSOR_PORT_DATA)) << 8;
    return pos;
}

// New function to scroll the terminal content up by one line
void framebuffer_scroll(void) {
    volatile uint16_t *framebuffer = (volatile uint16_t *)FRAMEBUFFER_MEMORY_OFFSET;
    uint16_t empty_cell_char = ' '; // Character for empty cell
    // Default attribute: black background (0), light grey foreground (7)
    uint8_t default_fg = 0x7;
    uint8_t default_bg = 0x0;
    uint16_t default_attrib_val = (default_bg << 4) | (default_fg & 0x0F);
    uint16_t empty_cell = ((uint16_t) empty_cell_char) | (((uint16_t) default_attrib_val) << 8);

    // Move all lines up by one
    // from row 1 to TERMINAL_HEIGHT-1 -> copy to row 0 to TERMINAL_HEIGHT-2
    for (int r = 0; r < TERMINAL_HEIGHT - 1; ++r) {
        for (int c = 0; c < TERMINAL_WIDTH; ++c) {
            framebuffer[r * TERMINAL_WIDTH + c] = framebuffer[(r + 1) * TERMINAL_WIDTH + c];
        }
    }

    // Clear the last line
    for (int c = 0; c < TERMINAL_WIDTH; ++c) {
        framebuffer[(TERMINAL_HEIGHT - 1) * TERMINAL_WIDTH + c] = empty_cell;
    }
}