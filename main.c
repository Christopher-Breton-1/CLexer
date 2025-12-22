#include <stdio.h>
#include <string.h>
#include <time.h>

#include "utils.h"
#include "re_parse_string.h"
#include "convert_postfix.h"
#include "regex.h"

int main(void) {
    // const char *input = "('(![']|\\\\')*')|(\"(![\"]|\\\\\")*\")"; //str
    // const char *input = "[0-9]+(_[0-9]+)*"; //int
    // const char *input = "([0-9]+(_[0-9]+)*)*.[0-9]+"; //float
    // const char *input = "\\*\\*|[=+\\-/*%]"; // arithmetic operators
    // const char *input = "&& |\\|\\||[=+\\-/*%]"; // boolean/logical/relational operators
    // const char *input = "[ \t\r\f\n]+"; // whitespace
    const char *input = "([_a-zA-Z]+([_a-zA-Z0-9])*)"; // id - LIMITED to ascii

    // const char *input = "(a|b)+c[0-9]+(x|y)?z(![j])*"; //what? figure out why nfa simulate is not ok. Check postfix
    // const char *input = "(a|b)+c[0-9]+(x|y)?z([j])*"; //what? figure out why nfa simulate is not ok. Check postfix
        // "(😊 (a|b|c)* (é[α\\-ωA-z]!δ (q+r?) *|û) (~!x (y|z) +) ?)";
         // "((a[b-d]+c)*|¬(t!u)[0-9]+(±|=)*)(foo|bar|baz)*";
           // "([a-zA-Z]![A-z0-9😊]+)?(((x*y+z?)![w])+h(i(j(k?))))+|";

    // const char *input = "[pqwr0-9]a+![a]"; //what? figure out why nfa simulate is not ok. Check postfix
    // const ASCII_CHAR* input_str = "abc1yzu";
    const ASCII_CHAR* input_str = "a_92huqfoq8bcp0q_28bc3";

    const size_t input_size = strlen((char*)input_str);
    if (re_match(input, (char*)input_str, input_size)) {
        printf("\nsuccess");
    } else {
        printf("\nno match");
    }
    //
    // exit(0);
    DFA* dfa = init_DFA();
    re_compile(input, dfa);

    // NFA nfa;
    // re_compile_nfa(input, &nfa);

    if (re_match_compiled(dfa, input_str, input_size)) {
        printf("\nsuccess");
    } else {
        printf("\nno match");
    }

    // if (dfa) free_DFA(dfa);

    // exit(0);
     constexpr size_t N = 100'000'000;
     // constexpr size_t N = 800'000'000;
     // constexpr uint64_t N = 48'000'000'000;

    struct timespec start, end;
    clock_gettime(CLOCK_MONOTONIC, &start);

     volatile bool result;
     for (uint64_t i = 0; i < N; i++) {
         // re_match(input, "123_456_789");
         // result = re_match(input, "123_456_789");
         result = re_match_compiled(dfa, input_str, input_size);
     }


    clock_gettime(CLOCK_MONOTONIC, &end);

    const double ms = (end.tv_sec - start.tv_sec) * 1000.0
             + (end.tv_nsec - start.tv_nsec) / 1e6;
     const double avg = ms / N;
     printf("\n\navg = %f ms\nparse speed = %f/s\ntotal time for %d runs: %fs", avg, 1000/avg, N, ms/1000);
//
     return 0;
}
