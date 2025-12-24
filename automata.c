//
// Created by PC on 2025-11-15.
//

#include "automata.h"

#include <string.h>

#include "convert_postfix.h"
#include "utils.h"


// TODO: add state transitions table for each state [state][byte] = next state and refactor to get rid of transition struct? Or keep transitions struct for serialization? I could also just build the structs at the moment of serialization and rebuild the state byte tables at deserialization.
#define MAX_DFA_SIZE_BYTES (5<<20) // 5mb
/*
 * papers of interest
 * Deconstructing Subset Construction - Reducing While Determinizing: https://arxiv.org/pdf/2505.10319
 */

int postfix_to_nfa(const char_array* postfix, NFA* output_nfa) {
    output_nfa->states = nullptr;
    output_nfa->transitions = nullptr;
    output_nfa->exception_fragments = nullptr;
    output_nfa->exception_frag_size = 0;
    output_nfa->n_states = 0;
    output_nfa->n_transitions = 0;
    NFA_FRAGMENT* frag_stack = arena_alloc(postfix->length*sizeof(NFA_FRAGMENT));
    uint16_t current_frag_idx = 0;

    if (!frag_stack) return -1;

    STATE* states = arena_alloc(2*postfix->length*sizeof(STATE));
    TRANSITION* transitions = arena_alloc(2*postfix->length*sizeof(TRANSITION));
    NFA_FRAGMENT* exception_fragments = arena_alloc(2*postfix->length*sizeof(NFA_FRAGMENT));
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
                    t.min = (uint8_t)(output_nfa->exception_frag_size & 0x00ff);
                    t.max = (uint8_t)(output_nfa->exception_frag_size >> 8);
                    transitions[current_transition_idx++] = t;

                    frag_stack[current_frag_idx++] = f;
                    exception_fragments[output_nfa->exception_frag_size++] = _frag;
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
                    t.min = 0;
                    t.max = 0xff;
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
                        t.max = _current;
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
                t.max = postfix->items[i+j];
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
    final_nfa.exception_fragments = exception_fragments;
    final_nfa.exception_frag_size = output_nfa->exception_frag_size;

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
            negated.n_transitions = nfa->n_transitions;
            negated.nfa.start = nfa->exception_fragments[exception_frag_idx].start;
            negated.nfa.accept = nfa->exception_fragments[exception_frag_idx].accept;

            ASCII_CHAR sim_input[2];
            sim_input[0] = byte[0];
            sim_input[1] = 0x00;
            const bool inner_result = nfa_simulate(&negated, sim_input, 1);
            return !inner_result;
        case RANGE:
            return *byte >= transition->min && *byte <= transition->max;
        case CHAR:
            return transition->min == *byte;
        default:
            return false;
    }
}


/*
 * const uint16_t MAX_STATES: the number of states in the NFA -> maximum possible number of states
 * const STATE*: NFA state array containing the NFA'S states
 * const TRANSITION* NFA transition array containing the NFA's transitions
 * uint16_t* state_set: the returned state set -> the states attainable from the current state(s). Initially, it contains the current state(s) index/indices
 * uint16_t* n_set_states: the returned number of states in the states set. Begins as the number of states in the initial state set.
 *
 * This function performs the epsilon closure on a set of states, returning a new set of states (indices)
 * which represents the initial states ∪ the states attainable through epsilon closures from the initial set of states.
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
        assert(current_state_idx < MAX_STATES);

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
                    }
                }
            }
        }
    }

    EPSILON_CLOSURE_END:
    free(bitset_scratch);
    return ret;
}


/*
 * Utility function for quicksort to sort state indices
 */
bool cmp(const void* a, const void* b) {
    const uint16_t cmp_a = *(uint16_t*)a;
    const uint16_t cmp_b = *(uint16_t*)b;
    if (cmp_a < cmp_b) return -1;
    if (cmp_a > cmp_b) return 1;
    return 0;
}

typedef enum {
    START,
    END
} SWEEP_EVENT;

typedef struct {
    uint16_t min;
    SWEEP_EVENT event;
    uint16_t next;
} transition_tuple;

/*
 * Utility function for quicksort to sort transition tuples by min value
 */
