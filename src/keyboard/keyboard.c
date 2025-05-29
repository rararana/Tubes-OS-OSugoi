#include "keyboard.h"
#include "../framebuffer/framebuffer.h"
#include "../framebuffer/portio.h"

// Add an array to track the last character position in each row
uint8_t last_char_position[TERMINAL_HEIGHT]; // Stores the last character position for each row

const char keyboard_scancode_1_to_ascii_map[256] = {
      0, 0x1B, '1', '2', '3', '4', '5', '6',  '7', '8', '9',  '0',  '-', '=', '\b', '\t',
    'q',  'w', 'e', 'r', 't', 'y', 'u', 'i',  'o', 'p', '[',  ']', '\n',   0,  'a',  's',
    'd',  'f', 'g', 'h', 'j', 'k', 'l', ';', '\'', '`',   0, '\\',  'z', 'x',  'c',  'v',
    'b',  'n', 'm', ',', '.', '/',   0, '*',    0, ' ',   0,    0,    0,   0,    0,    0,
      0,    0,   0,   0,   0,   0,   0,   0,    0,   0, '-',    0,    0,   0,  '+',    0,
      0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
      0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
      0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,

      0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
      0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
      0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
      0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
      0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
      0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
      0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
      0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
};

const char keyboard_scancode_shift_to_ascii_map[256] = {
    // 0x00 - 0x0F
    0, 27, '!', '@', '#', '$', '%', '^',
    '&', '*', '(', ')', '_', '+', '\b', '\t',

    // 0x10 - 0x1F
    'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I',
    'O', 'P', '{', '}', '\n', 0, 'A', 'S',

    // 0x20 - 0x2F
    'D', 'F', 'G', 'H', 'J', 'K', 'L', ':',
    '"', '~', 0, '|', 'Z', 'X', 'C', 'V',

    // 0x30 - 0x3F
    'B', 'N', 'M', '<', '>', '?', 0, '*',
    0, ' ', 0, 0, 0, 0, 0, 0,

    // 0x40 - 0x4F
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, '-', 0, 0, 0, '+',

    // 0x50 - 0x5F
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,

    // 0x60 - 0xFF
    [0x60 ... 0xFF] = 0
};

struct KeyboardDriverState keyboard_state = {
    .read_extended_mode = false,
    .keyboard_input_on = false,
    .keyboard_buffer = '\0',
    .ctrl_on = false,
    .caps_on = false,
    .shift_on = false
};

void keyboard_init(void) {
    for (int i = 0; i < TERMINAL_HEIGHT; i++) {
        last_char_position[i] = 0;
    }
}

/* Keyboard Interrupt Service Routine */
// void keyboard_isr(void) {
//     static bool extended = false;  // status baca extended scancode prefix 0xE0
    
//     uint8_t scancode = in(KEYBOARD_DATA_PORT);
//     if (scancode == 0xE0) {      /* EXTENDED_SCANCODE_BYTE */
//         extended = true;
//         return;                  /* tunggu byte berikutnya */
//     }

//     if (extended) {
//         extended = false;

//         bool is_break = scancode & 0x80;
//         uint8_t ext_make = scancode & 0x7F;   // 0x48, 0x50, 0x4B, 0x4D
//         if (is_break) return;                 // abaikan key-up

//         switch (ext_make) {
//             case 0x48: /* ↑ */ if (cursor_row) { cursor_row--; } break;
//             case 0x50: /* ↓ */ if (cursor_row < TERMINAL_HEIGHT-1) { cursor_row++; } break;
//             case 0x4B: /* ← */
//                 if (cursor_row || cursor_col) {
//                     if (cursor_col) cursor_col--; else { cursor_row--; cursor_col = TERMINAL_WIDTH-1; }
//                 }
//                 break;
//             case 0x4D: /* → */
//                 cursor_col++;
//                 if (cursor_col >= TERMINAL_WIDTH) { cursor_col = 0; cursor_row++; }
//                 if (cursor_row >= TERMINAL_HEIGHT) { cursor_row = TERMINAL_HEIGHT - 1; }
//                 break;
//         }
//         framebuffer_set_cursor(cursor_row, cursor_col);
//         return;
//     }

//     /* ---------- KEYBOARD NORMAL (tanpa 0xE0) ---------- */

//     bool is_break = scancode & 0x80;
//     uint8_t make_code = scancode & 0x7F;

//     if (is_break) {
//         // Tombol dilepas
//         if (make_code == LEFT_SHIFT_MAKE_SCANCODE || make_code == RIGHT_SHIFT_MAKE_SCANCODE) {
//             keyboard_state.shift_on = false;
//         } else if (make_code == CTRL_MAKE_SCANCODE) {
//             keyboard_state.ctrl_on = false;
//         }
//         return;
//     }

//     // Tombol ditekan (make code)

//     // Tangani tombol modifier
//     if (make_code == LEFT_SHIFT_MAKE_SCANCODE || make_code == RIGHT_SHIFT_MAKE_SCANCODE) {
//         keyboard_state.shift_on = true;
//         return;
//     }
//     if (make_code == CTRL_MAKE_SCANCODE) {
//         keyboard_state.ctrl_on = true;
//         return;
//     }
//     if (make_code == CAPSLOCK_SCANCODE) {
//         keyboard_state.caps_on = !keyboard_state.caps_on;
//         return;
//     }

