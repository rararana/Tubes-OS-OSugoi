#include "header/cpu/idt.h"

struct InterruptDescriptorTable _idt;
struct IDTR _idt_idtr;

void set_interrupt_gate(uint8_t int_vector, void *handler_address, uint16_t gdt_seg_selector, uint8_t privilege) {
    uint32_t handler = (uint32_t) handler_address;
    _idt.table[int_vector].offset_low = (uint16_t) (handler & 0xFFFF);
    _idt.table[int_vector].segment = gdt_seg_selector;
    _idt.table[int_vector]._reserved = 0;
    _idt.table[int_vector].type_attr = (1 << 7) | (privilege << 5) | (0x0E);
    _idt.table[int_vector].offset_high = (uint16_t) ((handler >> 16) & 0xFFFF);
}

void idt_initialize(void) {
    for (int i = 0; i < ISR_STUB_TABLE_LIMIT; i++) {
        set_interrupt_gate(i, isr_stub_table[i], 0x08, 0); 
    }
    _idt_idtr.limit = sizeof(struct InterruptDescriptorTable) - 1;
    _idt_idtr.base = (uint32_t)&_idt;
    asm volatile("lidt %0" : : "m" (_idt_idtr));
}