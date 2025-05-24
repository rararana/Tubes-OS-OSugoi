#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "header/stdlib/string.h"
#include "header/driver/ext2.h"

// Prototipe fungsi
void write_superblock_to_disk(void); // Nama baru untuk penulisan eksplisit ke disk
void write_bgdt_to_disk(void);     // Nama baru untuk penulisan eksplisit ke disk
uint32_t allocate_block(uint32_t prefered_bgd);
uint32_t deallocate_block(uint32_t *locations, uint32_t blocks);
void sync_node(struct EXT2Inode *node, uint32_t inode);


static struct EXT2Superblock sb;
struct EXT2BlockGroupDescriptorTable bgdt;

#define SUPERBLOCK_BLOCK_LOCATION 1
#define BGDT_BLOCK_LOCATION       2


const uint8_t fs_signature[BLOCK_SIZE] = {
    'C', 'o', 'u', 'r', 's', 'e', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ',  ' ',
    'D', 'e', 's', 'i', 'g', 'n', 'e', 'd', ' ', 'b', 'y', ' ', ' ', ' ', ' ',  ' ',
    'L', 'a', 'b', ' ', 'S', 'i', 's', 't', 'e', 'r', ' ', 'I', 'T', 'B', ' ',  ' ',
    'M', 'a', 'd', 'e', ' ', 'w', 'i', 't', 'h', ' ', '<', '3', ' ', ' ', ' ',  ' ',
    '-', '-', '-', '-', '-', '-', '-', '-', '-', '-', '-', '2', '0', '2', '5', '\n',
    [BLOCK_SIZE-2] = 'O',
    [BLOCK_SIZE-1] = 'k',
};
// Helpers

char *get_entry_name(void *entry) {
    struct EXT2DirectoryEntry *dir_entry = (struct EXT2DirectoryEntry *)entry;
    return (char *)dir_entry + sizeof(struct EXT2DirectoryEntry);
}

uint16_t get_entry_record_len(uint8_t name_len) {
    uint16_t len = sizeof(struct EXT2DirectoryEntry) + name_len;
    if (len % 4 != 0) {
        len += 4 - (len % 4);
    }
    return len;
}

uint32_t inode_to_bgd(uint32_t inode) {
    return (inode - 1) / INODES_PER_GROUP;
}


uint32_t inode_to_local(uint32_t inode) {
    return (inode - 1) % INODES_PER_GROUP;
}


void init_directory_table(struct EXT2Inode *node, uint32_t inode_num_param, uint32_t parent_inode_num_param) {
    memset(node, 0, sizeof(struct EXT2Inode)); 
    node->i_mode = EXT2_S_IFDIR | 0755; 
    if (node->i_block[0] == 0) {
        node->i_size = 0;
        node->i_blocks = 0;
        return; 
    }

    uint8_t *actual_dir_block_buffer = get_block(node->i_block[0]);
    if (!actual_dir_block_buffer) {
        node->i_size = 0;
        node->i_blocks = 0;
        return;
    }
    memset(actual_dir_block_buffer, 0, BLOCK_SIZE); 

    node->i_size = BLOCK_SIZE; 
    node->i_blocks = 1; 
    
    uint16_t rec_len_dot = get_entry_record_len(1);
    uint16_t rec_len_dotdot = BLOCK_SIZE - rec_len_dot; 

    struct EXT2DirectoryEntry *dot = (struct EXT2DirectoryEntry *)actual_dir_block_buffer;
    dot->inode = inode_num_param;
    dot->rec_len = rec_len_dot;
    dot->name_len = 1;
    dot->file_type = EXT2_FT_DIR;
    char *dot_name = get_entry_name(dot);
    dot_name[0] = '.';

    struct EXT2DirectoryEntry *dotdot = (struct EXT2DirectoryEntry *)(actual_dir_block_buffer + rec_len_dot);
    dotdot->inode = parent_inode_num_param;
    dotdot->rec_len = rec_len_dotdot;
    dotdot->name_len = 2;
    dotdot->file_type = EXT2_FT_DIR;
    char *dotdot_name = get_entry_name(dotdot);
    dotdot_name[0] = '.';
    dotdot_name[1] = '.';
    
    write_block(node->i_block[0], actual_dir_block_buffer); 
}


bool is_empty_storage(void) {
    uint8_t *boot_sector = get_block(BOOT_SECTOR);
    if (!boot_sector) return true; 
    return memcmp(boot_sector, fs_signature, BLOCK_SIZE) != 0;
}

struct EXT2Inode* get_inode(uint32_t inode_param) {
    if (inode_param == 0) return NULL;

    uint32_t bgd_index = inode_to_bgd(inode_param);
    uint32_t local_index = inode_to_local(inode_param);

    if (bgd_index >= GROUPS_COUNT) return NULL; 

    struct EXT2BlockGroupDescriptor* bgd = &bgdt.table[bgd_index];
    if (bgd->bg_inode_table == 0 && GROUPS_COUNT > 0) { // Tambahan check GROUPS_COUNT > 0 jika bgdt belum valid
        // Jika bgdt belum valid (misalnya dari init_ext2_memory_defaults), bg_inode_table bisa 0.
        // Ini akan ditangani jika get_block gagal.
    }


    uint32_t inode_table_block_offset = (local_index * sizeof(struct EXT2Inode)) / BLOCK_SIZE;
    uint32_t offset_in_inode_table_block = (local_index * sizeof(struct EXT2Inode)) % BLOCK_SIZE;
    
