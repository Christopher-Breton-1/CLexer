//
// Created by PC on 2025-11-21.
//

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "automata.h"
#include "convert_postfix.h"
#include "lexer.h"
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
    // TODO have a func output arena and not just have one for everything
    dynamic_array postfix;
    size_t re_string_size = strlen(re_string);
    if (!re_string_size) re_string_size = 1;
    if (!mem_arena_initialized()) init_mem_arena(re_string_size*1024); // kind of arbitrary at the moment
    arena_reset();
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

void re_test_match() {
    enum TOKENS {
        STARTOFTOKENS,
        STR = STARTOFTOKENS,
        INT,
        FLOAT,
        ARITHMETIC_OPS,
        LOGICAL_OPS,
        WHITESPACE,
        ID,
        MULTI_LINE_COMMENT,
        ENDOFTOKENS
    };
    constexpr size_t n_patterns = ENDOFTOKENS-STARTOFTOKENS;
    const ASCII_CHAR* re_patterns[] = {
        "('(![']|\\\\')*')|(\"(![\"]|\\\\\")*\")", // str
        "[0-9]+(_[0-9]+)*", //int
        "([0-9]+(_[0-9]+)*)*\\.[0-9]+", //float
        "\\*\\*|[=+\\-/*%]", // arithmetic operators
        "&&|\\|\\||==|\\!=|[<>!]", // boolean/logical/relational operators
        "[ \t\r\f\n]+", // whitespace
        "([_a-zA-Z]+([_a-zA-Z0-9])*)", // ids
        "/\\*(.)*\\*/" // multi-line comments
    };
    constexpr size_t n_inputs = 8;
    ASCII_CHAR* input_strings[] = {
        "'this is a valid string'", // should match STR
        "39_872_928", // should match INT
        "0.92884927", // should match FLOAT
        "+", // should match ARITHMETIC_OPS
        "&&", // should match LOGICAL_OPS
        " ", // should match WHITESPACE
        "_this_is_a_valid_id_99", // should match ID
        "098_8fjajjj3nn-", // should not match anything
    };
    ASCII_CHAR* combined_input_strings_valid = "'string token' 09_923_923 0.2387421 + && \n _id99";
    ASCII_CHAR* combined_input_strings_error = "'string token' 09_923_923 0.2387421 + && \n _id99 219_lfkajh'";
    ASCII_CHAR* combined_input_strings_newlines = "'string token'\n09_923_923 0.2387421\n+\n&&\n\n\n_id99\n\n/*one\ntwo\nthree*/";

    NFA nfa_array[n_patterns];

    for (size_t i = 0; i < n_patterns; ++i) {
        dynamic_array postfix;
        size_t re_string_size = strlen((char*)re_patterns[i]);
        if (!re_string_size) re_string_size = 1;
        if (!mem_arena_initialized()) init_mem_arena(re_string_size*1024); // kind of arbitrary at the moment
        arena_reset();

        const int err = parse_re_string((char*)re_patterns[i], &postfix);
        if (err) exit(1);

        nfa_array[i] = (NFA){};
        if (postfix_to_nfa(&postfix, &nfa_array[i]) != 0) exit(1);

        NFA_STATE* persistent_states = malloc(sizeof(NFA_STATE)*nfa_array[i].n_states);
        if (!persistent_states) exit(1);
        memcpy(persistent_states, nfa_array[i].states, sizeof(NFA_STATE)*nfa_array[i].n_states);
        nfa_array[i].states = persistent_states;

        TRANSITION* persistent_transitions = malloc(sizeof(TRANSITION)*nfa_array[i].n_transitions);
        if (!persistent_transitions) exit(1);
        memcpy(persistent_transitions, nfa_array[i].transitions, sizeof(TRANSITION)*nfa_array[i].n_transitions);
        nfa_array[i].transitions = persistent_transitions;

        NFA_FRAGMENT* persistent_frags = malloc(sizeof(NFA_FRAGMENT)*nfa_array[i].exception_frag_size);
        if (!persistent_frags) exit(1);
        memcpy(persistent_frags, nfa_array[i].exception_fragments, sizeof(NFA_FRAGMENT)*nfa_array[i].exception_frag_size);
        nfa_array[i].exception_fragments = persistent_frags;

        destroy_arena();
    }

    dynamic_array* accept_nfa_correspondance = init_dynamic_array(n_patterns, sizeof(uint16_t));
    NFA combined_nfa;
    if (combine_nfas_for_tokenization(nfa_array, n_patterns, &combined_nfa, accept_nfa_correspondance) != 0) exit(1);

    DFA* dfa = init_DFA();
    if (combined_nfa_to_dfa(&combined_nfa, n_patterns, accept_nfa_correspondance, dfa) != 0) exit(1); // may need to adjust if I hae many nfas

    free(combined_nfa.states);
    combined_nfa.states = nullptr;
    free(combined_nfa.transitions);
    combined_nfa.transitions = nullptr;
    free(combined_nfa.exception_fragments);
    combined_nfa.exception_fragments = nullptr;
    free_array(accept_nfa_correspondance);

    size_t non_dfa_size_bytes = sizeof(dfa) + (sizeof(DFA_STATE)*dfa->n_states) + (256*dfa->n_states*sizeof(int16_t));
    for (size_t i = 0; i < dfa->n_states; ++i) {
        if (dfa->states[i].token_correspondance == nullptr) continue;
        non_dfa_size_bytes += dfa->states[i].token_correspondance->capacity*dfa->states[i].token_correspondance->element_size;
    }

    // printf("\n\nNON MINIMIZED DFA BYTES: %zu\n", non_dfa_size_bytes);

    if (dfa_minimize(dfa) != 0) exit(1);

    LexToken token;
    const auto input = (InputSource){
        .type = STRING_INPUT,
        .string = {
            .input_text = (char*)combined_input_strings_newlines,
            .len = strlen((char*)combined_input_strings_newlines)
        }
    };
    char current_buffer[1024];
    char previous_buffer[1024];

    memcpy(current_buffer, input.string.input_text, input.string.len);
    auto reader = (InputReader){
        .input = input,
        .buffer_size = 1024,
        ._current_buffer = current_buffer,
        ._previous_buffer = previous_buffer,
        .current_symbol = &current_buffer[0],
        ._start_ptr = 0,
        ._forward_ptr = 0,
        .current_pos = 0,
        .current_line = 0,
        .current_col = 0,
        .eof_reached = false,
        .eof_pos = -1,
    };
    if (reader.buffer_size >= input.string.len) {
        reader.eof_reached = true;
        reader.eof_pos = input.string.len;
    }

    printf("INPUT STRING: \n%s\n\n", (char*)combined_input_strings_newlines);
    while (get_next_token(&reader, dfa, &token) == 0) {
        auto token_type = "";
        size_t token_line = token.line;
        size_t token_column = token.column;
        switch (token.type) {
            case STR:
                token_type = "STRING";
                break;
            case INT:
                token_type = "INT";
                break;
            case FLOAT:
                token_type = "FLOAT";
                break;
            case ARITHMETIC_OPS:
                token_type ="ARITHMETIC_OPERATOR";
                break;
            case LOGICAL_OPS:
                token_type = "LOGICAL_OPERATOR";
                break;
            case ID:
                token_type = "ID";
                break;
            case WHITESPACE:
                token_type = "WHITESPACE";
                break;
            case END_TOKEN:
                token_type = "END";
                break;
            case MULTI_LINE_COMMENT:
                token_type = "MULTI_LINE_COMMENT";
                break;
            default:
                token_type = "WHAT";
        }
        printf("TOKEN{type: %s, line_start:%zu, column_start: %zu}\n", token_type, token_line, token_column);
        if (token.type == END_TOKEN) break;
    }

    // uint16_t matched_items[n_patterns];
    // dynamic_array matched = {
    //     .capacity = n_patterns,
    //     .length = 0,
    //     .element_size = sizeof(uint16_t),
    //     .items = matched_items
    // };

    // for (int i = 0; i < n_inputs; ++i) {
    //     dfa_simulate_tokens(dfa, input_strings[i], strlen((char*)input_strings[i]), n_patterns, &matched);
    //     matched.length = 0;
    //     if (dfa_simulate_tokens(dfa, input_strings[i], strlen((char*)input_strings[i]), n_patterns, &matched)) {
    //         printf("Input string \"%s\" matched with:\n", (char*)input_strings[i]);
    //         for (size_t j = 0; j < matched.length; ++j) {
    //             switch (((uint16_t*)matched.items)[j]) {
    //                 case STR:
    //                     printf("    STRING pattern\n");
    //                     break;
    //                 case INT:
    //                     printf("    INT pattern\n");
    //                     break;
    //                 case FLOAT:
    //                     printf("    FLOAT pattern\n");
    //                     break;
    //                 case WHITESPACE:
    //                     printf("    WHITESPACE pattern\n");
    //                     break;
    //                 case ID:
    //                     printf("    ID pattern\n");
    //                     break;
    //                 case ARITHMETIC_OPS:
    //                     printf("    ARITHMETIC_OPS pattern\n");
    //                     break;
    //                 case LOGICAL_OPS:
    //                     printf("    LOGICAL_OPS pattern\n");
    //                     break;
    //                 default:
    //                     printf("WHAT? value: %d\n\n", ((uint16_t*)matched.items)[j]);
    //                     break;
    //             }
    //         }
    //     } else {
    //         printf("No match for input %s\n", (char*)input_strings[i]);
    //     }
    //     matched.length = 0;
    // }
    // size_t minimized_dfa_size_bytes = sizeof(dfa) + (sizeof(DFA_STATE)*dfa->n_states) + (256*dfa->n_states*sizeof(int16_t));
    // for (size_t i = 0; i < dfa->n_states; ++i) {
    //     if (dfa->states[i].token_correspondance == nullptr) continue;
    //     minimized_dfa_size_bytes += dfa->states[i].token_correspondance->capacity*dfa->states[i].token_correspondance->element_size;
    // }
    //
    // printf("\n\nFINAL MINIMIZED DFA BYTES: %zu\n", minimized_dfa_size_bytes);
    free_DFA(dfa);
}

