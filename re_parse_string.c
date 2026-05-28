//
// Created by Christopher Breton on 2025-11-17.
//
#include <stdint.h>
#include <string.h>

#include "utils.h"
#include "re_parse_string.h"

#include "convert_postfix.h"

//TODO: create error codes instead of just returning nullptr all the time


int parse_re_string(const char* input_string, dynamic_array* parsed_output) {

    const size_t input_size = strlen(input_string);
    const size_t alloc_size = !input_size ? 1 : input_size;
    dynamic_array parsed;
    // TODO check if arena alloc ok?
    parsed_output->items = arena_alloc(alloc_size*2);
    parsed_output->capacity = alloc_size*2;
    parsed_output->length = 0;
    parsed_output->element_size = sizeof(ASCII_CHAR);
    // memset(parsed_output->items, 0, parsed_output->capacity*parsed_output->element_size); // Not necessary with proper bounds checks

    parsed.items = arena_alloc(alloc_size*2);
    parsed.length = 0;
    parsed.capacity = alloc_size*2;
    parsed.element_size = sizeof(ASCII_CHAR);

    constexpr ASCII_CHAR re_empty = RE_EMPTY;
    constexpr ASCII_CHAR re_op_union = RE_OP_UNION;
    constexpr ASCII_CHAR re_op_concat = RE_OP_CONCAT;
    // constexpr ASCII_CHAR re_op_escape = RE_OP_ESCAPE;
    constexpr ASCII_CHAR re_op_any_except = RE_OP_ANY_EXCEPT;
    // constexpr ASCII_CHAR re_op_any = RE_OP_ANY;
    // constexpr ASCII_CHAR re_op_first = RE_OP_FIRST;
    // constexpr ASCII_CHAR re_op_last = RE_OP_LAST;
    // constexpr ASCII_CHAR re_op_kleene_star = RE_OP_KLEENE_STAR;
    constexpr ASCII_CHAR re_op_lparen = RE_OP_LPAREN;
    // constexpr ASCII_CHAR re_op_rparen = RE_OP_RPAREN;
    // constexpr ASCII_CHAR re_op_lbracket = RE_OP_LBRACKET;
    // constexpr ASCII_CHAR re_op_rbracket = RE_OP_RBRACKET;
    constexpr ASCII_CHAR re_op_range = RE_OP_RANGE;
    if (input_size == 0) {
        if (array_push(&re_empty, parsed_output) != 0)
            return -1;
        return 0;
    }

    bool escape = false;
    ASCII_CHAR op_char_prev = 0x00;

    ASCII_CHAR lookahead = 0x00;

    bool negate_next_class = false;

    for (size_t i = 0; i < input_size; ++i) {

        ASCII_CHAR current_char = input_string[i];
        unsigned int utf_8_bytes = utf8_len_table[current_char];
        unsigned int utf8_lookahead_bytes = 0;
        unsigned char op_char = OP_CHAR_BASE_MAP[current_char];
        unsigned char op_char_lookahead = 0x00;

        if (i + utf_8_bytes < input_size) {
            lookahead = input_string[i + utf_8_bytes];
            utf8_lookahead_bytes = utf8_len_table[lookahead];
            op_char_lookahead = OP_CHAR_BASE_MAP[lookahead];
        }

        switch (utf_8_bytes) {
            case 0:
                destroy_arena();
                return  -1;
            case 1:
                if (op_char != 0x00 && !escape) {
                    switch (op_char) {
                        case RE_OP_UNION:
                            bool previous_empty = false;
                            bool next_empty = false;

                            if (i == 0 || op_char_prev == RE_OP_LPAREN || op_char_prev == RE_OP_UNION || op_char_prev==RE_EMPTY) {
                                previous_empty = true;
                                if (op_char_prev != RE_EMPTY)
                                    if (array_push(&re_empty, &parsed) != 0)
                                        return -1;
                            }

                            if (op_char_lookahead == RE_OP_RPAREN || op_char_lookahead == RE_OP_UNION || i == input_size-1)
                                next_empty = true;

                            if (!previous_empty || previous_empty != next_empty  ) {
                                if (array_push(&re_op_union, &parsed) != 0)
                                    return -1;
                            }

                            if (i == input_size-1 || next_empty) {
                                if (!previous_empty)
                                    if (array_push(&re_empty, &parsed) != 0)
                                        return -1;
                                if (op_char_lookahead == RE_OP_UNION) ++i;
                                op_char_prev = RE_EMPTY;
                                continue;
                            }


                            break;

                        case RE_OP_LBRACKET: //only ascii ranges will be supported at the moment. UTF8 ok for char class but not range currently
                            //TODO ! handling to emit an RE_OP_ANY_EXCEPT token.
                            if (op_char_lookahead == RE_OP_RBRACKET) return -1;
                            if (array_push(&re_op_lparen, &parsed) != 0)
                                return -1;

                            const size_t initial_pos = i;

                            while (++i, i < input_size) {

                                current_char = input_string[i];
                                utf_8_bytes = utf8_len_table[current_char];
                                if (i == input_size-1 && current_char != ']') return -1;
                                lookahead = i < input_size-utf_8_bytes ? input_string[i+utf_8_bytes] : 0x00;

                                if (current_char == '\\' && !escape) {
                                    escape = true;
                                    continue;
                                }
                                if (!escape && current_char ==']') {
                                    current_char = RE_OP_RPAREN;
                                    if (array_push(&current_char, &parsed) != 0) return -1;
                                    if (negate_next_class) {
                                        if (array_push(&re_op_any_except, &parsed) != 0) return -1;
                                        negate_next_class = false;
                                    }
                                    break;
                                }
                                if (i > initial_pos+1)
                                    if (array_push(&re_op_union, &parsed) != 0) return -1;
                                if (lookahead == '-') { //if escaped, since we continue in the escape condition, '-' would be current_char.
                                    if (i > input_size-2) return -1;
                                    if (utf_8_bytes > 1) return -1;
                                    const ASCII_CHAR range_start = current_char;
                                    const ASCII_CHAR range_end = input_string[i + 2];
                                    if (utf8_len_table[range_end] > 1) return -1;
                                    if (range_start > range_end) return -1;
                                    if (array_push(&range_start, &parsed) != 0) return -1;
                                    if (array_push(&re_op_range, &parsed) != 0) return -1;
                                    if (array_push(&range_end, &parsed) != 0) return -1;
                                    i += 2;
                                    continue;
                                }
                                for (unsigned int j = 0; j < utf_8_bytes; ++j)
                                    if (array_push(&input_string[i+j], &parsed) != 0) return -1;
                                i += utf_8_bytes-1; // -1 becaues i will increment naturally on the next iteration
                                escape = false;
                            }
                            op_char = 0x00;
                            if (i + 1 < input_size) {
                                lookahead = input_string[i + 1];
                                utf8_lookahead_bytes = utf8_len_table[lookahead];
                                op_char_lookahead = OP_CHAR_BASE_MAP[lookahead];
                            }
                            break;
                        case RE_OP_ESCAPE:
                            escape = true;
                            break;
                        case RE_OP_ANY_EXCEPT:
                            if (i == input_size-1 || op_char_lookahead != RE_OP_LBRACKET) {
                                op_char = 0x00;
                                if (array_push(&current_char, &parsed) != 0) return -1;
                                break;
                            } else {
                                //escape must be encapsulated in a char class...if not then literal char ! is used.
                                negate_next_class = true;
                                break;
                            }
                        default:
                            ASCII_CHAR push_char = op_char;
                            if (op_char == RE_OP_RANGE) {
                                op_char = 0x00;
                                push_char = current_char;
                            }
                            if (array_push(&push_char, &parsed) != 0) return -1;
                            break;
                    }
                    break;
                }

                if (array_push(&current_char, &parsed) != 0) return -1;

                escape = false;
                op_char = 0x00;

                break;
            default:
                array_push(&current_char, &parsed);

                for (unsigned int j = 1; j < utf_8_bytes; ++j) {
                    current_char = input_string[++i];
                    if (array_push(&current_char, &parsed) != 0)
                        return -1;
                }

                break;
        }
        if (i < input_size-1 &&
            (utf_8_bytes > 1 || op_char == 0x00 || op_char == RE_OP_ANY || op_char >= RE_OP_KLEENE_STAR)
            && (utf8_lookahead_bytes > 1 || op_char_lookahead == RE_OP_ANY || op_char_lookahead == RE_OP_ANY_EXCEPT || op_char_lookahead <= RE_OP_LBRACKET || op_char_lookahead == RE_OP_RANGE)
            ) {
                array_push(&re_op_concat, &parsed);

            }

        op_char_prev = op_char;
    }

    return make_postfix(&parsed, parsed_output);
}
