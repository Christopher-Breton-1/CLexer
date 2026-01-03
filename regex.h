//
// Created by PC on 2025-11-21.
//

#ifndef REGEX_H
#define REGEX_H

#ifdef _WIN32
#define API __declspec(dllexport)
#else
#define API
#endif
#include "automata.h"
#include "lexer.h"

bool re_match_bytes(const char* re_bytes, size_t n_bytes, const char* input);

API bool re_match(const char* re_string, const char* input, const size_t input_size); // remove API if not making shared object library...

API int re_compile(const char* re_string, DFA* output_dfa);

API bool re_match_compiled(const DFA* dfa, const ASCII_CHAR* input, const size_t input_size);

void re_test_init(DFA* dfa);
void re_test_match(const DFA* dfa);

int re_compile_nfa(const char* re_string, NFA* output_nfa);
bool re_match_compiled_nfa(const NFA* nfa, const ASCII_CHAR* input, const size_t input_size);
void re_test_open();
#endif //REGEX_H
