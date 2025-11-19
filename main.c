#include <stdio.h>
#include <string.h>
#include <time.h>

#include "utils.h"
#include "re_parse_string.h"
#include "convert_postfix.h"

// //
// // Test file for regex parser
// //
//
//
// // Test result tracking
// static int tests_run = 0;
// static int tests_passed = 0;
// static int tests_failed = 0;
//
// // Helper to print byte array as hex
// static void print_hex(const char* label, const unsigned char* data, size_t len) {
//     printf("%s: ", label);
//     for (size_t i = 0; i < len; i++) {
//         printf("%02X ", data[i]);
//     }
//     printf("\n");
// }
//
// // Compare two byte arrays
// static bool arrays_equal(const unsigned char* a, size_t len_a, const unsigned char* b, size_t len_b) {
//     if (len_a != len_b) return false;
//     for (size_t i = 0; i < len_a; i++) {
//         if (a[i] != b[i]) return false;
//     }
//     return true;
// }
//
// // Test parse_re_string
// static void test_parse(const char* test_name, const char* input,
//                        const unsigned char* expected, size_t expected_len,
//                        bool should_succeed) {
//     tests_run++;
//
//     char_array* result = parse_re_string(input);
//
//     if (!should_succeed) {
//         if (result == NULL) {
//             tests_passed++;
//             printf("[PASS] %s: Correctly returned NULL\n", test_name);
//         } else {
//             tests_failed++;
//             printf("[FAIL] %s: Expected NULL but got result\n", test_name);
//             print_hex("  Got", result->items, result->length);
//             free_char_array(result);
//         }
//         return;
//     }
//
//     if (result == NULL) {
//         tests_failed++;
//         printf("[FAIL] %s: Unexpected NULL result\n", test_name);
//         return;
//     }
//
//     if (arrays_equal(result->items, result->length, expected, expected_len)) {
//         tests_passed++;
//         printf("[PASS] %s\n", test_name);
//     } else {
//         tests_failed++;
//         printf("[FAIL] %s\n", test_name);
//         print_hex("  Expected", expected, expected_len);
//         print_hex("  Got     ", result->items, result->length);
//     }
//
//     free_char_array(result);
// }
//
// // Test parse + postfix conversion
// static void test_postfix(const char* test_name, const char* input,
//                          const unsigned char* expected, size_t expected_len,
//                          bool should_succeed) {
//     tests_run++;
//
//     char_array* parsed = parse_re_string(input);
//     if (parsed == NULL) {
//         if (!should_succeed) {
//             tests_passed++;
//             printf("[PASS] %s: Correctly failed at parse\n", test_name);
//         } else {
//             tests_failed++;
//             printf("[FAIL] %s: Parse returned NULL\n", test_name);
//         }
//         return;
//     }
//
//     char_array postfix;
//     int ret = make_postfix(parsed, &postfix);
//
//     if (!should_succeed) {
//         if (ret != 0) {
//             tests_passed++;
//             printf("[PASS] %s: Correctly failed at postfix\n", test_name);
//         } else {
//             tests_failed++;
//             printf("[FAIL] %s: Expected failure but got result\n", test_name);
//             print_hex("  Got", postfix.items, postfix.length);
//             free(postfix.items);
//         }
//         free_char_array(parsed);
//         return;
//     }
//
//     if (ret != 0) {
//         tests_failed++;
//         printf("[FAIL] %s: Postfix conversion failed\n", test_name);
//         free_char_array(parsed);
//         return;
//     }
//
//     if (arrays_equal(postfix.items, postfix.length, expected, expected_len)) {
//         tests_passed++;
//         printf("[PASS] %s\n", test_name);
//     } else {
//         tests_failed++;
//         printf("[FAIL] %s\n", test_name);
//         print_hex("  Expected", expected, expected_len);
//         print_hex("  Got     ", postfix.items, postfix.length);
//     }
//
//     free(postfix.items);
//     free_char_array(parsed);
// }
//
// int main() {
//     printf("=== Regex Parser Tests ===\n\n");
//
//     // ===== EMPTY STRING TESTS =====
//     printf("--- Empty String Tests ---\n");
//
//     {
//         // Empty string should produce RE_EMPTY
//         unsigned char expected[] = {0x80};
//         test_parse("empty_string", "", expected, 1, true);
//     }
//
//     {
//         // Empty string postfix
//         unsigned char expected[] = {0x80};
//         test_postfix("empty_string_postfix", "", expected, 1, true);
//     }
//
//     // ===== SINGLE CHARACTER TESTS =====
//     printf("\n--- Single Character Tests ---\n");
//
//     {
//         // Single char 'a'
//         unsigned char expected[] = {'a'};
//         test_parse("single_char_a", "a", expected, 1, true);
//     }
//
//     {
//         // Single char postfix
//         unsigned char expected[] = {'a'};
//         test_postfix("single_char_a_postfix", "a", expected, 1, true);
//     }
//
//     {
//         // Dot (any char)
//         unsigned char expected[] = {0x85};
//         test_parse("dot", ".", expected, 1, true);
//     }
//
//     // ===== CONCATENATION TESTS =====
//     printf("\n--- Concatenation Tests ---\n");
//
//     {
//         // Two chars: ab
//         unsigned char expected[] = {'a', 0x88, 'b'};
//         test_parse("concat_ab", "ab", expected, 3, true);
//     }
//
//     {
//         // Two chars postfix: ab -> a b CONCAT
//         unsigned char expected[] = {'a', 'b', 0x88};
//         test_postfix("concat_ab_postfix", "ab", expected, 3, true);
//     }
//
//     {
//         // Three chars: abc
//         unsigned char expected[] = {'a', 0x88, 'b', 0x88, 'c'};
//         test_parse("concat_abc", "abc", expected, 5, true);
//     }
//
//     {
//         // Three chars postfix
//         unsigned char expected[] = {'a', 'b', 0x88, 'c', 0x88};
//         test_postfix("concat_abc_postfix", "abc", expected, 5, true);
//     }
//
//     // ===== UNION TESTS =====
//     printf("\n--- Union Tests ---\n");
//
//     {
//         // Simple union: a|b
//         unsigned char expected[] = {'a', 0x84, 'b'};
//         test_parse("union_ab", "a|b", expected, 3, true);
//     }
//
//     {
//         // Union postfix: a|b -> a b UNION
//         unsigned char expected[] = {'a', 'b', 0x84};
//         test_postfix("union_ab_postfix", "a|b", expected, 3, true);
//     }
//
//     {
//         // Leading empty: |a -> EMPTY | a
//         unsigned char expected[] = {0x80, 0x84, 'a'};
//         test_parse("union_leading_empty", "|a", expected, 3, true);
//     }
//
//     {
//         // Trailing empty: a| -> a | EMPTY
//         unsigned char expected[] = {'a', 0x84, 0x80};
//         test_parse("union_trailing_empty", "a|", expected, 3, true);
//     }
//
//     {
//         // Both empty: | -> EMPTY
//         unsigned char expected[] = {0x80};
//         test_parse("union_both_empty", "|", expected, 1, true);
//     }
//
//     {
//         // Double union: || -> EMPTY
//         unsigned char expected[] = {0x80};
//         test_parse("union_double", "||", expected, 1, true);
//     }
//
//     {
//         // Triple union: ||| -> EMPTY
//         unsigned char expected[] = {0x80};
//         test_parse("union_triple", "|||", expected, 1, true);
//     }
//
//     {
//         // Union in parens: (|) -> ( EMPTY )
//         unsigned char expected[] = {0x82, 0x80, 0x8C};
//         test_parse("union_in_parens", "(|)", expected, 3, true);
//     }
//
//     {
//         // Union before rparen: (a|) -> ( a | EMPTY )
//         unsigned char expected[] = {0x82, 'a', 0x84, 0x80, 0x8C};
//         test_parse("union_before_rparen", "(a|)", expected, 5, true);
//     }
//
//     {
//         // Union after lparen: (|a) -> ( EMPTY | a )
//         unsigned char expected[] = {0x82, 0x80, 0x84, 'a', 0x8C};
//         test_parse("union_after_lparen", "(|a)", expected, 5, true);
//     }
//
//     // ===== KLEENE STAR TESTS =====
//     printf("\n--- Kleene Star Tests ---\n");
//
//     {
//         // Simple star: a*
//         unsigned char expected[] = {'a', 0x89};
//         test_parse("kleene_a", "a*", expected, 2, true);
//     }
//
//     {
//         // Star postfix
//         unsigned char expected[] = {'a', 0x89};
//         test_postfix("kleene_a_postfix", "a*", expected, 2, true);
//     }
//
//     {
//         // Star with concat: a*b
//         unsigned char expected[] = {'a', 0x89, 0x88, 'b'};
//         test_parse("kleene_concat", "a*b", expected, 4, true);
//     }
//
//     {
//         // Double star: a**
//         unsigned char expected[] = {'a', 0x89, 0x89};
//         test_parse("kleene_double", "a**", expected, 3, true);
//     }
//
//     // ===== PLUS TESTS =====
//     printf("\n--- Plus Tests ---\n");
//
//     {
//         // Plus is desugared to concat + star: a+ -> a a*
//         // Postfix: a +
//         unsigned char expected[] = {'a', 0x8A};
//         test_postfix("plus_a_postfix", "a+", expected, 2, true);
//     }
//
//     // ===== OPTIONAL TESTS =====
//     printf("\n--- Optional Tests ---\n");
//
//     {
//         // Simple optional: a?
//         unsigned char expected[] = {'a', 0x8B};
//         test_parse("optional_a", "a?", expected, 2, true);
//     }
//
//     {
//         // Optional postfix
//         unsigned char expected[] = {'a', 0x8B};
//         test_postfix("optional_a_postfix", "a?", expected, 2, true);
//     }
//
//     // ===== PARENTHESES TESTS =====
//     printf("\n--- Parentheses Tests ---\n");
//
//     {
//         // Simple parens: (a)
//         unsigned char expected[] = {0x82, 'a', 0x8C};
//         test_parse("parens_a", "(a)", expected, 3, true);
//     }
//
//     {
//         // Parens postfix just outputs a
//         unsigned char expected[] = {'a'};
//         test_postfix("parens_a_postfix", "(a)", expected, 1, true);
//     }
//
//     {
//         // Nested parens: ((a))
//         unsigned char expected[] = {0x82, 0x82, 'a', 0x8C, 0x8C};
//         test_parse("nested_parens", "((a))", expected, 5, true);
//     }
//
//     {
//         // Parens with union: (a|b)
//         unsigned char expected[] = {0x82, 'a', 0x84, 'b', 0x8C};
//         test_parse("parens_union", "(a|b)", expected, 5, true);
//     }
//
//     {
//         // Parens with union postfix
//         unsigned char expected[] = {'a', 'b', 0x84};
//         test_postfix("parens_union_postfix", "(a|b)", expected, 3, true);
//     }
//
//     {
//         // Group with star: (ab)*
//         unsigned char expected[] = {0x82, 'a', 0x88, 'b', 0x8C, 0x89};
//         test_parse("group_star", "(ab)*", expected, 6, true);
//     }
//
//     {
//         // Group with star postfix
//         unsigned char expected[] = {'a', 'b', 0x88, 0x89};
//         test_postfix("group_star_postfix", "(ab)*", expected, 4, true);
//     }
//
//     // ===== CHARACTER CLASS TESTS =====
//     printf("\n--- Character Class Tests ---\n");
//
//     {
//         // Simple char class: [ab] -> (a|b)
//         unsigned char expected[] = {0x82, 'a', 0x84, 'b', 0x8C};
//         test_parse("charclass_ab", "[ab]", expected, 5, true);
//     }
//
//     {
//         // Char class postfix
//         unsigned char expected[] = {'a', 'b', 0x84};
//         test_postfix("charclass_ab_postfix", "[ab]", expected, 3, true);
//     }
//
//     {
//         // Range: [a-c] -> (a-c) with dash operator
//         unsigned char expected[] = {0x82, 'a', 0x86, 'c', 0x8C};
//         test_parse("charclass_range", "[a-c]", expected, 5, true);
//     }
//
//     {
//         // Range postfix: a c DASH
//         unsigned char expected[] = {'a', 'c', 0x86};
//         test_postfix("charclass_range_postfix", "[a-c]", expected, 3, true);
//     }
//
//     {
//         // Multiple ranges: [a-zA-Z]
//         unsigned char expected[] = {0x82, 'a', 0x86, 'z', 0x84, 'A', 0x86, 'Z', 0x8C};
//         test_parse("charclass_multi_range", "[a-zA-Z]", expected, 9, true);
//     }
//
//     {
//         // Mixed: [a-c0]
//         unsigned char expected[] = {0x82, 'a', 0x86, 'c', 0x84, '0', 0x8C};
//         test_parse("charclass_mixed", "[a-c0]", expected, 7, true);
//     }
//
//     {
//         // Single char class: [a]
//         unsigned char expected[] = {0x82, 'a', 0x8C};
//         test_parse("charclass_single", "[a]", expected, 3, true);
//     }
//
//     // ===== ESCAPE TESTS =====
//     printf("\n--- Escape Tests ---\n");
//
//     {
//         // Escaped star: \*
//         unsigned char expected[] = {'*'};
//         test_parse("escape_star", "\\*", expected, 1, true);
//     }
//
//     {
//         // Escaped pipe: \|
//         unsigned char expected[] = {'|'};
//         test_parse("escape_pipe", "\\|", expected, 1, true);
//     }
//
//     {
//         // Escaped paren: \(
//         unsigned char expected[] = {'('};
//         test_parse("escape_lparen", "\\(", expected, 1, true);
//     }
//
//     {
//         // Escaped backslash:
//         unsigned char expected[] = {'\\'};
//         test_parse("escape_backslash", "\\\\", expected, 1, true);
//     }
//
//     {
//         // Escaped in concat: a\*b
//         unsigned char expected[] = {'a', 0x88, '*', 0x88, 'b'};
//         test_parse("escape_in_concat", "a\\*b", expected, 5, true);
//     }
//
//     // ===== DIFFERENCE OPERATOR TESTS =====
//     printf("\n--- Difference Operator Tests ---\n");
//
//     {
//         // Simple difference: a!b
//         unsigned char expected[] = {'a', 0x87, 'b'};
//         test_parse("diff_ab", "a!b", expected, 3, true);
//     }
//
//     {
//         // Difference postfix
//         unsigned char expected[] = {'a', 'b', 0x87};
//         test_postfix("diff_ab_postfix", "a!b", expected, 3, true);
//     }
//
//     {
//         // Difference with groups: (a|b)!(c)
//         unsigned char expected[] = {0x82, 'a', 0x84, 'b', 0x8C, 0x87, 0x82, 'c', 0x8C};
//         test_parse("diff_groups", "(a|b)!(c)", expected, 9, true);
//     }
//
//     // ===== UTF-8 TESTS =====
//     printf("\n--- UTF-8 Tests ---\n");
//
//     {
//         // 2-byte UTF-8: é (C3 A9)
//         unsigned char expected[] = {0xC3, 0xA9};
//         test_parse("utf8_2byte", "é", expected, 2, true);
//     }
//
//     {
//         // 3-byte UTF-8: € (E2 82 AC)
//         unsigned char expected[] = {0xE2, 0x82, 0xAC};
//         test_parse("utf8_3byte", "€", expected, 3, true);
//     }
//
//     {
//         // 4-byte UTF-8: 😊 (F0 9F 98 8A)
//         unsigned char expected[] = {0xF0, 0x9F, 0x98, 0x8A};
//         test_parse("utf8_4byte", "😊", expected, 4, true);
//     }
//
//     {
//         // UTF-8 with concat: a😊
//         unsigned char expected[] = {'a', 0x88, 0xF0, 0x9F, 0x98, 0x8A};
//         test_parse("utf8_concat", "a😊", expected, 6, true);
//     }
//
//     {
//         // UTF-8 in char class: [a😊]
//         unsigned char expected[] = {0x82, 'a', 0x84, 0xF0, 0x9F, 0x98, 0x8A, 0x8C};
//         test_parse("utf8_charclass", "[a😊]", expected, 8, true);
//     }
//
//     // ===== COMPLEX PATTERN TESTS =====
//     printf("\n--- Complex Pattern Tests ---\n");
//
//     {
//         // Email-like: a+@a+
//         // This tests plus desugaring with concat
//         unsigned char expected[] = {'a', 0x8A, '@', 0x88, 'a', 0x8A, 0x88};
//         test_postfix("complex_email_like", "a+@a+", expected, 7, true);
//     }
//
//     {
//         // Nested groups: ((a|b)*c)
//         unsigned char expected[] = {'a', 'b', 0x84, 0x89, 'c', 0x88};
//         test_postfix("complex_nested", "((a|b)*c)", expected, 6, true);
//     }
//
//     {
//         // Optional group: (ab)?
//         unsigned char expected[] = {'a', 'b', 0x88, 0x8B};
//         test_postfix("complex_optional_group", "(ab)?", expected, 4, true);
//     }
//
//     // ===== ERROR CASES =====
//     printf("\n--- Error Cases ---\n");
//
//     {
//         // Unmatched rparen
//         test_postfix("error_unmatched_rparen", "a)", NULL, 0, false);
//     }
//
//     {
//         // Unmatched lparen
//         test_postfix("error_unmatched_lparen", "(a", NULL, 0, false);
//     }
//
//     {
//         // Empty brackets
//         test_parse("error_empty_brackets", "[]", NULL, 0, false);
//     }
//
//     {
//         // Unmatched bracket
//         test_postfix("error_unmatched_bracket", "[a", NULL, 0, false);
//     }
//
//     {
//         // Invalid range (end < start)
//         test_parse("error_invalid_range", "[z-a]", NULL, 0, false);
//     }
//
//     // ===== PRECEDENCE TESTS =====
//     printf("\n--- Precedence Tests ---\n");
//
//     {
//         // Union vs concat: ab|c -> (ab)|c
//         // Postfix: a b CONCAT c UNION
//         unsigned char expected[] = {'a', 'b', 0x88, 'c', 0x84};
//         test_postfix("precedence_union_concat", "ab|c", expected, 5, true);
//     }
//
//     {
//         // Star vs concat: ab* -> a(b*)
//         // Postfix: a b * CONCAT
//         unsigned char expected[] = {'a', 'b', 0x89, 0x88};
//         test_postfix("precedence_star_concat", "ab*", expected, 4, true);
//     }
//
//     {
//         // Union associativity: a|b|c
//         // Postfix: a b UNION c UNION
//         unsigned char expected[] = {'a', 'b', 0x84, 'c', 0x84};
//         test_postfix("precedence_union_assoc", "a|b|c", expected, 5, true);
//     }
//
//     {
//         // Difference same as union: a|b!c
//         // Postfix: a b UNION c DIFF
//         unsigned char expected[] = {'a', 'b', 0x84, 'c', 0x87};
//         test_postfix("precedence_diff_union", "a|b!c", expected, 5, true);
//     }
//
//     // ===== SUMMARY =====
//     printf("\n=== Test Summary ===\n");
//     printf("Total:  %d\n", tests_run);
//     printf("Passed: %d\n", tests_passed);
//     printf("Failed: %d\n", tests_failed);
//
//     return tests_failed > 0 ? 1 : 0;
// }
#include "utils.h"
int main(void) {
    // const char *input = "(\"(.!\"|\\\"|\\\\.)*\")|('(.!'|\\\'|\\\\.)*')"; //str
    // const char *input = "([0-9]+_*[0-9]+) | ([0-9]+)"; //int
    // const char *input = "(([0-9]+_*[0-9]+)|[0-9]*).[0-9]+"; //float
    // const char *input = "**|[=+-/*%]"; // arithmetic operators
    // const char *input = "&& |\\|\\||[=+\\-/*%]"; // boolean/logical/relational operators
    // const char *input = "[ \t\r\f\n]+"; // whitespace
    // const char *input = "([a-zA-Z]+[a-zA-Z0-9]*)"; // id - LIMITED to ascii
    const char *input = //"";
        // "(😊 (a|b|c)* (é[α\\-ωA-z]!δ (q+r?) *|û) (~!x (y|z) +) ?)";
         // "((a[b-d]+c)*|¬(t!u)[0-9]+(±|=)*)(foo|bar|baz)*";
           "([a-zA-Z]!([A-z0-9]😊)+)?(((x*y+z?)!w)+h(i(j(k?))))+|";

    char_array *seq = parse_re_string(input);


    printf("parse:\n");

    if (seq == nullptr) {
        printf("ERROR");
        exit(0);
    }

    char printop[16];
    for (int i = 0; i < seq->length; ++i) {
        bool operator = true;
        const ASCII_CHAR current = seq->items[i];
        const uint8_t utf8_bytes = utf8_len_table[current];
        if (utf8_bytes > 1) {
            for (uint8_t j = 0; j < utf8_bytes; ++j) {
                printf("%02X, ", seq->items[i+j]);
            }
            i += utf8_bytes-1;
            continue;
        }

        switch (current) {
            case RE_EMPTY:
                strcpy(printop, "EMPTY\0");
                break;
            case RE_OP_CONCAT:
                strcpy(printop, "CONCAT\0");
                break;
            case RE_OP_RANGE:
                strcpy(printop, "RANGE\0");
                break;
            case RE_OP_ANY_EXCEPT:
                strcpy(printop, "DIFF\0");
                break;
            case RE_OP_ANY:
                strcpy(printop, "DOT\0");
                break;
            case RE_OP_KLEENE_STAR:
                strcpy(printop, "STAR\0");
                break;
            case RE_OP_LPAREN:
                strcpy(printop, "LPAREN\0");
                break;
            case RE_OP_OPTIONAL:
                strcpy(printop, "MAYBE\0");
                break;
            case RE_OP_PLUS:
                strcpy(printop, "PLUS\0");
                break;
            case RE_OP_RPAREN:
                strcpy(printop, "RPAREN\0");
                break;
            case RE_OP_UNION:
                strcpy(printop, "UNION\0");
                break;
            default:
                operator = false;
                break;
        }

        if (!operator)
            printf("%02X, ", seq->items[i]);
        else
            printf("%s, ", printop);
    }
    char_array postfix;
    const int err = make_postfix(seq, &postfix);

    printf("\n\npostfix:\n");
    if (err) {
        printf("ERROR");
        exit(0);
    }
    for (int i = 0; i < postfix.length; ++i)
        printf("%02X, ", postfix.items[i]);
    //free_char_array(seq);
    //free(postfix.items);
    destroy_arena();


    constexpr size_t N = 3'500'000;
    // constexpr size_t N = 800'000'000;
    // constexpr uint64_t N = 48'000'000'000;

    const clock_t start = clock();

    for (uint64_t i = 0; i < N; i++) {
        char_array *seq = parse_re_string(input);
        make_postfix(seq, &postfix);
        arena_reset();
    }

    destroy_arena();

    const clock_t end = clock();

    const double ms = (double)(end - start) * 1000.0 / CLOCKS_PER_SEC;
    const double avg = ms / N;
    printf("\n\navg = %f ms\nparse speed = %f/s\ntotal time for %d runs: %fs", avg, 1000/avg, N, ms/1000);

    return 0;
}
