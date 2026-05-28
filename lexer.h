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
    size_t lexeme_length; // idx to lexeme end char + 1. Lexeme length = lexeme_end - lexeme_start. // TODO change to just keep the lexeme as char*... and handle memory
} LexTokenHead;
#define LEX_TOKEN_HEAD LexTokenHead _head;

typedef struct {
    LEX_TOKEN_HEAD
}LexTokenBase;

typedef struct {
    LEX_TOKEN_HEAD
    size_t line, column;
} LexTokenPos;
#define LEX_TOKEN_POS LexTokenPos _pos;

#define LexToken_Type(tok) ((tok)->_head.type)
#define LexToken_Start(tok) ((tok)->_head.lexeme_start)
#define LexToken_Length(tok) ((tok)->_head.lexeme_length)

/**
 * @param input InputSource: struct with the necessary information about the input to parse (file or text).
 * @param dfa const DFA*: Product dfa of combining the nfas created by the token regex patterns.
 * @param buffer_size const size_t the size of the rotating buffers
 * @param token_size size of used LexToken struct. If 0, LexTokenBase will be used. If 0 and calculate_pos = true, LexTokenPos will be used.
 * @param calculate_pos const bool true if the token generated should track positional (line, col) information else false.
 * @param token_postprocess void*: a token postprocessing function pointer. This function should take in a produced token as input.
 * @param userdata optional user data to pass to the token post-process function.
 * @return int: 0 for success (no errors) -1 or error code on error. TODO error codes.
 **/
int parse_text(const InputSource* input, const DFA* dfa, size_t buffer_size, size_t token_size, bool calculate_pos, void(*token_postprocess)(const LexTokenBase*, void*), void* userdata);

typedef struct {
    const InputSource* input;
    size_t buffer_size;
    char* _current_buffer;
    char* _previous_buffer;
    char* current_symbol;
    size_t _start_ptr; // index... not really a ptr TODO rename
    size_t _forward_ptr;
    size_t current_pos;
    bool calculate_pos;
    size_t current_line;
    size_t current_col;
    bool eof_reached;
    size_t eof_pos;
} InputReader;

int input_reader_init(InputReader* reader, const InputSource* input, size_t buffer_size, bool calculate_pos);
void input_reader_free(InputReader* reader);

int get_next_token(InputReader* input_reader, const DFA* dfa, LexTokenBase* out_token); // TODO remove?.. this is for testing for now

#endif //LEXER_H
