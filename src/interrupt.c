#include "header/cpu/interrupt.h"

void main_interrupt_handler(struct InterruptFrame frame) {
    switch (frame.int_number) {
        case(PIC1+IRQ1):
            keyboard_isr();
            break;
    }
}