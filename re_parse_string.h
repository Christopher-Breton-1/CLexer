//
// Created by PC on 2025-11-14.
//
#pragma once


#ifndef RE_PARSE_STRING_H
#define RE_PARSE_STRING_H

#include <stdint.h>
#include "utils.h"


char_array* parse_re_string(const char* input_string) ;

static constexpr unsigned char OP_CHAR_BASE_MAP[256] = {
    ['*']  = RE_OP_KLEENE_STAR,
    ['+']  = RE_OP_PLUS,
    ['?']  = RE_OP_OPTIONAL,
    ['|']  = RE_OP_UNION,
    ['(']  = RE_OP_LPAREN,
    [')']  = RE_OP_RPAREN,
    ['.']  = RE_OP_ANY,
    ['[']  = RE_OP_LBRACKET,
    [']']  = RE_OP_RBRACKET,
    ['-']  = RE_OP_RANGE,
    ['!']  = RE_OP_ANY_EXCEPT,
    ['\\'] = RE_OP_ESCAPE,
};

// int desugar_brackets(const char* input_string, size_t bracket_open_pos, size_t bracket_close_pos, char_array* output);





#endif //RE_PARSE_STRING_H
