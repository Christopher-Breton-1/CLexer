cmake_minimum_required(VERSION 3.31)
project(RegularExpressionParser C)

set(CMAKE_C_STANDARD 23)

add_executable(RegularExpressionParser main.c
        convert_postfix.h
        re_parse_string.h
        utils.h
        automata.h
        re_parse_string.c
        utils.c
        errors.h
        automata.c
        regex.h
        regex.c
        lexer.h
        lexer.c)

## below for making shared object
#add_library(regex SHARED
#        regex.c
#        automata.c
#        re_parse_string.c
#        convert_postfix.h
#        utils.c
#)
#
#target_include_directories(regex PUBLIC
#        ${CMAKE_CURRENT_SOURCE_DIR}
#)
#
#target_link_libraries(RegularExpressionParser PRIVATE regex)