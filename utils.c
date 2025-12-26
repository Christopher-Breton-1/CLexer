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
#include <string.h>


dynamic_array* init_dynamic_array(const size_t n, const size_t element_size) {
    dynamic_array* output = malloc(sizeof(dynamic_array));
    if (!output) return nullptr;
    output->items = malloc(n*element_size);
    if (!output->items) {
        free(output);
        return nullptr;
    }
    output->length = 0;
    output->capacity = n;
    output->element_size = element_size;
    return output;
}

nullptr_t free_array(dynamic_array* array) {
    free(array->items);
    array->items = nullptr;
    array->capacity = 0;
    array->length = 0;
    array->element_size = 0;
    free(array);
    return nullptr;
}

void free_many_arrays(const dynamic_array* arrays) {
    for (size_t i = 0; i < arrays->length; ++i) {
        free_array(((dynamic_array**)arrays->items)[i]);
    }
}

int expand_array(dynamic_array* array, const size_t new_cap) {
    void* tmp = realloc(array->items, new_cap*array->element_size);
    if (tmp) {
        array->items = tmp;
        array->capacity = new_cap;
    } else {
        return -1;
    }
    return 0;
}

int array_push(const void* element, dynamic_array* array) {
    if (array->length == array->capacity) {
        if (expand_array(array, array->capacity*2) == -1) return -1;
    }
    assert(array->length < array->capacity);
    char* dest = (char*)array->items + array->length++*array->element_size;
    memcpy(dest, element, array->element_size);
    return 0;
}

void* array_pop(dynamic_array* array) {
    if (array->length == 0) return nullptr;
    --array->length;
    return (char*)array->items + (array->length * array->element_size);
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
    // printf("\ncurrent mem size: %zu\ncurrently allocated: %zu\nrequested: %d\n\n", mem.size, mem.allocated, size);
    assert(mem.allocated + size <= mem.size);
    void* ret = mem.next_alloc;
    mem.next_alloc = mem.next_alloc+size;
    mem.allocated += size;

    return ret;
}

void arena_reset() {
    mem.next_alloc = mem.start_ptr;
    mem.allocated = 0;
}

void arena_reset_next(const size_t n) {
    assert((int64_t)mem.allocated - (int64_t)n >= 0);
    mem.next_alloc -= n;
    mem.allocated -= n;
}

void* arena_shift_back(const uint8_t* startptr, const size_t size) {
    assert(startptr+size <= mem.start_ptr + mem.allocated);
    assert(startptr >= mem.start_ptr);
    mem.allocated = size;
    mem.next_alloc = mem.start_ptr + size;
    if (size != 0)
        memmove(mem.start_ptr, startptr, size);
    return mem.start_ptr;
}