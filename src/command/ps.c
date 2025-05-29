#include "ps.h"

void ps_command(void) {
    uint32_t process_count = 0;
    // Panggil syscall 15 dengan sub-operasi 0xFFFFFFFF (marker) di ebx untuk mendapatkan jumlah proses.
    // Jumlah proses akan disimpan di alamat yang ditunjuk oleh ecx.
    syscall(15, 0xFFFFFFFF, (uint32_t)&process_count, 0);

    // Header disesuaikan dengan lebar kolom yang direncanakan
    // PID (6) | NAME (12)      | COMMAND
    char header[] = "PID   NAME        COMMAND"; 
    putsAttribute p_attr_header = { .count = strlen(header), .text_color = COLOR_WHITE };
    syscall(6, (uint32_t)header, (uint32_t)&p_attr_header, (uint32_t)&cursor_position); // Menggunakan cursor_position global dari user-shell.c
    print_newline(); // Menggunakan print_newline global dari user-shell.c
    
    char pad_buffer[20]; // Buffer untuk spasi padding

    for (uint32_t i = 0; i < process_count; i++) {
        uint32_t pid_val;
        char name_from_kernel[11]; 
        memset(name_from_kernel, 0, 11);

        // Panggil syscall 15 dengan sub-operasi mendapatkan info proses berdasarkan indeks.
        // ebx = indeks proses (i)
        // ecx = pointer ke variabel untuk menyimpan PID (pid_val)
        // edx = pointer ke buffer untuk menyimpan nama proses (name_from_kernel)
        syscall(15, i, (uint32_t)&pid_val, (uint32_t)name_from_kernel); 

        if (pid_val == (uint32_t)-1) { // Asumsi kernel mengembalikan -1 jika indeks tidak valid/error
            continue; 
        }

        char temp_str_pid[12]; 
        simple_itoa(pid_val, temp_str_pid); // simple_itoa dari stdlib

        char command_display_path[64]; 
        strcpy(command_display_path, "/bin/"); // Asumsi prefix
        strcat(command_display_path, name_from_kernel); 

        putsAttribute p_attr_data = { .text_color = COLOR_WHITE };
        
        // 1. Cetak PID
        p_attr_data.count = strlen(temp_str_pid);
        syscall(6, (uint32_t)temp_str_pid, (uint32_t)&p_attr_data, (uint32_t)&cursor_position);

        // 2. Padding untuk PID agar mencapai lebar kolom 6
        int spaces_after_pid = 6 - strlen(temp_str_pid);
        if (spaces_after_pid < 1) spaces_after_pid = 1; 
        if (spaces_after_pid >= (int)sizeof(pad_buffer)) spaces_after_pid = sizeof(pad_buffer) -1;
        memset(pad_buffer, ' ', spaces_after_pid);
        pad_buffer[spaces_after_pid] = '\0';
        p_attr_data.count = strlen(pad_buffer);
        syscall(6, (uint32_t)pad_buffer, (uint32_t)&p_attr_data, (uint32_t)&cursor_position);
        
        // 3. Cetak NAME (nama pendek dari kernel)
        p_attr_data.count = strlen(name_from_kernel);
        syscall(6, (uint32_t)name_from_kernel, (uint32_t)&p_attr_data, (uint32_t)&cursor_position);

        // 4. Padding untuk NAME agar mencapai lebar kolom 12 (setelah PID)
        int spaces_after_name = 12 - strlen(name_from_kernel);
        if (spaces_after_name < 1) spaces_after_name = 1; 
        if (spaces_after_name >= (int)sizeof(pad_buffer)) spaces_after_name = sizeof(pad_buffer) -1;
        memset(pad_buffer, ' ', spaces_after_name);
        pad_buffer[spaces_after_name] = '\0';
        p_attr_data.count = strlen(pad_buffer);
        syscall(6, (uint32_t)pad_buffer, (uint32_t)&p_attr_data, (uint32_t)&cursor_position);

        // 5. Cetak COMMAND
        p_attr_data.count = strlen(command_display_path);
        syscall(6, (uint32_t)command_display_path, (uint32_t)&p_attr_data, (uint32_t)&cursor_position);
        
        print_newline();
    }
}