    // Jika bgd->bg_inode_table masih 0 (karena bgdt dari init default), get_block akan gagal jika block 0 tidak boleh diakses
    // Ini mengasumsikan bgdt global sudah diisi (dari disk atau dari init default).
    if (bgd->bg_inode_table == 0 && GROUPS_COUNT > 0) return NULL; // Jika pointer tabel inode invalid

    uint8_t* inode_table_block_ptr = get_block(bgd->bg_inode_table + inode_table_block_offset);
    if (!inode_table_block_ptr) return NULL; 
    
    return (struct EXT2Inode*)(inode_table_block_ptr + offset_in_inode_table_block);
}

// Mengganti nama create_ext2 menjadi fungsi yang hanya inisialisasi variabel di memori
void init_ext2_structures_in_memory(void) {
    // Fungsi ini TIDAK menulis ke disk. Hanya mengisi variabel global sb dan bgdt
    // dengan nilai-nilai default/terhitung seolah-olah filesystem baru dibuat.
    
    memset(&sb, 0, sizeof(struct EXT2Superblock));
    sb.s_inodes_count = INODES_PER_GROUP * GROUPS_COUNT;
    sb.s_blocks_count = DISK_SPACE / BLOCK_SIZE; // Total blok yang *bisa* dikelola FS ini
    sb.s_r_blocks_count = 0; 
    sb.s_first_data_block = BGDT_BLOCK_LOCATION + 1; 
    sb.s_first_ino = 2; 
    sb.s_blocks_per_group = BLOCKS_PER_GROUP;
    sb.s_frags_per_group = BLOCKS_PER_GROUP; 
    sb.s_inodes_per_group = INODES_PER_GROUP;
    sb.s_magic = EXT2_SUPER_MAGIC; // Magic default, akan ditimpa jika load dari disk berhasil
    
    // Hitung free counts seolah-olah baru dibuat
    sb.s_free_blocks_count = sb.s_blocks_count;
    if (SUPERBLOCK_BLOCK_LOCATION != 0 ) { 
        sb.s_free_blocks_count--; 
    }
    sb.s_free_blocks_count--; // Untuk BGDT

    sb.s_free_inodes_count = sb.s_inodes_count;
    
    memset(&bgdt, 0, sizeof(struct EXT2BlockGroupDescriptorTable));
    uint32_t current_block_abs_for_metadata = sb.s_first_data_block; 

    if (GROUPS_COUNT > 0) { // Hanya jika GROUPS_COUNT valid
        for (unsigned int i = 0; i < GROUPS_COUNT; i++) {
            bgdt.table[i].bg_block_bitmap = current_block_abs_for_metadata++;
            bgdt.table[i].bg_inode_bitmap = current_block_abs_for_metadata++;
            bgdt.table[i].bg_inode_table = current_block_abs_for_metadata;
            current_block_abs_for_metadata += INODES_TABLE_BLOCK_COUNT;
            
            uint32_t metadata_blocks_in_this_group = 1 + 1 + INODES_TABLE_BLOCK_COUNT;
            if (sb.s_free_blocks_count >= metadata_blocks_in_this_group) { // Hindari underflow
                 sb.s_free_blocks_count -= metadata_blocks_in_this_group;
            } else {
                 sb.s_free_blocks_count = 0; // Error case
            }


            bgdt.table[i].bg_free_blocks_count = sb.s_blocks_per_group - metadata_blocks_in_this_group;
            bgdt.table[i].bg_free_inodes_count = sb.s_inodes_per_group; 
            bgdt.table[i].bg_used_dirs_count = 0; 
            
            if (i == 0) { 
                if (bgdt.table[i].bg_free_inodes_count > 0) bgdt.table[i].bg_free_inodes_count--;
                if (sb.s_free_inodes_count > 0) sb.s_free_inodes_count--;          
                bgdt.table[i].bg_used_dirs_count = 1; 
            }
        }
    } else { // Jika GROUPS_COUNT = 0, set free counts ke 0 atau nilai aman lainnya
        sb.s_free_blocks_count = 0;
        sb.s_free_inodes_count = 0;
    }
}

