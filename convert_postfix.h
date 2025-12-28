//
// Created by PC on 2025-11-14.
//

#ifndef CONVERT_POSTFIX_H
#define CONVERT_POSTFIX_H

#include <stdlib.h>
#include <stdio.h>
#include "utils.h"

// TODO: replace with enqueue and refactor
// Currently: naive enqueue on a stack (using dynamic array structure instead of queue).
static void array_enqueue(const char item, dynamic_array *queue) {
    //printf("array_enqueue: %02X\n", item);
    array_push(&item, queue);
}

// TODO: replace with dequeue and refactor
// Currently: naive dequeue on a stack (using dynamic array structure instead of queue).
static char array_dequeue(dynamic_array* queue) {
    assert(queue->length > 0);
    const char first = ((char*)queue->items)[0];
    //printf("array_dequeue: %02X\n", first);
    for (size_t i = 1; i < queue->length; ++i)
        ((char*)queue->items)[i-1] = ((char*)queue->items)[i];
    --queue->length;
    return first;
}

static unsigned char* stack_top(const dynamic_array* stack) {
    return &((unsigned char*)stack->items)[stack->length-1];
}

static int precedence(const unsigned char op) {
    switch (op) {
        case RE_OP_ANY_EXCEPT:
        case RE_OP_PLUS:
        case RE_OP_KLEENE_STAR:
        case RE_OP_OPTIONAL:
            return 3;

        case RE_OP_CONCAT:
            return 2;

        case RE_OP_RANGE:
            return 1;

        case RE_OP_UNION:
            return 0;

        default:
            return -1;
    }
}

static int make_postfix(const dynamic_array* input, dynamic_array* queue) {
    // shunting yard
    ASCII_CHAR* mem_chunk = arena_alloc(input->length*sizeof(ASCII_CHAR));
    if (!mem_chunk) return -1;

    queue->length = 0;

    dynamic_array stack;
    stack.length = 0;
    stack.capacity = input->length;
    stack.items = mem_chunk;
    stack.element_size = sizeof(ASCII_CHAR);

    int paren_count = 0;
    int bracket_count = 0;

    for (size_t i = 0; i < input->length; ++i) {
        const unsigned char current = ((char*)input->items)[i];
        if (current >= RE_OP_FIRST && current <= RE_OP_LAST) { // handle operator char
            switch (current) {
                case RE_OP_LPAREN:
                    ++paren_count;
                    array_push(&current, &stack);
                    break;
                case RE_OP_RPAREN:
                    --paren_count;
                    if (paren_count < 0) {
                        printf("FUCK (rparen paren count less than 0)\n"); 
                        queue->items   = nullptr;
                        queue->length  = 0;
                        queue->capacity = 0;
                        return -1;
                    }
                    bool paren_unmatched = true;
                    while (stack.length > 0) {
                        const unsigned char popped = *(unsigned char*)array_pop(&stack);
                        if (popped == RE_OP_LPAREN) {
                            paren_unmatched = false;
                            break;
                        }
                        array_enqueue(popped, queue);
                    }
                    if (paren_unmatched) {
                        printf("FUCK (rparen paren unmatched)\n"); 
                        queue->items   = nullptr;
                        queue->length  = 0;
                        queue->capacity = 0;
                        return -1;
                    }
                    break;
                case RE_OP_LBRACKET:
                    ++bracket_count;
                    array_push(&current, &stack);
                    break;
                case RE_OP_RBRACKET:
                    --bracket_count;
                    if (bracket_count < 0) {
                        printf("FUCK (rbracket bracket count less than 0)\n");
                        queue->items   = nullptr;
                        queue->length  = 0;
                        queue->capacity = 0;
                        return -1;
                    }

                    bool bracket_unmatched = true;
                    while (stack.length > 0) {
                        const unsigned char popped = *(unsigned char*)array_pop(&stack);
                        if (popped == RE_OP_LBRACKET) {
                            bracket_unmatched = false;
                            break;
                        }
                        array_enqueue(popped, queue);
                    }
                    if (bracket_unmatched) {
                        printf("FUCK (rbracket bracket unmatched)\n");
                        queue->items   = nullptr;
                        queue->length  = 0;
                        queue->capacity = 0;
                        return -1;
                    }
                    break;
                case RE_OP_CONCAT:
                case RE_OP_RANGE:
                case RE_OP_UNION:

                    while (stack.length > 0 ) {
                        const unsigned char top = *stack_top(&stack);
                        if (top == RE_OP_LBRACKET || top == RE_OP_LPAREN) break;
                        if (precedence(top) < precedence(current)) break;
                        array_enqueue(*(unsigned char*)array_pop(&stack), queue);
                    }
                    array_push(&current, &stack);
                    break;
                default:
                    array_enqueue(current, queue);
                    break;
            }
        } else {
            array_enqueue(current, queue);
        }
    }

    while (stack.length > 0) {
        const unsigned char op = *(unsigned char*)array_pop(&stack);
        if (op == RE_OP_LPAREN || op == RE_OP_LBRACKET) {
            queue->items   = nullptr;
            queue->length  = 0;
            queue->capacity = 0;
            return -1;
        }
        array_enqueue(op, queue);
    }

    arena_reset_next(stack.capacity+input->capacity);
    return 0;
}


#endif //CONVERT_POSTFIX_H
