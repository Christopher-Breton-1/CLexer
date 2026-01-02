//
// Created by PC on 2025-12-30.
//

#ifndef LEXER_H
#define LEXER_H
#include <stdio.h>
#include <stddef.h>

#include "automata.h"

#define BUF_SIZE_KB 64
#define BUFFER_SIZE 1024 * BUF_SIZE_KB

typedef int TokenType;
#define ERROR_TOKEN -1
#define END_TOKEN -2

/**
 * @brief Holds information about an input to parse.
 *
 * @details This struct holds the following information:
 * - type enum: The type of input source (FILE_INPUT or STRING_INPUT).
 * - file: FILE* Pointer used when type is FILE_INPUT.
 * - string.input_text: char* - The raw text for string-based input (STRING_INPUT only).
 * - string.len: size_t Length of the input text (STRING_INPUT only).
 */
typedef struct {
    enum {FILE_INPUT, STRING_INPUT} type;
    union {
        FILE* file;
        struct {char* input_text; size_t len;} string;
    };
} InputSource;

typedef struct {
    TokenType type;
    size_t lexeme_start; // idx to lexeme start
    size_t lexeme_end; // idx to lexeme end char + 1. Lexeme length = lexeme_end - lexeme_start. // TODO change to just keep the lexeme as char*... and handle memory
    size_t line, column;
} LexToken;

/**
 * @param input InputSource: struct with the necessary information about the input to parse (file or text).
 * @param dfa const DFA*: Product dfa of combining the nfas created by the token regex patterns.
 * @param token_postprocess void*: a token postprocessing function pointer. This function should take in a produced token as input.
 * @return int: 0 for success (no errors) -1 or error code on error. TODO error codes.
 **/
int parse_text(const InputSource* input, const DFA* dfa, void(*token_postprocess)(const LexToken*));

typedef struct {
    const InputSource* input;
    size_t buffer_size;
    char* _current_buffer;
    char* _previous_buffer;
    char* current_symbol;
    size_t _start_ptr; // index... not really a ptr TODO rename
    size_t _forward_ptr;
    size_t current_pos;
    size_t current_line;
    size_t current_col;
    bool eof_reached;
    size_t eof_pos;
} InputReader; // TODO remove? this is for testing for now

int get_next_token(InputReader* input_reader, const DFA* dfa, LexToken* out_token); // TODO remove?.. this is for testing for now

#endif //LEXER_H