// Ini adalah fungsi format yang sebenarnya, bisa dipanggil secara eksplisit jika diperlukan.
void format_disk_as_ext2(void) {
    // 1. Tulis signature
    uint8_t *block0 = get_block(BOOT_SECTOR);
    if (!block0) return; 
    memcpy(block0, fs_signature, BLOCK_SIZE);
    write_block(BOOT_SECTOR, block0);
    
    // 2. Panggil init_ext2_structures_in_memory untuk mengisi sb dan bgdt dengan nilai baru
    init_ext2_structures_in_memory(); 
    // Sekarang sb dan bgdt di memori berisi struktur untuk FS baru.

    // 3. Tulis sb dan bgdt yang baru ini ke disk
    write_superblock_to_disk();
    write_bgdt_to_disk();

    // 4. Inisialisasi bitmaps dan tabel inode di disk berdasarkan sb dan bgdt yang baru
    if (GROUPS_COUNT > 0) {
        for (unsigned int i = 0; i < GROUPS_COUNT; i++) {
            uint32_t metadata_blocks_in_this_group = 1 + 1 + INODES_TABLE_BLOCK_COUNT;
            
            uint8_t *current_block_bitmap_ptr = get_block(bgdt.table[i].bg_block_bitmap);
            if(!current_block_bitmap_ptr) continue; // Atau handle error
            memset(current_block_bitmap_ptr, 0, BLOCK_SIZE);
            for (unsigned int j = 0; j < metadata_blocks_in_this_group; j++) {
                if ((j / 8) < BLOCK_SIZE) { 
                    current_block_bitmap_ptr[j / 8] |= (1 << (j % 8));
                }
            }
            write_block(bgdt.table[i].bg_block_bitmap, current_block_bitmap_ptr);
            
            uint8_t *current_inode_bitmap_ptr = get_block(bgdt.table[i].bg_inode_bitmap);
            if(!current_inode_bitmap_ptr) continue; // Atau handle error
            memset(current_inode_bitmap_ptr, 0, BLOCK_SIZE);
            if (i == 0) { 
                uint32_t root_inode_local_idx_val = inode_to_local(2);
                current_inode_bitmap_ptr[root_inode_local_idx_val / 8] |= (1 << (root_inode_local_idx_val % 8)); 
            }
            write_block(bgdt.table[i].bg_inode_bitmap, current_inode_bitmap_ptr);
            
            for (unsigned int j = 0; j < INODES_TABLE_BLOCK_COUNT; j++) {
                uint8_t *inode_table_block_to_clear = get_block(bgdt.table[i].bg_inode_table + j);
                if(!inode_table_block_to_clear) continue; // Atau handle error
                memset(inode_table_block_to_clear, 0, BLOCK_SIZE);
                write_block(bgdt.table[i].bg_inode_table + j, inode_table_block_to_clear);
            }
            
            if (i == 0) { 
                uint32_t root_inode_val = 2;
                uint32_t root_local_idx = inode_to_local(root_inode_val);
                uint32_t root_inode_table_block_idx_offset = (root_local_idx * sizeof(struct EXT2Inode)) / BLOCK_SIZE;
                uint32_t root_inode_offset_in_that_block = (root_local_idx * sizeof(struct EXT2Inode)) % BLOCK_SIZE;
                
                uint8_t* root_inode_containing_block_ptr = get_block(bgdt.table[0].bg_inode_table + root_inode_table_block_idx_offset);

                if (root_inode_containing_block_ptr) {
                    struct EXT2Inode *root_inode_struct_ptr_on_disk = (struct EXT2Inode *)(root_inode_containing_block_ptr + root_inode_offset_in_that_block);
                    
                    uint32_t root_dir_data_block_num = allocate_block(0); 
                    if (root_dir_data_block_num == 0) return; 
                    root_inode_struct_ptr_on_disk->i_block[0] = root_dir_data_block_num;

                    init_directory_table(root_inode_struct_ptr_on_disk, root_inode_val, root_inode_val); 
                    
                    write_block(bgdt.table[0].bg_inode_table + root_inode_table_block_idx_offset, root_inode_containing_block_ptr);
                } else return;
            }
        }
    }
}


void initialize_filesystem_ext2(void) {
    // 1. Selalu inisialisasi struktur sb dan bgdt di memori dengan nilai default/terhitung.
    //    Fungsi ini TIDAK menulis ke disk.
    init_ext2_structures_in_memory();

    // 2. Coba baca signature dari disk.
    uint8_t *boot_sector_check = get_block(BOOT_SECTOR);
    bool disk_has_our_signature = false;
    if (boot_sector_check && memcmp(boot_sector_check, fs_signature, BLOCK_SIZE) == 0) {
        disk_has_our_signature = true;
    }

    if (disk_has_our_signature) {
        // Signature kita ditemukan. Coba muat Superblock.
        uint8_t *block1_sb_disk = get_block(SUPERBLOCK_BLOCK_LOCATION);
        if (block1_sb_disk) {
            struct EXT2Superblock temp_sb_from_disk; // Baca ke temp dulu
            memcpy(&temp_sb_from_disk, block1_sb_disk, sizeof(struct EXT2Superblock));

            if (temp_sb_from_disk.s_magic == EXT2_SUPER_MAGIC && temp_sb_from_disk.s_first_ino == 2) {
                // Superblock di disk valid dan kompatibel, gunakan ini.
                memcpy(&sb, &temp_sb_from_disk, sizeof(struct EXT2Superblock)); // Timpa sb default dengan dari disk

                uint8_t *block2_bgdt_disk = get_block(BGDT_BLOCK_LOCATION);
                if (block2_bgdt_disk) {
                    memcpy(&bgdt, block2_bgdt_disk, sizeof(struct EXT2BlockGroupDescriptorTable)); // Timpa bgdt default
                    // Di sini, sb dan bgdt telah berhasil dimuat dari disk yang ada.
                    framebuffer_write_string(9, 0, "Existing FS Loaded.", 0xF,0x0);
                } else {
                    // Gagal muat BGDT, FS tidak konsisten. sb sudah dari disk tapi magic salah.
                    sb.s_magic = 0; // Tandai sb global sebagai tidak valid
                    framebuffer_write_string(7, 0, "Existing FS: BGDT load fail.", 0xF,0x0);
                }
            } else {
                // Magic atau first_ino di disk tidak cocok. Jangan gunakan SB dari disk.
                // sb dan bgdt global akan tetap berisi nilai dari init_ext2_structures_in_memory().
                // Disk tidak diformat ulang.
                if(!(temp_sb_from_disk.s_magic == EXT2_SUPER_MAGIC )) framebuffer_write_string(7, 0, "!= ext2supermagic", 0xF,0x0);
                if(!(temp_sb_from_disk.s_first_ino == 2 )) framebuffer_write_string(7, 0, "!= 2.", 0xF,0x0);
                sb.s_magic = 0; // Tandai sb default sebagai tidak valid juga, karena disk ada signature tapi SBnya beda.
            }
        } else {
            // Gagal baca blok Superblock. Jangan gunakan SB dari disk.
            // sb dan bgdt global akan tetap berisi nilai dari init_ext2_structures_in_memory().
            // Disk tidak diformat ulang.
            framebuffer_write_string(7, 0, "Existing FS: SB read fail.", 0xF,0x0);
            sb.s_magic = 0; // Tandai sb default sebagai tidak valid
        }
    } else {
        // Disk dianggap "kosong" (tidak ada signature kita).
        // sb dan bgdt global sudah diisi oleh init_ext2_structures_in_memory().
        // Kita TIDAK memanggil format_disk_as_ext2() secara otomatis.
        // Filesystem akan beroperasi pada struktur memori default, dan disk tidak akan tersentuh.
        // Operasi tulis akan gagal jika mencoba menulis ke disk yang "kosong" ini tanpa format.
        framebuffer_write_string(6, 0, "Disk empty or no signature. Using mem-defaults.", 0xF,0x0);
        // Jika Anda ingin memformat disk kosong secara otomatis, panggil format_disk_as_ext2() di sini.
        // format_disk_as_ext2(); // Contoh jika ingin format disk kosong
    }
}


