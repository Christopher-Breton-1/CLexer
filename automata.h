//
// Created by PC on 2025-11-15.
//

#ifndef automata_H
#define automata_H

#include "utils.h"


// TODO I could actually handle utf8 ranges in here instead of at the parse stage or check the code point at parse ( to check for validity ) and recheck here too
typedef enum {
    CHAR,
    ANY,
    ANY_EXCEPT,
    RANGE,
    EPSILON,
} TransitionType;


typedef struct STATE STATE;

typedef struct {

} TRANSITION_BASE;
typedef struct{
    TransitionType type;
    union {
        struct {  // for CHAR
            ASCII_CHAR ch;
        };
        struct {  // for RANGE
            ASCII_CHAR a;
            ASCII_CHAR b;
        };
        struct {  // for ANY_EXCEPT
            uint32_t fragment_start;
            uint32_t fragment_accept;
        };
    };
    uint32_t next;
} NFA_TRANSITION;

typedef struct STATE {
    uint8_t n_transitions;
    int32_t transitions_start;
} STATE;

typedef struct {
    uint32_t start; //idx of start state
    uint32_t accept; // idx of accept state
} NFA_FRAGMENT;

typedef struct {
    size_t n_states;
    size_t n_transitions;
    STATE* states;
    NFA_TRANSITION* transitions;
    NFA_FRAGMENT nfa;
} NFA;

typedef struct {
    TransitionType type;
    union {
        struct {
            uint8_t hi;
            uint8_t lo;
        };
        struct {
            uint8_t ch;
        };
    };
    uint32_t dest;  // could probably just be a uint16 tbh
} DFA_TRANSITION;

typedef struct {
    size_t n_states;
    size_t n_transitions;
    STATE* states;
    DFA_TRANSITION* transitions;
    uint32_t* accepting_states;
} DFA;



int postfix_to_nfa(const char_array* postfix, NFA* output_nfa); // MYT

int nfa_to_dfa(NFA* nfas, size_t n_nfas, int16_t* token_ids, DFA* output_dfa); // powerset

void save_to_disk(); //save minimized dfa to disk
void load_from_disk(); //load minimized dfa from disk

bool nfa_simulate(const NFA* nfa, const ASCII_CHAR* input);

bool dfa_simulate(const DFA* dfa, const ASCII_CHAR* input);

#endif //automata_H
