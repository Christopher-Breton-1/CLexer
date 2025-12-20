//
// Created by PC on 2025-11-15.
//

#include "automata.h"

#include <string.h>

#include "convert_postfix.h"
#include "utils.h"



int postfix_to_nfa(const char_array* postfix, NFA* output_nfa) {
    output_nfa->states = nullptr;
    output_nfa->transitions = nullptr;
    output_nfa->n_states = 0;
    output_nfa->n_transitions = 0;
    NFA_FRAGMENT* frag_stack = arena_alloc(postfix->length*sizeof(NFA_FRAGMENT));
    uint32_t current_frag_idx = 0;

    if (!frag_stack) return -1;

    STATE* states = arena_alloc(2*postfix->length*sizeof(STATE));
    TRANSITION* transitions = arena_alloc(2*postfix->length*sizeof(TRANSITION));

    uint32_t current_state_idx = 0;
    uint32_t current_transition_idx = 0;

    ASCII_CHAR range_start; //todo change to code point in the future
    ASCII_CHAR range_end;   //todo change to code point in the futureASCII_CHAR range_start; //todo change to code point in the future

    //todo need to check utf8 length again or else I might process utf bytes as ops by mistake.
    for (size_t i = 0; i < postfix->length; ++i) {
        ASCII_CHAR _current = postfix->items[i];
        const uint8_t utf8_len = utf8_len_table[_current];
        ASCII_CHAR lookahead_1 = i < postfix->length-utf8_len? postfix->items[i+utf8_len] : 0x00;
        ASCII_CHAR lookahead_2 = i < postfix->length-2*utf8_len? postfix->items[i+2*utf8_len] : 0x00;

        NFA_FRAGMENT f;

        if (lookahead_2 == RE_OP_RANGE) {
            range_start = _current;
            _current = RE_OP_RANGE;
            range_end = lookahead_1;
            i += 2*utf8_len;
        }


        if (utf8_len == 1 || (_current >= RE_EMPTY && _current <= RE_OP_LAST)) {
            switch (_current) {
                case RE_OP_RANGE: {
                    STATE start;
                    start.n_transitions = 1;
                    start.transitions_start = (int32_t)current_transition_idx;
                    f.start = current_state_idx;
                    states[current_state_idx++] = start;

                    STATE accept;
                    accept.n_transitions = 0;
                    accept.transitions_start = -1;
                    f.accept = current_state_idx;
                    states[current_state_idx++] = accept;

                    TRANSITION t;
                    t.min = range_start;
                    t.max = range_end;
                    t.type = RANGE;
                    t.next = current_state_idx - 1;
                    transitions[current_transition_idx++] = t;

                    frag_stack[current_frag_idx++] = f;
                    break;
                }
                case RE_OP_CONCAT: {
                    //TODO bounds check
                    const NFA_FRAGMENT* B = &frag_stack[--current_frag_idx];
                    const NFA_FRAGMENT* A = &frag_stack[--current_frag_idx];

                    states[A->accept] = states[B->start];

                    f.start = A->start;
                    f.accept = B->accept;
                    frag_stack[current_frag_idx++] = f;

                    break;
                }
                case RE_OP_UNION: {
                    //TODO bounds check
                    const NFA_FRAGMENT* B = &frag_stack[--current_frag_idx];
                    const NFA_FRAGMENT* A = &frag_stack[--current_frag_idx];

                    STATE start;
                    start.n_transitions = 2;
                    start.transitions_start = (int32_t)current_transition_idx;
                    f.start = current_state_idx;
                    states[current_state_idx++] = start;

                    TRANSITION ts1;
                    ts1.type = EPSILON;
                    ts1.next = A->start;
                    transitions[current_transition_idx++] = ts1;

                    TRANSITION ts2;
                    ts2.type = EPSILON;
                    ts2.next = B->start;
                    transitions[current_transition_idx++] = ts2;

                    TRANSITION tf1;
                    tf1.type = EPSILON;
                    tf1.next = current_state_idx;
                    states[A->accept].transitions_start = (int32_t)current_transition_idx;
                    states[A->accept].n_transitions = 1;
                    transitions[current_transition_idx++] = tf1;

                    TRANSITION tf2;
                    tf2.type = EPSILON;
                    tf2.next = current_state_idx;
                    states[B->accept].transitions_start = (int32_t)current_transition_idx;
                    states[B->accept].n_transitions = 1;
                    transitions[current_transition_idx++] = tf2;

                    STATE accept;
                    accept.n_transitions = 0;
                    accept.transitions_start = -1;

                    f.accept = current_state_idx;
                    states[current_state_idx++] = accept;

                    frag_stack[current_frag_idx++] = f;
                    break;
                }
                case RE_OP_KLEENE_STAR: {
                    //TODO bounds check -> would be better to implement a pop from frag function or something
                    NFA_FRAGMENT _frag = frag_stack[--current_frag_idx];

                    // Copy existing transitions (if any) to ensure contiguity
                    uint8_t old_n = states[_frag.accept].n_transitions;
                    TRANSITION* old_transitions = &transitions[states[_frag.accept].transitions_start];

                    states[_frag.accept].transitions_start = (int32_t)current_transition_idx;

                    for (uint8_t t = 0; t < old_n; t++) {
                        transitions[current_transition_idx++] = old_transitions[t];
                    }

                    TRANSITION loop;
                    loop.next = _frag.start;
                    loop.type = EPSILON;
                    transitions[current_transition_idx++] = loop;

                    STATE accept;
                    accept.n_transitions = 0;
                    accept.transitions_start = -1;
                    f.accept = current_state_idx;
                    states[current_state_idx++] = accept;

                    TRANSITION e3;
                    e3.next = f.accept;
                    e3.type = EPSILON;
                    transitions[current_transition_idx++] = e3;

                    states[_frag.accept].n_transitions +=2;

                    STATE start;
                    start.n_transitions = 2;
                    start.transitions_start = (int32_t)current_transition_idx;
                    f.start = current_state_idx;
                    states[current_state_idx++] = start;

                    TRANSITION e1;
                    e1.next = _frag.start;
                    e1.type = EPSILON;
                    transitions[current_transition_idx++] = e1;

                    TRANSITION e2;
                    e2.next = f.accept;
                    e2.type = EPSILON;
                    transitions[current_transition_idx++] = e2;

                    frag_stack[current_frag_idx++] = f;
                    break;
                }
                case RE_OP_PLUS: {
                    //TODO bounds check -> would be better to implement a pop from frag function or something
                    NFA_FRAGMENT _frag = frag_stack[--current_frag_idx];

                    // Copy existing transitions (if any) to ensure contiguity
                    uint8_t old_n = states[_frag.accept].n_transitions;
                    TRANSITION* old_transitions = &transitions[states[_frag.accept].transitions_start];

                    states[_frag.accept].transitions_start = (int32_t)current_transition_idx;

                    for (uint8_t t = 0; t < old_n; t++) {
                        transitions[current_transition_idx++] = old_transitions[t];
                    }

                    TRANSITION loop;
                    loop.next = _frag.start;
                    loop.type = EPSILON;
                    transitions[current_transition_idx++] = loop;

                    STATE accept;
                    accept.n_transitions = 0;
                    accept.transitions_start = -1;
                    f.accept = current_state_idx;
                    states[current_state_idx++] = accept;

                    TRANSITION e3;
                    e3.next = f.accept;
                    e3.type = EPSILON;
                    transitions[current_transition_idx++] = e3;

                    states[_frag.accept].n_transitions +=2;

                    STATE start;
                    start.n_transitions = 1;
                    start.transitions_start = (int32_t)current_transition_idx;
                    f.start = current_state_idx;
                    states[current_state_idx++] = start;

                    TRANSITION e1;
                    e1.next = _frag.start;
                    e1.type = EPSILON;
                    transitions[current_transition_idx++] = e1;

                    frag_stack[current_frag_idx++] = f;
                    break;
                }
                case RE_OP_OPTIONAL:{
                    ///TODO bounds check -> would be better to implement a pop from frag function or something
                    NFA_FRAGMENT _frag = frag_stack[--current_frag_idx];

                    STATE start;
                    start.n_transitions = 2;
                    start.transitions_start = (int32_t)current_transition_idx;
                    f.start = current_state_idx;
                    states[current_state_idx++] = start;

                    TRANSITION e1;
                    e1.next = _frag.start;
                    e1.type = EPSILON;
                    transitions[current_transition_idx++] = e1;

                    STATE accept;
                    accept.n_transitions = 0;
                    accept.transitions_start = -1;
                    f.accept = current_state_idx;

                    TRANSITION e2;
                    e2.next = f.accept;
                    e2.type = EPSILON;
                    transitions[current_transition_idx++] = e2;
                    states[current_state_idx++] = accept;

                    TRANSITION e3;
                    e3.next = f.accept;
                    e3.type = EPSILON;

                    states[_frag.accept].n_transitions += 1;
                    states[_frag.accept].transitions_start = (int32_t)current_transition_idx;
                    transitions[current_transition_idx++] = e3;

                    frag_stack[current_frag_idx++] = f;

                    break;
            }
                case RE_OP_ANY_EXCEPT: {
                    NFA_FRAGMENT _frag = frag_stack[--current_frag_idx];

                    STATE start;
                    start.n_transitions = 1;
                    start.transitions_start = (int32_t)current_transition_idx;
                    f.start = current_state_idx;
                    states[current_state_idx++] = start;

                    STATE accept;
                    accept.n_transitions = 0;
                    accept.transitions_start = -1;
                    f.accept = current_state_idx;
                    states[current_state_idx++] = accept;

                    TRANSITION t;
                    t.type = ANY_EXCEPT;
                    t.next = f.accept;
                    t.min = (uint8_t)(_current & 0x00ff);
                    t.max = (uint8_t)(_current >> 8);
                    transitions[current_transition_idx++] = t;

                    frag_stack[current_frag_idx++] = f;
                    break;
                }
                case RE_OP_ANY: {
                    STATE start;
                    start.n_transitions = 1;
                    start.transitions_start = (int32_t)current_transition_idx;
                    f.start = current_state_idx;
                    states[current_state_idx++] = start;

                    TRANSITION t;
                    t.next = current_state_idx;
                    t.type = ANY;
                    transitions[current_transition_idx++] = t;

                    STATE accept;
                    accept.transitions_start = -1;
                    accept.n_transitions = 0;
                    f.accept = current_state_idx;
                    states[current_state_idx++] = accept;

                    frag_stack[current_frag_idx++] = f;
                    break;
                }
                default:
                    STATE start;
                    start.n_transitions = 1;
                    start.transitions_start = (int32_t)current_transition_idx;
                    f.start = current_state_idx;
                    states[current_state_idx++] = start;

                    STATE accept;
                    accept.n_transitions = 0;
                    accept.transitions_start = -1;
                    f.accept = current_state_idx;

                    TRANSITION t;
                    t.next = current_state_idx;
                    if (_current == RE_EMPTY) {
                        t.type = EPSILON;
                    } else {
                        t.type = CHAR;
                        t.min = _current;
                    }
                    transitions[current_transition_idx++] = t;


                    states[current_state_idx++] = accept;

                    frag_stack[current_frag_idx++] = f;
                    break;
            }
        } else {
            f.start = current_state_idx;

            for (uint8_t j = 0; j < utf8_len; ++j) {
                STATE s;
                s.n_transitions = 1;
                s.transitions_start = (int32_t)current_transition_idx;
                states[current_state_idx++] = s;

                TRANSITION t;
                t.type = CHAR;
                t.min = postfix->items[i+j];
                t.next = current_state_idx;
                transitions[current_transition_idx++] = t;
            }

            STATE accept;
            accept.n_transitions = 0;
            accept.transitions_start = -1;
            f.accept = current_state_idx;
            states[current_state_idx++] = accept;

            frag_stack[current_frag_idx++] = f;

            i += utf8_len - 1;
        }
    }




    NFA final_nfa;
    final_nfa.nfa = frag_stack[--current_frag_idx];
    final_nfa.n_states = current_state_idx;
    final_nfa.states = states;
    final_nfa.n_transitions = current_transition_idx;
    final_nfa.transitions = transitions;

    *output_nfa = final_nfa;
    return 0;
}; // MYT

