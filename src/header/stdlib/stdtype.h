#ifndef _STDTYPE_H
#define _STDTYPE_H

#include <stdint.h>
#include <stddef.h>

// Tipe data umum yang digunakan di seluruh sistem
typedef uint8_t  byte;
typedef uint16_t word;
typedef uint32_t dword;
typedef uint64_t qword;

// Tipe data untuk integer signed
typedef signed char int8_t;  // Menambahkan definisi untuk int8_t jika belum ada
typedef signed short int16_t;
typedef signed int int32_t;
typedef signed long long int64_t;

#endif