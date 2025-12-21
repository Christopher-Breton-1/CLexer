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
    uint16_t current_frag_idx = 0;

    if (!frag_stack) return -1;

    STATE* states = arena_alloc(2*postfix->length*sizeof(STATE));
    TRANSITION* transitions = arena_alloc(2*postfix->length*sizeof(TRANSITION));

    uint16_t current_state_idx = 0;
    uint16_t current_transition_idx = 0;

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
                    output_nfa->exception_fragments[output_nfa->exception_frag_size++] = _frag;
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


// uint16_t get_uint16_idx_from_32bit_bitset

// TODO
/*
 * const uint16_t MAX_STATES: the number of states in the NFA -> maximum possible number of states
 * const STATE*: NFA state array containing the NFA'S states
 * const TRANSITION* NFA transition array containing the NFA's transitions
 * uint16_t* state_set: the returned state set -> the states attainable from the current state(s). Initially, it contains the current state(s) index/indices
 * uint16_t* n_set_states: the returned number of states in the states set. Begins as the number of states in the initial state set.
 *
 * This function performs the epsilon closure on a set of states, returning a new set of states (indices)
 * which represents the initial states  ∪ the states attainable through epsilon closures from the initial set of states.
 * A bitset is used to manage the state set.
 */
int epsilon_closure(const uint16_t MAX_STATES, const STATE* states, const TRANSITION* transitions, uint16_t* state_set, uint16_t* n_set_states) {
    assert(*n_set_states <= MAX_STATES);
    int ret = 0;
    const uint16_t bitset_words = (MAX_STATES + 31) >> 5; // 5 for 32 bit. Increase or decrease accordingly...
    uint32_t* bitset_scratch = calloc(bitset_words, sizeof(uint32_t));
    if (!bitset_scratch) {
        ret = -1;
        goto EPSILON_CLOSURE_END;
    }

    // Initialize the bitset to the initial states
    for (uint16_t i = 0; i < *n_set_states; ++i) {
        const uint16_t current_state_idx = state_set[i];
        bitset_scratch[current_state_idx >> 5] |= 1u << (current_state_idx & 31); // set idx bit to 1
    }

    // Go through the states set and add states to the set that are attainable through an epsilon transition
    for (uint16_t i = 0; i < *n_set_states; ++i) {
        const uint16_t current_state_idx = state_set[i];
        //assert(current_state_idx < MAX_STATES);
        if (current_state_idx > MAX_STATES) {
            printf("uh oh");
        }

        // Add state to bitset
        const uint16_t bitset_idx = current_state_idx >> 5; // 2**5 = 32 for 32 bit bitset. Equivalent to whole division of idx by 32.
        const uint8_t bitset_pos = current_state_idx & 31; // for 32 bit bitset. Equivalent to idx % 32
        bitset_scratch[bitset_idx] |= 1u << bitset_pos; // set idx bit to 1

        // Find the current state's epsilon transitions, if any, and add the next states to the state set if not in the bitset.
        for (uint16_t j = 0; j < states[current_state_idx].n_transitions; ++j) {
            const uint16_t transition_idx = states[current_state_idx].transitions_start + j;
            if (transitions[transition_idx].type == EPSILON) {
                // check if the next transition is in the bitset. If not, add to state set and the bitset
                if (!(bitset_scratch[transitions[transition_idx].next >> 5] & (1u << (transitions[transition_idx].next & 31)))) {
                    // Add to bitset
                    bitset_scratch[transitions[transition_idx].next >> 5] |= (1u << (transitions[transition_idx].next & 31));
                    // Add to states set and increment n_set_states
                    state_set[(*n_set_states)++] = transitions[transition_idx].next;
                    if (*n_set_states >= MAX_STATES) {
                        ret = -1;
                        goto EPSILON_CLOSURE_END;
                    };
                }
            }
        }
    }

    EPSILON_CLOSURE_END:
    free(bitset_scratch);
    return ret;
}


