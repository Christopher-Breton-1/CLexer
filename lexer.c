//
// Created by PC on 2025-12-30.
//


#include "lexer.h"

#include <string.h>

// typedef struct {
//     InputSource input;
//     size_t buffer_size;
//     char* _current_buffer;
//     char* _previous_buffer;
//     char* current_symbol;
//     size_t _start_ptr; // index... not really a ptr TODO rename
//     size_t _forward_ptr;
//     size_t current_pos;
//     size_t current_line;
//     size_t current_col;
// } InputReader;

static inline char* get_buffer_ptr(const InputReader* input_reader, size_t buf_idx) {
    char* buffer = input_reader->_current_buffer;
    if (buf_idx < input_reader->buffer_size && input_reader->current_pos >= input_reader->buffer_size) {
        buffer = input_reader->_previous_buffer;
    } else if (buf_idx >= input_reader->buffer_size) {
        buf_idx -= input_reader->buffer_size;
    }
    return &buffer[buf_idx];
}

static inline bool should_emit_end(const InputReader* input_reader) {
    if (input_reader->_forward_ptr >= input_reader->buffer_size) {
        return input_reader->eof_reached && (input_reader->eof_pos == (input_reader->_forward_ptr - input_reader->buffer_size));
    }
    return input_reader->eof_reached && (input_reader->eof_pos == input_reader->_forward_ptr);
}

static inline bool should_load_buffer(const InputReader* input_reader) {
    return input_reader->_forward_ptr >= 2*input_reader->buffer_size
            || (input_reader->current_pos < input_reader->buffer_size
                && input_reader->_forward_ptr == input_reader->buffer_size);
}

static inline int load_next_buffer(InputReader* input_reader, const bool init_buffers) {
    const bool first_load = input_reader->current_pos < input_reader->buffer_size
                && input_reader->_forward_ptr == input_reader->buffer_size;

    if (input_reader->_start_ptr < input_reader->buffer_size && input_reader->current_pos >= input_reader->buffer_size) {
        // Too long. Loading the next buffer will corrupt the current lexeme
        printf("ERROR loading next buffer will corrupt the current lexeme.");
        return -1; // TODO emit error token?
    }
    // Rotate buffers
    if (!init_buffers) memcpy(input_reader->_previous_buffer, input_reader->_current_buffer, input_reader->buffer_size);
    if (!first_load && !init_buffers) {
        input_reader->_start_ptr -= input_reader->buffer_size;
        input_reader->_forward_ptr -= input_reader->buffer_size;
    }
    if (input_reader->input->type == FILE_INPUT) {
        const size_t count = input_reader->buffer_size;
        const size_t n = fread(input_reader->_current_buffer, sizeof(char), count, input_reader->input->file);
        if (n < count) {
            if (ferror(input_reader->input->file)) {
                // I/O error on file read.... :(
                return -1;
            }
            if (feof(input_reader->input->file)) {
                input_reader->eof_reached = true;
                input_reader->eof_pos = n;
            }
        }
    } else {
        // Why do you even have a string this long. Maybe I just have a small buffer. Nonyobusnis
        const size_t string_length = input_reader->input->string.len;
        const size_t left_to_read = string_length-input_reader->current_pos-1;
        const size_t copy_size =  left_to_read <= input_reader->buffer_size? left_to_read : input_reader->buffer_size;
        memcpy(input_reader->_current_buffer, input_reader->input->string.input_text+input_reader->current_pos+1, copy_size);
        if (left_to_read <= input_reader->buffer_size) {
            input_reader->eof_reached = true;
            input_reader->eof_pos = copy_size-1;
        }
    }
    if (init_buffers) input_reader->current_symbol = input_reader->_current_buffer;
    return 0;
}

