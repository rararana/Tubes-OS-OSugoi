#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

#include "header/driver/ext2.h"
#include "header/driver/disk.h"
#include "header/stdlib/string.h"

#define TRUE 1
#define FALSE 0

// Global variable
uint8_t *image_storage;
uint8_t *file_buffer;

int main(int argc, char *argv[]) {
    if (argc < 4) {
        fprintf(stderr, "inserter: ./inserter <file to insert> <parent cluster index> <storage>\n");
        exit(1);
    }

    // Read storage into memory, requiring 4 MB memory
    printf("Allocating memory for image storage and file buffer...\n");
    image_storage = malloc(4*1024*1024);
    file_buffer   = malloc(4*1024*1024);
    if (image_storage == NULL || file_buffer == NULL) {
        fprintf(stderr, "Memory allocation failed!\n");
        exit(1);
    }

    static uint8_t read_buffer[4*1024*1024];
    printf("Opening storage file %s...\n", argv[3]);
    FILE *fptr = fopen(argv[3], "r");
    if (!fptr) {
        fprintf(stderr, "Failed to open storage file\n");
        exit(1);
    }
    fread(image_storage, 4*1024*1024, 1, fptr);
    fclose(fptr);

    // Read target file, assuming file is less than 4 MiB
    printf("Opening target file %s...\n", argv[1]);
    FILE *fptr_target = fopen(argv[1], "r");
    size_t filesize = 0;
    if (fptr_target != NULL) {
        fread(file_buffer, 4*1024*1024, 1, fptr_target);
        fseek(fptr_target, 0, SEEK_END);
        filesize = ftell(fptr_target);
        fclose(fptr_target);
    } else {
        fprintf(stderr, "Failed to open target file\n");
        exit(1);
    }

    int filename_length = strlen(argv[1]);

    printf("Filename : %s\n",  argv[1]);
    printf("Filesize : %ld bytes\n", filesize);

    // Initialize filesystem
    printf("Initializing filesystem EXT2...\n");
    initialize_filesystem_ext2();

    struct EXT2DriverRequest request;
    struct EXT2DriverRequest reqread;
    printf("Filename       : %s\n", argv[1]);
    printf("Filename length: %d\n", filename_length);

    request.buf = file_buffer;
    request.buffer_size = filesize;
    request.name = argv[1];
    request.name_len = filename_length;
    request.is_directory = FALSE;
    sscanf(argv[2], "%u", &request.parent_inode);

    reqread = request;
    reqread.buf = read_buffer;
    int retcode = read(reqread);
    if (retcode == 0) {
        bool same = TRUE;
        for (uint32_t i = 0; i < filesize; i++) {
            if (read_buffer[i] != file_buffer[i]) {
                printf("Files do not match\n");
                same = FALSE;
                break;
            }
        }
        if (same) {
            printf("Files are the same\n");
        }
    }

    int is_replace = FALSE;
    retcode = write(&request);
    if (retcode == 1 && is_replace) {
        retcode = delete(request);
        retcode = write(&request);
    }
    if (retcode == 0)
        puts("Write success");
    else if (retcode == 1)
        puts("Error: File/folder name already exists");
    else if (retcode == 2)
        puts("Error: Invalid parent node index");
    else
        puts("Error: Unknown error");

    // Write image back to storage
    printf("Writing storage file back...\n");
    fptr = fopen(argv[3], "w");
    if (fptr) {
        fwrite(image_storage, 4 * 1024 * 1024, 1, fptr);
        fclose(fptr);
    } else {
        fprintf(stderr, "Failed to write storage file\n");
    }

    // Free memory
    free(image_storage);
    free(file_buffer);

    return 0;
}