bool is_directory_empty(uint32_t inode_param) {
    struct EXT2Inode *node = get_inode(inode_param);
    if (!node) return true;
    if (node->i_block[0] == 0) return true; 
    uint8_t *block_content = get_block(node->i_block[0]); 
    if (!block_content) return true; 

    uint32_t offset = 0;
    while (offset < BLOCK_SIZE) { 
        struct EXT2DirectoryEntry *entry = get_directory_entry(block_content, offset); 
        if (!entry || entry->rec_len == 0) break; 

        if (entry->inode != 0) {
            char *name = get_entry_name(entry);
            if (!(entry->name_len == 1 && name[0] == '.') &&
                !(entry->name_len == 2 && name[0] == '.' && name[1] == '.')) { 
                return false; 
            }
        }
        if (offset + entry->rec_len > BLOCK_SIZE ) break; 
        offset += entry->rec_len;
    }
    return true;
}

int8_t read(struct EXT2DriverRequest request) {
    if (sb.s_magic != EXT2_SUPER_MAGIC) return -1; // Cek FS valid dulu
    if (!request.buf || request.buffer_size == 0) return -1;
    if (request.parent_inode == 0) return -1; 

    struct EXT2Inode *inode = get_inode(request.parent_inode); 
    if (!inode) return 2; 
    if ((inode->i_mode & EXT2_S_IFREG) == 0) return 1; 

    uint32_t bytes_read = 0;
    uint32_t current_file_offset = 0; 
    // Jika request memiliki field offset, gunakan itu:
    // if (request.offset_defined_field) current_file_offset = request.offset_value_field;


    if (current_file_offset >= inode->i_size) return 0; 

    uint32_t bytes_to_read_total = request.buffer_size;
    if (current_file_offset + bytes_to_read_total > inode->i_size) {
        bytes_to_read_total = inode->i_size - current_file_offset;
    }


    for (unsigned int i = 0; i < 12 && bytes_read < bytes_to_read_total; i++) {
        uint32_t block_num_in_file_data = current_file_offset / BLOCK_SIZE; 
        if (i < block_num_in_file_data && current_file_offset > 0) continue; 

        uint32_t block_index_on_disk = inode->i_block[i];
        if (block_index_on_disk == 0) break; 

        void *block_data_from_disk = get_block(block_index_on_disk);
        if(!block_data_from_disk) return -1; 

        uint32_t offset_within_this_disk_block = current_file_offset % BLOCK_SIZE;
        uint32_t amount_to_read_from_this_block = BLOCK_SIZE - offset_within_this_disk_block;
        
        if (amount_to_read_from_this_block > (bytes_to_read_total - bytes_read)) {
            amount_to_read_from_this_block = bytes_to_read_total - bytes_read;
        }

        memcpy((uint8_t*)request.buf + bytes_read, (uint8_t*)block_data_from_disk + offset_within_this_disk_block, amount_to_read_from_this_block);
        bytes_read += amount_to_read_from_this_block;
        current_file_offset += amount_to_read_from_this_block; 
    }
    return 0;
}

struct EXT2DirectoryEntry* get_directory_entry(void *block_data, uint32_t offset) {
    if (!block_data || offset >= BLOCK_SIZE) { 
        return NULL;
    }

    struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)((uint8_t *)block_data + offset);

    if (offset + sizeof(struct EXT2DirectoryEntry) > BLOCK_SIZE) return NULL; 
    if (entry->rec_len == 0 ) return NULL; 
    if (entry->rec_len < get_entry_record_len(0)) return NULL; 
    if (offset + entry->rec_len > BLOCK_SIZE) return NULL; 
    if (entry->name_len > entry->rec_len - sizeof(struct EXT2DirectoryEntry)) return NULL; 

    return entry;
}

int8_t read_directory(struct EXT2DriverRequest *prequest) {
    if (sb.s_magic != EXT2_SUPER_MAGIC) return -1; // Cek FS valid dulu
    if (!prequest || !prequest->buf) return -1;
    if (prequest->parent_inode == 0) return -1;

    struct EXT2Inode *inode = get_inode(prequest->parent_inode);
    if (!inode) return 2;
    if (!((inode->i_mode & EXT2_S_IFDIR)))return 1; 

    uint32_t block_index_on_disk = inode->i_block[0]; 
    if (block_index_on_disk == 0) { 
        if (prequest->buffer_size > 0) {
            ((char*)prequest->buf)[0] = '\0'; 
        }
        return 0; 
    }
    void *block_data_from_disk = get_block(block_index_on_disk);
    if (!block_data_from_disk) return -1; 

    uint32_t bytes_to_copy = inode->i_size; 
    if (bytes_to_copy > BLOCK_SIZE) bytes_to_copy = BLOCK_SIZE; 

    if (prequest->buffer_size < bytes_to_copy) {
        bytes_to_copy = prequest->buffer_size;
    }
    memcpy(prequest->buf, block_data_from_disk, bytes_to_copy);
    return 0;
}