// TODO make static? idk
int get_next_token(InputReader* input_reader, const DFA* dfa, LexToken* out_token) {
    int ret = 0;
    int32_t current_dfa_state = 0; // Initial state is idx 0 of dfa's STATE* array.
    int32_t current_accept_state_idx = -1;
    size_t current_accept_state_buffer_pos = 0;
    size_t current_accept_state_next_line_pos = 0;
    size_t current_accept_state_next_col_pos = 0;
    size_t current_lexeme_length = 0;
    const size_t lexeme_start_line = input_reader->current_line;
    const size_t lexeme_start_col = input_reader->current_col;
    bool reset_col = false;

    bool emit_end = should_emit_end(input_reader);

    char current_symbol;
    if (!emit_end) {
        current_symbol = *input_reader->current_symbol;
    } else {
        out_token->type = END_TOKEN;
        out_token->line = lexeme_start_line;
        out_token->column = lexeme_start_col+1;
        out_token->lexeme_start = input_reader->current_pos - current_lexeme_length;
        out_token->lexeme_end = input_reader->current_pos;
        return 0;
    }
    if (current_symbol == '\n') {
        reset_col = true;
    }
    while (true) {
        current_dfa_state = dfa->states[current_dfa_state].transitions[current_symbol];
        if (current_dfa_state < 0 || emit_end) { // if less than 0, this means a special token.
            if (current_accept_state_idx == -1) {
                current_dfa_state = ERROR_TOKEN;
                out_token->type = ERROR_TOKEN;
                printf("\n\nERROR :(");
                ret = -1;
            } else {
                bool accept_state_found = false;
                // get the token type from the token_correspondance bitset
                for (size_t i = 0; i < dfa->states[current_accept_state_idx].token_correspondance->length; ++i) {
                    for (size_t bit_pos = 0; bit_pos < 64; ++bit_pos) {
                        if ((1ULL << bit_pos) & ((uint64_t*)dfa->states[current_accept_state_idx].token_correspondance->items)[i]) {
                            out_token->type = (TokenType)((64*i)+bit_pos);
                            accept_state_found = true;
                            break;
                        }
                        if (accept_state_found) break;
                    }
                }
            }
            out_token->line = lexeme_start_line;
            out_token->column = lexeme_start_col;
            out_token->lexeme_start = input_reader->current_pos - current_lexeme_length;
            out_token->lexeme_end = input_reader->current_pos;

            input_reader->_start_ptr = current_accept_state_buffer_pos;
            input_reader->_forward_ptr = input_reader->_start_ptr;
            input_reader->current_col = current_accept_state_next_col_pos;
            input_reader->current_line = current_accept_state_next_line_pos;
            input_reader->current_symbol = get_buffer_ptr(input_reader, current_accept_state_buffer_pos);

            return ret;
        }
        // Update stuff, continue
        ++current_lexeme_length;
        ++input_reader->_forward_ptr;
        // Check if we need to load new buffers
        const bool load_new_buf = should_load_buffer(input_reader);


        if (load_new_buf) {
            load_next_buffer(input_reader, false);
        }

        emit_end = should_emit_end(input_reader);
        if (!emit_end){
            // update current symbol if end not reached
            current_symbol = *get_buffer_ptr(input_reader, input_reader->_forward_ptr);
            input_reader->current_pos++;
            // Update line and column positions
            if (reset_col) {
                input_reader->current_line++;
                input_reader->current_col = 0;
                if (current_symbol != '\n') reset_col = false;
            } else {
                if (current_symbol != '\r') input_reader->current_col++;
                if (current_symbol == '\n') reset_col = true;
            }
        }
        // update accept indices and positions
        if (dfa->states[current_dfa_state].token_correspondance != nullptr) {
            // Accepting state, update current accepting state
            current_accept_state_idx = current_dfa_state;
            current_accept_state_buffer_pos = input_reader->_forward_ptr;
            current_accept_state_next_col_pos = input_reader->current_col;
            current_accept_state_next_line_pos = input_reader->current_line;
        }
    }
}

int parse_text(const InputSource* input, const DFA* dfa, void(*token_postprocess)(const LexToken*)) {
    if (!input || !dfa || !token_postprocess) return -1;
    int ret = 0;
    InputReader input_reader = {
        .input = input,
        .buffer_size = BUFFER_SIZE,
        ._current_buffer = nullptr,
        ._previous_buffer = nullptr,
        .current_symbol = nullptr,
        ._start_ptr = 0,
        ._forward_ptr = 0,
        .current_pos = 0,
        .current_line = 0,
        .current_col = 0,
        .eof_reached = false,
        .eof_pos = 0
    };

    input_reader._current_buffer = malloc(BUFFER_SIZE);
    if (!input_reader._current_buffer) return -1;

    input_reader._previous_buffer = malloc(BUFFER_SIZE);
    if (!input_reader._previous_buffer) {
        free(input_reader._current_buffer);
        return -1;
    }

    // initialize the current buffer with initial
    if (load_next_buffer(&input_reader, true) != 0) {
        ret = -1;
        goto PARSE_TEXT_END;
    }

    LexToken token;
    while (true) {
        if (get_next_token(&input_reader, dfa, &token) != 0) {
            ret = -1;
            goto PARSE_TEXT_END;
        }
        token_postprocess(&token); // This processes end token as well. I think this is good?
        if (token.type == END_TOKEN) break;
    }

    PARSE_TEXT_END:
    free(input_reader._current_buffer);
    free(input_reader._previous_buffer);
    return ret;
}