//     // Tangani arrow keys (extended scancode ditandai bit 7 set)
//     if (scancode == EXT_SCANCODE_UP) {
//         if (cursor_row > 0) {
//             cursor_row--;
//             framebuffer_set_cursor(cursor_row, cursor_col);
//         }
//         return;
//     } else if (scancode == EXT_SCANCODE_DOWN) {
//         if (cursor_row < TERMINAL_HEIGHT - 1) {
//             cursor_row++;
//             framebuffer_set_cursor(cursor_row, cursor_col);
//         }
//         return;
//     } else if (scancode == EXT_SCANCODE_LEFT) {
//         if (!(cursor_row == 0 && cursor_col == 0)) {
//             if (cursor_col == 0) {
//                 cursor_row--;
//                 cursor_col = last_char_position[cursor_row]; // Move to the last character position
//             } else {
//                 cursor_col--;
//             }
//             framebuffer_set_cursor(cursor_row, cursor_col);
//         }
//         return;
//     } else if (scancode == EXT_SCANCODE_RIGHT) {
//         if (!(cursor_row == TERMINAL_HEIGHT - 1 && cursor_col == TERMINAL_WIDTH - 1)) {
//             if (cursor_col == TERMINAL_WIDTH - 1) {
//                 cursor_row++;
//                 cursor_col = 0;
//             } else {
//                 if (cursor_col < last_char_position[cursor_row] + 1) {
//                     cursor_col++;
//                 }
//             }
//             framebuffer_set_cursor(cursor_row, cursor_col);
//         }
//         return;
//     }

//     // Tangani backspace (0x0E)
//     if (make_code == 0x0E) {
//         if (!(cursor_row == 0 && cursor_col == 0)) {
//             if (cursor_col == 0) {
//                 cursor_row--;
//                 cursor_col = last_char_position[cursor_row];
//             } else {
//                 cursor_col--;
//                 framebuffer_write(cursor_row, cursor_col, ' ', 0xF, 0x0); // Hapus karakter
//                 if (cursor_col == last_char_position[cursor_row]) {
//                     last_char_position[cursor_row] = cursor_col;
//                 }
//             }
//             framebuffer_set_cursor(cursor_row, cursor_col);
//         }
//         return;
//     }

//     // Tangani enter (newline) (0x1C)
//     if (make_code == 0x1C) {
//         last_char_position[cursor_row] = cursor_col;
//         cursor_col = 0;
//         cursor_row++;
//         if (cursor_row >= TERMINAL_HEIGHT) {
//             cursor_row = 0;
//             for (int i = 0; i < TERMINAL_HEIGHT; i++) {
//                 last_char_position[i] = 0;
//             }
//         }
//         framebuffer_set_cursor(cursor_row, cursor_col);
//         return;
//     }

//     char ascii = keyboard_state.shift_on ? keyboard_scancode_shift_to_ascii_map[make_code] : keyboard_scancode_1_to_ascii_map[make_code];

//     if (ascii == 0)
//         return;

//     if (ascii >= 'a' && ascii <= 'z') {
//         if (keyboard_state.shift_on ^ keyboard_state.caps_on)
//             ascii -= 32; // ke uppercase
//     } else if (ascii >= 'A' && ascii <= 'Z') {
//         if (!(keyboard_state.shift_on ^ keyboard_state.caps_on))
//             ascii += 32; // ke lowercase
//     }

//     if (keyboard_state.keyboard_input_on) {
//         keyboard_state.keyboard_buffer = ascii;

//         framebuffer_write(cursor_row, cursor_col, ascii, 0xF, 0x0); // tulis putih di hitam
        
//         if (cursor_col >= last_char_position[cursor_row]) {
//             last_char_position[cursor_row] = cursor_col;
//         }
        
//         cursor_col++;
//         if (cursor_col >= TERMINAL_WIDTH) {
//             cursor_col = 0;
//             cursor_row++;
//             if (cursor_row >= TERMINAL_HEIGHT) {
//                 cursor_row = 0;
//                 for (int i = 0; i < TERMINAL_HEIGHT; i++) {
//                     last_char_position[i] = 0;
//                 }
//             }
//         }
//         framebuffer_set_cursor(cursor_row, cursor_col);
//     }
// }

void keyboard_state_activate(void) {
    keyboard_state.keyboard_input_on = true;
}

void keyboard_state_deactivate(void) {
    keyboard_state.keyboard_input_on = false;
}

void get_keyboard_buffer(char* buf) {
    if(buf != NULL) {
        *buf = keyboard_state.keyboard_buffer;
        keyboard_state.keyboard_buffer = '\0'; // flush the buffer  
    }
}

void keyboard_isr(void) {
    uint16_t scancode = in(KEYBOARD_DATA_PORT);
    // TODO : Implement scancode processing
    if(keyboard_state.keyboard_input_on){
        char mapped = keyboard_scancode_1_to_ascii_map[scancode];
        keyboard_state.keyboard_buffer = mapped;
    }
    pic_ack(PIC1_OFFSET + IRQ_KEYBOARD);
}