int cmp_transition_tuples(const void* a, const void* b) {
    const transition_tuple* cmp_a = (transition_tuple*)a;
    const transition_tuple* cmp_b = (transition_tuple*)b;

    if (cmp_a->min < cmp_b->min) return -1;
    if (cmp_a->min > cmp_b->min) return 1;
    return 0;
}

DFA* init_DFA() {
    DFA* dfa = malloc(sizeof(DFA));
    if (!dfa) return nullptr;
    dfa->n_states = 0;
    dfa->n_transitions = 0;
    dfa->states = nullptr;
    dfa->transitions = nullptr;
    dfa->accepting_states = nullptr;
    return dfa;
}

void free_DFA(DFA* dfa) {
    free(dfa->states);
    free(dfa->transitions);
    free(dfa->accepting_states);
    dfa->states = nullptr;
    dfa->transitions = nullptr;
    dfa->accepting_states = nullptr;
    free(dfa);
}

/*
 * Powerset construction algorithm to convert a single NFA to a DFA.
 * nfa is the input NFA struct to convert to a dfa.
 * output_dfa is a DFA pointer that must be initialized with the init_dfa function
 * TODO: figure out a good way to estimate the max amount of DFA states that get generated from a thompson nfa
 * max amount = 2**n but that blows up way too much memory and is most likely way excessive for most/all use cases.
 * see https://arxiv.org/html/2407.09891v3
 * TODO make tests that compares the output from nfas to equivalent dfas to make sure they give the same outputs in all conditions.
 * see https://journaljamcs.com/index.php/JAMCS/article/view/1276
 * It is up to the caller to free the memory allocated to the dfa states array and the dfa transitions array with the free_DFA function.
 * This function uses a dfa state scratch that has a maximum size of MAX_DFA_SIZE_BYTES as well as a state tracking stack of max size MAX_DFA_SIZE_BYTES/5 (arbitrary, may need to ajust)
 */
