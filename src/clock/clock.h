#ifndef _CLOCK_H
#define _CLOCK_H

#include <stdint.h>
#include <stddef.h>
#include <stdarg.h> 

typedef struct {
    int32_t row;
    int32_t col;
} CP;

typedef struct {
    uint32_t count;
    uint32_t text_color;
} putsExtraAttribute;

struct Time {
    uint32_t second;
    uint32_t minute;
    uint32_t hour;
    uint32_t day;
    uint32_t month;
    uint32_t year;
};

#define DEFAULT_ROW 24
#define DEFAULT_COL 60

void syscall_clock(uint32_t eax, uint32_t ebx, uint32_t ecx, uint32_t edx);


#endif