int8_t write(struct EXT2DriverRequest *request) {
    if (sb.s_magic != EXT2_SUPER_MAGIC) return -1; // Cek FS valid dulu
    if (!request || request->parent_inode == 0 || !request->name || request->name_len == 0) return -1;

    struct EXT2Inode *parent_inode_obj = get_inode(request->parent_inode);
    if (!parent_inode_obj) return 2; 
    if (!((parent_inode_obj->i_mode & EXT2_S_IFDIR))) return 2; 

    uint32_t dir_block_num = parent_inode_obj->i_block[0]; 
    if (dir_block_num == 0) { 
        return -1; 
    }
    
    uint8_t *dir_block_data = get_block(dir_block_num);
    if(!dir_block_data) return -1; 

    uint32_t offset = 0;
    struct EXT2DirectoryEntry *entry;
    while (offset < BLOCK_SIZE) { 
        entry = get_directory_entry(dir_block_data, offset);
        if (!entry || entry->rec_len == 0) break;
        if (entry->inode != 0) {
            if (entry->name_len == request->name_len && strncmp(get_entry_name(entry), request->name, request->name_len) == 0) {
                return 1; 
            }
        }
        if (offset + entry->rec_len > BLOCK_SIZE ) break;
        offset += entry->rec_len;
    }

    uint32_t target_inode_num = allocate_node();
    if (target_inode_num == 0) return -1; 

    uint16_t required_rec_len_for_new_entry = get_entry_record_len(request->name_len);
    offset = 0;
    bool entry_added = false;
    struct EXT2DirectoryEntry *last_valid_entry = NULL;

    while (offset < BLOCK_SIZE) {
        entry = get_directory_entry(dir_block_data, offset);
        if (!entry) break; 
        if (entry->rec_len == 0 && entry->inode == 0 && offset !=0) { 
            if (last_valid_entry) {
                uint16_t actual_size_last = get_entry_record_len(last_valid_entry->name_len);
                if (last_valid_entry->rec_len > actual_size_last) { 
                    uint16_t padding_in_last = last_valid_entry->rec_len - actual_size_last;
                    if (padding_in_last >= required_rec_len_for_new_entry) {
                        last_valid_entry->rec_len = actual_size_last;
                        struct EXT2DirectoryEntry *new_entry_ptr = (struct EXT2DirectoryEntry *)((char *)last_valid_entry + actual_size_last);
                        new_entry_ptr->inode = target_inode_num;
                        new_entry_ptr->rec_len = padding_in_last;
                        new_entry_ptr->name_len = request->name_len;
                        new_entry_ptr->file_type = (request->buffer_size == 0 && request->buf == NULL) ? EXT2_FT_DIR : EXT2_FT_REG_FILE;
                        memcpy(get_entry_name(new_entry_ptr), request->name, request->name_len);
                        entry_added = true;
                    }
                }
            }
            break;
        }
        if (entry->rec_len == 0) break; 


        uint16_t actual_size_of_current_entry = get_entry_record_len(entry->name_len);
        
        if (entry->inode == 0) { 
            if (entry->rec_len >= required_rec_len_for_new_entry) { 
                uint16_t old_rec_len_of_hole = entry->rec_len;
                entry->inode = target_inode_num;
                entry->rec_len = required_rec_len_for_new_entry; 
                entry->name_len = request->name_len;
                entry->file_type = (request->buffer_size == 0 && request->buf == NULL) ? EXT2_FT_DIR : EXT2_FT_REG_FILE;
                memcpy(get_entry_name(entry), request->name, request->name_len);

                if (old_rec_len_of_hole > required_rec_len_for_new_entry) {
                    uint16_t remaining_hole_space = old_rec_len_of_hole - required_rec_len_for_new_entry;
                    if (remaining_hole_space >= get_entry_record_len(0)) { 
                        struct EXT2DirectoryEntry *next_hole_entry = (struct EXT2DirectoryEntry *)((char *)entry + required_rec_len_for_new_entry);
                        next_hole_entry->inode = 0;
                        next_hole_entry->rec_len = remaining_hole_space;
                        next_hole_entry->name_len = 0;
                        next_hole_entry->file_type = EXT2_FT_UNKNOWN;
                    } else {
                        entry->rec_len = old_rec_len_of_hole;
                    }
                }
                entry_added = true;
                break;
            }
        } else if (entry->rec_len > actual_size_of_current_entry) { 
            uint16_t padding_space_in_current_entry = entry->rec_len - actual_size_of_current_entry;
            if (padding_space_in_current_entry >= required_rec_len_for_new_entry) { 
                entry->rec_len = actual_size_of_current_entry; 
                
                struct EXT2DirectoryEntry *new_entry_ptr = (struct EXT2DirectoryEntry *)((char *)entry + actual_size_of_current_entry);
                new_entry_ptr->inode = target_inode_num;
                new_entry_ptr->rec_len = padding_space_in_current_entry; 
                new_entry_ptr->name_len = request->name_len;
                new_entry_ptr->file_type = (request->buffer_size == 0 && request->buf == NULL) ? EXT2_FT_DIR : EXT2_FT_REG_FILE;
                memcpy(get_entry_name(new_entry_ptr), request->name, request->name_len);
                entry_added = true;
                break;
            }
        }
        last_valid_entry = entry;
        if (offset + entry->rec_len > BLOCK_SIZE ) break;
        offset += entry->rec_len;
    }


    if (!entry_added) {
        deallocate_node(target_inode_num); 
        return -1; 
    }

    write_block(dir_block_num, dir_block_data); 

    struct EXT2Inode *new_inode_obj = get_inode(target_inode_num);
    if (!new_inode_obj) { 
        deallocate_node(target_inode_num); 
        return -1;
    }
    memset(new_inode_obj, 0, sizeof(struct EXT2Inode)); 
    
    if (request->buffer_size == 0 && request->buf == NULL) { 
        new_inode_obj->i_mode = EXT2_S_IFDIR | 0755;
        
        uint32_t new_dir_data_block = allocate_block(inode_to_bgd(target_inode_num));
        if (new_dir_data_block == 0) {
            deallocate_node(target_inode_num); 
            return -1;
        }
        new_inode_obj->i_block[0] = new_dir_data_block;
        init_directory_table(new_inode_obj, target_inode_num, request->parent_inode); 

        uint32_t bgd_idx_new_dir = inode_to_bgd(target_inode_num);
        if(bgd_idx_new_dir < GROUPS_COUNT) bgdt.table[bgd_idx_new_dir].bg_used_dirs_count++;
        write_bgdt_to_disk(); 
    } else { 
        new_inode_obj->i_mode = EXT2_S_IFREG | 0644;
        new_inode_obj->i_size = request->buffer_size;
        if (request->buffer_size > 0 && request->buf != NULL) {
            allocate_node_blocks(request->buf, new_inode_obj, inode_to_bgd(target_inode_num));
        } else {
            new_inode_obj->i_blocks = 0; 
        }
    }
    sync_node(new_inode_obj, target_inode_num); 
    return 0; 
}

