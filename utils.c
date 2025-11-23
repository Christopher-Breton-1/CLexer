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

// hash function below
// provided by claude sonnet 4.5
// uint64_t to make probability of collisions exceedingly low as to be ignored...
// probably


uint64_t hash_bitset(const uint32_t* bitset, const size_t n_words) {
    uint64_t h = 14695981039346656037ULL;
    for (size_t i = 0; i < n_words; i++) {
        h ^= (bitset[i] & 0xFF);
        h *= 1099511628211ULL;
        h ^= ((bitset[i] >> 8) & 0xFF);
        h *= 1099511628211ULL;
        h ^= ((bitset[i] >> 16) & 0xFF);
        h *= 1099511628211ULL;
        h ^= (bitset[i] >> 24);
        h *= 1099511628211ULL;
    }
    return h;
}

int hash_table_init(HASH_TABLE* table, size_t initial_size) {
    // Round up to power of 2
    size_t size = 1;
    while (size < initial_size) size <<= 1;

    table->hashes = calloc(size, sizeof(uint64_t));
    table->indices = malloc(size * sizeof(uint32_t));
    table->size = size;
    table->count = 0;

    if (!table->hashes || !table->indices) {
        free(table->hashes);
        free(table->indices);
        return -1;
    }
    return 0;
}

void hash_table_free(HASH_TABLE* table) {
    free(table->hashes);
    free(table->indices);
    table->hashes = nullptr;
    table->indices = nullptr;
    table->size = 0;
    table->count = 0;
}

// Returns existing index if found, -1 if inserted as new
int32_t hash_table_lookup_or_insert(HASH_TABLE* table, const uint64_t hash, const uint32_t new_idx) {
    const size_t mask = table->size - 1;
    size_t slot = hash & mask;

    while (table->hashes[slot] != 0) {
        if (table->hashes[slot] == hash)
            return (int32_t)table->indices[slot];
        slot = (slot + 1) & mask;
    }

    table->hashes[slot] = hash;
    table->indices[slot] = new_idx;
    table->count++;
    return -1;
}