//combine multiple nfas together through unions. Need to keep track of which is which somehow for later token emission (know which one matched) Should be simple enough by tagging the nfas.
// void combine_nfas(NFA* nfas, NFA* output_nfa){}

bool nfa_match(const NFA* nfa, const TRANSITION* transition, const ASCII_CHAR* byte) {
    switch (transition->type) {
        case EPSILON:
            return false;
        case ANY:
            return true;
        case ANY_EXCEPT:
            NFA negated;

            const uint16_t exception_frag_idx = (uint16_t)(transition->max << 8) | (uint16_t)transition->min;

            negated.n_states = nfa->n_states;
            negated.states = nfa->states;
            negated.transitions = nfa->transitions;
            negated.transitions = nfa->transitions;
            negated.nfa.start = nfa->exception_fragments[exception_frag_idx].start;
            negated.nfa.accept = nfa->exception_fragments[exception_frag_idx].accept;

            ASCII_CHAR sim_input[2];
            sim_input[0] = byte[0];
            sim_input[1] = 0x00;
            const bool inner_result = nfa_simulate(&negated, sim_input);
            return !inner_result;
        case RANGE:
            return *byte >= transition->min && *byte <= transition->max;
        case CHAR:
            return transition->min == *byte;
        default:
            return false;
    }
}


