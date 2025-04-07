#include "header/driver/keyboard.h"
#include "header/driver/framebuffer.h"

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

char keyboard_scancode_shift_to_ascii_map[256] = {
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

/* Keyboard Interrupt Service Routine */

void keyboard_isr(void) {
    uint8_t scancode = in(KEYBOARD_DATA_PORT);
    char ascii;

    // PERLU GK YA? KATA GPT GK PERLU AND TAKUT MALAH POSSIBLY BIKIN ERROR
    // SOALNYA VOID MALAH RETURN 0
    // DAN KATANYA UDH GK MUNGKIN >= 256
    // if (scancode >= 256){ return 0; } // invalid

    if (keyboard_state.keyboard_input_on){

        // when shift, ctrl is pressed, adjust keyboard state
        if (scancode == LEFT_SHIFT_MAKE_SCANCODE || scancode == RIGHT_SHIFT_MAKE_SCANCODE){
            keyboard_state.shift_on = true;
        } else if (scancode == LEFT_SHIFT_BREAK_SCANCODE || scancode == RIGHT_SHIFT_BREAK_SCANCODE){
            keyboard_state.shift_on = false;
        } else if (scancode == CTRL_MAKE_SCANCODE){
            keyboard_state.ctrl_on = true;
        } else if (scancode == CTRL_BREAK_SCANCODE){
            keyboard_state.ctrl_on = false;
        }

        // when caps is pressed, adjust keyboard state
        if (scancode == CAPSLOCK_SCANCODE){
            keyboard_state.caps_on = !keyboard_state.caps_on;
            return; 
        }
        

        // handle character
        if (keyboard_state.shift_on){
            ascii = keyboard_scancode_shift_to_ascii_map[scancode];
        } else {
            ascii = keyboard_scancode_1_to_ascii_map[scancode];
        }
        
        // adjust to upper/lower case when caps is on (adjust from shift_on)
        if (ascii >= 'a' && ascii <= 'z' && keyboard_state.caps_on){
            ascii -= 32; // to upper
        } else if (ascii >= 'A' && ascii <= 'Z'  && keyboard_state.caps_on){
            ascii += 32; // to lower
        }

        // handle arrow
        if (scancode == EXT_SCANCODE_UP){ // cursor up
            if (cursor_row > 0){
                cursor_row --;
                framebuffer_set_cursor(cursor_row, cursor_col);
            }
            return;
        } else if (scancode == EXT_SCANCODE_DOWN){ // cursor down
            if (cursor_row < TERMINAL_HEIGHT - 1){
                cursor_row ++;
                framebuffer_set_cursor(cursor_row, cursor_col);
            }
            return;
        } else if (scancode == EXT_SCANCODE_RIGHT){
            if (!(cursor_row == TERMINAL_HEIGHT - 1 && cursor_col == TERMINAL_WIDTH - 1)){
                if (cursor_col == TERMINAL_WIDTH - 1){
                    cursor_row ++; cursor_col = 0; // move to next line
                } else {
                    cursor_col ++; // move to next col
                }
                framebuffer_set_cursor(cursor_row, cursor_col);
            }
            return;
        } else if (scancode == EXT_SCANCODE_LEFT){
            if (!(cursor_row == 0 && cursor_col == 0)){
                if (cursor_col == 0){
                    cursor_row --; cursor_col = TERMINAL_WIDTH - 1; // move to prev line
                } else {
                    cursor_col --; // move to prev col
                }
                framebuffer_set_cursor(cursor_row, cursor_col);
            }
            return;
        }

        keyboard_state.keyboard_buffer = ascii;
    }
}

void keyboard_state_activate(void){
    keyboard_state.keyboard_input_on = true;
}

void keyboard_state_deactivate(void){
    keyboard_state.keyboard_input_on = false;
}

void get_keyboard_buffer(char* buf){
    if(buf != NULL){
        *buf = keyboard_state.keyboard_buffer;
        keyboard_state.keyboard_buffer = '\0'; // flush the buffer  
    }
}
