#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "../paging/paging.h"

// ini page table buat kernel
__attribute__((aligned(0x1000))) struct PageDirectory _paging_kernel_page_directory = {
    .table = {
        [0] = {
            .flag.present_bit       = 1,
            .flag.write_bit         = 1,
            .flag.use_pagesize_4_mb = 1,
            .lower_address          = 0,
        },
        [0x300] = {
            .flag.present_bit       = 1,
            .flag.write_bit         = 1,
            .flag.use_pagesize_4_mb = 1,
            .lower_address          = 0,
        },
    }
};

static struct PageManagerState page_manager_state = {
    .page_frame_map = {
        [0]                            = true,
        [1 ... PAGE_FRAME_MAX_COUNT-1] = false
    },
    // TODO: Initialize page manager state properly
    .free_page_frame_count = PAGE_FRAME_MAX_COUNT - 1
};

void update_page_directory_entry(
    struct PageDirectory *page_dir,
    void *physical_addr, 
    void *virtual_addr, 
    struct PageDirectoryEntryFlag flag
) {
    uint32_t page_index = ((uint32_t) virtual_addr >> 22) & 0x3FF;
    page_dir->table[page_index].flag          = flag;
    page_dir->table[page_index].lower_address = ((uint32_t) physical_addr >> 22) & 0x3FF;
    flush_single_tlb(virtual_addr);
}

void flush_single_tlb(void *virtual_addr) {
    asm volatile("invlpg (%0)" : /* <Empty> */ : "b"(virtual_addr): "memory");
}



/* --- Memory Management --- */
// TODO: Implement
bool paging_allocate_check(uint32_t amount) {
    uint32_t frames_needed = (amount + PAGE_FRAME_SIZE - 1) / PAGE_FRAME_SIZE;
    if (frames_needed > page_manager_state.free_page_frame_count) {
        return false;
    }
    return true;
}


bool paging_allocate_user_page_frame(struct PageDirectory *page_dir, void *virtual_addr) {
    /**
     * TODO: Find free physical frame and map virtual frame into it
     * - Find free physical frame in page_manager_state.page_frame_map[] using any strategies
     * - Mark page_manager_state.page_frame_map[]
     * - Update page directory with user flags:
     *     > present bit    true
     *     > write bit      true
     *     > user bit       true
     *     > pagesize 4 mb  true
     */ 

    // Pastikan masih ada frame kosong
    if (!paging_allocate_check(PAGE_FRAME_SIZE)) {
        return false;
    }

    // Cari frame pertama yang bebas (first-fit)
    for (uint32_t idx = 0; idx < PAGE_FRAME_MAX_COUNT; idx++) {

        if (!page_manager_state.page_frame_map[idx]) {
            // Tandai alokasi
            page_manager_state.page_frame_map[idx] = true;
            page_manager_state.free_page_frame_count--;

            // Hitung alamat fisik
            uintptr_t phys = (uintptr_t)idx * PAGE_FRAME_SIZE;

            // Susun flag untuk user page (present, RW, user, 4MiB)
            struct PageDirectoryEntryFlag flag = {
                .present_bit          = 1,
                .write_bit       = 1,
                .user_supervisor  = 1,
                .page_write_through = 0,
                .page_cache_disable = 0,
                .accessed         = 0,
                .dirty            = 0,
                .use_pagesize_4_mb  = 1,  // 4 MiB
            };

            // update PDE: mapping virtual_addr menjadi phys dengan flag di atas
            update_page_directory_entry(page_dir, (void*)phys, virtual_addr, flag);
            return true;
        }
    }

    // kalo loop habis tapi tak ketemu, gagal
    return false;
}

