#include "header/driver/syscall-command.h"
#include "header/driver/framebuffer.h"

static int VGA_WIDTH = 80;

int8_t syscall_putchar(char* buffer, uint32_t text_color, CursorPosition* cursor_position){
    framebuffer_write((*cursor_position).row, (*cursor_position).col, *buffer, text_color, 0x0);
    if((*cursor_position).col >= VGA_WIDTH -1){
        (*cursor_position).row++;
        (*cursor_position).col = -1;
    }
    return 0;
}

int8_t syscall_puts(char* buffer, PutsAttribute* p, CursorPosition* cursor_position){
    for(uint32_t i=0; i<(*p).count; i++){
        syscall_putchar(buffer+i, (*p).text_color, cursor_position);
        (*cursor_position).col++;
    }
    return 0;
}