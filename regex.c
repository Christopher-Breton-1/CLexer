//
// Created by PC on 2025-11-21.
//

#include "regex.h"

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
    if (!mem_arena_initialized()) {
        init_mem_arena(re_string_size * 1024);
    } else {
        arena_reset();
    }
    const int err = parse_re_string(re_string, &postfix);
    if (err) return -1;

    NFA temp_nfa = {0};
    if (postfix_to_nfa(&postfix, &temp_nfa) != 0) return -1;
    if (NFA_deepcopy_into(&temp_nfa, output_nfa) != 0) return -1;

    return 0;
}


bool re_match_compiled_nfa(const NFA* nfa, const ASCII_CHAR* input, const size_t input_size) {
    return nfa_simulate(nfa, input, input_size);
}

int re_compile(const char* re_string, DFA* output_dfa) {
    // TODO have a func output arena and not just have one for everything
    //  or just malloc and free as needed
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
    // Minimize?? Should I make this optional?
    if (dfa_minimize(output_dfa) != 0) return -1;
    destroy_arena();
    return 0;
}

bool re_match_compiled(const DFA* dfa, const ASCII_CHAR* input, const size_t input_size) {
    return dfa_simulate(dfa, input, input_size);
}

// bool re_match_compiled_tokens(const DFA* dfa, const ASCII_CHAR* input, const size_t input_size, dynamic_array* matched) {
//     return dfa_simulate_tokens(dfa, input, input_size, matched);
// }


int re_multipattern_compile(const char** patterns, const size_t n_patterns, DFA* out_dfa) {
    if (!mem_arena_initialized()) {
        const int err = init_mem_arena(10 * 1024); //init to 10kb because why not
        if (err != 0) return -1;
    } else {
        arena_reset();
    }
    NFA* nfa_array = malloc(sizeof(NFA)*n_patterns);
    if (!nfa_array) {
        destroy_arena();
        return -1;
    }
    for (size_t i = 0; i < n_patterns; ++i) {
        dynamic_array postfix;
        if (parse_re_string(patterns[i], &postfix) != 0) {
            return -1;
        }

        NFA nfa;
        if (postfix_to_nfa(&postfix, &nfa) != 0) {
            destroy_arena();
            for (size_t j = 0; j < i; ++j) {
                free(nfa_array[j].transitions);
                free(nfa_array[j].states);
                free(nfa_array[j].exception_fragments);
            }
            free(nfa_array);
            return -1;
        }
        NFA_STATE* nfa_states = malloc(sizeof(NFA_STATE) * nfa.n_states);
        // TODO make an nfa free function.
        if (!nfa_states) {
            for (size_t j = 0; j < i; ++j) {
                free(nfa_array[j].transitions);
                free(nfa_array[j].states);
                free(nfa_array[j].exception_fragments);
            }
            return -1;
        }
        memcpy(nfa_states, nfa.states, nfa.n_states*sizeof(NFA_STATE)); // TODO check for error here?
        TRANSITION* nfa_transitions = malloc(sizeof(TRANSITION) * nfa.n_transitions);
        if (!nfa_transitions) {
            destroy_arena();
            for (size_t j = 0; j < i; ++j) {
                free(nfa_array[j].transitions);
                free(nfa_array[j].states);
                free(nfa_array[j].exception_fragments);
            }
            free(nfa_states);
            free(nfa_array);
            return -1;
        }
        memcpy(nfa_transitions, nfa.transitions, nfa.n_transitions*sizeof(TRANSITION)); // TODO check for failed copy
        NFA_FRAGMENT* nfa_exception_fragments = malloc(sizeof(NFA_FRAGMENT)*nfa.exception_frag_size);
        if (!nfa_exception_fragments) {
            destroy_arena();
            for (size_t j = 0; j < i; ++j) {
                free(nfa_array[j].transitions);
                free(nfa_array[j].states);
                free(nfa_array[j].exception_fragments);
            }
            free(nfa_states);
            free(nfa_transitions);
            free(nfa_array);
            return -1;
        }
        memcpy(nfa_exception_fragments, nfa.exception_fragments, nfa.exception_frag_size*sizeof(NFA_FRAGMENT)); // TODO check for failed copy

        nfa.states = nfa_states;
        nfa.transitions = nfa_transitions;
        nfa.exception_fragments = nfa_exception_fragments;
        nfa_array[i] = nfa;
        arena_reset();
    }
    destroy_arena();
    dynamic_array* accept_nfa_correspondance = init_dynamic_array(n_patterns, sizeof(uint16_t));
    if (!accept_nfa_correspondance) {
        for (size_t i = 0; i < n_patterns; ++i) {
            free(nfa_array[i].transitions);
            free(nfa_array[i].states);
            free(nfa_array[i].exception_fragments);
        }
        free(nfa_array);
        return -1;
    }
    NFA combined_nfa;
    if (combine_nfas_for_tokenization(nfa_array, n_patterns, &combined_nfa, accept_nfa_correspondance) != 0) {
        for (size_t i = 0; i < n_patterns; ++i) {
            free(nfa_array[i].transitions);
            free(nfa_array[i].states);
            free(nfa_array[i].exception_fragments);
        }
        free_array(accept_nfa_correspondance);
        free(nfa_array);
        return -1;
    }
    free(nfa_array);

    if (combined_nfa_to_dfa(&combined_nfa, n_patterns, accept_nfa_correspondance, out_dfa) != 0) {
        free(combined_nfa.states);
        free(combined_nfa.transitions);
        free(combined_nfa.exception_fragments);
        free_array(accept_nfa_correspondance);
        return -1;
    }
    free(combined_nfa.states);
    free(combined_nfa.transitions);
    free(combined_nfa.exception_fragments);
    free_array(accept_nfa_correspondance);
    if (dfa_minimize(out_dfa) != 0) { // TODO do I have anything to free here?
        return -1;
    }
    return 0;
}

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