bool paging_free_user_page_frame(struct PageDirectory *page_dir, void *virtual_addr) {
    /* 
     * TODO: Deallocate a physical frame from respective virtual address
     * - Use the page_dir.table values to check mapped physical frame
     * - Remove the entry by setting it into 0
     */
        // 1) Hitung index PDE (10 bit dari VA)
    uint32_t pd_idx = ((uintptr_t)virtual_addr >> 22) & 0x3FF;
    struct PageDirectoryEntry *pde = &page_dir->table[pd_idx];

    // 2) Kalau belum dipetakan, gagal
    if (!pde->flag.present_bit) {
        return false;
    }

    // 3) Ambil index frame fisik yang dulu dipakai
    uint32_t frame_idx = pde->lower_address;

    // 4) Unmap: reset seluruh field entri jadi 0
    *pde = (struct PageDirectoryEntry){ 0 };

    // 5) Flush TLB untuk VA itu
    flush_single_tlb(virtual_addr);

    // 6) Tandai kembali frame fisik sebagai free
    if (frame_idx < PAGE_FRAME_MAX_COUNT &&
        page_manager_state.page_frame_map[frame_idx]) {
        page_manager_state.page_frame_map[frame_idx] = false;
        page_manager_state.free_page_frame_count++;
        return true;
    }

    // Kalau frame_idx out-of-range atau sudah bebas → error
    return false;
}

// TAMBAHAN 4.1.1
__attribute__((aligned(0x1000))) static struct PageDirectory page_directory_list[PAGING_DIRECTORY_TABLE_MAX_COUNT] = {0};

static struct {
    bool page_directory_used[PAGING_DIRECTORY_TABLE_MAX_COUNT];
} page_directory_manager = {
    .page_directory_used = {false},
};

struct PageDirectory* paging_create_new_page_directory(void) {
    /*
     * TODO: Get & initialize empty page directory from page_directory_list
     * - Iterate page_directory_list[] & get unused page directory
     * - Mark selected page directory as used
     * - Create new page directory entry for kernel higher half with flag:
     *     > present bit    true
     *     > write bit      true
     *     > pagesize 4 mb  true
     *     > lower address  0
     * - Set page_directory.table[0x300] with kernel page directory entry
     * - Return the page directory address
     */ 
    for(uint32_t i=0; i<PAGING_DIRECTORY_TABLE_MAX_COUNT; i++){
        if(!page_directory_manager.page_directory_used[i]){

            page_directory_manager.page_directory_used[i] = true;

            struct PageDirectory* new_directory = &page_directory_list[i];

            struct PageDirectoryEntry new_entry = {
                .flag.present_bit       = 1,
                .flag.write_bit         = 1,
                .flag.use_pagesize_4_mb = 1,
                .lower_address          = 0,
            };

            new_directory->table[0x300] = new_entry;
            return new_directory;
        }
    }
    return NULL;
}

bool paging_free_page_directory(struct PageDirectory *page_dir) {
    /**
     * TODO: Iterate & clear page directory values
     * - Iterate page_directory_list[] & check &page_directory_list[] == page_dir
     * - If matches, mark the page directory as unusued and clear all page directory entry
     * - Return true
     */
    for(uint32_t i=0; i<PAGING_DIRECTORY_TABLE_MAX_COUNT; i++){
        if(&page_directory_list[i] == page_dir){
            page_directory_manager.page_directory_used[i] = false;

            
            memset(page_dir, 0x0, sizeof(struct PageDirectory));
        }
    }
    return false;
}

struct PageDirectory* paging_get_current_page_directory_addr(void) {
    uint32_t current_page_directory_phys_addr;
    __asm__ volatile("mov %%cr3, %0" : "=r"(current_page_directory_phys_addr): /* <Empty> */);
    uint32_t virtual_addr_page_dir = current_page_directory_phys_addr + KERNEL_VIRTUAL_ADDRESS_BASE;
    return (struct PageDirectory*) virtual_addr_page_dir;
}

void paging_use_page_directory(struct PageDirectory *page_dir_virtual_addr) {
    uint32_t physical_addr_page_dir = (uint32_t) page_dir_virtual_addr;
    // Additional layer of check & mistake safety net
    if ((uint32_t) page_dir_virtual_addr > KERNEL_VIRTUAL_ADDRESS_BASE)
        physical_addr_page_dir -= KERNEL_VIRTUAL_ADDRESS_BASE;
    __asm__  volatile("mov %0, %%cr3" : /* <Empty> */ : "r"(physical_addr_page_dir): "memory");
}