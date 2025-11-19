//
// Created by PC on 2025-11-14.
//

#ifndef CONVERT_POSTFIX_H
#define CONVERT_POSTFIX_H

#include <stdlib.h>

#include "utils.h"


static void enqueue(const char item, char_array* queue) {
    //printf("enqueue: %02X\n", item);
    push_byte(item, queue);
}

static char dequeue(char_array* queue) {
    assert(queue->length > 0);
    const char first = queue->items[0];
    //printf("dequeue: %02X\n", first);
    for (size_t i = 1; i < queue->length; ++i)
        queue->items[i-1] = queue->items[i];
    --queue->length;
    return first;
}

static void stack_push(const char item, char_array* stack) {
    //printf("stack push: %02X\n", item);
    push_byte(item, stack);
}

static unsigned char stack_pop(char_array* stack) {
    assert(stack->length > 0);
    //printf("stack pop: %02X\n", stack->items[stack->length-1]);
    return stack->items[--stack->length];

}

static unsigned char* stack_top(const char_array* stack) {
    return &stack->items[stack->length-1];
}

static int precedence(const unsigned char op) {
    switch (op) {
        case RE_OP_PLUS:
        case RE_OP_KLEENE_STAR:
        case RE_OP_OPTIONAL:
            return 3;

        case RE_OP_CONCAT:
            return 2;

        case RE_OP_RANGE:
            return 1;

        case RE_OP_ANY_EXCEPT:
        case RE_OP_UNION:
            return 0;

        default:
            return -1;
    }
}

static int make_postfix(const char_array* input, char_array* queue) {
    // shunting yard
    ASCII_CHAR* mem_chunk = arena_alloc(2*input->length*sizeof(ASCII_CHAR));
    if (!mem_chunk) return -1;

    queue->length = 0;
    queue->capacity = input->length;
    queue->items = mem_chunk;

    char_array stack;
    stack.length = 0;
    stack.capacity = input->length;
    stack.items = &mem_chunk[input->length];


    int paren_count = 0;
    int bracket_count = 0;

    for (size_t i = 0; i < input->length; ++i) {
        const unsigned char current = input->items[i];
        if (current >= RE_OP_FIRST && current <= RE_OP_LAST) { // handle operator char
            switch (current) {
                case RE_OP_LPAREN:
                    ++paren_count;
                    stack_push(current, &stack);
                    break;
                case RE_OP_RPAREN:
                    --paren_count;
                    if (paren_count < 0) {
                        printf("FUCK (rparen paren count less than 0)\n"); 
                        //free(mem_chunk);
                        queue->items   = nullptr;
                        queue->length  = 0;
                        queue->capacity = 0;
                        return -1;
                    }
                    bool paren_unmatched = true;
                    while (stack.length > 0) {
                        const unsigned char popped = stack_pop(&stack);
                        if (popped == RE_OP_LPAREN) {
                            paren_unmatched = false;
                            break;
                        }
                        enqueue(popped, queue);
                    }
                    if (paren_unmatched) {
                        printf("FUCK (rparen paren unmatched)\n"); 
                        //free(mem_chunk);
                        queue->items   = nullptr;
                        queue->length  = 0;
                        queue->capacity = 0;
                        return -1;
                    }
                    break;
                case RE_OP_LBRACKET:
                    ++bracket_count;
                    stack_push(current, &stack);
                    break;
                case RE_OP_RBRACKET:
                    --bracket_count;
                    if (bracket_count < 0) {
                        printf("FUCK (rbracket bracket count less than 0)\n");
                        //free(mem_chunk);
                        queue->items   = nullptr;
                        queue->length  = 0;
                        queue->capacity = 0;
                        return -1;
                    }

                    bool bracket_unmatched = true;
                    while (stack.length > 0) {
                        const unsigned char popped = stack_pop(&stack);
                        if (popped == RE_OP_LBRACKET) {
                            bracket_unmatched = false;
                            break;
                        }
                        enqueue(popped, queue);
                    }
                    if (bracket_unmatched) {
                        printf("FUCK (rbracket bracket unmatched)\n");
                        //free(mem_chunk);
                        queue->items   = nullptr;
                        queue->length  = 0;
                        queue->capacity = 0;
                        return -1;
                    }
                    break;
                case RE_OP_CONCAT:
                case RE_OP_ANY_EXCEPT:
                case RE_OP_RANGE:
                case RE_OP_UNION:

                    while (stack.length > 0 ) {
                        const unsigned char top = *stack_top(&stack);
                        if (top == RE_OP_LBRACKET || top == RE_OP_LPAREN) break;
                        if (precedence(top) < precedence(current)) break;
                        enqueue(stack_pop(&stack), queue);
                    }
                    stack_push(current, &stack);
                    break;
                default:
                    enqueue(current, queue);
                    break;
            }
        } else {
            enqueue(current, queue);
        }
    }

    while (stack.length > 0) {
        const unsigned char op = stack_pop(&stack);
        if (op == RE_OP_LPAREN || op == RE_OP_LBRACKET) {
            //free(mem_chunk);
            queue->items   = nullptr;
            queue->length  = 0;
            queue->capacity = 0;
            return -1;
        }
        enqueue(op, queue);
    }

    return 0;
}


#endif //CONVERT_POSTFIX_H
