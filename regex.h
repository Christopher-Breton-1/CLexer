//
// Created by PC on 2025-11-21.
//

#ifndef REGEX_H
#define REGEX_H

#include "automata.h"
#include "lexer.h"

bool re_match_bytes(const char* re_bytes, size_t n_bytes, const char* input);

bool re_match(const char* re_string, const char* input, const size_t input_size); // remove API if not making shared object library...

int re_compile(const char* re_string, DFA* output_dfa);

bool re_match_compiled(const DFA* dfa, const ASCII_CHAR* input, const size_t input_size);

void re_test_init(DFA* dfa);
void re_test_match(const DFA* dfa);

int re_compile_nfa(const char* re_string, NFA* output_nfa);
bool re_match_compiled_nfa(const NFA* nfa, const ASCII_CHAR* input, const size_t input_size);
int re_multipattern_compile(const char** patterns, const size_t n_patterns, DFA* out_dfa);
void re_test_open();
#endif //REGEX_H