int single_nfa_to_dfa(const NFA* nfa, DFA* output_dfa) {
    const float state_transition_ratio = (float)3/(float)50; // rough estimation of upper bound state:transition ratio
    int ret = 0;
    size_t max_map_size = MAX_DFA_SIZE_BYTES;
    size_t dfa_states_size = 0;
    bool max_size_reached = false;
    if (nfa->n_states * sizeof(STATE) < MAX_DFA_SIZE_BYTES*state_transition_ratio) {
        if (2*nfa->n_states*sizeof(STATE) < MAX_DFA_SIZE_BYTES) {
            dfa_states_size = 2*nfa->n_states;
        } else {
            dfa_states_size = (MAX_DFA_SIZE_BYTES*state_transition_ratio)/sizeof(STATE);
        }
    } else {
        return -1; // too big :(
    }
    STATE* dfa_states = malloc(dfa_states_size*sizeof(STATE)); // start with 2*nfa.n_states
    if (!dfa_states) return -1;
    uint16_t n_dfa_states = 0;

    TRANSITION* dfa_transitions = malloc((size_t)((float)MAX_DFA_SIZE_BYTES*((float)1-state_transition_ratio)));
    if (!dfa_transitions) {
        free(dfa_states);
        return -1;
    }
    uint16_t dfa_transitions_size = 0;

    uint16_t** dfa_nfa_states_map = malloc(dfa_states_size*sizeof(uint16_t*));
    if (!dfa_nfa_states_map) {
        free(dfa_states);
        free(dfa_transitions);
        return -1;
    }

    uint16_t states_scratch_size = 0;
    uint16_t* states_scratch = malloc(nfa->n_states*sizeof(uint16_t));

    if (!states_scratch) {
        free(dfa_states);
        free(dfa_transitions);
        free(dfa_nfa_states_map);
        return -1;
    }

    uint16_t* accepting_dfa_states = malloc(256*sizeof(uint16_t)); // assume 256 is a reasonable max for number of accepting states.
    if (!accepting_dfa_states) {
        ret = -1;
        free(dfa_states);
        free(dfa_transitions);
        goto SINGLE_NFA_DFA_END;
    }
    uint16_t n_accepting_dfa_states = 0;

    size_t dfa_bytes = sizeof(DFA); // initial DFA size, with empty states, transitions and accepting_states arrays.
    size_t current_map_bytes = 0;

    uint16_t* state_stack = malloc((MAX_DFA_SIZE_BYTES/5)*sizeof(uint16_t));
    if (!state_stack) {
        ret = -1;
        free(dfa_states);
        free(dfa_transitions);
        free(accepting_dfa_states);
        goto SINGLE_NFA_DFA_END;
    }

    // set the dfa start state
    states_scratch[0] = nfa->nfa.start;
    states_scratch_size = 1;

    if (epsilon_closure(nfa->n_states, nfa->states, nfa->transitions, states_scratch, &states_scratch_size) != 0) {
        ret = -1;
        free(state_stack);
        goto SINGLE_NFA_DFA_END;
    }

    current_map_bytes += sizeof(uint16_t)*states_scratch_size; // TODO actually check the size
    qsort(states_scratch, states_scratch_size, sizeof(uint16_t), (void*)cmp);

    dfa_nfa_states_map[0] = malloc((states_scratch_size+1)*sizeof(uint16_t));
    if (!dfa_nfa_states_map[0]) {
        ret = -1;
        free(state_stack);
        goto SINGLE_NFA_DFA_END;
    }
    dfa_nfa_states_map[0][0] = states_scratch_size; // store the number of states in the first element of the array
    memcpy(dfa_nfa_states_map[0]+1, states_scratch, states_scratch_size*sizeof(uint16_t));

    uint16_t dfa_nfa_states_map_size = 1;

    dfa_states[n_dfa_states++] = (STATE){0, 0};

    for (uint16_t i = 0; i < states_scratch_size; ++i) { // TODO prime candidate to separate into a different function?
        if (states_scratch[i] == nfa->nfa.accept) {
            accepting_dfa_states[0] = 0;
            n_accepting_dfa_states = 1;
            break;
        }
    }

    state_stack[0] = 0;
    uint16_t state_stack_size = 1;


    transition_tuple* transitions_tuple_scratch = malloc(4*nfa->n_transitions*sizeof(transition_tuple)); // a lil extra
    if (!transitions_tuple_scratch) {
        ret = -1;
        goto SINGLE_NFA_DFA_END;
    }
    uint16_t transitions_tuple_scratch_size = 0;

    uint16_t* active_destinations = malloc(nfa->n_states*sizeof(uint16_t));
    if (!active_destinations) {
        ret = -1;
        free(transitions_tuple_scratch);
        goto SINGLE_NFA_DFA_END;
    }
    uint16_t active_dest_size = 0;

    while (state_stack_size > 0) {

        --state_stack_size; // Pop the first state on the states stack
        uint16_t current_dfa_state = state_stack[state_stack_size];
        uint16_t* current_states = dfa_nfa_states_map[current_dfa_state];
        const uint16_t n_transitions = 0; // Initialize the number of transitions for the current state to 0

        dfa_states[current_dfa_state].transitions_start = dfa_transitions_size; // Update the start location of current state's transitions in the transition array (important)
        // For each state in the current states of the state map
        transitions_tuple_scratch_size = 0;
        active_dest_size = 0;

        for (uint16_t i = 1; i <= current_states[0]; ++i) {
            // For each transition in a state
            for (uint16_t j = 0; j < nfa->states[current_states[i]].n_transitions; ++j) {
                uint16_t transitions_start = nfa->states[current_states[i]].transitions_start;
                uint16_t next_state = nfa->transitions[transitions_start + j].next;
                TRANSITION* current_transition = &nfa->transitions[transitions_start + j];
                switch (current_transition->type) {
                    case ANY_EXCEPT:
                        // Collect the inverted transitions from the sub-nfa
                        uint16_t exception_frag_idx = current_transition->min | current_transition->max << 8;
                        NFA_FRAGMENT* exception_fragment = &nfa->exception_fragments[exception_frag_idx];
                        uint16_t* _epsilon_states = malloc(sizeof(uint16_t)*nfa->n_states);
                        _epsilon_states[0] = exception_fragment->start;
                        uint16_t _epsilon_states_size = 1;
                        if (epsilon_closure(nfa->n_states, nfa->states, nfa->transitions, _epsilon_states, &_epsilon_states_size) != 0) {
                            ret = -1;
                            free(transitions_tuple_scratch);
                            free(active_destinations);
                            free(state_stack);
                            goto SINGLE_NFA_DFA_END;
                        }

                        uint64_t ranges[4] = {0}; // range value bitset
                        for (uint16_t state_idx = 0; state_idx < _epsilon_states_size; ++state_idx) {
                            // I could just have a 256 length uint16 array and fill it with min to max vals, then, starting at 0,
                            // calculate the complement transitions in a loop. should be less code I think then below (wrong) approach.

                            for (uint16_t transition_idx = nfa->states[_epsilon_states[state_idx]].transitions_start;
                                transition_idx < nfa->states[_epsilon_states[state_idx]].transitions_start + nfa->states[_epsilon_states[state_idx]].n_transitions;
                                ++transition_idx) {
                                current_transition = &nfa->transitions[transition_idx];

                                if (current_transition->type == EPSILON) continue;

                                for (uint16_t r = current_transition->min; r <= current_transition->max; ++r) {
                                    uint8_t bitset_idx = r >> 6;
                                    uint8_t bit_pos = r & 63;
                                    ranges[bitset_idx] |= 1ULL << bit_pos;
                                }
                            }
                        }
                        int current_min = -1;
                        // take the bitset complement
                        for (uint16_t r = 0; r < 4; r++) {
                            ranges[r] ^= 0xffffffffffffffff;
                            // Find min and max and emit transitions.
                            for (uint8_t pos = 0; pos < 64; ++pos) {
                                uint8_t val = 64*r + pos;
                                if ((ranges[r] & (1ULL << pos)) == 0) {
                                    if (current_min != -1) {
                                        transitions_tuple_scratch[transitions_tuple_scratch_size++] = (transition_tuple){
                                            .min = current_min,
                                            .event = START,
                                            .next = next_state
                                        };
                                        transitions_tuple_scratch[transitions_tuple_scratch_size++] = (transition_tuple){
                                            .min = val,
                                            .event = END,
                                            .next = next_state
                                        };
                                        current_min = -1;
                                    }
                                } else if (current_min == -1) {
                                    current_min = val;
                                }
                            }
                        }
                        // emit final range from min to 256 if current_min != -1
                        if (current_min != -1) {
                            transitions_tuple_scratch[transitions_tuple_scratch_size++] = (transition_tuple){
                                .min = current_min,
                                .event = START,
                                .next = next_state
                            };
                            transitions_tuple_scratch[transitions_tuple_scratch_size++] = (transition_tuple){
                                .min = 256,
                                .event = END,
                                .next = next_state
                            };
                        }
                        // If sub-pattern exclusion is supported, need to walk states using a stack and visited set or bitset
                        // Current approach assumes simple character exclusion where the worst case is a start state leading to multiple chars/ranges by union, which all end at the same accept state (start, one middle layer, accept)
                        // Therefore, for the simple approach, a single epsilon closure should be sufficient.
                        free(_epsilon_states);
                        break;
                    case EPSILON:
                        break;
                    default:
                        // Create a min and max+1 event and store in the transitions_tuple_scratch
                        transitions_tuple_scratch[transitions_tuple_scratch_size++] = (transition_tuple) {
                            .min = current_transition->min,
                            .event = START,
                            .next = next_state
                        };
                        transitions_tuple_scratch[transitions_tuple_scratch_size++] = (transition_tuple) {
                            .min = current_transition->max+1,
                            .event = END,
                            .next = next_state
                        };
                        break;
                }
            }
        }
        qsort(transitions_tuple_scratch, transitions_tuple_scratch_size, sizeof(transition_tuple), (void*)cmp_transition_tuples);

        // Sweep line algorithm
        uint16_t last_val = 0;
        for (uint16_t i = 0; i < transitions_tuple_scratch_size; ++i) {
            uint16_t current_val = transitions_tuple_scratch[i].min;
            // Create DFA transition when encountering a boundary, add new state and states to states map if not already present.
            if (i > 0 && last_val < current_val && active_dest_size > 0) {
                // Create a new entry in the nfa_dfa states map if one does not exist for the current nfa states
                memcpy(states_scratch, active_destinations, active_dest_size*sizeof(uint16_t));
                states_scratch_size = active_dest_size;
                epsilon_closure(nfa->n_states, nfa->states, nfa->transitions, states_scratch, &states_scratch_size);
                qsort(states_scratch, states_scratch_size, sizeof(uint16_t), (void*)cmp);

                int found_idx = -1;
                for (int arr_idx = 0; arr_idx < dfa_nfa_states_map_size; ++arr_idx) {
                    uint16_t* _current_array = dfa_nfa_states_map[arr_idx];
                    if (_current_array[0] == states_scratch_size && memcmp(_current_array+1, states_scratch, states_scratch_size*sizeof(uint16_t)) == 0) {
                        found_idx = arr_idx;
                        break;
                    }
                }
                if (found_idx == -1) {
                    found_idx = dfa_nfa_states_map_size;
                    dfa_nfa_states_map[dfa_nfa_states_map_size] = malloc((states_scratch_size+1)*sizeof(uint16_t));
                    if (!dfa_nfa_states_map[0]) {
                        free(active_destinations);
                        active_destinations = nullptr;
                        free(transitions_tuple_scratch);
                        transitions_tuple_scratch = nullptr;
                        free(state_stack);
                        state_stack = nullptr;
                        ret = -1;
                        goto SINGLE_NFA_DFA_END;
                    }
                    dfa_nfa_states_map[dfa_nfa_states_map_size][0] = states_scratch_size;
                    memcpy(dfa_nfa_states_map[dfa_nfa_states_map_size]+1, states_scratch, states_scratch_size*sizeof(uint16_t));
                    dfa_nfa_states_map_size++;
                    state_stack[state_stack_size++] = n_dfa_states; // Add new state to states stack
                    dfa_states[n_dfa_states++] = (STATE){0, 0};
                    dfa_bytes += sizeof(STATE);
                    for (uint16_t a = 0; a < states_scratch_size; ++a) {
                        if (states_scratch[a] == nfa->nfa.accept) {
                            accepting_dfa_states[n_accepting_dfa_states++] = found_idx;
                            break;
                        }
                    }
                    if (dfa_bytes > MAX_DFA_SIZE_BYTES) {
                        free(active_destinations);
                        active_destinations = nullptr;
                        free(transitions_tuple_scratch);
                        transitions_tuple_scratch = nullptr;
                        free(state_stack);
                        state_stack = nullptr;
                        ret = -1;
                        goto SINGLE_NFA_DFA_END;
                    }
                }

                TRANSITION transition = {
                    .min = last_val,
                    .max = current_val - 1,
                    .next = found_idx
                };

                if (transition.min == transition.max) {
                    transition.type = CHAR;
                } else if (transition.min == 0 && transition.max == 0xff) {
                    transition.type = ANY;
                } else {
                    transition.type = RANGE;
                }
                dfa_transitions[dfa_transitions_size++] = transition;
                dfa_states[current_dfa_state].n_transitions++;
                dfa_bytes += sizeof(TRANSITION);
                if (dfa_bytes > MAX_DFA_SIZE_BYTES) {
                    free(active_destinations);
                    active_destinations = nullptr;
                    free(transitions_tuple_scratch);
                    transitions_tuple_scratch = nullptr;
                    free(state_stack);
                    state_stack = nullptr;
                    ret = -1;
                    goto SINGLE_NFA_DFA_END;
                }
            }
            if (transitions_tuple_scratch[i].event == START) {
                active_destinations[active_dest_size++] = transitions_tuple_scratch[i].next;
            } else {
                // END event - Remove from active_destinations
                for (uint16_t pos = 0; pos < active_dest_size; ++pos) {
                    if (active_destinations[pos] == transitions_tuple_scratch[i].next) {
                        memmove(&active_destinations[pos], &active_destinations[pos+1], (active_dest_size - pos - 1) * sizeof(uint16_t));
                        --active_dest_size;
                        break;
                    }
                }
            }

            last_val = current_val;
        }
    }

    free(transitions_tuple_scratch);
    free(active_destinations);
    free(state_stack);
    SINGLE_NFA_DFA_END:
    for (size_t i = 0; i < dfa_nfa_states_map_size; ++i) {
        free(dfa_nfa_states_map[i]);
    }
    free(dfa_nfa_states_map);
    free(states_scratch);

    if (ret == -1) return ret;

    STATE* tmp_states = realloc(dfa_states, n_dfa_states*sizeof(STATE));
    if (tmp_states) {
        dfa_states = tmp_states;
    }
    TRANSITION* tmp_transitions = realloc(dfa_transitions, dfa_transitions_size*sizeof(TRANSITION));
    if (tmp_transitions) {
        dfa_transitions = tmp_transitions;
    }

    uint16_t* tmp_accepting = realloc(accepting_dfa_states, n_accepting_dfa_states*sizeof(uint16_t)); // TODO increase accepting states size if too small in the loop)
    if (tmp_accepting) {
        accepting_dfa_states = tmp_accepting;
    }
    output_dfa->states = dfa_states;
    output_dfa->transitions = dfa_transitions;
    output_dfa->accepting_states = accepting_dfa_states;
    output_dfa->n_accepting_states = n_accepting_dfa_states;
    output_dfa->n_states = n_dfa_states;
    output_dfa->n_transitions = dfa_transitions_size;

    return ret;

    // TODO add bounds checks and dynamically increase size of arrays if needed
    // could just implement a quick dynamic array data structure for this.
    // TODO make sure dfa size stays under MAX_DFA_SIZE_BYTES
}


