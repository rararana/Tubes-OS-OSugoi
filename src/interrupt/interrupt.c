#include "command.h"
#include "interrupt.h"
#include "../framebuffer/portio.h"
#include "../keyboard/keyboard.h"
#include "../gdt/gdt.h"
#include "../filesystem/ext2.h"
#include "../framebuffer/framebuffer.h"
#include "../stdlib/string.h"
#include "../clock/cmos.h"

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
        case 13: // Asumsi 13 adalah nomor syscall untuk EXIT
            {
                // uint32_t exit_code = frame.cpu.general.ebx; // Ambil exit code dari ebx
                // struct ProcessControlBlock *current_pcb = process_get_current_running_pcb_pointer();
                if (current_process_idx < PROCESS_COUNT_MAX && process_manager_state._process_used[current_process_idx] ) {
                    uint32_t pid_to_terminate = _process_list[current_process_idx].metadata.pid;
                    process_destroy(pid_to_terminate);
                }
                // PENTING: Setelah proses saat ini dihentikan,
                // kita tidak bisa kembali ke sana. Kita HARUS memanggil scheduler
                // untuk menjalankan proses lain.
                scheduler_switch_to_next_process(); // Fungsi ini adalah noreturn
            }
            break;
        case 14: // Syscall untuk Execute Program
            {
                char* user_filename_ptr = (char*)frame.cpu.general.ebx;
                int32_t* user_pid_result_ptr = (int32_t*)frame.cpu.general.ecx;
                uint32_t parent_inode_from_user = frame.cpu.general.edx; // Inode CWD dari shell

                char kernel_filename_buffer[PROCESS_NAME_LENGTH_MAX + 1];
                int32_t creation_status = PROCESS_CREATE_FAIL_INVALID_ENTRYPOINT;

                if (user_filename_ptr == NULL || user_pid_result_ptr == NULL || parent_inode_from_user == 0) {
                    if (user_pid_result_ptr != NULL) *user_pid_result_ptr = PROCESS_CREATE_FAIL_INVALID_ENTRYPOINT;
                    goto exec_end_case14_v2;
                }

                uint32_t name_len = 0;
                for (name_len = 0; name_len < PROCESS_NAME_LENGTH_MAX; ++name_len) {
                    // TODO: Implementasikan cara aman untuk membaca dari user_filename_ptr[name_len]
                    kernel_filename_buffer[name_len] = user_filename_ptr[name_len]; 
                    if (user_filename_ptr[name_len] == '\0') break;
                    if (user_filename_ptr[name_len] == '/') { 
                        *user_pid_result_ptr = PROCESS_CREATE_FAIL_INVALID_ENTRYPOINT;
                        goto exec_end_case14_v2;
                    }
                }
                kernel_filename_buffer[name_len] = '\0';

                if (name_len == 0 || name_len >= PROCESS_NAME_LENGTH_MAX) {
                     *user_pid_result_ptr = PROCESS_CREATE_FAIL_INVALID_ENTRYPOINT;
                     goto exec_end_case14_v2;
                }

                struct EXT2DriverRequest exec_fs_request_internal;
                memset(&exec_fs_request_internal, 0, sizeof(struct EXT2DriverRequest));
                
                exec_fs_request_internal.parent_inode = parent_inode_from_user; 
                exec_fs_request_internal.name         = kernel_filename_buffer;
                exec_fs_request_internal.name_len     = name_len; 
                exec_fs_request_internal.buf          = (uint8_t*)0x0;        
                exec_fs_request_internal.buffer_size  = 0x100000;   
                exec_fs_request_internal.is_directory = false;

                creation_status = process_create_user_process(exec_fs_request_internal);
                
                if (creation_status == PROCESS_CREATE_SUCCESS) {
                    *user_pid_result_ptr = 0; // Sukses (idealnya PID, tapi 0 untuk sekarang)
                } else {
                    *user_pid_result_ptr = creation_status; 
                }
            }
exec_end_case14_v2:
            break;
        case 15:
            {
                uint32_t operation_or_index = frame.cpu.general.ebx;

                if (operation_or_index == 0xFFFFFFFF) { // Sub-operasi: Dapatkan jumlah proses
                    uint32_t* user_process_count_ptr = (uint32_t*)frame.cpu.general.ecx;
                    // PENTING: Validasi pointer sebelum menulis
                    if (user_process_count_ptr != NULL) { // Anda mungkin perlu validasi alamat user-space
                        *user_process_count_ptr = process_manager_state.active_process_count;
                    }
                } else { // Sub-operasi: Dapatkan info proses berdasarkan indeks dari daftar proses AKTIF
                    uint32_t target_idx_in_active_list = operation_or_index;
                    uint32_t* user_pid_ptr = (uint32_t*)frame.cpu.general.ecx;
                    char* user_name_buffer = (char*)frame.cpu.general.edx; 
                    
                    // PENTING: Validasi pointer sebelum menulis
                    if (user_pid_ptr == NULL || user_name_buffer == NULL) { // Validasi dasar
                        break; 
                    }

                    uint32_t current_active_proc_scanned_idx = 0;
                    bool found = false;
                    for (uint32_t i = 0; i < PROCESS_COUNT_MAX; i++) {
                        if (process_manager_state._process_used[i]) { // Hanya proses yang aktif
                            if (current_active_proc_scanned_idx == target_idx_in_active_list) {
                                *user_pid_ptr = _process_list[i].metadata.pid;
                                // Salin nama, pastikan tidak overflow dan null-terminated
                                // KERNEL_PROCESS_NAME_BUFFER_SIZE harus sesuai dengan yang diharapkan shell (11)
                                strncpy(user_name_buffer, _process_list[i].metadata.name, 10);
                                user_name_buffer[10] = '\0'; 
                                found = true;
                                break;
                            }
                            current_active_proc_scanned_idx++;
                        }
                    }
                    if (!found) { 
                        *user_pid_ptr = (uint32_t)-1; // Indikasi proses tidak ditemukan/indeks salah
                        user_name_buffer[0] = '\0';   // Kirim string kosong untuk nama
                    }
                }
            }
            break;
        case 16: {                                   /* SYS_KILL */
            uint32_t pid = frame.cpu.general.ebx;    /* arg0 = pid to kill */
            bool ok;
            /* If caller tries to kill itself, use the helper that
            already does proper context-switching. */
            struct ProcessControlBlock *curr = process_get_current_running_pcb_pointer();
            if (curr && curr->metadata.pid == pid) {
                terminate_current_process(0);        /* never returns */
                __builtin_unreachable();
            }

            /* otherwise destroy target */
            ok = process_destroy(pid);               /* frees memory & PCB */
            frame.cpu.general.eax = ok;              /* return 1 = success, 0 = not found */
        }
            break;
        case 17:
            struct EXT2DriverRequest request = {
                .buf                   = (uint8_t*) 0,
                .parent_inode          = frame.cpu.general.ecx,
                .buffer_size           = 0x100000,
            };
            memcpy(request.name, (const void*)(uintptr_t) frame.cpu.general.ebx, 8);
            request.name = "clock";
            request.name_len = 5;
            process_create_user_process(request);
            break;
        case 18:
            read_rtc((struct Time*) frame.cpu.general.ebx);
            break;
    } 
} 


