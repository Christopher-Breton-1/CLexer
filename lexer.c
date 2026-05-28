//
// Created by PC on 2025-12-30.
//


#include "lexer.h"

#include <string.h>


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
    if (!input_reader->eof_reached) return false;

    if (input_reader->input->type == STRING_INPUT) {
        return input_reader->_forward_ptr >= input_reader->eof_pos;
    }

    // FILE_INPUT double-buffer logic
    if (input_reader->_forward_ptr >= input_reader->buffer_size) {
        return input_reader->eof_pos == (input_reader->_forward_ptr - input_reader->buffer_size);
    }
    return input_reader->eof_pos == input_reader->_forward_ptr;
}

static inline bool should_load_buffer(const InputReader* input_reader) {
    if (input_reader->eof_reached) return false;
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
    if (!init_buffers) {
        memcpy(input_reader->_previous_buffer, input_reader->_current_buffer, input_reader->buffer_size);
        if (!first_load) {
            input_reader->_start_ptr -= input_reader->buffer_size;
            input_reader->_forward_ptr -= input_reader->buffer_size;
        }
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
    } // STRING input init handled in

    if (init_buffers) input_reader->current_symbol = input_reader->_current_buffer;
    return 0;
}

// TODO make static? idk
int get_next_token(InputReader* input_reader, const DFA* dfa, LexTokenBase* out_token) {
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
        if (input_reader->current_symbol == nullptr) {
            return -1; // cannot get a token for NULL symbol.
        }
        current_symbol = *input_reader->current_symbol;
    } else {
        LexToken_Type(out_token) = END_TOKEN;
        if (input_reader->calculate_pos) {
            ((LexTokenPos*)out_token)->line = lexeme_start_line;
            ((LexTokenPos*)out_token)->column = lexeme_start_col+1;
        }
        LexToken_Start(out_token) = input_reader->current_pos - current_lexeme_length;
        LexToken_Length(out_token) = current_lexeme_length;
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
                LexToken_Type(out_token) = ERROR_TOKEN;
            } else {
                bool accept_state_found = false;
                // get the token type from the token_correspondance bitset
                for (size_t i = 0; i < dfa->states[current_accept_state_idx].token_correspondance->length; ++i) {
                    for (size_t bit_pos = 0; bit_pos < 64; ++bit_pos) {
                        if ((1ULL << bit_pos) & ((uint64_t*)dfa->states[current_accept_state_idx].token_correspondance->items)[i]) {
                            LexToken_Type(out_token) = (TokenType)((64*i)+bit_pos);
                            accept_state_found = true;
                            break;
                        }
                        if (accept_state_found) break;
                    }
                }
            }
            if (input_reader->calculate_pos) {
                ((LexTokenPos*)out_token)->line = lexeme_start_line;
                ((LexTokenPos*)out_token)->column = lexeme_start_col;
            }
            LexToken_Start(out_token) = input_reader->current_pos - current_lexeme_length;
            LexToken_Length(out_token) = current_lexeme_length;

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

        input_reader->current_pos++;
        if (!emit_end){
            // update current symbol if end not reached
            current_symbol = *get_buffer_ptr(input_reader, input_reader->_forward_ptr);
            // Update line and column positions
            if (input_reader->calculate_pos) {
                if (reset_col) {
                    input_reader->current_line++;
                    input_reader->current_col = 0;
                    if (current_symbol != '\n') reset_col = false;
                } else {
                    if (current_symbol != '\r') input_reader->current_col++;
                    if (current_symbol == '\n') reset_col = true;
                }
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


int input_reader_init(InputReader* reader, const InputSource* input, const size_t buffer_size, const bool calculate_pos) {
    reader->input = input;
    reader->buffer_size = buffer_size;
    reader->_current_buffer = nullptr;
    reader->_previous_buffer = nullptr;
    reader->current_symbol = nullptr;
    reader->_start_ptr = 0;
    reader->_forward_ptr = 0;
    reader->current_pos = 0;
    reader->calculate_pos = calculate_pos;
    reader->current_line = 0;
    reader->current_col = 0;
    reader->eof_reached = false;
    reader->eof_pos = 0;

    if (input->type == FILE_INPUT) {
        reader->_current_buffer = malloc(buffer_size);
        if (!reader->_current_buffer) return -1;

        reader->_previous_buffer = malloc(buffer_size);
        if (!reader->_previous_buffer) {
            free(reader->_current_buffer);
            return -1;
        }
    } else {
        // string_input - use string directly
        reader->_current_buffer = (char*)input->string.input_text;
        reader->_previous_buffer = nullptr;
        reader->buffer_size = input->string.len;
        reader->eof_reached = true;
        reader->eof_pos = input->string.len;
    }

    if (input->type == FILE_INPUT) {
        if (load_next_buffer(reader, true) != 0) {
            free(reader->_current_buffer);
            free(reader->_previous_buffer);
            return -1;
        }
    } else {
        reader->current_symbol = reader->_current_buffer;
    }

    return 0;
}

void input_reader_free(InputReader* reader) {
    if (reader->input->type == FILE_INPUT) {
        free(reader->_current_buffer);
        free(reader->_previous_buffer);
    }
    // string input: don't free - we don't own the string
    *reader = (InputReader){nullptr};
}

int parse_text(
        const InputSource* input,
        const DFA* dfa,
        const size_t buffer_size,
        const size_t token_size,
        const bool calculate_pos,
        void(*token_postprocess)(const LexTokenBase*, void*),
        void* userdata
    ) {

    if (!input || !dfa || !token_postprocess) return -1;
    int ret = 0;

    const size_t _buffer_size = buffer_size > 0? buffer_size : BUFFER_SIZE;
    InputReader input_reader;
    if (input_reader_init(&input_reader, input, _buffer_size, calculate_pos) < 0) {
        return -1;
    }

    LexTokenBase* token = malloc(token_size);
    if (!token) {
        ret = -1;
        goto PARSE_TEXT_END;
    }

    size_t _token_size = token_size;
    if (token_size == 0) {
        if (calculate_pos) {
            _token_size = sizeof(LexTokenPos);
        } else {
            _token_size = sizeof(LexTokenBase);
        }
    }
    memset(token, 0, _token_size);

    while (true) {
        if (get_next_token(&input_reader, dfa, token) != 0) {
            ret = -1;
            goto PARSE_TEXT_END;
        }

        token_postprocess(token, userdata);

        if (LexToken_Type(token) == END_TOKEN) break;
    }

    free(token);

    PARSE_TEXT_END:
    input_reader_free(&input_reader);

    return ret;
}
