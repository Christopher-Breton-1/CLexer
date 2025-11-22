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
} TRANSITION;

typedef struct STATE {
    uint8_t n_transitions;
    TRANSITION* transitions;
} STATE;

typedef struct {
    uint32_t start; //idx of start state
    uint32_t accept; // idx of accept state
} NFA_FRAGMENT;

typedef struct {
    size_t n_states;
    size_t n_transitions;
    STATE* states;
    TRANSITION* transitions;
    NFA_FRAGMENT nfa;
} NFA;

void pop_frag();

int postfix_to_nfa(const char_array* postfix, NFA* output_nfa); // MYT

//dfa construction algorithm from powerset algorithm
void powerset_dfa();

//combine multiple nfas together through unions. Need to keep track of which is which somehow for later token emission (know which one matched) Should be simple enough by tagging the nfas.
void combine_nfa();
void nfa_to_dfa();
void dfa_minimize();

void save_to_disk(); //save minimized dfa to disk
void load_from_disk(); //load minimized dfa from disk


// TODO redo from scratch on my own without AI
void _epsilon_closure(uint32_t MAX_STATES, const STATE* states, uint32_t* state_set, uint32_t* n_set_states);

bool match(const NFA* nfa, const TRANSITION* transition, const ASCII_CHAR* byte);

bool nfa_simulate(const NFA* nfa, const ASCII_CHAR* input);
#endif //automata_H