// TODO
void epsilon_closure(const uint32_t MAX_STATES, const STATE* states, uint32_t* state_set, uint32_t* n_set_states, const TRANSITION* transitions) {

}

// provided by claude sonnet 4.5
void indices_to_bitset(const uint32_t* indices, uint32_t n_indices, uint32_t* bitset, size_t bitset_words) {
    memset(bitset, 0, bitset_words * sizeof(uint32_t));
    for (uint32_t i = 0; i < n_indices; i++) {
        const uint32_t state = indices[i];
        bitset[state / 32] |= (1U << (state % 32));
    }
}

typedef enum {
    START,
    END
} LIMIT;

typedef struct {
    uint16_t val;
    LIMIT limit;
    uint32_t dest;
} transition_tuple;

typedef struct {
    uint16_t hi;
    uint16_t lo;
    uint32_t* dest_bitset;
} transition_intermediary;

int cmp(const void* a, const void* b) {
    const int diff = ((transition_tuple*)a)->val - ((transition_tuple*)b)->val;
    return diff;
}

void get_dfa_transitions(
    const uint32_t* from_state_indices,
    const uint32_t n_states,
    const STATE* all_nfa_states,
    const uint32_t MAX_STATES,
    const TRANSITION* in_transitions,
    uint32_t* bitset_scratch,
    const size_t bitset_words,
    transition_intermediary* out_transitions,
    uint32_t* n_out
){
    transition_tuple* scratch = malloc(MAX_STATES*sizeof(transition_tuple)*2);
    if (!scratch) return; //blow up TODO return error code

    *n_out = 0;

    uint32_t n_transitions = 0;
    for (uint32_t i = 0; i < n_states; ++i) {
        const uint32_t state_idx = from_state_indices[i];
        for (uint8_t j = 0; j < all_nfa_states[state_idx].n_transitions; ++j) {
            const uint32_t t_idx = all_nfa_states[state_idx].transitions_start+j;
            const TRANSITION* t = &in_transitions[t_idx];
            transition_tuple start;
            transition_tuple end;
            switch (t->type) {
                case EPSILON:
                    continue;
                case CHAR:
                    start.val = t->min;
                    start.dest = t->next;
                    start.limit = START;
                    end.val = t->min+1;
                    end.dest = t->next;
                    end.limit = END;
                    break;
                case RANGE:
                    start.val = t->min;
                    start.dest = t->next;
                    start.limit = START;
                    end.val = t->max+1;
                    end.dest = t->next;
                    end.limit = END;
                    break;
                case ANY:
                    start.val = 0;
                    start.dest = t->next;
                    start.limit = START;
                    end.val = 256;
                    end.dest = t->next;
                    end.limit = END;
                    break;
                case ANY_EXCEPT: {
                    break;
                } // TODO unwrap the values of the any except transitions and invert (get their complement) them for the DFA transitions
            }
            scratch[n_transitions++] = start;
            scratch[n_transitions++] = end;
        }
    }

    qsort(scratch, n_transitions, sizeof(transition_tuple), &cmp);

    memset(bitset_scratch, 0, bitset_words * sizeof(uint32_t));


    free(scratch);
}

