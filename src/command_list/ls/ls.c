#include "ls.h"

// Menggunakan cursor_position global dari user-shell
extern CP cursor_position;
extern struct FAT32DriverState current_dir;
extern CurrentWorkingDirectory current_working_directory;

void ls(Arg* argument) {
    (void)argument; // Argumen tidak dipakai, ls hanya baca cwd
    uint8_t dir_buffer[BLOCK_SIZE];
    struct EXT2DriverRequest read_req = {
        .buf = dir_buffer,
        .name = NULL, // Tidak pakai nama, baca berdasarkan inode parent
        .name_len = 0,
        .parent_inode = current_dir.current_directory_inode,
        .buffer_size = BLOCK_SIZE,
        .is_directory = true
    };
    int8_t result = read_directory(&read_req);
    if (result != 0) {
        puts("Gagal membaca direktori.\n", NULL, &cursor_position);
        return;
    }

    // Parsing isi direktori dan tampilkan
    uint32_t offset = 0;
    while (offset < BLOCK_SIZE) {
        struct EXT2DirectoryEntry* entry = get_directory_entry(dir_buffer, offset);
        if (entry == NULL || entry->inode == 0 || entry->rec_len == 0)
            break; // Tidak ada entry lagi atau invalid
        char* name = get_entry_name(entry);
        if (name == NULL)
            break;
        // Tentukan warna teks berdasar tipe file
        uint32_t color = COLOR_LIGHT_GRAY; // Default warna file biasa
        if (entry->file_type == EXT2_FT_DIR) {
            color = COLOR_LIGHT_BLUE; // Direktori warna biru muda
        }
        puts(name, NULL, &cursor_position);
        puts("\n", NULL, &cursor_position);
        offset += entry->rec_len;
    }
}