int8_t delete(struct EXT2DriverRequest request) {
    if (sb.s_magic != EXT2_SUPER_MAGIC) return -1; // Cek FS valid dulu
    if (request.parent_inode == 0 || !request.name || request.name_len == 0) return 3; 
    
    struct EXT2Inode *parent_inode_obj = get_inode(request.parent_inode);
    if (!parent_inode_obj) return 3; 
    if (!((parent_inode_obj->i_mode & EXT2_S_IFDIR))) return 3; 

    uint32_t dir_block_num = parent_inode_obj->i_block[0]; 
    if (dir_block_num == 0) return 1; 
    
    uint8_t *dir_block_data = get_block(dir_block_num);
    if(!dir_block_data) return -1; 

    uint32_t offset = 0;
    struct EXT2DirectoryEntry *entry_to_delete = NULL, *prev_entry = NULL;
    uint32_t target_inode_num_to_delete = 0;

    while (offset < BLOCK_SIZE) {
        struct EXT2DirectoryEntry *current_entry = get_directory_entry(dir_block_data, offset);
        if (!current_entry || current_entry->rec_len == 0) break; 

        if (current_entry->inode != 0) { 
            if (current_entry->name_len == request.name_len && 
                strncmp(get_entry_name(current_entry), request.name, current_entry->name_len) == 0) {
                
                bool type_match = (request.is_directory && current_entry->file_type == EXT2_FT_DIR) ||
                                  (!request.is_directory && current_entry->file_type == EXT2_FT_REG_FILE);
                if (type_match) {
                    target_inode_num_to_delete = current_entry->inode;
                    entry_to_delete = current_entry;
                    break; 
                }
            }
        }
        prev_entry = current_entry;
        if (offset + current_entry->rec_len > BLOCK_SIZE) break;
        offset += current_entry->rec_len;
    }

    if (target_inode_num_to_delete == 0 || !entry_to_delete) return 1; 

    if (request.is_directory) {
         struct EXT2Inode *inode_to_check_empty = get_inode(target_inode_num_to_delete);
         if(!inode_to_check_empty) return 1; 
         if (!is_directory_empty(target_inode_num_to_delete)) {
            return 2; 
         }
    }

    if (prev_entry != NULL && (uint8_t*)prev_entry + prev_entry->rec_len == (uint8_t*)entry_to_delete) {
        prev_entry->rec_len += entry_to_delete->rec_len;
    } else {
        entry_to_delete->inode = 0; 
    }
    write_block(dir_block_num, dir_block_data); 
    
    deallocate_node(target_inode_num_to_delete); 
    
    return 0; 
}

uint32_t allocate_node(void) {
    if (sb.s_magic != EXT2_SUPER_MAGIC) return 0; // Cek FS valid dulu
    for (uint32_t group = 0; group < GROUPS_COUNT; group++) {
        struct EXT2BlockGroupDescriptor *bgd = &bgdt.table[group];
        if (bgd->bg_free_inodes_count == 0) continue;
        
        uint8_t *bitmap_data = get_block(bgd->bg_inode_bitmap); 
        if(!bitmap_data) continue; 

        for (uint32_t i = 0; i < INODES_PER_GROUP; i++) {
            uint32_t byte_idx = i / 8;
            uint8_t bit_mask = 1 << (i % 8);
            if (byte_idx >= BLOCK_SIZE) break; 

            if (!(bitmap_data[byte_idx] & bit_mask)) { 
                bitmap_data[byte_idx] |= bit_mask; 
                write_block(bgd->bg_inode_bitmap, bitmap_data); 

                bgd->bg_free_inodes_count--;
                sb.s_free_inodes_count--;
                write_superblock_to_disk();
                write_bgdt_to_disk();
                return (group * INODES_PER_GROUP) + i + 1; 
            }
        }
    }
    return 0; 
}

