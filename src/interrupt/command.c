#include "command.h"
#include "../framebuffer/framebuffer.h"
#include "../keyboard/keyboard.h"

int8_t putchar(char* buffer, uint32_t text_color, CP* cursor_position){
    framebuffer_write((*cursor_position).row, (*cursor_position).col, *buffer, text_color, 0x0);
    if((*cursor_position).col >= TERMINAL_WIDTH -1){
        (*cursor_position).row++;
        (*cursor_position).col = -1;
    }
    return 0;
}

int8_t puts(char* buffer, putsExtraAttribute* p, CP* cursor_position){
    for(int32_t i=0; i <(*p).count; i++){
        putchar(buffer+i, (*p).text_color, cursor_position);
        (*cursor_position).col++;
    }
    return 0;
}