// int nfa_to_dfa(NFA* nfas, const size_t n_nfas, int16_t* token_ids, DFA* output_dfa) {
//     NFA nfa;
//     // if (n_nfas > 1) combine_nfas(nfas, &nfa); else nfa = nfas[0]; //TODO implement later
//     nfa = nfas[0];
//
//     const size_t bitset_words = (nfa.n_states + 31) / 32;
//
//     void* mem = malloc(
//         4*nfa.n_states*sizeof(STATE) + // for the dfa states
//         4*nfa.n_transitions*sizeof(TRANSITION) + // for the dfa transitions
//         sizeof(uint32_t)*nfa.n_states + // for epsilon closure set
//         sizeof(uint32_t) * bitset_words  +   // bitset scratch dfa
//         sizeof(uint32_t) * bitset_words     // bitset scratch e_transitions
//         );
//     if (!mem) return -1;
//
//     auto dfa_states = (STATE*)mem;
//     uint32_t n_states = 0;
//
//     auto dfa_transitions = (TRANSITION*)(dfa_states + 4*nfa.n_states);
//     uint32_t n_transitions = 0;
//
//     auto closure_scratch = (uint32_t*)(dfa_transitions + 4*nfa.n_transitions);
//     closure_scratch[0] = nfa.nfa.start;
//     uint32_t n_closure = 1;
//
//     auto bitset = closure_scratch + nfa.n_states;
//     memset(bitset, 0, bitset_words * sizeof(uint32_t));
//
//     auto et_bitset = bitset + bitset_words;
//
//     HASH_TABLE table;
//     hash_table_init(&table, 4* nfa.n_states * 2);
//
//     epsilon_closure(nfa.n_states, nfa.states, closure_scratch, &n_closure, nfa.transitions);
//     for (size_t i = 0;; ++i) {
//
//
//
//         // what is the exit condition? size of table is the same as before?
//     }
//
//
//     // powerset
//     STATE initial;
//
//     hash_table_free(&table);
//     // copy states and transitions into new malloc'd memory that will need to be freed by caller (not ideal).
//     //...
//     free(mem);
//     return 0;
// }


