#include "command.h"
#include "../framebuffer/framebuffer.h"

// Helper function to handle cursor wrapping and screen scrolling
// This is called after a character is processed or cursor position is otherwise updated.
static void _internal_handle_cursor_wrap_and_scroll(CP* cp) {
    // Handle column wrapping
    if (cp->col >= TERMINAL_WIDTH) {
        cp->col = 0;
        cp->row++;
    }

    // Handle scrolling if row goes off screen
    if (cp->row >= TERMINAL_HEIGHT) {
        framebuffer_scroll(); // Scroll the screen content up
        cp->row = TERMINAL_HEIGHT - 1; // Place cursor on the new last line
    }
}

/**
 * @brief Kernel-side putchar implementation.
 *
 * Writes the character pointed to by buffer to the screen at the given cursor_position,
 * handling newlines, backspaces, wrapping, and scrolling.
 * Updates the cursor_position struct and the hardware cursor.
 *
 * @param buffer Pointer to the character to print.
 * @param text_color The color attribute (foreground in low nibble, background in high).
 * @param cursor_position Pointer to the shell's cursor position struct.
 * @return int8_t Typically 0.
 */
int8_t putchar(char* buffer, uint32_t text_color, CP* cursor_position) {
    char character_to_print = *buffer; // Dereference the pointer to get the character
    // For any printable character:
    if (cursor_position->row >= TERMINAL_HEIGHT) {
            framebuffer_scroll();
            cursor_position->row = TERMINAL_HEIGHT - 1;
    }
    if (cursor_position->col >= TERMINAL_WIDTH) {
        cursor_position->col = 0;
        cursor_position->row++;
        if (cursor_position->row >= TERMINAL_HEIGHT) {
            framebuffer_scroll();
            cursor_position->row = TERMINAL_HEIGHT - 1;
        }
    }

    framebuffer_write(cursor_position->row, cursor_position->col, character_to_print, text_color, 0x0);
    _internal_handle_cursor_wrap_and_scroll(cursor_position);
    return 0;
}

/**
 * @brief Kernel-side puts implementation.
 *
 * Writes a string to the screen using your putchar for each character.
 *
 * @param buffer Pointer to the string to print.
 * @param p Pointer to putsAttribute struct (contains count and text_color).
 * @param cursor_position Pointer to the shell's cursor position struct.
 * @return int8_t Typically 0.
 */
int8_t puts(char* buffer, putsAttribute* p, CP* cursor_position) {
    uint32_t chars_to_print = p->count;
    for (uint32_t i = 0; i < chars_to_print; i++) {
        putchar(&buffer[i], p->text_color, cursor_position);
        (*cursor_position).col++;
    }
    return 0;
}

/**
 * @brief Moves the hardware text cursor and writes a colored space at the new position.
 *
 * Sets the hardware cursor to (r, c). Then, writes a space character at (r,c)
 * using cursor_color to define the foreground and background of that space.
 *
 * @param r The target row.
 * @param c The target column.
 * @param cursor_color The VGA attribute for the space (e.g., (bg << 4) | fg).
 * @return int8_t Typically 0.
 */
int8_t move_text_cursor(uint16_t r, uint16_t c, uint32_t cursor_color) {
    framebuffer_set_cursor((uint8_t)r, (uint8_t)c);
    if (r < TERMINAL_HEIGHT && c < TERMINAL_WIDTH) {
        framebuffer_write((uint8_t)r, (uint8_t)c, ' ', cursor_color, 0x0);
    }

    return 0;
}

int8_t clear_screen() {
    framebuffer_clear(); 
    return 0;
}

uint16_t get_cursor_position(){
    return framebuffer_get_cursor_position();
}