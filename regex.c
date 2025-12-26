//
// Created by PC on 2025-11-21.
//

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "automata.h"
#include "re_parse_string.h"
#include "utils.h"


void print_postfix(const dynamic_array* postfix) {
    char printop[16];
    for (int i = 0; i < postfix->length; ++i) {
        bool operator = true;
        const ASCII_CHAR current = ((ASCII_CHAR*)postfix->items)[i];
        const uint8_t utf8_bytes = utf8_len_table[current];
        if (utf8_bytes > 1) {
            for (uint8_t j = 0; j < utf8_bytes; ++j) {
                printf("%02X, ", ((ASCII_CHAR*)postfix->items)[i+j]);
            }
            i += utf8_bytes-1;
            continue;
        }

        switch (current) {
            case RE_EMPTY:
                strcpy(printop, "EMPTY\0");
                break;
            case RE_OP_CONCAT:
                strcpy(printop, "CONCAT\0");
                break;
            case RE_OP_RANGE:
                strcpy(printop, "RANGE\0");
                break;
            case RE_OP_ANY_EXCEPT:
                strcpy(printop, "ANY_EXCEPT\0");
                break;
            case RE_OP_ANY:
                strcpy(printop, "DOT\0");
                break;
            case RE_OP_KLEENE_STAR:
                strcpy(printop, "STAR\0");
                break;
            case RE_OP_LPAREN:
                strcpy(printop, "LPAREN\0");
                break;
            case RE_OP_OPTIONAL:
                strcpy(printop, "MAYBE\0");
                break;
            case RE_OP_PLUS:
                strcpy(printop, "PLUS\0");
                break;
            case RE_OP_RPAREN:
                strcpy(printop, "RPAREN\0");
                break;
            case RE_OP_UNION:
                strcpy(printop, "UNION\0");
                break;
            default:
                operator = false;
                break;
        }

        if (!operator)
            printf("%02X, ", ((ASCII_CHAR*)postfix->items)[i]);
        else
            printf("%s, ", printop);
    }
}
bool re_match(const char* re_string, const char* input, const size_t input_size) {
    // va_list args;
    // bool match_bytes = false;
    // va_start(args, input);
    //
    // if (va_arg(args, bool)) match_bytes = true;

    dynamic_array postfix;
    size_t re_string_size = strlen(re_string);
    if (!re_string_size) re_string_size = 1;
    if (!mem_arena_initialized()) init_mem_arena(re_string_size*1024); // kind of arbitrary at the moment TODO figure this out or use dynamic alloc.
    const int err = parse_re_string(re_string, &postfix);
    if (err) return false;

    NFA nfa;
    postfix_to_nfa(&postfix, &nfa);
    const bool output = nfa_simulate(&nfa, (ASCII_CHAR*)input, input_size);
    destroy_arena();
    return output;
}

int re_compile_nfa(const char* re_string, NFA* output_nfa) {
    dynamic_array postfix;
    size_t re_string_size = strlen(re_string);
    if (!re_string_size) re_string_size = 1;
    if (!mem_arena_initialized()) init_mem_arena(re_string_size*1024); // kind of arbitrary at the moment
    const int err = parse_re_string(re_string, &postfix);
    if (err) return -1;

    postfix_to_nfa(&postfix, output_nfa);
    return 0;
}

bool re_match_compiled_nfa(const NFA* nfa, const ASCII_CHAR* input, const size_t input_size) {
    return nfa_simulate(nfa, input, input_size);
}

int re_compile(const char* re_string, DFA* output_dfa) {
    dynamic_array postfix;
    size_t re_string_size = strlen(re_string);
    if (!re_string_size) re_string_size = 1;
    if (!mem_arena_initialized()) init_mem_arena(re_string_size*1024); // kind of arbitrary at the moment
    const int err = parse_re_string(re_string, &postfix);
    if (err) return -1;

    NFA nfa;
    if (postfix_to_nfa(&postfix, &nfa) != 0) return -1;

    if (single_nfa_to_dfa(&nfa, output_dfa) != 0) return -1; // may need to adjust if I hae many nfas
    destroy_arena();
    return 0;
}

bool re_match_compiled(const DFA* dfa, const ASCII_CHAR* input, const size_t input_size) {
    return dfa_simulate(dfa, input, input_size);
}