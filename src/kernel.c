#include <stdint.h>
#include "header/cpu/gdt.h"
#include "header/driver/framebuffer.h"
#include "header/kernel-entrypoint.h"
#include "header/cpu/interrupt.h"
#include "header/cpu/idt.h"
#include "header/driver/keyboard.h"
#include "header/driver/disk.h"
#include "header/driver/ext2.h"
#include <stdbool.h>

// Buffer for read operations
// char read_buffer[256];
// char write_message[] = " hello back to sister";

void kernel_setup(void) {
    // Initialize system components
    load_gdt(&_gdt_gdtr);
    pic_remap();
    initialize_idt();
    activate_keyboard_interrupt();
    framebuffer_clear();
    framebuffer_set_cursor(0, 0);
   
    keyboard_state_activate();
    
    // Test EXT2 filesystem functions
    // test_ext2_filesystem();

    create_ext2();
    
    // Infinite loop to keep the kernel running
    while (true);
}