#include <stdio.h>
#include <string.h>
#include "regex.h"

int main() {
    const char* input_pattern = "!";

    DFA* dfa = init_DFA();
    re_compile(input_pattern, dfa);

    const char* input_string = "!";
    const bool result = re_match_compiled(dfa, (ASCII_CHAR*)input_string, strlen(input_string));
    if (result) printf("true");
    if (!result) printf("false");
    free_DFA(dfa);
    return 0;
}