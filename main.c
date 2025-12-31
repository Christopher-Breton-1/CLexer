#include <fenv.h>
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
    // const char *input = "([_a-zA-Z]+([_a-zA-Z0-9])*)"; // id - LIMITED to ascii

    // const char *input = "(a|b)+c[0-9]+(x|y)?z(![j])*"; //what? figure out why nfa simulate is not ok. Check postfix
    // const char *input = "(a|b)+c[0-9]+(x|y)?z([j])*"; //what? figure out why nfa simulate is not ok. Check postfix
        // "(😊 (a|b|c)* (é[α\\-ωA-z]!δ (q+r?) *|û) (~!x (y|z) +) ?)";
         // "((a[b-d]+c)*|¬(t!u)[0-9]+(±|=)*)(foo|bar|baz)*";
           // "([a-zA-Z]![A-z0-9😊]+)?(((x*y+z?)![w])+h(i(j(k?))))+|";

    const char *input = "(abstract|assert|boolean|break|byte|case|catch|char|class|const|continue|default|do|double|else|enum|extends|final|finally|float|for|goto|if|implements|import|instanceof|int|interface|long|native|new|package|private|protected|public|return|short|static|strictfp|super|switch|synchronized|this|throw|throws|transient|try|void|volatile|while| )+";
    // const ASCII_CHAR* input_str = "aBCd_efg19920";
    // const ASCII_CHAR* input_str = "'hello alfred my friend'";
    const ASCII_CHAR* input_str = "if while for return int char void class public private static final abstract implements interface synchronized volatile transient instanceof boolean double float long short byte enum extends throws throw try catch finally break continue switch case default do else goto native new package protected strictfp super this assert const";

   //TODO remove arena alloc from nfa?

    re_test_match();
    exit(0);
    // const size_t input_size = strlen((char*)input_str);
    // if (re_match(input, (char*)input_str, input_size)) {
    //     printf("\nsuccess (nfa)");
    // } else {
    //     printf("\nno match (nfa)");
    // }
    // //
    // exit(0);
    // DFA* dfa = init_DFA();
    // re_compile(input, dfa);
    //
    // if (re_match_compiled(dfa, input_str, input_size)) {
    //     printf("\nsuccess (dfa)");
    // } else {
    //     printf("\nno match (dfa)");
    // }
    // dfa_minimize(dfa);
    //
    //    if (re_match_compiled(dfa, input_str, input_size)) {
    //        printf("\nsuccess (dfa minimized)");
    //    } else {
    //        printf("\nno match (dfa minimized)");
    //    }
    //
    // //NFA nfa
    // // re_compile_nfa(input, &nfa);
    //
    //
    //
    //
    //
    // if (dfa) free_DFA(dfa);
    // dfa = nullptr;
    //

     exit(0);
      constexpr size_t N = 1'000'000;
     // constexpr size_t N = 800'000'000;
     // constexpr uint64_t N = 48'000'000'000;

    struct timespec start, end;
    clock_gettime(CLOCK_MONOTONIC, &start);

     volatile bool result;
     for (uint64_t i = 0; i < N; i++) {
         // // re_match(input, "123_456_789");
         // // result = re_match(input, "123_456_789");
         // dfa = init_DFA();
         // re_compile(input, dfa);
         // dfa_minimize(dfa);
         // result = re_match_compiled(dfa, input_str, input_size);
         // free_DFA(dfa);
         re_test_match();
     }


    clock_gettime(CLOCK_MONOTONIC, &end);

    const double ms = (end.tv_sec - start.tv_sec) * 1000.0
             + (end.tv_nsec - start.tv_nsec) / 1e6;
     const double avg = ms / N;
     printf("\n\navg = %f ms\nparse speed = %f/s\ntotal time for %d runs: %fs", avg, 1000/avg, N, ms/1000);
//
     return 0;
}
