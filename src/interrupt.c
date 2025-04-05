#include "src/header/cpu/interrupt.h"
#include "src/header/driver/keyboard.h"

void main_interrupt_handler(struct InterruptFrame frame) {
    switch (frame.int_number) {
        // ...

        // if keyboard is used, call keyboard_isr()
        case (PIC1_OFFSET + IRQ_KEYBOARD){
            keyboard_isr();
            break;
        }
    }
}


// activating keyboard interruprt
void activate_keyboard_interrupt(void) {
    out(PIC1_DATA, in(PIC1_DATA) & ~(1 << IRQ_KEYBOARD));
}
