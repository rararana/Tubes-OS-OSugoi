// ls.c
#include "ls.h"
#define LS_BUFFER_SIZE 1024     // Ukuran buffer untuk menampung entri direktori (bisa disesuaikan)

void ls_command(void) {
    char dir_buffer[LS_BUFFER_SIZE];
    struct EXT2DriverRequest request;
    int8_t retcode;

    // Siapkan request untuk read_directory
    request.buf = dir_buffer;
    request.buffer_size = LS_BUFFER_SIZE;
    // parent_inode di sini adalah inode dari direktori yang ingin kita baca isinya
    request.parent_inode = current_working_directory.current_inode; 
    request.name = NULL;       // Tidak mencari nama spesifik, kita mau semua entri
    request.name_len = 0;
    request.is_directory = true; // Menandakan kita beroperasi pada direktori (meskipun read_directory sudah implisit)

    // Panggil syscall read_directory (nomor 1)
    syscall(1, (uint32_t)&request, (uint32_t)&retcode, 0);

    if (retcode == 0) { // Sukses membaca direktori
        uint32_t offset = 0;
        struct EXT2DirectoryEntry *entry;
        putsAttribute p_attr;
        p_attr.text_color = COLOR_WHITE; // Warna default untuk file

        while (offset < request.buffer_size) { // Gunakan buffer_size yang diisi oleh read_directory jika berbeda, atau ukuran buffer awal
            entry = (struct EXT2DirectoryEntry *)(dir_buffer + offset);

            if (entry->inode == 0 || entry->rec_len == 0) { // Entri tidak digunakan atau akhir dari data yang valid
                break; 
            }
            
            char *name = NULL; 
            syscall(11, (uint32_t)entry, (uint32_t)&name, 0);

            if (name == NULL) { 
                // Seharusnya tidak terjadi jika entry valid dan syscall bekerja
                offset += entry->rec_len;
                if (entry->rec_len == 0) break;
                continue;
            }

            if (name[0] == '.' && entry->name_len == 1) { // Abaikan "."
                 offset += entry->rec_len;
                 if (entry->rec_len == 0) break; // Safety break
                 continue;
            }
            if (name[0] == '.' && name[1] == '.' && entry->name_len == 2) { // Abaikan ".."
                 offset += entry->rec_len;
                 if (entry->rec_len == 0) break; // Safety break
                 continue;
            }


            // Tampilkan nama entry
            p_attr.count = entry->name_len;
            if (entry->file_type == EXT2_FT_DIR) {
                p_attr.text_color = COLOR_LIGHT_BLUE; // Warna berbeda untuk direktori
            } else {
                p_attr.text_color = COLOR_WHITE;
            }
            syscall(6, (uint32_t)name, (uint32_t)&p_attr, (uint32_t)&cursor_position);
            
            // Tambahkan spasi atau pemisah antar entri, dan atur cursor_position
            // Misalnya, tambahkan dua spasi
            if (cursor_position.col + entry->name_len + 2 < 80) { // Cek batas layar sederhana
                p_attr.count = 2;
                p_attr.text_color = COLOR_WHITE;
                syscall(6, (uint32_t)"  ", (uint32_t)&p_attr, (uint32_t)&cursor_position);
            } else { // Pindah baris jika sudah penuh
                cursor_position.row++;
                cursor_position.col = 0;
                syscall(8, cursor_position.row, cursor_position.col, COLOR_WHITE); // Syscall untuk move_text_cursor
            }
            
            offset += entry->rec_len;
            if (entry->rec_len == 0) break; // Safety break jika rec_len korup
        }
        // Setelah semua entri ditampilkan, pastikan kursor pindah ke baris baru jika ada output
        if (request.buffer_size > 0 && offset > 0) { // Cek jika ada sesuatu yang di-list
             // Cek jika kursor tidak di awal kolom, berarti ada entri terakhir yang tidak membuat baris baru
            if (cursor_position.col != 0) {
                cursor_position.row++;
                cursor_position.col = 0;
            }
        }

    } else {
        // Gagal membaca direktori, tampilkan pesan error
        putsAttribute p_attr_err;
        char err_msg[] = "ls: cannot access directory";
        p_attr_err.count = strlen(err_msg);
        p_attr_err.text_color = COLOR_LIGHT_RED;
        syscall(6, (uint32_t)err_msg, (uint32_t)&p_attr_err, (uint32_t)&cursor_position);
        cursor_position.row++;
        cursor_position.col = 0;
    }
    // Pastikan kursor siap di baris baru untuk prompt berikutnya
    // Jika tidak ada output sama sekali, mungkin tidak perlu baris baru eksplisit di sini
    // karena get_command akan menangani baris baru setelah perintah.
    // Namun, jika ls menghasilkan output, kita ingin prompt berikutnya di baris baru.
    // Fungsi get_command sudah increment cursor_position.row, jadi mungkin ini tidak perlu.
    // syscall(8, cursor_position.row, cursor_position.col, COLOR_WHITE); // Pindahkan kursor ke awal baris prompt
}