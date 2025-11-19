//
// Created by Christopher Breton on 2025-11-17.
//
#include <stdint.h>
#include <string.h>

#include "utils.h"
#include "re_parse_string.h"

//TODO: create error codes instead of just returning nullptr all the time


char_array* parse_re_string(const char* input_string) {
    if (!mem_arena_initialized()) init_mem_arena(strlen(input_string)*9+3*sizeof(char_array)); //6 for now, to be adjusted. This is probably not where I want to initialize this memory?

    const size_t input_size = strlen(input_string);

    char_array* output = init_char_array(input_size*3);

    if (input_size == 0) {
        if (push_byte(RE_EMPTY, output) != 0)
            return nullptr;
        return output;
    }

    bool escape = false;
    ASCII_CHAR op_char_prev = 0x00;

    ASCII_CHAR lookahead = 0x00;

    for (size_t i = 0; i < input_size; ++i) {

        ASCII_CHAR current_char = input_string[i];
        unsigned int utf_8_bytes = utf8_len_table[current_char];
        unsigned int utf8_lookahead_bytes = 0;
        const unsigned char op_char = OP_CHAR_BASE_MAP[current_char];
        unsigned char op_char_lookahead = 0x00;

        if (i + utf_8_bytes < input_size) {
            lookahead = input_string[i + utf_8_bytes];
            utf8_lookahead_bytes = utf8_len_table[lookahead];
            op_char_lookahead = OP_CHAR_BASE_MAP[lookahead];
        }

        switch (utf_8_bytes) {
            case 0:
                destroy_arena();
                return nullptr;
            case 1:
                if (op_char != 0x00 && !escape) {
                    switch (op_char) {
                        // case RE_ANY_EXCEPT: // rename to any except. serves as an op to accept any char. If symbol after !
                        // is a character, that singular character is the except. If multiple characters are to be excluded,
                        // what follows the ! character must be surrounded by square brackets.
                        case RE_OP_UNION:
                            bool previous_empty = false;
                            bool next_empty = false;

                            if (i == 0 || op_char_prev == RE_OP_LPAREN || op_char_prev == RE_OP_UNION || op_char_prev==RE_EMPTY) {
                                previous_empty = true;
                                if (op_char_prev != RE_EMPTY)
                                    if (push_byte(RE_EMPTY, output) != 0)
                                        return nullptr;
                            }

                            if (op_char_lookahead == RE_OP_RPAREN || op_char_lookahead == RE_OP_UNION || i == input_size-1)
                                next_empty = true;

                            if (!previous_empty || previous_empty != next_empty  ) {
                                if (push_byte(RE_OP_UNION, output) != 0)
                                    return nullptr;
                            }

                            if (i == input_size-1 || next_empty) {
                                if (!previous_empty)
                                    if (push_byte(RE_EMPTY, output) != 0)
                                        return nullptr;
                                if (op_char_lookahead == RE_OP_UNION) ++i;
                                op_char_prev = RE_EMPTY;
                                continue;
                            }


                            break;

                        case RE_OP_LBRACKET: //only ascii ranges will be supported at the moment. UTF8 ok for char class but not range currently
                            //TODO ! handling to emit an RE_OP_ANY_EXCEPT token.
                            if (op_char_lookahead == RE_OP_RBRACKET) return nullptr;
                            if (push_byte(RE_OP_LPAREN, output) != 0)
                                return nullptr;

                            const size_t initial_pos = i;

                            while (++i, i < input_size) {

                                current_char = input_string[i];
                                utf_8_bytes = utf8_len_table[current_char];
                                if (i == input_size-1 && current_char != ']') return nullptr;
                                lookahead = i < input_size-utf_8_bytes ? input_string[i+utf_8_bytes] : 0x00;

                                if (current_char == '\\' && !escape) {
                                    escape = true;
                                    continue;
                                }
                                if (!escape && current_char ==']') {
                                    current_char = RE_OP_RPAREN;
                                    if (push_byte(current_char, output) != 0) return nullptr;
                                    break;
                                }
                                if (i > initial_pos+1)
                                    if (push_byte(RE_OP_UNION, output) != 0) return nullptr;
                                if (lookahead == '-') { //if escaped, since we continue in the escape condition, '-' would be current_char.
                                    if (i > input_size-2) return nullptr;
                                    if (utf_8_bytes > 1) return nullptr;
                                    const ASCII_CHAR range_start = current_char;
                                    const ASCII_CHAR range_end = input_string[i + 2];
                                    if (utf8_len_table[range_end] > 1) return nullptr;
                                    if (range_start > range_end) return nullptr;
                                    if (push_byte(range_start, output) != 0) return nullptr;
                                    if (push_byte(RE_OP_RANGE, output) != 0) return nullptr;
                                    if (push_byte(range_end, output) != 0) return nullptr;
                                    i += 2;
                                    continue;
                                }
                                for (uint8_t j = 0; j < utf_8_bytes; ++j)
                                    if (push_byte(input_string[i+j], output) != 0) return nullptr;
                                i += utf_8_bytes-1; // -1 becaues i will increment naturally on the next iteration
                                escape = false;
                            }
                            break;
                        case RE_OP_ESCAPE:
                            escape = true;
                            break;
                        default:
                            if (push_byte(op_char, output) != 0) return nullptr;
                            break;
                    }
                    break;
                }

                if (push_byte(current_char, output) != 0) return nullptr;

                escape = false;

                break;
            default:
                push_byte(current_char, output);

                for (unsigned int j = 1; j < utf_8_bytes; ++j) {
                    current_char = input_string[++i];
                    if (push_byte(current_char, output) != 0)
                        return nullptr;
                }

                break;
        }
        if (i < input_size-1 &&
            (utf_8_bytes > 1 || op_char == 0x00 || op_char == RE_OP_ANY || op_char >= RE_OP_KLEENE_STAR)
            && (utf8_lookahead_bytes > 1 || op_char_lookahead == RE_OP_ANY || op_char_lookahead <= RE_OP_LBRACKET)
            ) {
                push_byte(RE_OP_CONCAT, output);

            }

        op_char_prev = op_char;
    }

    return output;
}