void dfa_minimize(){}

void save_to_disk(){} //save minimized dfa to disk
void load_from_disk(){} //load minimized dfa from disk


// bool dfa_match(const DFA* dfa, const TRANSITION* transition, const ASCII_CHAR* byte) {
//     switch (transition->type) {
//         case ANY:
//             return true;
//         case RANGE:
//             return *byte >= transition->lo && *byte <= transition->hi;
//         case CHAR:
//             return transition->ch == *byte;
//         default:
//             return false;
//     }
// }

bool nfa_simulate(const NFA* nfa, const ASCII_CHAR* input) {
    uint32_t* mem_ptr = malloc(nfa->n_states*sizeof(uint32_t)*2);
    if (!mem_ptr) return false; // ehhhhhh TODO make better use less malloc if possible.
    uint32_t* current_states = mem_ptr;
    uint32_t* next_states = current_states + nfa->n_states;

    current_states[0] = nfa->nfa.start;
    uint32_t states_set_idx = 1;

    const size_t input_len = strlen((char*)input);
    for (size_t char_idx = 0; char_idx < input_len; ++char_idx) {
        uint32_t next_idx = 0;
        epsilon_closure(nfa->n_states, nfa->states, current_states,  &states_set_idx, nfa->transitions);
        for (uint32_t j = 0; j < states_set_idx; ++j) {
            for (uint8_t k = 0; k < nfa->states[current_states[j]].n_transitions; ++k) {
                if (nfa_match(nfa, &nfa->transitions[nfa->states[current_states[j]].transitions_start+k], &input[char_idx]))
                    next_states[next_idx++] = nfa->transitions[nfa->states[current_states[j]].transitions_start+k].next;
            }
        }
            if (next_idx == 0) {
                goto ABORT;
            }

            uint32_t* tmp = current_states;
            current_states = next_states;
            next_states = tmp;
            states_set_idx = next_idx;
    }

    epsilon_closure(nfa->n_states, nfa->states, current_states,  &states_set_idx, nfa->transitions);
    for (uint32_t j = 0; j < states_set_idx; ++j) {
        if (current_states[j] == nfa->nfa.accept) {
            free(mem_ptr);
            return true;
        }
    }

    ABORT:
    free(mem_ptr);
    return false;
}


