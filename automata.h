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

/*
 * Specifically for NFA ANY_EXCEPT transitions,
 * uint16_t(max << 8) | (uint_16t)min is the index of the nfa sub-fragment
 * on which to simulate the input character.
 * currently overkill since the exception fragment array is limited to 256 so uint8_t would be sufficient and min would be enough to store the index....
 */
typedef struct{
    TransitionType type;
    ASCII_CHAR min;
    ASCII_CHAR max;
    uint16_t next;
} TRANSITION;

typedef struct STATE {
    uint16_t n_transitions;
    uint16_t transitions_start; //index of the start transition n the state array
    bool accepting;
} NFA_STATE;

typedef struct  {
    int32_t* transitions; // needs to be int32_t since int16 only goes up to about half the max value of uint16_t which is the value of n_states.
    dynamic_array* token_correspondance; // Nullptr if state is not accepting. Can have multiple. Only useful for lexing purposes or for generally tracking which initial pattern(s) matched a given input. 64 bit bitset since I don't expect there to be thousands of input regexes? Dynamic array manages the bitset
} DFA_STATE;

typedef struct {
    uint16_t start; //idx of start state
    uint16_t accept; // idx of accept state
} NFA_FRAGMENT;

typedef struct {
    size_t n_states;
    size_t n_transitions;
    NFA_STATE* states;
    TRANSITION* transitions;
    uint8_t exception_frag_size; // currently limited to 256
    NFA_FRAGMENT* exception_fragments;
    uint16_t start_state;
} NFA;

typedef struct {
    uint16_t n_patterns;
    uint16_t n_states;
    DFA_STATE* states;
} DFA;



int postfix_to_nfa(const dynamic_array* postfix, NFA* output_nfa); // MYT

DFA* init_DFA();
void free_DFA(DFA* dfa);

int combine_nfas_for_tokenization(NFA* nfas, size_t n_nfas, NFA* combined_nfa, dynamic_array* accept_nfa_correspondance);
void free_NFA(NFA* nfa);
int NFA_deepcopy_into(NFA* src, NFA* dest);

int single_nfa_to_dfa(const NFA* nfa, DFA* output_dfa);
int combined_nfa_to_dfa(const NFA* combined_nfa, size_t n_nfas, dynamic_array* accept_nfa_correspondance, DFA* output_dfa); // powerset
int dfa_minimize(DFA* dfa);
size_t get_dfa_size(const DFA* dfa);

int save_dfa_to_disk(const DFA* dfa, const char* filepath); //save minimized dfa to disk
DFA* load_dfa_from_disk(const char* filepath); //load minimized dfa from disk

bool nfa_simulate(const NFA* nfa, const ASCII_CHAR* input, const size_t input_size);

bool dfa_simulate(const DFA* dfa, const ASCII_CHAR* input, const size_t input_size);
bool dfa_simulate_tokens(const DFA* dfa, const ASCII_CHAR* input, const size_t input_size, dynamic_array* matched);

#endif //automata_H
