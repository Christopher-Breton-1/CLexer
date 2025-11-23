//
// Created by PC on 2025-11-15.
//

#ifndef OPERATOR_ENUM_H
#define OPERATOR_ENUM_H

#define RE_EMPTY 0x80
#define RE_OP_FIRST 0x81
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>

enum RegexOperator {
    RE_OP_ESCAPE = RE_OP_FIRST,               // \ // escape character  0x81
    RE_OP_LPAREN,                             // (                      0x82
    RE_OP_LBRACKET,                           // [                      0x83

    RE_OP_UNION,                              // |                      0x84
    RE_OP_ANY,                                // . // any character     0x85
    RE_OP_RANGE,                               // -                      0x86
    RE_OP_ANY_EXCEPT,                        // !                      0x87
    RE_OP_CONCAT,                             // Concatenation          0x88

    RE_OP_KLEENE_STAR,                        // *                      0x89
    RE_OP_PLUS,                               // +                      0x8A
    RE_OP_OPTIONAL,                           // ?                      0x8B
    RE_OP_RPAREN,                             // )                      0x8C
    RE_OP_RBRACKET,                           // ]                      0x8D
    RE_OP_LAST = RE_OP_RBRACKET
};

typedef unsigned char ASCII_CHAR;

typedef struct {
    size_t capacity;
    size_t length;
    unsigned char* items;
} char_array;

static constexpr unsigned char OP_CHAR_BASE_MAP[256] = {
    ['*']  = RE_OP_KLEENE_STAR,
    ['+']  = RE_OP_PLUS,
    ['?']  = RE_OP_OPTIONAL,
    ['|']  = RE_OP_UNION,
    ['(']  = RE_OP_LPAREN,
    [')']  = RE_OP_RPAREN,
    ['.']  = RE_OP_ANY,
    ['[']  = RE_OP_LBRACKET,
    [']']  = RE_OP_RBRACKET,
    ['-']  = RE_OP_RANGE,
    ['!']  = RE_OP_ANY_EXCEPT,
    ['\\'] = RE_OP_ESCAPE,
};

static constexpr uint8_t utf8_len_table[256] = {
    // 0x00–0x7F: ASCII (1 byte)
    [0x00 ... 0x7F] = 1,

    // 0xC2–0xDF: 2-byte leading bytes
    [0xC2 ... 0xDF] = 2,

    // 0xE0–0xEF: 3-byte leading bytes
    [0xE0 ... 0xEF] = 3,

    // 0xF0–0xF4: 4-byte leading bytes
    [0xF0 ... 0xF4] = 4,

    // Everything else (0x80–0xBF continuation, 0xC0–0xC1, 0xF5–0xFF) stays 0
};

// static uint32_t unicode_code_point(char* bytes) {
//
// }

char_array* init_char_array(size_t n);

// nullptr_t free_char_array(char_array* input);
//
// int expand_array(char_array* arr, size_t new_cap);

int push_byte(unsigned char byte, char_array* byte_array);

// int push_n_bytes_lookbehind(char_array* output_array, const size_t start, const size_t end);

typedef struct {
    bool initialized;
    size_t size;
    size_t allocated;
    uint8_t* start_ptr;
    uint8_t* next_alloc;
} arena;

bool mem_arena_initialized();

int init_mem_arena(uint32_t size);

void destroy_arena();

void* arena_alloc(uint32_t size);

void arena_reset();

void arena_reset_next(size_t n);

void* arena_shift_back(const uint8_t* startptr, size_t size);

typedef struct {
    uint64_t* hashes;
    uint32_t* indices;
    size_t size;       // must be power of 2
    size_t count;      // number of entries
} HASH_TABLE;

uint64_t hash_bitset(const uint32_t* bitset, const size_t n_words);

int hash_table_init(HASH_TABLE* table, size_t initial_size);

void hash_table_free(HASH_TABLE* table);

// Returns existing index if found, -1 if inserted as new
int32_t hash_table_lookup_or_insert(HASH_TABLE* table, uint64_t hash, uint32_t new_idx);

#endif //OPERATOR_ENUM_H