void deallocate_node(uint32_t inode_param) {
    if (sb.s_magic != EXT2_SUPER_MAGIC) return; // Cek FS valid dulu
    if (inode_param == 0 || inode_param == 2) return; 
    
    uint32_t group = inode_to_bgd(inode_param);
    uint32_t local_index = inode_to_local(inode_param);

    if (group >= GROUPS_COUNT) return;

    struct EXT2BlockGroupDescriptor *bgd = &bgdt.table[group];
    uint8_t *bitmap_data = get_block(bgd->bg_inode_bitmap);
    if(!bitmap_data) return;

    uint32_t byte_idx = local_index / 8;
    uint8_t bit_mask = 1 << (local_index % 8);

    if (!(bitmap_data[byte_idx] & bit_mask)) return; 

    bitmap_data[byte_idx] &= ~bit_mask; 
    write_block(bgd->bg_inode_bitmap, bitmap_data);

    bgd->bg_free_inodes_count++;
    sb.s_free_inodes_count++;
    
    struct EXT2Inode *node_to_clear = get_inode(inode_param);
    if (node_to_clear) {
        if ((node_to_clear->i_mode & EXT2_S_IFDIR) && bgd->bg_used_dirs_count > 0) {
             bgd->bg_used_dirs_count--;
        }
        for (int i = 0; i < 12; i++) {
            if (node_to_clear->i_block[i] != 0) {
                uint32_t temp_block_val = node_to_clear->i_block[i];
                deallocate_block(&temp_block_val, 1); 
                node_to_clear->i_block[i] = 0;
            }
        }
        memset(node_to_clear, 0, sizeof(struct EXT2Inode)); 
        sync_node(node_to_clear, inode_param); 
    }
    write_superblock_to_disk(); 
    write_bgdt_to_disk();
}

void deallocate_blocks(void *loc, uint32_t blocks_count) { 
    if (sb.s_magic != EXT2_SUPER_MAGIC) return; // Cek FS valid dulu
    uint32_t *block_ptrs = (uint32_t *)loc; 
    uint32_t num_direct_blocks_to_check = blocks_count < 12 ? blocks_count : 12;
    for (uint32_t i = 0; i < num_direct_blocks_to_check; i++) {
        if (block_ptrs[i] != 0) { 
            deallocate_block(&block_ptrs[i], 1); 
        }
    }
}

uint32_t deallocate_block(uint32_t *locations, uint32_t blocks_param) {
    if (sb.s_magic != EXT2_SUPER_MAGIC) return 0; // Cek FS valid dulu
    bool changed = false;
    for (uint32_t i = 0; i < blocks_param; i++) {
        uint32_t block_to_dealloc = locations[i];
        if (block_to_dealloc == 0) continue;
        
        if (block_to_dealloc < sb.s_first_data_block) continue; 
                                                        
        uint32_t block_relative_to_first_data = block_to_dealloc - sb.s_first_data_block;
        uint32_t group = block_relative_to_first_data / sb.s_blocks_per_group;
        uint32_t local_block_idx_in_group_bitmap = block_relative_to_first_data % sb.s_blocks_per_group;


        if (group >= GROUPS_COUNT) continue;
        
        struct EXT2BlockGroupDescriptor *bgd_ptr = &bgdt.table[group];
        uint8_t *block_bitmap_data = get_block(bgd_ptr->bg_block_bitmap);
        if(!block_bitmap_data) continue;

        uint32_t byte_in_bitmap = local_block_idx_in_group_bitmap / 8;
        uint8_t bit_in_byte = local_block_idx_in_group_bitmap % 8;
        
        if (byte_in_bitmap < BLOCK_SIZE) { 
            if (block_bitmap_data[byte_in_bitmap] & (1 << bit_in_byte)) { 
                block_bitmap_data[byte_in_bitmap] &= ~(1 << bit_in_byte);
                write_block(bgd_ptr->bg_block_bitmap, block_bitmap_data);
                bgd_ptr->bg_free_blocks_count++;
                sb.s_free_blocks_count++;
                changed = true;
            }
        }
        locations[i] = 0; 
    }
    if(changed) {
        write_superblock_to_disk();
        write_bgdt_to_disk();
    }
    return 0;
}