void dfa_minimize(){}

void save_to_disk(){} //save minimized dfa to disk
void load_from_disk(){} //load minimized dfa from disk


__attribute__((hot)) bool dfa_match(const TRANSITION* transition, const ASCII_CHAR* byte) {
    switch (transition->type) {
        case ANY:
            return true;
        case RANGE:
            ASCII_CHAR min = transition->min;
            if (min == 0) min = 1; //Change if ever byte support is accepted and not just char support. Currently if 0 is accepted, it will cause problems due to the null terminating byte in strings.
            return *byte >= min && *byte <= transition->max;
        case CHAR:
            return transition->min == *byte;
        default:
            return false;
    }
}

bool nfa_simulate(const NFA* nfa, const ASCII_CHAR* input, const size_t input_size) { // NOLINT(*-no-recursion)
    uint16_t* mem_ptr = malloc(nfa->n_states*sizeof(uint16_t)*2);
    if (!mem_ptr) return false; // ehhhhhh TODO make better use less malloc if possible. Who cares really
    uint16_t* current_states = mem_ptr;
    uint16_t* next_states = current_states + nfa->n_states;

    current_states[0] = nfa->nfa.start;
    uint16_t states_set_idx = 1;

    for (size_t char_idx = 0; char_idx < input_size; ++char_idx) {
        uint16_t next_idx = 0;
        if (epsilon_closure(nfa->n_states, nfa->states, nfa->transitions, current_states,  &states_set_idx) != 0) {
            goto ABORT_NFA_SIMULATE;
        }
        for (uint16_t j = 0; j < states_set_idx; ++j) {
            for (uint8_t k = 0; k < nfa->states[current_states[j]].n_transitions; ++k) {
                if (nfa_match(nfa, &nfa->transitions[nfa->states[current_states[j]].transitions_start+k], &input[char_idx]))
                    next_states[next_idx++] = nfa->transitions[nfa->states[current_states[j]].transitions_start+k].next;
            }
        }
            if (next_idx == 0) {
                goto ABORT_NFA_SIMULATE;
            }

            uint16_t* tmp = current_states;
            current_states = next_states;
            next_states = tmp;
            states_set_idx = next_idx;
    }

    if (epsilon_closure(nfa->n_states, nfa->states, nfa->transitions, current_states,  &states_set_idx) != 0) {
        goto ABORT_NFA_SIMULATE;
    }

    for (uint16_t j = 0; j < states_set_idx; ++j) {
        if (current_states[j] == nfa->nfa.accept) {
            free(mem_ptr);
            return true;
        }
    }

    ABORT_NFA_SIMULATE:
    free(mem_ptr);
    return false;
}


__attribute__((hot)) bool dfa_simulate(const DFA* dfa, const ASCII_CHAR* input, const size_t input_size) {
    // Change this if using bytes and not chars in order to be able to include the null byte
    uint16_t current_state = 0;

    for (size_t i = 0; i < input_size; ++i) {
        ASCII_CHAR current_byte = input[i];
        bool fail = true;
        for (uint16_t j = dfa->states[current_state].transitions_start; j < dfa->states[current_state].transitions_start + dfa->states[current_state].n_transitions; ++j) {
            if (dfa_match(&dfa->transitions[j], &current_byte)) {
                current_state = dfa->transitions[j].next;
                fail = false;
                break;
            }
        }
        if (fail) return false;
    }

    for (uint16_t i = 0; i < dfa->n_accepting_states; ++i) {
        if (current_state == dfa->accepting_states[i]) return true;
    }

    return false;
}