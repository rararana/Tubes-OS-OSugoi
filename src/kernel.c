#include <stdint.h>
#include "header/cpu/gdt.h"
#include "header/text/framebuffer.h"
#include "header/kernel-entrypoint.h"
#include "header/cpu/interrupt.h"
#include <stdbool.h>

void kernel_setup(void) {
    // uint16_t* framebuffer = (uint16_t*) FRAMEBUFFER_MEMORY_OFFSET;
    // uint16_t empty_cell = (0x00 | (0x07 << 8));  // 0x00 (empty character) and 0x07 (light gray text on black background)

    // // Clear the screen by setting each framebuffer cell to empty with the default color
    // for (int i = 0; i < 80 * 25; i++) {  // 80 columns x 25 rows = 2000 cells
    //     framebuffer[i] = empty_cell;  // Set all cells to empty with default color
    // }

    //TEST FRAME BUFFER
    // framebuffer_clear();
    // framebuffer_write(3, 8,  'H', 0, 0xF);
    // framebuffer_write(3, 9,  'a', 0, 0xF);
    // framebuffer_write(3, 10, 'i', 0, 0xF);
    // framebuffer_write(3, 11, '!', 0, 0xF);
    // framebuffer_set_cursor(3, 10);
    // while (true);

    //TEST IDT
    load_gdt(&_gdt_gdtr);
    while (true) b += 1;

    // Call initialize_idt()

    activate_keyboard_interrupt();
    pic_remap();
    initialize_idt();
    framebuffer_clear();
    framebuffer_set_cursor(0, 0);
    __asm__("int $0x4");
    while (true);   
}