void allocate_node_blocks(void *ptr, struct EXT2Inode *node, uint32_t prefered_bgd_idx) {
    if (sb.s_magic != EXT2_SUPER_MAGIC) return; // Cek FS valid dulu
    uint32_t file_size = node->i_size;
    if (file_size == 0) {
        node->i_blocks = 0;
        return;
    }
    uint32_t blocks_needed = (file_size + BLOCK_SIZE - 1) / BLOCK_SIZE;
    if (blocks_needed > 12) blocks_needed = 12; 

    node->i_blocks = blocks_needed; 
    
    uint32_t allocated_count = 0;
    uint8_t *data_ptr = (uint8_t *)ptr;

    for (uint32_t i = 0; i < 12 && allocated_count < blocks_needed; i++) {
        node->i_block[i] = allocate_block(prefered_bgd_idx);
        if (node->i_block[i] == 0) { 
             for(uint32_t k=0; k < i; k++) { 
                 uint32_t temp_b_val = node->i_block[k]; 
                 if(temp_b_val != 0) deallocate_block(&temp_b_val, 1);
                 node->i_block[k] = 0; 
             }
             node->i_size = allocated_count * BLOCK_SIZE; 
             node->i_blocks = allocated_count; 
             return; 
        }
        
        uint32_t bytes_to_write_this_block = BLOCK_SIZE;
        if (allocated_count == blocks_needed - 1 && (file_size % BLOCK_SIZE != 0)) {
            bytes_to_write_this_block = file_size % BLOCK_SIZE;
        }
        
        uint8_t *block_buffer_for_write = get_block(node->i_block[i]); 
        if(!block_buffer_for_write) { 
            uint32_t temp_b_val_curr = node->i_block[i]; 
            deallocate_block(&temp_b_val_curr,1); 
            node->i_block[i]=0; 
             for(uint32_t k=0; k < i; k++) { 
                 uint32_t temp_b_val_prev = node->i_block[k]; 
                 if(temp_b_val_prev != 0) deallocate_block(&temp_b_val_prev, 1);
                 node->i_block[k] = 0; 
             }
            node->i_size = allocated_count * BLOCK_SIZE;
            node->i_blocks = allocated_count;
            return;
        }

        if (data_ptr != NULL) { 
             memcpy(block_buffer_for_write, data_ptr + (allocated_count * BLOCK_SIZE), bytes_to_write_this_block);
        } else { 
             memset(block_buffer_for_write, 0, bytes_to_write_this_block);
        }

        if (bytes_to_write_this_block < BLOCK_SIZE) { 
            memset(block_buffer_for_write + bytes_to_write_this_block, 0, BLOCK_SIZE - bytes_to_write_this_block);
        }
        write_block(node->i_block[i], block_buffer_for_write); 
        allocated_count++;
    }
     if (allocated_count < blocks_needed ) { 
        node->i_size = allocated_count * BLOCK_SIZE; 
        node->i_blocks = allocated_count;
    }
}


void sync_node(struct EXT2Inode *node_buffer, uint32_t inode_num_param) {
    if (sb.s_magic != EXT2_SUPER_MAGIC) return; // Cek FS valid dulu
    if (inode_num_param == 0) return;
    uint32_t group = inode_to_bgd(inode_num_param);
    uint32_t local_index_in_table = inode_to_local(inode_num_param);

    if (group >= GROUPS_COUNT) return;

    struct EXT2BlockGroupDescriptor *bgd = &bgdt.table[group];
    if (bgd->bg_inode_table == 0) return; 

    uint32_t inode_byte_offset_in_group_table = local_index_in_table * sizeof(struct EXT2Inode);
    uint32_t block_offset_within_inode_table_blocks = inode_byte_offset_in_group_table / BLOCK_SIZE;
    uint32_t inode_offset_within_that_block = inode_byte_offset_in_group_table % BLOCK_SIZE;
    
    uint32_t actual_disk_block_for_inode = bgd->bg_inode_table + block_offset_within_inode_table_blocks;
    
    uint8_t *inode_table_disk_block_buffer = get_block(actual_disk_block_for_inode);
    if (!inode_table_disk_block_buffer) return; 

    memcpy(inode_table_disk_block_buffer + inode_offset_within_that_block, node_buffer, sizeof(struct EXT2Inode));
    
    write_block(actual_disk_block_for_inode, inode_table_disk_block_buffer);
}

void write_superblock_to_disk(void) { // Nama baru
    write_block(SUPERBLOCK_BLOCK_LOCATION, (const uint8_t*)&sb);
}

void write_bgdt_to_disk(void) { // Nama baru
    write_block(BGDT_BLOCK_LOCATION, (const uint8_t*)&bgdt);
}

uint32_t allocate_block(uint32_t prefered_bgd_idx) {
    if (sb.s_magic != EXT2_SUPER_MAGIC) return 0; // Cek FS valid dulu
    uint32_t groups_to_search[GROUPS_COUNT ? GROUPS_COUNT : 1];
    uint32_t num_groups_to_search = 0;

    if (GROUPS_COUNT > 0) {
        prefered_bgd_idx %= GROUPS_COUNT; 
        groups_to_search[num_groups_to_search++] = prefered_bgd_idx;
        for (uint32_t i = 0; i < GROUPS_COUNT; i++) {
            if (i != prefered_bgd_idx) {
                 if (num_groups_to_search < GROUPS_COUNT) { 
                    groups_to_search[num_groups_to_search++] = i;
                 } else break;
            }
        }
    } else { 
        return 0;
    }

    for (uint32_t i = 0; i < num_groups_to_search; i++) {
        uint32_t current_group_idx = groups_to_search[i];
        struct EXT2BlockGroupDescriptor *bgd = &bgdt.table[current_group_idx];

        if (bgd->bg_free_blocks_count > 0) {
            uint8_t *block_bitmap_data = get_block(bgd->bg_block_bitmap);
            if(!block_bitmap_data) continue;

            for (uint32_t bit_idx_in_group_bitmap = 0; bit_idx_in_group_bitmap < sb.s_blocks_per_group; bit_idx_in_group_bitmap++) {
                uint32_t byte_in_bitmap_arr = bit_idx_in_group_bitmap / 8;
                uint8_t bit_mask_in_byte = 1 << (bit_idx_in_group_bitmap % 8);
                
                if (byte_in_bitmap_arr >= BLOCK_SIZE) break; 

                if (!(block_bitmap_data[byte_in_bitmap_arr] & bit_mask_in_byte)) {
                    block_bitmap_data[byte_in_bitmap_arr] |= bit_mask_in_byte; 
                    write_block(bgd->bg_block_bitmap, block_bitmap_data);

                    bgd->bg_free_blocks_count--;
                    sb.s_free_blocks_count--;
                    write_superblock_to_disk();
                    write_bgdt_to_disk();
                    
                    return (current_group_idx * sb.s_blocks_per_group) + sb.s_first_data_block + bit_idx_in_group_bitmap;
                }
            }
        }
    }
    return 0; 
}