void main_interrupt_handler(struct InterruptFrame frame) {
    uint32_t user_esp = 0;
    uint32_t user_ss = 0;
    bool from_user_mode = (frame.int_stack.cs & 0x3) == 0x3;

    if(from_user_mode){
        uint32_t *stack_after_eflags = (uint32_t*)(&frame.int_stack.eflags) + 1;
        user_esp = stack_after_eflags[0]; // ESP user
        user_ss  = stack_after_eflags[1]; // SS user
    }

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
        case (PIC1_OFFSET + IRQ_TIMER): // Timer Interrupt (IRQ0)
            {
                // 1. Simpan konteks proses yang sedang berjalan saat ini
                if (current_process_idx < PROCESS_COUNT_MAX &&
                    process_manager_state._process_used[current_process_idx]) {
                    
                    struct ProcessControlBlock *pcb = &_process_list[current_process_idx];

                    // Salin register general purpose dan segment data dari frame.cpu
                    pcb->context.cpu = frame.cpu; 
                    
                    // Salin EIP, CS, EFLAGS dari frame.int_stack
                    pcb->context.eip    = frame.int_stack.eip;
                    pcb->context.cs     = frame.int_stack.cs;
                    pcb->context.eflags = frame.int_stack.eflags;

                    // Simpan ESP dan SS user mode jika interrupt datang dari user mode
                    if (from_user_mode) {
                        pcb->context.esp = user_esp;
                        pcb->context.ss  = user_ss;
                    } else {
                        // Jika interrupt terjadi saat di kernel mode (misalnya, nested interrupt,
                        // atau proses kernel murni yang di-preempt), ESP yang relevan adalah kernel ESP.
                        // Kernel ESP saat ini (frame.cpu.stack.esp) adalah ESP *setelah* semua register di-push oleh stub.
                        // ESP yang perlu disimpan adalah ESP *sebelum* interrupt handler ini dipanggil,
                        // yaitu ESP yang akan dipulihkan oleh iret.
                        // Untuk proses kernel, ESP dan SS nya mungkin selalu menunjuk ke stack kernelnya.
                        // Field `context.esp` dan `context.ss` di PCB untuk proses kernel
                        // mungkin perlu penanganan khusus atau tidak diubah jika selalu sama.
                        // Untuk kesederhanaan awal, jika interrupt dari kernel, kita mungkin tidak perlu
                        // menyimpan ESP/SS secara khusus di sini karena `process_context_switch`
                        // akan memuatnya dari konteks proses kernel yang dituju.
                        // Namun, jika proses kernel juga di-preempt, kernel stack pointer-nya perlu disimpan.
                        // Untuk OS sederhana dengan proses user, fokus pada penyimpanan ESP/SS user.
                        // Jika `from_user_mode` salah, maka `pcb->context.esp` dan `ss` tidak akan terupdate dengan benar.
                        // Ini bagian yang tricky.
                        // Untuk sekarang, kita asumsikan timer interrupt utama terjadi dari user mode,
                        // atau jika dari kernel mode, ESP/SS yang ada di PCB sudah benar untuk proses kernel.
                    }
                    
                    // Page directory sudah ada di pcb->context.page_directory_virtual_addr,
                    // tidak perlu disalin dari frame karena tidak berubah oleh interrupt biasa.

                    // Ubah status proses yang diinterupsi menjadi READY (jika sedang RUNNING)
                    if (pcb->metadata.state == PROCESS_RUNNING) {
                        pcb->metadata.state = PROCESS_READY;
                    }
                }

                // 2. Kirim ACK ke PIC untuk timer SEBELUM memanggil scheduler yang mungkin tidak kembali
                pic_ack(IRQ_TIMER);

                // 3. Panggil scheduler untuk memilih dan beralih ke proses berikutnya
                scheduler_switch_to_next_process(); // Fungsi ini noreturn
            }
            break;
        default:
            framebuffer_write(0, 0, frame.int_number, 0xF, 0); // Tampilkan nomor interrupt
            framebuffer_write_string(1, 0, "Unhandled Interrupt!", 0x0C, 0x00);
            // Anda bisa menambahkan __asm__("hlt") di sini jika ini adalah kondisi fatal
            break;
    }
}