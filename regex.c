//
// Created by PC on 2025-11-21.
//

#include <stdarg.h>
#include <string.h>

#include "automata.h"
#include "re_parse_string.h"
#include "utils.h"

bool re_match(const char* re_string, const char* input) {
    // va_list args;
    bool match_bytes = false;
    // va_start(args, input);
    //
    // if (va_arg(args, bool)) match_bytes = true;

    char_array postfix;
    size_t re_string_size = strlen(re_string);
    if (!re_string_size) re_string_size = 1;
    if (!mem_arena_initialized()) init_mem_arena(re_string_size*1024); // kind of arbitrary at the moment
    const int err = parse_re_string(re_string, &postfix);
    if (err) return false;

    // char printop[16];
    // for (int i = 0; i < postfix.length; ++i) {
    //     bool operator = true;
    //     const ASCII_CHAR current = postfix.items[i];
    //     const uint8_t utf8_bytes = utf8_len_table[current];
    //     if (utf8_bytes > 1) {
    //         for (uint8_t j = 0; j < utf8_bytes; ++j) {
    //             printf("%02X, ", postfix.items[i+j]);
    //         }
    //         i += utf8_bytes-1;
    //         continue;
    //     }
    //
    //     switch (current) {
    //         case RE_EMPTY:
    //             strcpy(printop, "EMPTY\0");
    //             break;
    //         case RE_OP_CONCAT:
    //             strcpy(printop, "CONCAT\0");
    //             break;
    //         case RE_OP_RANGE:
    //             strcpy(printop, "RANGE\0");
    //             break;
    //         case RE_OP_ANY_EXCEPT:
    //             strcpy(printop, "ANY_EXCEPT\0");
    //             break;
    //         case RE_OP_ANY:
    //             strcpy(printop, "DOT\0");
    //             break;
    //         case RE_OP_KLEENE_STAR:
    //             strcpy(printop, "STAR\0");
    //             break;
    //         case RE_OP_LPAREN:
    //             strcpy(printop, "LPAREN\0");
    //             break;
    //         case RE_OP_OPTIONAL:
    //             strcpy(printop, "MAYBE\0");
    //             break;
    //         case RE_OP_PLUS:
    //             strcpy(printop, "PLUS\0");
    //             break;
    //         case RE_OP_RPAREN:
    //             strcpy(printop, "RPAREN\0");
    //             break;
    //         case RE_OP_UNION:
    //             strcpy(printop, "UNION\0");
    //             break;
    //         default:
    //             operator = false;
    //             break;
    //     }
    //
    //     if (!operator)
    //         printf("%02X, ", postfix.items[i]);
    //     else
    //         printf("%s, ", printop);
    // }

    NFA nfa;
    postfix_to_nfa(&postfix, &nfa);
    const bool output = nfa_simulate(&nfa, (ASCII_CHAR*)input);
    destroy_arena();
    return output;
}
