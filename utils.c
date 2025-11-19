//
// Created by PC on 2025-11-19.
//
//
// Created by PC on 2025-11-15.
//

#define RE_EMPTY 0x80
#define RE_OP_FIRST 0x81

#include <stdint.h>
#include <stdlib.h>
#include "utils.h"

#include <stdio.h>


// static uint32_t unicode_code_point(char* bytes) {
//
// }

char_array* init_char_array(const size_t n) {
    if (!mem_arena_initialized()) init_mem_arena(n*2);
    char_array* output = arena_alloc(sizeof(char_array));
    if (!output) return nullptr;
    const uint8_t alloc = n < 255 ? 255 : n;
    output->items = arena_alloc(alloc);
    if (!output->items) return nullptr;
    output->length = 0;
    output->capacity = alloc;
    return output;
}

// nullptr_t free_char_array(char_array* input) {
//     free(input->items);
//     free(input);
//     return nullptr;
// }
//
// int expand_array(char_array* arr, const size_t new_cap) {
//     unsigned char* new_arr = realloc(arr->items, new_cap);
//     if (!new_arr) return -1;
//     arr->items = new_arr;
//     arr->capacity = new_cap;
//     return 0;
// }

int push_byte(const unsigned char byte, char_array* byte_array) {
    // if (byte_array->length == byte_array->capacity) {
    //     if (expand_array(byte_array, byte_array->capacity*2) == -1) return -1;
    // }
    assert(byte_array->length < byte_array->capacity);
    byte_array->items[byte_array->length++] = byte;
    return 0;
}


arena mem;

bool mem_arena_initialized() {
    return mem.initialized;
}

int init_mem_arena(const uint32_t size) {
    mem.start_ptr = malloc(size);
    if (!mem.start_ptr) {
        return -1;
    }
    mem.next_alloc = mem.start_ptr;
    mem.size = size;
    mem.initialized=true;
    return 0;
}

void destroy_arena() {
    free(mem.start_ptr);
    mem.start_ptr = nullptr;
    mem.next_alloc = nullptr;
    mem.size = 0;
    mem.allocated=0;
    mem.initialized=false;
}

void* arena_alloc(const uint32_t size) {
    if (mem.allocated + size > mem.size) {
        const size_t new_size = mem.size < size? size*2 : mem.size*2;
        void* new_ptr = realloc(mem.start_ptr, new_size);
        if (!new_ptr) return nullptr;
        mem.next_alloc=new_ptr+mem.allocated;
        mem.start_ptr = new_ptr;
        mem.size = new_size;
        printf("expanding");
    }

    void* ret = mem.next_alloc;
    mem.next_alloc = mem.next_alloc+size;
    mem.allocated += size;

    return ret;
}

void arena_reset() {
    mem.next_alloc = mem.start_ptr;
    mem.allocated = 0;
}
