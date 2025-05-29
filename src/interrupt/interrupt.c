#include "command.h"
#include "interrupt.h"
#include "../framebuffer/portio.h"
#include "../keyboard/keyboard.h"
#include "../gdt/gdt.h"
#include "../filesystem/ext2.h"
#include "../framebuffer/framebuffer.h"
#include "../stdlib/string.h"

void io_wait(void) {
    out(0x80, 0);
}

void pic_ack(uint8_t irq) {
    if (irq >= 8) out(PIC2_COMMAND, PIC_ACK);
    out(PIC1_COMMAND, PIC_ACK);
}

void pic_remap(void) {
    // Starts the initialization sequence in cascade mode
    out(PIC1_COMMAND, ICW1_INIT | ICW1_ICW4); 
    io_wait();
    out(PIC2_COMMAND, ICW1_INIT | ICW1_ICW4);
    io_wait();
    out(PIC1_DATA, PIC1_OFFSET); // ICW2: Master PIC vector offset
    io_wait();
    out(PIC2_DATA, PIC2_OFFSET); // ICW2: Slave PIC vector offset
    io_wait();
    out(PIC1_DATA, 0x04); // ICW3: tell Master PIC, slave PIC at IRQ2 (0000 0100)
    io_wait();
    out(PIC2_DATA, 0x02); // ICW3: tell Slave PIC its cascade identity (0000 0010)
    io_wait();

    out(PIC1_DATA, ICW4_8086);
    io_wait();
    out(PIC2_DATA, ICW4_8086);
    io_wait();

    // Disable all interrupts
    out(PIC1_DATA, PIC_DISABLE_ALL_MASK);
    out(PIC2_DATA, PIC_DISABLE_ALL_MASK);

}

// activating keyboard interruprt
void activate_keyboard_interrupt(void) {
    out(PIC1_DATA, in(PIC1_DATA) & ~(1 << IRQ_KEYBOARD));
}

struct TSSEntry _interrupt_tss_entry = { 
    .ss0  = GDT_KERNEL_DATA_SEGMENT_SELECTOR, 
}; 
 
void set_tss_kernel_current_stack(void) { 
    uint32_t stack_ptr; 
    // Reading base stack frame instead esp 
    __asm__ volatile ("mov %%ebp, %0": "=r"(stack_ptr) : /* <Empty> */); 
    // Add 8 because 4 for ret address and other 4 is for stack_ptr variable 
    _interrupt_tss_entry.esp0 = stack_ptr + 8;  
} 

void syscall(struct InterruptFrame frame) { 
    switch (frame.cpu.general.eax) { 
        case 0: 
            *((int8_t*) frame.cpu.general.ecx) = read( 
                *(struct EXT2DriverRequest*) frame.cpu.general.ebx 
            ); 
            break; 
        case 1:
            *((int8_t*) frame.cpu.general.ecx) = read_directory(
                (struct EXT2DriverRequest*) frame.cpu.general.ebx
            );   
            break;
        case 2:
            *((int8_t*) frame.cpu.general.ecx) = write(
                (struct EXT2DriverRequest*) frame.cpu.general.ebx
            );
            break;
        case 3:
            *((int8_t*) frame.cpu.general.ecx) = delete(
                *(struct EXT2DriverRequest*) frame.cpu.general.ebx
            );
            break;
        case 4: 
            // get_keyboard_buffer((char*) frame.cpu.general.ebx); 
            char temp_buf = 0;
            get_keyboard_buffer(&temp_buf);
            // Store result in a register or return it somehow
            *((char*) frame.cpu.general.ebx) = temp_buf;
            break; 
        case 5:
            putchar(
                (char*) frame.cpu.general.ebx,
                frame.cpu.general.ecx,
                (CP*) frame.cpu.general.edx
            );
            break;
        case 6: 
            puts( 
                (char*) frame.cpu.general.ebx, 
                (putsAttribute*) frame.cpu.general.ecx, 
                (CP*) frame.cpu.general.edx
            );
            break; 
        case 7:  
            keyboard_state_activate(); 
            break; 
        case 8:
            move_text_cursor(
                frame.cpu.general.ebx,
                frame.cpu.general.ecx,
                frame.cpu.general.edx
            );
            break;
        case 9:
            clear_screen();
            break;
        case 10:
            *((uint16_t*) frame.cpu.general.ebx) = get_cursor_position();
            break;
        case 11:
            // to get entry name
            void *user_entry_ptr = (void*)frame.cpu.general.ebx;
            char **user_result_name_ptr_location = (char**)frame.cpu.general.ecx;
            char *name_pointer_in_userspace = get_entry_name(user_entry_ptr);
            if(user_result_name_ptr_location != NULL){
                *user_result_name_ptr_location = name_pointer_in_userspace;
            }
            break;
        case 12:
            {
                struct EXT2RenameOrMoveRequest user_request_params_copy;
                struct EXT2RenameOrMoveRequest *user_request_ptr = (struct EXT2RenameOrMoveRequest*) frame.cpu.general.ebx;
                int8_t *user_retcode_ptr = (int8_t*) frame.cpu.general.ecx;

                if (user_request_ptr == NULL || user_retcode_ptr == NULL) {
                    if (user_retcode_ptr != NULL) *user_retcode_ptr = -1; 
                    break;
                }
                
                memcpy(&user_request_params_copy, user_request_ptr, sizeof(struct EXT2RenameOrMoveRequest));

                *user_retcode_ptr = ext2_rename_or_move(
                    user_request_params_copy.old_parent_inode_num,
                    user_request_params_copy.old_name,
                    user_request_params_copy.old_name_len,
                    user_request_params_copy.new_parent_inode_num,
                    user_request_params_copy.new_name,
                    user_request_params_copy.new_name_len
                );
            }
            break;
        case 13:
            break;
        case 14:
            break;
        case 15:
            break;
    } 
} 


void main_interrupt_handler(struct InterruptFrame frame) {
    switch (frame.int_number) {
        case PAGE_FAULT:
            __asm__("hlt");
            break;
        case(PIC1+IRQ_KEYBOARD):
            keyboard_isr();
            pic_ack(IRQ_KEYBOARD);
            break;
        case(SYSCALL): // System call interrupt
            syscall(frame);
            break;
        default:
            framebuffer_write(40, 0, frame.int_number, 0xF, 0);
            break;
    }
}