typedef enum {
    START,
    END
} LIMIT;

typedef struct {
    uint16_t val;
    LIMIT limit;
    uint16_t dest;
} transition_tuple;

typedef struct {
    uint16_t hi;
    uint16_t lo;
    uint16_t* dest_bitset;
} transition_intermediary;

int cmp(const void* a, const void* b) {
    const int diff = ((transition_tuple*)a)->val - ((transition_tuple*)b)->val;
    return diff;
}

// TODO: revise, make from scratch again if necessary
void get_dfa_transitions(
    const uint16_t* from_state_indices,
    const uint16_t n_states,
    const STATE* all_nfa_states,
    const uint16_t MAX_STATES,
    const TRANSITION* in_transitions,
    uint16_t* bitset_scratch,
    const size_t bitset_words,
    transition_intermediary* out_transitions,
    uint16_t* n_out
){
    transition_tuple* scratch = malloc(MAX_STATES*sizeof(transition_tuple)*2);
    if (!scratch) return; //blow up TODO return error code

    *n_out = 0;

    uint16_t n_transitions = 0;
    for (uint16_t i = 0; i < n_states; ++i) {
        const uint16_t state_idx = from_state_indices[i];
        for (uint8_t j = 0; j < all_nfa_states[state_idx].n_transitions; ++j) {
            const uint16_t t_idx = all_nfa_states[state_idx].transitions_start+j;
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

    memset(bitset_scratch, 0, bitset_words * sizeof(uint16_t));


    free(scratch);
}

int nfa_to_dfa(NFA* nfas, const size_t n_nfas, int16_t* token_ids, DFA* output_dfa) {

}


void dfa_minimize(){}

void save_to_disk(){} //save minimized dfa to disk
void load_from_disk(){} //load minimized dfa from disk


bool dfa_match(const TRANSITION* transition, const ASCII_CHAR* byte) {
    switch (transition->type) {
        case ANY:
            return true;
        case RANGE:
            return *byte >= transition->min && *byte <= transition->max;
        case CHAR:
            return transition->min == *byte;
        default:
            return false;
    }
}

bool nfa_simulate(const NFA* nfa, const ASCII_CHAR* input) {
    uint16_t* mem_ptr = malloc(nfa->n_states*sizeof(uint16_t)*2);
    if (!mem_ptr) return false; // ehhhhhh TODO make better use less malloc if possible. Who cares really
    uint16_t* current_states = mem_ptr;
    uint16_t* next_states = current_states + nfa->n_states;

    current_states[0] = nfa->nfa.start;
    uint16_t states_set_idx = 1;

    const size_t input_len = strlen((char*)input);
    for (size_t char_idx = 0; char_idx < input_len; ++char_idx) {
        uint16_t next_idx = 0;
        epsilon_closure(nfa->n_states, nfa->states, nfa->transitions, current_states,  &states_set_idx);
        for (uint16_t j = 0; j < states_set_idx; ++j) {
            for (uint8_t k = 0; k < nfa->states[current_states[j]].n_transitions; ++k) {
                if (nfa_match(nfa, &nfa->transitions[nfa->states[current_states[j]].transitions_start+k], &input[char_idx]))
                    next_states[next_idx++] = nfa->transitions[nfa->states[current_states[j]].transitions_start+k].next;
            }
        }
            if (next_idx == 0) {
                goto ABORT;
            }

            uint16_t* tmp = current_states;
            current_states = next_states;
            next_states = tmp;
            states_set_idx = next_idx;
    }

    epsilon_closure(nfa->n_states, nfa->states, nfa->transitions, current_states,  &states_set_idx);
    for (uint16_t j = 0; j < states_set_idx; ++j) {
        if (current_states[j] == nfa->nfa.accept) {
            free(mem_ptr);
            return true;
        }
    }

    ABORT:
    free(mem_ptr);
    return false;
}


/*
 * TODO:
 * - 
 */