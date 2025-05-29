#include "scheduler.h"

uint32_t current_process_idx = 0;
uint32_t next_process_idx = 0;

void activate_timer_interrupt(void) {
    __asm__ volatile("cli");
    // Setup how often PIT fire
    uint32_t pit_timer_counter_to_fire = PIT_TIMER_COUNTER;
    out(PIT_COMMAND_REGISTER_PIO, PIT_COMMAND_VALUE);
    out(PIT_CHANNEL_0_DATA_PIO, (uint8_t) (pit_timer_counter_to_fire & 0xFF));
    out(PIT_CHANNEL_0_DATA_PIO, (uint8_t) ((pit_timer_counter_to_fire >> 8) & 0xFF));

    // Activate the interrupt
    out(PIC1_DATA, in(PIC1_DATA) & ~(1 << IRQ_TIMER));
}

void pic_ack2(uint8_t irq) {
    if (irq >= 8) out(PIC2_COMMAND, PIC_ACK);
    out(PIC1_COMMAND, PIC_ACK);
}

void scheduler_init(void){
    activate_timer_interrupt();
}

__attribute__((noreturn)) void scheduler_switch_to_next_process(void){
    _process_list[current_process_idx].metadata.state = PROCESS_READY;
    
    current_process_idx = next_process_idx;

    uint32_t i = current_process_idx + 1;
    while(i != current_process_idx){
        
        if(process_manager_state._process_used[i] && _process_list[i].metadata.state == PROCESS_READY){
            next_process_idx = i;
            break;
        }
        i++;
        if(i >= PROCESS_COUNT_MAX){
            i = 0;
        }
    }

    if(i == current_process_idx){
        next_process_idx = current_process_idx;
    } else {
        next_process_idx = i;
    }

    _process_list[current_process_idx].metadata.state = PROCESS_RUNNING;
    paging_use_page_directory(_process_list[current_process_idx].context.page_directory_virtual_addr);
    pic_ack2(PIC1_OFFSET + IRQ_TIMER);
    process_context_switch(_process_list[current_process_idx].context);
}