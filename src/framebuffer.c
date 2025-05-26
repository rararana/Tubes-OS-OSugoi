#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "header/driver/framebuffer.h"
#include "header/stdlib/string.h"
#include "header/cpu/portio.h"

static int VGA_WIDTH = 80;

uint8_t cursor_row = 0;
uint8_t cursor_col = 0;

void framebuffer_set_cursor(uint8_t r, uint8_t c) {
    // TODO : Implement
    uint16_t pos = r * VGA_WIDTH + c;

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
    where = (volatile uint16_t *)FRAMEBUFFER_MEMORY_OFFSET + (row * VGA_WIDTH + col) ;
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
            if (current_col >= VGA_WIDTH) {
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


// void framebuffer_puts(const char* buffer, unsigned int count, uint8_t attribute_byte) {
//     uint8_t fg_color = attribute_byte & 0x0F;
//     uint8_t bg_color = (attribute_byte >> 4) & 0x0F;
//     const uint8_t TAB_WIDTH_SPACES = 4;

//     for (unsigned int i = 0; i < count; ++i) {
//         char current_char = buffer[i];

//         if (cursor_row >= TERMINAL_HEIGHT) {
//             // Jika kursor di luar batas bawah, reset ke baris terakhir
//             // Implementasi ini tidak melakukan scrolling.
//             // Anda mungkin ingin menambahkan scrolling atau clear screen di sini jika diperlukan.
//             cursor_row = TERMINAL_HEIGHT - 1;
//             cursor_col = 0;
//         }

//         if (current_char == '\n') {
//             cursor_row++;
//             cursor_col = 0;
//         } else if (current_char == '\r') {
//             cursor_col = 0;
//         } else if (current_char == '\t') {
//             for (uint8_t s = 0; s < TAB_WIDTH_SPACES; ++s) {
//                 if (cursor_col >= TERMINAL_WIDTH) {
//                     cursor_row++;
//                     cursor_col = 0;
//                     if (cursor_row >= TERMINAL_HEIGHT) {
//                         cursor_row = TERMINAL_HEIGHT - 1; // Tetap di baris terakhir
//                         // Tidak ada scrolling
//                     }
//                 }
//                 if (cursor_row < TERMINAL_HEIGHT) { // Hanya tulis jika di dalam batas
//                     framebuffer_write(cursor_row, cursor_col, ' ', fg_color, bg_color);
//                 }
//                 cursor_col++;
//             }
//         } else { // Karakter yang dapat dicetak
//             if (cursor_col >= TERMINAL_WIDTH) {
//                 cursor_row++;
//                 cursor_col = 0;
//                 if (cursor_row >= TERMINAL_HEIGHT) {
//                      cursor_row = TERMINAL_HEIGHT - 1; // Tetap di baris terakhir
//                      // Tidak ada scrolling
//                 }
//             }
//             if (cursor_row < TERMINAL_HEIGHT) { // Hanya tulis jika di dalam batas
//                 framebuffer_write(cursor_row, cursor_col, current_char, fg_color, bg_color);
//             }
//             cursor_col++;
//         }
//     }

//     // Pastikan kursor tidak melebihi batas setelah loop
//     if (cursor_row >= TERMINAL_HEIGHT) {
//         cursor_row = TERMINAL_HEIGHT - 1;
//     }
//     if (cursor_col >= TERMINAL_WIDTH) {
//         // Jika kolom melebihi batas di akhir, pindah ke baris baru jika memungkinkan
//         // atau tetap di kolom terakhir baris terakhir.
//         if (cursor_row < TERMINAL_HEIGHT -1) {
//             cursor_row++;
//             cursor_col = 0;
//         } else {
//             cursor_col = TERMINAL_WIDTH -1;
//         }
//     }


//     framebuffer_set_cursor(cursor_row, cursor_col);
// }

static uint8_t _framebuffer_get_attribute_at(uint8_t r, uint8_t c) {
    if (r >= TERMINAL_HEIGHT || c >= TERMINAL_WIDTH) {
        return 0;
    }
    uint8_t* fb_mem = FRAMEBUFFER_MEMORY_OFFSET;
    return fb_mem[2 * (r * TERMINAL_WIDTH + c) + 1];
}

static void _scroll_terminal_up(struct CursorPosition* cp_ref) {
    // Pindahkan semua baris satu ke atas
    for (uint8_t r = 0; r < TERMINAL_HEIGHT - 1; ++r) {
        for (uint8_t c = 0; c < TERMINAL_WIDTH; ++c) {
            char char_to_move = _framebuffer_get_char_at(r + 1, c);
            uint8_t attr_to_move = _framebuffer_get_attribute_at(r + 1, c);
            uint8_t fg_scroll = attr_to_move & 0x0F;
            uint8_t bg_scroll = (attr_to_move >> 4) & 0x0F;
            framebuffer_write(r, c, char_to_move, fg_scroll, bg_scroll);
        }
    }

    uint8_t default_fg = 0x07; // Abu-abu
    uint8_t default_bg = 0x00; // Hitam
    for (uint8_t c = 0; c < TERMINAL_WIDTH; ++c) {
        framebuffer_write(TERMINAL_HEIGHT - 1, c, ' ', default_fg, default_bg);
    }
    if (cp_ref) {
      cp_ref->row = TERMINAL_HEIGHT - 1;
    }
}

int8_t putchar(char char_to_print, uint8_t text_color_attribute, struct CursorPosition* cp) {
    if (!cp) {
        return -1;
    }

    uint8_t fg_color = text_color_attribute & 0x0F;
    uint8_t bg_color = (text_color_attribute >> 4) & 0x0F;
    const uint8_t TAB_SPACES = 4;

    if (cp->row >= TERMINAL_HEIGHT) {
        _scroll_terminal_up(cp);
    }

    if (char_to_print == '\n') {
        cp->row++;
        cp->col = 0;
    } else if (char_to_print == '\r') {
        cp->col = 0;
    } else if (char_to_print == '\t') {
        for (uint8_t s = 0; s < TAB_SPACES; ++s) {
            if (cp->col >= TERMINAL_WIDTH) {
                cp->row++;
                cp->col = 0;
            }
            if (cp->row >= TERMINAL_HEIGHT) {
                _scroll_terminal_up(cp);
            }
            framebuffer_write(cp->row, cp->col, ' ', fg_color, bg_color);
            cp->col++;
        }
    } else { 
        if (cp->col >= TERMINAL_WIDTH) {
            cp->row++;
            cp->col = 0;
        }

        if (cp->row >= TERMINAL_HEIGHT) {
           _scroll_terminal_up(cp); 
        }
        framebuffer_write(cp->row, cp->col, char_to_print, fg_color, bg_color);
        cp->col++; 
    }

    if (cp->row >= TERMINAL_HEIGHT) {
        _scroll_terminal_up(cp); 
    }

    return 0;
}

int8_t puts(const char* buffer, struct PutsAttribute* pa, struct CursorPosition* cp) {
    if (!buffer || !pa || !cp) return -1;
    
    for (unsigned int i = 0; i < pa->count; i++) {
        putchar(buffer[i], pa->text_color_attribute, cp);
    }

    return 0;
}