static LexTokenBase* buf = nullptr;
static size_t bufsize = 0;
static FILE* savefile = nullptr;
static const char* token_save_file = "../test/test_tokens";

static FILE* input_file = nullptr;
static const char* input_file_path = "../test/filetest1";
static size_t total_tokens = 0;

static void token_postprocess(const LexTokenBase* _token, void* userdata) {
    ++total_tokens;
    if (buf == nullptr) {
        buf = malloc(1024 * sizeof(LexTokenBase));
        if (!buf) exit(999);
    }

    buf[bufsize++] = *_token;
    if (savefile == nullptr) savefile = fopen(token_save_file, "a");
    if (bufsize == 1024 || LexToken_Type(_token) == END_TOKEN) {
        if (!savefile) exit(888);
        const size_t n = fwrite(buf, sizeof(LexTokenPos), bufsize, savefile);
        if (n != bufsize) exit (777);
        bufsize = 0;
    }
    auto token_type = "";
    const size_t token_line = ((LexTokenPos*)_token)->line;
    const size_t token_column = ((LexTokenPos*)_token)->column;
    const size_t lexeme_length = LexToken_Length(_token);
    if (input_file == nullptr) exit(555);
    char* lexeme = malloc(lexeme_length+1);
    if (!lexeme) exit(666);
    const long pos = ftell(input_file);
    fseek(input_file, LexToken_Start(_token), SEEK_SET);
    fread(lexeme, 1, lexeme_length, input_file);
    fseek(input_file, pos, SEEK_SET);
    lexeme[lexeme_length] = 0x00;
    switch (LexToken_Type(_token)) {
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
    printf("TOKEN{type: %s, lexeme: %s, line_start: %zu, column_start: %zu}\n", token_type, lexeme, token_line+1, token_column+1);
    if (LexToken_Type(_token) == END_TOKEN) {
        printf("\n\n %zu total tokens generated", total_tokens);
        total_tokens = 0;
        fclose(savefile);
        savefile = nullptr;
    }
    free(lexeme);
}

void re_test_open() {
    if (savefile == nullptr) savefile = fopen(token_save_file, "rb");
    if (!savefile) exit(111);

    if (input_file == nullptr) input_file = fopen(input_file_path, "rb");
    if (!input_file) {
        fclose(savefile);
        exit(222);
    }
    fseek(input_file, 0, SEEK_END);
    fseek(input_file, 0, SEEK_SET);

    // long file_size = -1;
    // uint8_t n_tries = 0;
    // while (file_size == -1) {
    fseek(savefile, 0, SEEK_END);
    const long file_size = ftell(savefile);
    fseek(savefile, 0, SEEK_SET);
    //     n_tries++;
    //     if (n_tries == 255) exit(255);
    // }

    const size_t n_tokens = file_size / sizeof(LexTokenPos);

    LexTokenPos* tokens = malloc(file_size);
    if (!tokens) exit(1515);

    const size_t ok = fread(tokens, sizeof(LexTokenPos), n_tokens, savefile);
    if (ok != n_tokens) exit(333);

    for (size_t n = 0; n < n_tokens; ++n) {
        token_postprocess((LexTokenBase*)&tokens[n], nullptr);
    }

    free(tokens);
    // fclose(savefile);
    // fclose(input_file);
    // savefile = nullptr;
    // input_file = nullptr;
}

void re_test_init(DFA* dfa) {
    constexpr size_t n_patterns = ENDOFTOKENS-STARTOFTOKENS;
    const ASCII_CHAR* re_patterns[] = {
        "('(![']|\\\\')*')|(\"(![\"]|\\\\\")*\")", // str
        "[0-9]+(_[0-9]+)*", //int
        "([0-9]+(_[0-9]+)*)*\\.[0-9]+", //float
        "\\*\\*|[=+\\-/*%]", // arithmetic operators
        "&&|\\|\\||==|\\!=|[<>!]", // boolean/logical/relational operators
        "[ \t\r\f\n]+", // whitespace
        "([_a-zA-Z]+([_a-zA-Z0-9])*)", // ids
        "/\\*(![*]|\\*![/])*\\*/" // multi-line comments
        // "/\\*(.)*\\*/" // greedy multi-line comments - not good! Consumes past the end.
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
    ASCII_CHAR* combined_input_strings_newlines = "'s85'09_92\n p p88";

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

    if (combined_nfa_to_dfa(&combined_nfa, n_patterns, accept_nfa_correspondance, dfa) != 0) exit(1); // may need to adjust if I hae many nfas

    free(combined_nfa.states);
    combined_nfa.states = nullptr;
    free(combined_nfa.transitions);
    combined_nfa.transitions = nullptr;
    free(combined_nfa.exception_fragments);
    combined_nfa.exception_fragments = nullptr;
    free_array(accept_nfa_correspondance);

    const size_t non_dfa_size_bytes = get_dfa_size(dfa);


    printf("\n\nNON MINIMIZED DFA BYTES: %zu\n", non_dfa_size_bytes);

    if (dfa_minimize(dfa) != 0) exit(1);

    const size_t minimized_dfa_size_bytes = get_dfa_size(dfa);


    printf("\n\nFINAL MINIMIZED DFA BYTES: %zu\n", minimized_dfa_size_bytes);

    // printf("\nsaving dfa to disk if not already done.");
    save_dfa_to_disk(dfa, "../test/test_dfa_save.dfa");
    // printf("\nfreeing dfa");

    for (size_t i = 0; i < dfa->n_states; i++) {
        free(dfa->states[i].transitions);
        free_array(dfa->states[i].token_correspondance);
    }
    free(dfa->states);
    //
    // // printf("\nloading saved dfa\n");
    DFA* loaded_dfa = load_dfa_from_disk("../test/test_dfa_save.dfa");
    // if (loaded_dfa == nullptr) exit(1234);
    *dfa = *loaded_dfa;
    const size_t loaded_dfa_size = get_dfa_size(loaded_dfa);
    free(loaded_dfa);
    // printf("\nLoaded dfa size in memory: %zu\n\n", loaded_dfa_size);
    // re_test_match(dfa);
}

void re_test_match(const DFA* dfa) {
    if (input_file == nullptr) {
        input_file = fopen(input_file_path, "rb");
        if (!input_file) {
            perror("error opening file");
            exit(1);
        }
    }
    const auto input = (InputSource){
        .type = FILE_INPUT,
        .file = input_file
        };

    parse_text(&input, dfa, 0, 0, true, token_postprocess, nullptr);
    fclose(input_file);
}