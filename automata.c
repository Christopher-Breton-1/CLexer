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
// TODO move away from arena alloc here for the final states.
int postfix_to_nfa(const dynamic_array* postfix, NFA* output_nfa) {
    output_nfa->states = nullptr;
    output_nfa->transitions = nullptr;
    output_nfa->exception_fragments = nullptr;
    output_nfa->exception_frag_size = 0;
    output_nfa->n_states = 0;
    output_nfa->n_transitions = 0;
    NFA_FRAGMENT* frag_stack = arena_alloc(postfix->length*sizeof(NFA_FRAGMENT));
    uint16_t current_frag_idx = 0;

    if (!frag_stack) return -1;

    NFA_STATE* states = arena_alloc(4*postfix->length*sizeof(NFA_STATE));
    TRANSITION* transitions = arena_alloc(4*postfix->length*sizeof(TRANSITION));
    NFA_FRAGMENT* exception_fragments = arena_alloc(4*postfix->length*sizeof(NFA_FRAGMENT));
    uint16_t current_state_idx = 0;
    uint16_t current_transition_idx = 0;

    ASCII_CHAR range_start; //todo change to code point in the future
    ASCII_CHAR range_end;   //todo change to code point in the futureASCII_CHAR range_start; //todo change to code point in the future

    //todo need to check utf8 length again or else I might process utf bytes as ops by mistake.
    for (size_t i = 0; i < postfix->length; ++i) {
        ASCII_CHAR _current = ((ASCII_CHAR*)postfix->items)[i];
        const uint8_t utf8_len = utf8_len_table[_current];
        ASCII_CHAR lookahead_1 = (i + utf8_len < postfix->length) ? ((ASCII_CHAR*)postfix->items)[i+utf8_len] : 0x00;
        ASCII_CHAR lookahead_2 = (i + 2*utf8_len < postfix->length) ? ((ASCII_CHAR*)postfix->items)[i+2*utf8_len] : 0x00;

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
                    NFA_STATE start;
                    start.n_transitions = 1;
                    start.transitions_start = (int32_t)current_transition_idx;
                    start.accepting = false;
                    f.start = current_state_idx;
                    states[current_state_idx++] = start;

                    NFA_STATE accept;
                    accept.n_transitions = 0;
                    accept.transitions_start = -1;
                    accept.accepting = false;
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

                    NFA_STATE start;
                    start.n_transitions = 2;
                    start.transitions_start = (int32_t)current_transition_idx;
                    start.accepting = false;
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

                    NFA_STATE accept;
                    accept.n_transitions = 0;
                    accept.transitions_start = -1;
                    accept.accepting = false;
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

                    for (uint16_t t = 0; t < old_n; t++) {
                        transitions[current_transition_idx++] = old_transitions[t];
                    }

                    TRANSITION loop;
                    loop.next = _frag.start;
                    loop.type = EPSILON;
                    transitions[current_transition_idx++] = loop;

                    NFA_STATE accept;
                    accept.n_transitions = 0;
                    accept.transitions_start = -1;
                    accept.accepting = false;
                    f.accept = current_state_idx;
                    states[current_state_idx++] = accept;

                    TRANSITION e3;
                    e3.next = f.accept;
                    e3.type = EPSILON;
                    transitions[current_transition_idx++] = e3;

                    states[_frag.accept].n_transitions +=2;

                    NFA_STATE start;
                    start.n_transitions = 2;
                    start.transitions_start = (int32_t)current_transition_idx;
                    start.accepting = false;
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

                    for (uint16_t t = 0; t < old_n; t++) {
                        transitions[current_transition_idx++] = old_transitions[t];
                    }

                    TRANSITION loop;
                    loop.next = _frag.start;
                    loop.type = EPSILON;
                    transitions[current_transition_idx++] = loop;

                    NFA_STATE accept;
                    accept.n_transitions = 0;
                    accept.transitions_start = -1;
                    accept.accepting = false;
                    f.accept = current_state_idx;
                    states[current_state_idx++] = accept;

                    TRANSITION e3;
                    e3.next = f.accept;
                    e3.type = EPSILON;
                    transitions[current_transition_idx++] = e3;

                    states[_frag.accept].n_transitions +=2;

                    NFA_STATE start;
                    start.n_transitions = 1;
                    start.transitions_start = (int32_t)current_transition_idx;
                    start.accepting = false;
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

                    NFA_STATE start;
                    start.n_transitions = 2;
                    start.transitions_start = (int32_t)current_transition_idx;
                    start.accepting = false;
                    f.start = current_state_idx;
                    states[current_state_idx++] = start;

                    TRANSITION e1;
                    e1.next = _frag.start;
                    e1.type = EPSILON;
                    transitions[current_transition_idx++] = e1;

                    NFA_STATE accept;
                    accept.n_transitions = 0;
                    accept.transitions_start = -1;
                    accept.accepting = false;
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

                    NFA_STATE start;
                    start.n_transitions = 1;
                    start.transitions_start = (int32_t)current_transition_idx;
                    start.accepting = false;
                    f.start = current_state_idx;
                    states[current_state_idx++] = start;

                    NFA_STATE accept;
                    accept.n_transitions = 0;
                    accept.transitions_start = -1;
                    accept.accepting = false;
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
                    NFA_STATE start;
                    start.n_transitions = 1;
                    start.transitions_start = (int32_t)current_transition_idx;
                    start.accepting = false;
                    f.start = current_state_idx;
                    states[current_state_idx++] = start;

                    TRANSITION t;
                    t.next = current_state_idx;
                    t.type = ANY;
                    t.min = 0;
                    t.max = 0xff;
                    transitions[current_transition_idx++] = t;

                    NFA_STATE accept;
                    accept.transitions_start = -1;
                    accept.n_transitions = 0;
                    accept.accepting = false;
                    f.accept = current_state_idx;
                    states[current_state_idx++] = accept;

                    frag_stack[current_frag_idx++] = f;
                    break;
                }
                default:
                    NFA_STATE start;
                    start.n_transitions = 1;
                    start.transitions_start = (int32_t)current_transition_idx;
                    start.accepting = false;
                    f.start = current_state_idx;
                    states[current_state_idx++] = start;

                    NFA_STATE accept;
                    accept.n_transitions = 0;
                    accept.transitions_start = -1;
                    accept.accepting = false;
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
                NFA_STATE s;
                s.n_transitions = 1;
                s.transitions_start = (int32_t)current_transition_idx;
                s.accepting = false;
                states[current_state_idx++] = s;

                TRANSITION t;
                t.type = CHAR;
                t.min = ((ASCII_CHAR*)postfix->items)[i+j];
                t.max = ((ASCII_CHAR*)postfix->items)[i+j];
                t.next = current_state_idx;
                transitions[current_transition_idx++] = t;
            }

            NFA_STATE accept;
            accept.n_transitions = 0;
            accept.transitions_start = -1;
            accept.accepting = false;
            f.accept = current_state_idx;
            states[current_state_idx++] = accept;

            frag_stack[current_frag_idx++] = f;

            i += utf8_len - 1;
        }
    }


    NFA_FRAGMENT final_frag = frag_stack[--current_frag_idx];

    NFA final_nfa;
    final_nfa.start_state = final_frag.start;
    states[final_frag.accept].accepting = true;
    final_nfa.n_states = current_state_idx;
    final_nfa.states = states;
    final_nfa.n_transitions = current_transition_idx;
    final_nfa.transitions = transitions;
    final_nfa.exception_fragments = exception_fragments;
    final_nfa.exception_frag_size = output_nfa->exception_frag_size;

    *output_nfa = final_nfa;
    return 0;
}; // MYT

bool nfa_match(const NFA* nfa, const TRANSITION* transition, const ASCII_CHAR* byte) { // NOLINT(*-no-recursion)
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
            negated.start_state = nfa->exception_fragments[exception_frag_idx].start;
            negated.states[nfa->exception_fragments[exception_frag_idx].accept].accepting = true;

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
  Combine multiple NFAs through unions into one NFA with multiple accepting states corresponding to the indices of
  the NFAs in the nfas array parameter. Each input NFA of this array should be an output of the postfix_to_nfa function.
  Do not try to combine NFAs that are the product of this function - tokenization results will not be what is expected.
  combined_nfa and accept_nfa_correspondance should be zero/null-initialized by the caller.
  accept_nfa_correspondance should have elements of size uint16_t (are you really going to combine more than 65k nfas????).
  The elements of accept_nfa_correspondance are array[nfa_idx in nfas] = accepting state in combined nfa.
 */
int combine_nfas_for_tokenization(NFA* nfas, const size_t n_nfas, NFA* combined_nfa, dynamic_array* accept_nfa_correspondance) {

    uint16_t n_total_states = 1; // Add one state only - a new start state
    uint16_t n_total_transitions = n_nfas; // n_nfas new epsilon transitions.
    uint16_t n_total_exception_fragments = 0;
    for (size_t i = 0; i < n_nfas; ++i) {
        n_total_states += nfas[i].n_states;
        n_total_transitions += nfas[i].n_transitions;
        n_total_exception_fragments += nfas[i].exception_frag_size;
    }

    NFA_STATE* new_states = malloc(n_total_states*sizeof(NFA_STATE));
    if (!new_states) {
        free_array(accept_nfa_correspondance);
        free(combined_nfa);
        return -1;
    }
    TRANSITION* new_transitions = malloc(n_total_transitions*sizeof(TRANSITION));
    if (!new_transitions) {
        free_array(accept_nfa_correspondance);
        free(combined_nfa);
        free(new_states);
        return -1;
    }
    NFA_FRAGMENT* new_exception_fragments = malloc(n_total_exception_fragments*sizeof(NFA_FRAGMENT));
    if (!new_exception_fragments) {
        free_array(accept_nfa_correspondance);
        free(combined_nfa);
        free(new_states);
        free(new_transitions);
        return -1;
    }

    // TODO need to keep track of exception fragments as well later on... probably after I fill up the new states.



    // set new start state at index 0 of the states array, with its transitions also starting at 0.
    new_states[0] = (NFA_STATE){
        .n_transitions = n_nfas,
        .transitions_start = 0,
    };


    uint16_t transitions_offset = n_nfas;
    uint16_t states_offset = 1;
    uint16_t exception_fragment_offset = 0;

    for (size_t i = 0; i < n_nfas; ++i) {
        const uint16_t current_nfa_start_idx = nfas[i].start_state + states_offset;
        for (size_t s = 0; s < nfas[i].n_states; ++s) {
            new_states[states_offset + s] = (NFA_STATE){
                .transitions_start = nfas[i].states[s].transitions_start + transitions_offset,
                .n_transitions = nfas[i].states[s].n_transitions,
                .accepting = nfas[i].states[s].accepting
            };
            if (nfas[i].states[s].accepting) {
                ((uint16_t*)accept_nfa_correspondance->items)[i] = states_offset + s; // Every nfa has one accepting state.
            }
        }
        for (size_t t = 0; t < nfas[i].n_transitions; ++t) {
            if (nfas[i].transitions[t].type == ANY_EXCEPT) {
                const uint16_t old_frag_idx = (nfas[i].transitions[t].max << 8) | nfas[i].transitions[t].min;
                const uint16_t new_frag_idx = old_frag_idx + exception_fragment_offset;
                nfas[i].transitions[t].min = new_frag_idx & 0x00ff;
                nfas[i].transitions[t].max = new_frag_idx >> 8;
            }
            new_transitions[transitions_offset + t] = (TRANSITION){
                .type = nfas[i].transitions[t].type,
                .min = nfas[i].transitions[t].min,
                .max = nfas[i].transitions[t].max,
                .next = nfas[i].transitions[t].next + states_offset
            };
        }
        for (size_t f = 0; f < nfas[i].exception_frag_size; ++f) {
            new_exception_fragments[f + exception_fragment_offset] = (NFA_FRAGMENT){
                .start = nfas[i].exception_fragments[f].start + states_offset,
                .accept = nfas[i].exception_fragments[f].accept + states_offset
            };
        }

        new_transitions[i] = (TRANSITION){
            .type = EPSILON,
            .min = -1,
            .max = -1,
            .next = current_nfa_start_idx
        };

        states_offset += nfas[i].n_states;
        transitions_offset += nfas[i].n_transitions;
        exception_fragment_offset += nfas[i].exception_frag_size;
    }

    combined_nfa->start_state = 0;
    combined_nfa->states = new_states;
    combined_nfa->n_states = n_total_states;
    combined_nfa->transitions = new_transitions;
    combined_nfa->n_transitions = n_total_transitions;
    combined_nfa->exception_fragments = new_exception_fragments;
    combined_nfa->exception_frag_size = n_total_exception_fragments;

    // Free old nfas
    for (size_t i = 0; i < n_nfas; ++i) {
        free(nfas[i].states);
        nfas[i].states = nullptr;
        free(nfas[i].transitions);
        nfas[i].transitions = nullptr;
        free(nfas[i].exception_fragments);
        nfas[i].exception_fragments = nullptr;
        nfas[i].n_states = 0;
        nfas[i].n_transitions = 0;
        nfas[i].exception_frag_size = 0;
        nfas[i].start_state = 0;
        // Caller responsible for freeing the nfa ptr itself if dynamically allocated.
    }

    accept_nfa_correspondance->length = n_nfas;
    return 0;
}

// DO NOT USE IF NFA IS ONLY IN MEM ARENA AND HAS NOT BEEN DEEP-COPIED!
void free_NFA(NFA* nfa) {
    free(nfa->states);
    free(nfa->transitions);
    free(nfa->exception_fragments);
    nfa->n_states = 0;
    nfa->n_transitions = 0;
    nfa->exception_frag_size = 0;
    nfa->start_state = 0;
    free(nfa); // TODO should I leave this one up to the caller?
}

int NFA_deepcopy_into(NFA* src, NFA* dst) {
    NFA_STATE* nfa_states = malloc(src->n_states * sizeof(NFA_STATE));
    if (!nfa_states) return -1;
    TRANSITION* nfa_transitions = malloc(src->n_transitions * sizeof(TRANSITION));
    if (!nfa_transitions) {
        free(nfa_states);
        return -1;
    }
    NFA_FRAGMENT* nfa_fragments = malloc(src->exception_frag_size * sizeof(NFA_FRAGMENT));
    if (!nfa_fragments) {
        free(nfa_states);
        free(nfa_transitions);
        return -1;
    }

    memcpy(nfa_states, src->states, sizeof(NFA_STATE) * src->n_states);
    memcpy(nfa_transitions, src->transitions, sizeof(TRANSITION) * src->n_transitions);
    memcpy(nfa_fragments, src->exception_fragments, sizeof(NFA_FRAGMENT) * src->exception_frag_size);

    *dst = *src;
    dst->states = nfa_states;
    dst->transitions = nfa_transitions;
    dst->exception_fragments = nfa_fragments;

    return 0;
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
int epsilon_closure(const uint16_t MAX_STATES, const NFA_STATE* states, const TRANSITION* transitions, uint16_t* state_set, uint16_t* n_set_states) {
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
    dfa->states = nullptr;
    return dfa;
}

void free_DFA(DFA* dfa) {
    for (size_t n = 0; n < dfa->n_states; ++n) {
        free(dfa->states[n].transitions);
        dfa->states[n].transitions = nullptr;
        free_array(dfa->states[n].token_correspondance);
        dfa->states[n].token_correspondance = nullptr;
    }
    free(dfa->states);
    dfa->states = nullptr;
    dfa->n_patterns = 0;
    dfa->n_states = 0;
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
 int combined_nfa_to_dfa(const NFA* combined_nfa, const size_t n_nfas, dynamic_array* accept_nfa_correspondance, DFA* output_dfa) {
    // TODO: replace size asserts with checks and error returns so that they work in release. Maybe add a max size in the dynamic array struct
    int ret = 0;
    size_t max_map_size = MAX_DFA_SIZE_BYTES;
    size_t dfa_states_size = combined_nfa->n_states;
    size_t map_size_bytes = 0;

    // Helper array to easily free all created arrays within this function.
    dynamic_array* arrays_buffer = init_dynamic_array(5, sizeof(dynamic_array*));
    if (!arrays_buffer) return -1;

    dynamic_array* dfa_states_array = init_dynamic_array(dfa_states_size, sizeof(DFA_STATE));

    if (!dfa_states_array) {
        free_array(arrays_buffer);
        return -1;
    }
    array_push(&dfa_states_array, arrays_buffer);

    assert(
        dfa_states_array->capacity*dfa_states_array->element_size
        + 256*sizeof(int32_t)*dfa_states_array->capacity // each state has a transition array of 256 elements corresponding to specific bytes
        < MAX_DFA_SIZE_BYTES
        );

    dynamic_array* dfa_states_map_array = init_dynamic_array(dfa_states_size, sizeof(dynamic_array*));
    if (!dfa_states_map_array) {
        free_many_arrays(arrays_buffer);
        free_array(arrays_buffer);
        return -1;
    }
    array_push(&dfa_states_map_array, arrays_buffer);
    assert(dfa_states_map_array->capacity*dfa_states_map_array->element_size < max_map_size);

    dynamic_array* states_scratch = init_dynamic_array(combined_nfa->n_states, sizeof(uint16_t));
    if (!states_scratch) {
        free_many_arrays(arrays_buffer);
        free_array(arrays_buffer);
        return -1;
    }
    array_push(&states_scratch, arrays_buffer);

    size_t dfa_bytes = sizeof(DFA); // initial DFA size, with empty states, transitions and accepting_states arrays.

    dynamic_array* state_stack = init_dynamic_array(combined_nfa->n_states, sizeof(uint16_t));
    if (!state_stack) {
        free_many_arrays(arrays_buffer);
        free_array(arrays_buffer);
        return -1;
    }
    array_push(&state_stack, arrays_buffer);

    // set the dfa start state
    array_push(&combined_nfa->start_state, states_scratch);

    if (epsilon_closure(combined_nfa->n_states, combined_nfa->states, combined_nfa->transitions, states_scratch->items, (uint16_t*)&states_scratch->length) != 0) {
        free_many_arrays(arrays_buffer);
        free_array(arrays_buffer);
        return -1;
    }

    qsort(states_scratch->items, states_scratch->length, states_scratch->element_size, (void*)cmp);
    map_size_bytes += states_scratch->element_size*states_scratch->length + sizeof(dynamic_array);
    assert(map_size_bytes <= max_map_size);

    dynamic_array* initial_map_array = init_dynamic_array(states_scratch->length, states_scratch->element_size);
    if (!initial_map_array) {
        free_many_arrays(arrays_buffer);
        free_array(arrays_buffer);
        return -1;
    }
    memcpy(initial_map_array->items, states_scratch->items, states_scratch->length*states_scratch->element_size);
    initial_map_array->length = states_scratch->length;
    array_push(&initial_map_array, dfa_states_map_array);

    int32_t* initial_state_transitions = malloc(sizeof(int32_t)*256);
    if (!initial_state_transitions) {
        free_many_arrays(arrays_buffer);
        free_array(arrays_buffer);
        return -1;
    }
    memset(initial_state_transitions, -1, sizeof(int32_t)*256); // set all state transitions to -1 initially
    DFA_STATE initial_dfa_state = {initial_state_transitions, nullptr};

    // TODO add free for the token correspondance dynamic array on later fail paths. Done but double-check
    for (size_t i = 0; i < states_scratch->length; ++i) {
        if (combined_nfa->states[((uint16_t*)states_scratch->items)[i]].accepting) {
            if (initial_dfa_state.token_correspondance == nullptr) {
                const size_t bitset_words = (n_nfas + 63) >> 6;
                initial_dfa_state.token_correspondance = init_dynamic_array(bitset_words, sizeof(uint64_t));
                if (!initial_dfa_state.token_correspondance) {
                    free_many_arrays(arrays_buffer);
                    free_array(arrays_buffer);
                    return -1;
                }
                memset(initial_dfa_state.token_correspondance->items, 0, bitset_words*sizeof(uint64_t));
                initial_dfa_state.token_correspondance->length = bitset_words;
            }
            for (size_t nfa_idx = 0; nfa_idx < n_nfas; ++nfa_idx) {
                if (((uint16_t*)accept_nfa_correspondance->items)[nfa_idx] == ((uint16_t*)states_scratch->items)[i]) {
                    size_t word_idx = nfa_idx >> 6;
                    uint8_t bit_pos = nfa_idx & 63;
                    ((uint64_t*)initial_dfa_state.token_correspondance->items)[word_idx] |= 1ULL << bit_pos;
                }
            }
        }
    }
    array_push(&initial_dfa_state, dfa_states_array);
    size_t initial_correspondance_array_size = initial_dfa_state.token_correspondance == nullptr? 0 : initial_dfa_state.token_correspondance->length*initial_dfa_state.token_correspondance->element_size;
    dfa_bytes += sizeof(DFA_STATE) + 256*sizeof(int32_t) + sizeof(dynamic_array) + initial_correspondance_array_size;
    assert(dfa_bytes <= MAX_DFA_SIZE_BYTES);

    uint16_t initial_dfa_idx = 0;
    array_push(&initial_dfa_idx, state_stack); // Push the newly created dfa state on the state stack

    dynamic_array* transitions_tuple_scratch = init_dynamic_array(2*combined_nfa->n_transitions, sizeof(transition_tuple));
    if (!transitions_tuple_scratch) {
        ret = -1;
        goto FREE_DFA_TRANSITIONS;
    }
    array_push(&transitions_tuple_scratch, arrays_buffer);

    dynamic_array* active_destinations = init_dynamic_array(combined_nfa->n_states, sizeof(uint16_t));
    if (!active_destinations) {
        ret = -1;
        goto FREE_DFA_TRANSITIONS;
    }
    array_push(&active_destinations, arrays_buffer);

    while (state_stack->length > 0) {
        uint16_t current_dfa_state = *(uint16_t*)array_pop(state_stack);
        dynamic_array* current_states = ((dynamic_array**)dfa_states_map_array->items)[current_dfa_state];

        // For each state in the current states of the state map
        transitions_tuple_scratch->length = 0;
        active_destinations->length = 0;

        for (size_t i = 0; i < current_states->length; ++i) {
            // For each transition in an nfa state
            uint16_t current_states_item = ((uint16_t*)current_states->items)[i];
            for (uint16_t j = 0; j < combined_nfa->states[current_states_item].n_transitions; ++j) {
                uint16_t transitions_start = combined_nfa->states[current_states_item].transitions_start;
                uint16_t next_state = combined_nfa->transitions[transitions_start + j].next;
                TRANSITION* current_transition = &combined_nfa->transitions[transitions_start + j];
                // Create transition tuples for the sweep line algorithm
                switch (current_transition->type) {
                    case ANY_EXCEPT:
                        // Collect the inverted transitions from the sub-nfa
                        uint16_t exception_frag_idx = current_transition->min | current_transition->max << 8;
                        NFA_FRAGMENT* exception_fragment = &combined_nfa->exception_fragments[exception_frag_idx];
                        uint16_t* _epsilon_states = malloc(sizeof(uint16_t)*combined_nfa->n_states);
                        _epsilon_states[0] = exception_fragment->start;
                        uint16_t _epsilon_states_size = 1;
                        if (epsilon_closure(combined_nfa->n_states, combined_nfa->states, combined_nfa->transitions, _epsilon_states, &_epsilon_states_size) != 0) {
                            ret = -1;
                            goto FREE_DFA_TRANSITIONS;
                        }

                        uint64_t ranges[4] = {0}; // range value bitset
                        for (uint16_t state_idx = 0; state_idx < _epsilon_states_size; ++state_idx) {

                            for (uint16_t transition_idx = combined_nfa->states[_epsilon_states[state_idx]].transitions_start;
                                transition_idx < combined_nfa->states[_epsilon_states[state_idx]].transitions_start + combined_nfa->states[_epsilon_states[state_idx]].n_transitions;
                                ++transition_idx) {
                                current_transition = &combined_nfa->transitions[transition_idx];

                                if (current_transition->type == EPSILON) continue;

                                // Accumulate ranges in a bitset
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
                                        transition_tuple start_tuple = {
                                            .min = current_min,
                                            .event = START,
                                            .next = next_state
                                        };
                                        array_push(&start_tuple, transitions_tuple_scratch);
                                        transition_tuple end_tuple = {
                                            .min = val,
                                            .event = END,
                                            .next = next_state
                                        };
                                        array_push(&end_tuple, transitions_tuple_scratch);
                                        current_min = -1;
                                    }
                                } else if (current_min == -1) {
                                    current_min = val;
                                }
                            }
                        }
                        // emit final range from min to 256 if current_min != -1
                        if (current_min != -1) {
                            transition_tuple start_tuple = {
                                .min = current_min,
                                .event = START,
                                .next = next_state
                            };
                            array_push(&start_tuple, transitions_tuple_scratch);
                            transition_tuple end_tuple = {
                                .min = 256,
                                .event = END,
                                .next = next_state
                            };
                            array_push(&end_tuple, transitions_tuple_scratch);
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
                        transition_tuple start_tuple = {
                            .min = current_transition->min,
                            .event = START,
                            .next = next_state
                        };
                        array_push(&start_tuple, transitions_tuple_scratch);
                        transition_tuple end_tuple = {
                            .min = current_transition->max+1,
                            .event = END,
                            .next = next_state
                        };
                        array_push(&end_tuple, transitions_tuple_scratch);
                        break;
                }
            }
        }
        qsort(transitions_tuple_scratch->items, transitions_tuple_scratch->length, sizeof(transition_tuple), (void*)cmp_transition_tuples);

        // Sweep line algorithm
        uint16_t last_val = 0;
        for (size_t i = 0; i < transitions_tuple_scratch->length; ++i) {
            uint16_t current_val = ((transition_tuple*)transitions_tuple_scratch->items)[i].min;
            // Create DFA transition when encountering a boundary, add new state and states to states map if not already present.
            if (i > 0 && last_val < current_val && active_destinations->length > 0) {
                // Create a new entry in the nfa_dfa states map if one does not exist for the current nfa states
                memcpy(states_scratch->items, active_destinations->items, active_destinations->length*sizeof(uint16_t));
                states_scratch->length = active_destinations->length;
                epsilon_closure(combined_nfa->n_states, combined_nfa->states, combined_nfa->transitions, states_scratch->items, (uint16_t*)&states_scratch->length);
                qsort(states_scratch->items, states_scratch->length, sizeof(uint16_t), (void*)cmp);

                int32_t found_idx = -1;
                for (size_t arr_idx = 0; arr_idx < dfa_states_map_array->length; ++arr_idx) {
                    dynamic_array* _current_array = ((dynamic_array**)dfa_states_map_array->items)[arr_idx];
                    if (_current_array->length == states_scratch->length && memcmp(_current_array->items, states_scratch->items, states_scratch->length*sizeof(uint16_t)) == 0) {
                        found_idx = (int32_t)arr_idx;
                        break;
                    }
                }
                // if dfa state does not exist, create a new one
                if (found_idx == -1) {
                    found_idx = (int32_t)dfa_states_map_array->length;
                    dynamic_array* _next_states = init_dynamic_array(states_scratch->length, sizeof(uint16_t));
                    if (!_next_states) {
                        ret = -1;
                        goto FREE_DFA_TRANSITIONS;
                    }
                    memcpy(_next_states->items, states_scratch->items, states_scratch->length*states_scratch->element_size);
                    _next_states->length = states_scratch->length;
                    array_push(&_next_states, dfa_states_map_array);
                    array_push(&found_idx, state_stack); // Add new dfa state to state stack
                    map_size_bytes += (states_scratch->length*states_scratch->element_size) + sizeof(dynamic_array);
                    assert(map_size_bytes <= max_map_size); //TODO replace with actual check
                    int32_t* current_state_transitions = malloc(sizeof(int32_t)*256);
                    if (!current_state_transitions) {
                        ret = -1;
                        goto FREE_DFA_TRANSITIONS;
                    }
                    memset(current_state_transitions, -1, sizeof(int32_t)*256);
                    DFA_STATE new_state = {current_state_transitions, nullptr};
                    for (size_t a = 0; a < states_scratch->length; ++a) {
                        if (combined_nfa->states[((uint16_t*)states_scratch->items)[a]].accepting) {
                            if (new_state.token_correspondance == nullptr) {
                                const size_t bitset_words = (n_nfas + 63) >> 6;
                                new_state.token_correspondance = init_dynamic_array(bitset_words, sizeof(uint64_t));
                                if (!new_state.token_correspondance) {
                                    free_many_arrays(arrays_buffer);
                                    free_array(arrays_buffer);
                                    return -1;
                                }
                                memset(new_state.token_correspondance->items, 0, bitset_words*sizeof(uint64_t));
                                new_state.token_correspondance->length = bitset_words;
                            }
                            for (size_t nfa_idx = 0; nfa_idx < n_nfas; ++nfa_idx) {
                                if (((uint16_t*)accept_nfa_correspondance->items)[nfa_idx] == ((uint16_t*)states_scratch->items)[a]) {
                                    size_t word_idx = nfa_idx >> 6;
                                    uint8_t bit_pos = nfa_idx & 63;
                                    ((uint64_t*)new_state.token_correspondance->items)[word_idx] |= 1ULL << bit_pos;
                                }
                            }
                            // Don't break after the first find in order to be able to identify inputs that match multiple patterns (accepting states that correspond to more than one pattern).
                        }
                    }
                    size_t token_correspondance_array_size = new_state.token_correspondance == nullptr? 0 : new_state.token_correspondance->length*new_state.token_correspondance->element_size;
                    dfa_bytes += sizeof(DFA_STATE) + sizeof(int32_t)*256 + sizeof(dynamic_array) + token_correspondance_array_size;
                    array_push(&new_state, dfa_states_array);
                    assert(dfa_bytes <= MAX_DFA_SIZE_BYTES); // TODO replace with actual runtime check
                }

                // Create an entry in the current state's transition array with the index of found_idx state. (The "to" state).
                for (uint16_t ch = last_val; ch < current_val; ++ch) {
                    ((DFA_STATE*)dfa_states_array->items)[current_dfa_state].transitions[ch] = (int32_t)found_idx;
                }
            }
            if (((transition_tuple*)transitions_tuple_scratch->items)[i].event == START) {
                array_push(&((transition_tuple*)transitions_tuple_scratch->items)[i].next, active_destinations);
            } else {
                // END event - Remove from active_destinations
                for (size_t pos = 0; pos < active_destinations->length; ++pos) {
                    if (((uint16_t*)active_destinations->items)[pos] == ((transition_tuple*)transitions_tuple_scratch->items)[i].next) {
                        memmove(&((uint16_t*)active_destinations->items)[pos], &((uint16_t*)active_destinations->items)[pos+1], (active_destinations->length - pos - 1) * sizeof(uint16_t));
                        --active_destinations->length;
                        break;
                    }
                }
            }

            last_val = current_val;
        }
    }


    DFA_STATE* tmp_states = malloc(dfa_states_array->length*dfa_states_array->element_size);
    if (!tmp_states) {
        ret = -1;
        goto FREE_DFA_BUFFERS;
    }
    memcpy(tmp_states, dfa_states_array->items, dfa_states_array->length*dfa_states_array->element_size);

    output_dfa->n_patterns = n_nfas;
    output_dfa->states = tmp_states;
    output_dfa->n_states = dfa_states_array->length;

    FREE_DFA_BUFFERS:
    free_many_arrays(dfa_states_map_array);
    free_many_arrays(arrays_buffer);
    free_array(arrays_buffer);
    return ret;

    FREE_DFA_TRANSITIONS:
    // TODO rename. Fail path
    for (size_t i = 0; i < dfa_states_array->length; ++i) {
        free(((DFA_STATE*)dfa_states_array->items)[i].transitions);
        free_array(((DFA_STATE*)dfa_states_array->items)[i].token_correspondance);
    }
    goto FREE_DFA_BUFFERS;
}

int single_nfa_to_dfa(const NFA* nfa, DFA* output_dfa) {
    uint16_t correspondance_items[1] = {0};
    dynamic_array accept_nfa_correspondance = {
        .capacity = 1,
        .length = 1,
        .items = correspondance_items,
        .element_size = sizeof(uint64_t)
    };
    for (size_t i = 0; i < nfa->n_states; ++i) {
        if (nfa->states[i].accepting) {
            correspondance_items[0] = i;
        }
    }
    return combined_nfa_to_dfa(nfa, 1, &accept_nfa_correspondance, output_dfa);
}

// in place dfa minimization using partition refinement
int dfa_minimize(DFA* dfa) {
    int ret = 0;
    // Initialize partitions buffer queue
    queue* current_partitions = init_queue(dfa->n_states, sizeof(dynamic_array*));
    if (!current_partitions) return -1;
    queue* next_partitions = init_queue(dfa->n_states, sizeof(dynamic_array*));
    if (!next_partitions) {
        free_queue(current_partitions);
        return -1;
    }

    uint16_t n_accepting = 0;
    uint16_t n_non_accepting = 0;

    // Get the number of accepting and non-accepting states
    for (uint16_t i = 0; i < dfa->n_states; ++i) {
        if (dfa->states[i].token_correspondance != nullptr) {
            n_accepting++;
        } else {
            n_non_accepting++;
        }
    }

    // Initialize memory for the initial non-accepting group, if any
    dynamic_array* non_accepting_group = nullptr;
    if (n_non_accepting > 0) {
        non_accepting_group = init_dynamic_array(n_non_accepting, sizeof(uint16_t));
        if (!non_accepting_group) {
            free_queue(current_partitions);
            free_queue(next_partitions);
            return -1;
        }
    }

    // Initialize memory for accepting group. There should always be at least one accepting state.
    dynamic_array* accepting_group = init_dynamic_array(n_accepting, sizeof(uint16_t));
    if (!accepting_group) {
        free_queue(current_partitions);
        free_queue(next_partitions);
        free_array(non_accepting_group); // Ok to free nullptr if n_non_accepting is 0
        return -1;
    }

    // Initialize the initial partitions to the accepting and non-accepting states.
    for (uint16_t i = 0; i < dfa->n_states; ++i) {
        if (dfa->states[i].token_correspondance != nullptr) {
            array_push(&i, accepting_group);
        } else {
            // No need for checks
            // If there are no non-accepting states then this condition will never be entered
            array_push(&i, non_accepting_group);
        }
    }

    // Enqueue initial partitions
    if (n_non_accepting > 0) {
        if (enqueue(&non_accepting_group, current_partitions) != 0) {
            free_queue(current_partitions);
            free_queue(next_partitions);
            free_array(non_accepting_group);
            free_array(accepting_group);
            return -1;
        }
    }
    if (enqueue(&accepting_group, current_partitions) != 0) {
        free_queue(current_partitions);
        free_queue(next_partitions);
        free_array(non_accepting_group);
        free_array(accepting_group);
        return -1;
    }
    // Make a correspondance array to more easily find the correspondance between old dfa states and the partition groups
    uint16_t* partition_correspondance = malloc(dfa->n_states*sizeof(uint16_t));
    if (!partition_correspondance) {
        free_queue(current_partitions);
        free_queue(next_partitions);
        free_array(non_accepting_group);
        free_array(accepting_group);
        return -1;
    }

    // Initialize partition correspondance map to the correct groups
    for (size_t i = 0; i < current_partitions->length; ++i) {
        const dynamic_array* current_partition = ((dynamic_array**)current_partitions->items)[i];
        for (size_t j = 0; j<current_partition->length; ++j) {
            const uint16_t current_state = ((uint16_t*)current_partition->items)[j];
            partition_correspondance[current_state] = i;
        }
    }

    bool partition_fail = false;


    // Partition refinement
    while (true) {
        const size_t last_partitions_buffer_length = current_partitions->length;
        // go through every partition...
        for (size_t i = 0; i < last_partitions_buffer_length; ++i) {
            dynamic_array* working_partition = *(dynamic_array**)dequeue(current_partitions); // TODO check successful dequeue
            // create an initial partition to build on top of, add the first element of the working partition, and add to the next partitions
            dynamic_array* first_group = init_dynamic_array(working_partition->length, sizeof(uint16_t));
            if (!first_group) {
                ret = -1;
                partition_fail = true;
                goto PARTITION_END;
            }
            // Check if the other states in the working partition are distinguishable from the first in the partition.
            array_push(&((uint16_t*)working_partition->items)[0], first_group); // TODO make sure pushes and enqueues are successful
            enqueue(&first_group, next_partitions);
            for (size_t s = 1; s < working_partition->length; ++s) {
                bool matched = false;
                // Transition match the states to the first states in each group and check for a match.
                for (size_t group = next_partitions->start_idx; group != next_partitions->end_idx; group = (group+1)%next_partitions->capacity) {
                    dynamic_array* current_group = ((dynamic_array**)next_partitions->items)[group];
                    // Compare transitions and which groups they lead to
                    for (uint16_t ch = 0; ch < 256; ++ch) {
                        const int32_t group_correspondance_dfa_state = dfa->states[((uint16_t*)current_group->items)[0]].transitions[ch];
                        int32_t group_correspondance_partition = -1;
                        if (group_correspondance_dfa_state != -1) {
                            group_correspondance_partition = (int32_t)partition_correspondance[(uint16_t)group_correspondance_dfa_state];
                        }
                        const int32_t state_correspondance_dfa_state = dfa->states[((uint16_t*)working_partition->items)[s]].transitions[ch];
                        int32_t state_correspondance_partition = -1;
                        if (state_correspondance_dfa_state != -1) {
                            state_correspondance_partition = (int32_t)partition_correspondance[(uint16_t)state_correspondance_dfa_state];
                        }
                        if (group_correspondance_partition == state_correspondance_partition && ch == 255) { // if ch == 255 then we are checking the last transition.
                            matched = true;
                            break;
                        }
                        if (group_correspondance_partition != state_correspondance_partition) {
                            break;
                        }
                    }
                    // If matched, check if token correspondance arrays are identical. If not unmatch, else push state to current group.
                    if (matched) {
                        DFA_STATE* state1 = &dfa->states[((uint16_t*)current_group->items)[0]];
                        DFA_STATE* state2 = &dfa->states[((uint16_t*)working_partition->items)[s]];

                        if ((state1->token_correspondance == nullptr) != (state2->token_correspondance == nullptr)) {
                            matched = false;
                        } else if ((state1->token_correspondance != nullptr) && (state1->token_correspondance->length != state2->token_correspondance->length)) {
                            matched = false;
                        } else if (state1->token_correspondance != nullptr) {
                            // Compare bitsets
                            if (memcmp(state1->token_correspondance->items, state2->token_correspondance->items, state1->token_correspondance->length * sizeof(uint64_t)) != 0) {
                                matched = false;
                            }
                        }

                        if (matched) {
                            // Add the checked state to the appropriate group
                            array_push(&((uint16_t *) working_partition->items)[s], current_group);
                            break;
                        }
                    }
                }

                // if unmatched after going through all groups, create a new group and add it to next_partitions
                if (!matched) {
                    dynamic_array* new_group = init_dynamic_array(working_partition->length, sizeof(uint16_t));
                    if (!new_group) {
                        ret = -1;
                        partition_fail = true;
                        goto PARTITION_END;
                    }
                    array_push(&((uint16_t*)working_partition->items)[s], new_group);
                    enqueue(&new_group, next_partitions); // TODO check enqueue success.
                } // continue to next state in the working partition
            }
            free_array(working_partition);
        }

        // swap current partitions and next partitions, reset next_partitions length
        queue* tmp = current_partitions;
        current_partitions = next_partitions;
        next_partitions = tmp;

        // Rebuild correspondance map according to states in the new partitions
        // TODO: put this after break condition check?
        for (size_t partition_idx = current_partitions->start_idx;
            partition_idx != current_partitions->end_idx;
            partition_idx = (partition_idx+1)%current_partitions->capacity) {

            const dynamic_array* current_partition = ((dynamic_array**)current_partitions->items)[partition_idx];
            for (size_t partition_state_idx = 0; partition_state_idx < current_partition->length; partition_state_idx++) {
                const uint16_t partition_dfa_state = ((uint16_t*)current_partition->items)[partition_state_idx];
                partition_correspondance[partition_dfa_state] = partition_idx;
            }
        }

        // Check break condition (last n_partitions = current n_partitions)
        if (last_partitions_buffer_length == current_partitions->length) break;
    }
    PARTITION_END:
    // TODO fail free section. Put a flag and send to end... DONE (double check mallocs and frees though)
    while (next_partitions->length > 0 && next_partitions->items!=current_partitions->items) {
        dynamic_array* old_partition = *(dynamic_array**)dequeue(next_partitions);
        free_array(old_partition);
    }

    if (partition_fail) {
        free_queue(next_partitions);
        goto DFA_MINIMIZE_END;
    }

    // Create new states based on new partitions (if the new dfa is different from the initial one)
    if (current_partitions->length != dfa->n_states) {
        // Initialize new memory for the new dfa states
        DFA_STATE* new_dfa_states = malloc(sizeof(DFA_STATE) * current_partitions->length);
        if (!new_dfa_states) {
            ret = -1;
            goto DFA_MINIMIZE_END;
        }

        // Find new start state and ensure its position at idx 0 of the partition buffer in order to simplify state assignment logic
        // next_partitions should be empty and freed which is perfect for us at this point.
        size_t n_partitions = current_partitions->length;
        uint16_t idx = 1;
        for (size_t i = 0; i < n_partitions; ++i) {
            dynamic_array* current_partition = *(dynamic_array**)dequeue(current_partitions);
            bool contains_start = false;
            for (size_t array_idx = 0; array_idx < current_partition->length; ++array_idx) {
                if (((uint16_t*)current_partition->items)[array_idx] == 0) {
                    // Place partition with start idx at index 0 of next_partitions buffer
                    contains_start = true;
                    break;
                }
            }
            if (contains_start) {
                ((dynamic_array**)next_partitions->items)[0] = current_partition;
            } else {
                ((dynamic_array**)next_partitions->items)[idx++] = current_partition;
            }
        }
        // All of the partitions have been transferred from current_partitions to next_partitions.
        // current_partitions can be freed now after swap.
        next_partitions->length = n_partitions;
        next_partitions->start_idx = 0;
        next_partitions->end_idx = current_partitions->length;
        free_queue(current_partitions);
        current_partitions = next_partitions;
        next_partitions = nullptr;

        // Initialize empty states
        for (size_t i = 0; i < current_partitions->length; ++i)  {
            // Check if states are accepting or not and adjust the partition correspondance map to reflect the most up-to date structure
            const dynamic_array* current_partition = ((dynamic_array**)current_partitions->items)[i];
            for (size_t j = 0; j < current_partition->length; ++j) {
                const uint16_t current_dfa_state = ((uint16_t*)current_partition->items)[j];
                partition_correspondance[current_dfa_state] = (int32_t)i;
            }
            new_dfa_states[i] = (DFA_STATE){nullptr, nullptr};
        }

        // Go through the partitions, set the new state's transitions and token correspondance for the accepting states.
        for (size_t i = 0; i < current_partitions->length; ++i)  {
            const dynamic_array* current_partition = ((dynamic_array**)current_partitions->items)[i];
            dynamic_array* token_correspondance = nullptr;
            // Initialize new transitions
            int32_t* new_transitions = malloc(sizeof(int32_t)*256);
            if (!new_transitions) {
                goto FREE_STATE_TRANSITIONS_ON_FAILURE;
            }
            memset(new_transitions, -1, sizeof(int32_t));
            // Assign -1 initialized transitions to new start state
            new_dfa_states[i].transitions = new_transitions;

            // Go through each state in the partition group, and correspond their transition destination states to the new group.
            // If state is accepting, set correspondance array.
            for (size_t state_idx = 0; state_idx < current_partition->length; ++state_idx) {
                const uint16_t current_state = ((uint16_t*)current_partition->items)[state_idx];
                for (uint16_t ch = 0; ch < 256; ++ch) {
                    const int32_t old_next = dfa->states[current_state].transitions[ch];
                    int32_t new_transition;
                    if (old_next == -1) {
                        new_transition = -1;
                    } else {
                        new_transition = (int32_t)partition_correspondance[(uint16_t)old_next];
                    }
                    new_dfa_states[i].transitions[ch] = new_transition;
                }
                // Check accepting states
                // If state is accepting, appropriately set the initial nfa index for token match
                if (dfa->states[current_state].token_correspondance != nullptr) {
                    if (token_correspondance == nullptr) {
                        // Initialize new correspondance array
                        token_correspondance = init_dynamic_array(dfa->states[current_state].token_correspondance->length, dfa->states[current_state].token_correspondance->element_size);
                        // If fail be sad
                        if (!token_correspondance) {
                            goto FREE_STATE_TRANSITIONS_ON_FAILURE;
                        }
                        token_correspondance->length = dfa->states[current_state].token_correspondance->length;
                        // Copy contents on success
                        memcpy(token_correspondance->items, dfa->states[current_state].token_correspondance->items, token_correspondance->length*token_correspondance->element_size);
                    } else {
                        for (size_t bitset_word = 0; bitset_word < token_correspondance->length; ++bitset_word) {
                            // set union of token/nfa indices
                            ((uint64_t*)token_correspondance->items)[bitset_word] |= ((uint64_t*)dfa->states[current_state].token_correspondance->items)[bitset_word];
                        }
                    }
                }
            }
            new_dfa_states[i].token_correspondance = token_correspondance;
        }

        // For each old dfa state, free its transitions and token correspondance arrays
        for (uint16_t i = 0; i < dfa->n_states; ++i) {
            free(dfa->states[i].transitions);
            free_array(dfa->states[i].token_correspondance); // Could be nullptr. Ok to free nullptr.
        }

        // Free old states
        free(dfa->states);
        dfa->n_states = (uint16_t)current_partitions->length; // Assign dfa.n_states to the new number of states
        dfa->states = new_dfa_states; // Replace the old states with the new ones

        goto DFA_MINIMIZE_END;

        FREE_STATE_TRANSITIONS_ON_FAILURE: // failure case to avoid repetition in frees above
        for (size_t i = 0; i < current_partitions->length; ++i) { // New dfa states size is the same as partitions buffer length
            free(new_dfa_states[i].transitions); // Ok to free nullptr if a transition hasn't been initialized yet.
            free_array(new_dfa_states[i].token_correspondance); // None should be nullptr so should be ok.
        }
        free(new_dfa_states);
        ret = -1;
        // goto DFA_MINIMIZE_END; no need for goto at the moment. Just fall through. Could be needed if code is added after
    } //  else: Same number of states as initial dfa so it is identical. Exit here and leave the dfa unchanged

    DFA_MINIMIZE_END:
    while (current_partitions->length > 0) {
        dynamic_array* old_partition = *(dynamic_array**)dequeue(current_partitions);
        free_array(old_partition);
    }
    free_queue(current_partitions);
    free(partition_correspondance);
    return ret;
}

size_t get_dfa_size(const DFA* dfa) {
    size_t dfa_size = sizeof(DFA) + (sizeof(DFA_STATE)*dfa->n_states) + (256*sizeof(int32_t)*dfa->n_states);

    for (size_t i = 0; i < dfa->n_states; ++i) {
        if (dfa->states[i].token_correspondance == nullptr) continue;
        dfa_size += sizeof(dynamic_array);
        dfa_size += dfa->states[i].token_correspondance->capacity*dfa->states[i].token_correspondance->element_size;
    }
    return dfa_size;
}
typedef struct {
    ASCII_CHAR min;
    ASCII_CHAR max;
    uint16_t next;
} DFA_SAVE_TRANSITION;

// typedef struct {
//     size_t n_transitions;
//     DFA_SAVE_TRANSITION* transitions;
//     size_t n_tokens; // If 0 then nullptr/non-accepting
//     int* token_correspondance;
// } DFA_SAVE_STATE;



typedef struct l {
    char magic[5];
    uint8_t major_version;
    uint8_t minor_version;
    uint32_t dfa_size;
    uint16_t n_patterns;
    uint16_t n_states;
    uint32_t checksum; // not implemented yet
    uint64_t reserved;
} DFAFileHeader;

bool file_extension_present(const char* filepath) {
    for (int i = (int)strlen(filepath)-1; i >= 0 ; --i) {
        if (filepath[i] == '.') {
            return true;
        }
        if (filepath[i] == '/' || filepath[i] == '\\') break;
    }

    return false;
}

// filepath should be a null-terminated string.
int save_dfa_to_disk(const DFA* dfa, const char* filepath) {
    const auto file_extension = ".dfa";
    // TODO look into checksums
    const DFAFileHeader header = {
        .magic = {(char)0xCB, 'D', 'F', 'A', '\0'},
        .major_version = 0,
        .minor_version = 1,
        .dfa_size = (uint32_t)get_dfa_size(dfa),
        .n_patterns = dfa->n_patterns,
        .n_states = dfa->n_states,
        .checksum = 0,
        .reserved = 0,
    };

    DFA_SAVE_TRANSITION transitions[256];

    char* file_dest = nullptr;
    if (!file_extension_present(filepath)) {
        file_dest = malloc(strlen(filepath) + strlen(file_extension) + 1);
        if (!file_dest) return -1;
        strcpy(file_dest, filepath);
        strcat(file_dest, file_extension);
    } else {
        file_dest = malloc(strlen(filepath) + 1);
        if (!file_dest) return -1;
        strcpy(file_dest, filepath);
    }

    FILE* save_file = fopen(file_dest, "wb");
    if (!save_file) {
        printf("cannot save dfa to file location %s", filepath);
        free(file_dest);
        return -1;
    }

    fwrite(&header, sizeof(DFAFileHeader), 1, save_file);

    for (size_t s = 0; s < dfa->n_states; ++s) {
        uint16_t n_state_transitions = 0;

        int min = -1;
        int max = -1;
        int32_t current_next = -1;

        for (int t = 0; t < 256; ++t) {
            if (dfa->states[s].transitions[t] != -1) {
                if (min == -1) {
                    min = t;
                    current_next = dfa->states[s].transitions[t];
                    continue;
                }
                if ((t == min + 1 || t == max + 1) && dfa->states[s].transitions[t] == current_next) {
                    max = t;
                } else {
                    // current_next state changed, save current range
                    if (max == -1) max = min;
                    transitions[n_state_transitions++] = (DFA_SAVE_TRANSITION){
                        .min = (char)min,
                        .max = (char)max,
                        .next = current_next
                    };
                    min = t;
                    max = -1;
                    current_next = dfa->states[s].transitions[t];
                }
            } else if (min != -1) {
                if (max == -1) max = min;
                transitions[n_state_transitions++] = (DFA_SAVE_TRANSITION){
                    .min = min,
                    .max = max,
                    .next = current_next
                };
                min = -1;
                max = -1;

                if (dfa->states[s].transitions[t] != -1) {
                    min = t;
                    current_next = dfa->states[s].transitions[t];
                }
            }
        }
        // Save final range if exists
        if (min != -1) {
            if (max == -1) max = min;
            transitions[n_state_transitions++] = (DFA_SAVE_TRANSITION){
                .min = (char)min,
                .max = (char)max,
                .next = current_next
            };
        }


        uint16_t* token_correspondance = nullptr;
        size_t token_correspondance_length = 0;

        if ((dfa->states[s].token_correspondance != nullptr) && (dfa->states[s].token_correspondance->length > 0)) {
            size_t max_tokens = 0;
            for (size_t bitset_word = 0; bitset_word < dfa->states[s].token_correspondance->length; ++bitset_word) {
                for (uint8_t bit = 0; bit < 64; ++bit) {
                    if (((uint64_t*)dfa->states[s].token_correspondance->items)[bitset_word] & (1ULL << bit)) {
                        ++max_tokens;
                    }
                }
            }
            token_correspondance = malloc(max_tokens*sizeof(uint16_t));
            if (!token_correspondance) {
                fclose(save_file);
                free(file_dest);
                return -1;
            }
            for (size_t bitset_word = 0; bitset_word < dfa->states[s].token_correspondance->length; ++bitset_word) {
                for (uint8_t bit = 0; bit < 64; ++bit) {
                    if (((uint64_t*)dfa->states[s].token_correspondance->items)[bitset_word] & (1ULL << bit)) {
                        token_correspondance[token_correspondance_length++] = (bitset_word*64) + bit;
                    }
                }
            }
        }

        // Save current state - corresponds to struct DFA_SAVE_STATE (if it still existed)
        fwrite(&n_state_transitions, sizeof(uint16_t), 1, save_file); // n_transitions
        fwrite(transitions, sizeof(DFA_SAVE_TRANSITION), n_state_transitions, save_file); // transitions
        fwrite(&token_correspondance_length, sizeof(size_t), 1, save_file); //n_tokens
        fwrite(token_correspondance, sizeof(uint16_t), token_correspondance_length, save_file); // token correspondance array

        free(token_correspondance);
    }

    fclose(save_file);
    free(file_dest);
    return 0;
} //save minimized dfa to disk (any dfa really this function can't tell if a dfa is minimized or not).

DFA* load_dfa_from_disk(const char* filepath) {
    const char* file_extension = ".dfa";

    char* file_dest;
    if (!file_extension_present(filepath)) {
        file_dest = malloc(strlen(filepath) + strlen(file_extension) + 1);
        if (!file_dest) return nullptr;
        strcpy(file_dest, filepath);
        strcat(file_dest, file_extension);
    } else {
        file_dest = malloc(strlen(filepath) + 1);
        if (!file_dest) return nullptr;
        strcpy(file_dest, filepath);
    }

    FILE* dfa_file = fopen(file_dest, "rb");
    if (!dfa_file) {
        free(file_dest);
        return nullptr; // could not open file. TODO better error handling and messaging
        }

    DFAFileHeader header;
    fread(&header, sizeof(DFAFileHeader), 1, dfa_file);
    DFA* dfa = init_DFA();
    DFA_STATE* dfa_states = malloc(sizeof(DFA_STATE)*header.n_states);
    if (!dfa_states) {
        free_DFA(dfa);
        fclose(dfa_file);
        return nullptr;
    }

    for (size_t s = 0; s < header.n_states; ++s) {
        uint16_t n_save_transitions;
        size_t n_correspondance_tokens;

        // Load current state in the same order that it was saved in.
        fread(&n_save_transitions, sizeof(uint16_t), 1, dfa_file);

        DFA_SAVE_TRANSITION* state_transitions = malloc(sizeof(DFA_SAVE_TRANSITION) * n_save_transitions);
        if (!state_transitions) {
            free_DFA(dfa);
            free(dfa_states);
            fclose(dfa_file);
            return nullptr;
        }
        fread(state_transitions, sizeof(DFA_SAVE_TRANSITION), n_save_transitions, dfa_file);
        int32_t* loaded_dfa_transitions = malloc(sizeof(int32_t)*256);
        if (!loaded_dfa_transitions) {
            free_DFA(dfa);
            free(dfa_states);
            free(state_transitions);
            fclose(dfa_file);
            return nullptr;
        }
        for (int i = 0; i < 256; i++) loaded_dfa_transitions[i] = -1;
        for (size_t t = 0; t < n_save_transitions; ++t) {
            for (uint16_t r = (uint16_t)state_transitions[t].min ; r < (uint16_t)state_transitions[t].max + 1; ++r) {
                loaded_dfa_transitions[r] = (int32_t)state_transitions[t].next;
            }
        }

        fread(&n_correspondance_tokens, sizeof(size_t), 1, dfa_file); //n_tokens

        uint16_t* saved_token_correspondance = malloc(sizeof(uint16_t) * n_correspondance_tokens);
        if (!saved_token_correspondance) {
            free_DFA(dfa);
            free(dfa_states);
            free(state_transitions);
            free(loaded_dfa_transitions);
            fclose(dfa_file);
            return nullptr;
        }
        fread(saved_token_correspondance, sizeof(uint16_t), n_correspondance_tokens, dfa_file); // token correspondance array
        dynamic_array* loaded_token_correspondance = nullptr;

        if (n_correspondance_tokens > 0) {
            const uint16_t max_token_index = saved_token_correspondance[n_correspondance_tokens - 1];
            const size_t correspondance_bitset_words = (max_token_index >> 6) + 1;
            loaded_token_correspondance = init_dynamic_array(correspondance_bitset_words, sizeof(uint64_t));
            if (!loaded_token_correspondance) {
                free_DFA(dfa);
                free(dfa_states);
                free(state_transitions);
                free(saved_token_correspondance);
                free(loaded_dfa_transitions);
                fclose(dfa_file);
                return nullptr;
            }

            memset(loaded_token_correspondance->items, 0, sizeof(uint64_t)*correspondance_bitset_words);
            for (size_t token = 0; token < n_correspondance_tokens; ++token) {
                const size_t word = saved_token_correspondance[token] >> 6;
                const uint8_t bit = saved_token_correspondance[token] & 63;
                ((uint64_t*)loaded_token_correspondance->items)[word] |= (1ULL << bit);
            }
            loaded_token_correspondance->length = correspondance_bitset_words;
        }

        dfa_states[s] = (DFA_STATE){
            .transitions = loaded_dfa_transitions,
            .token_correspondance = loaded_token_correspondance
        };
        free(state_transitions);
        free(saved_token_correspondance);
    }

    dfa->n_patterns = header.n_patterns;
    dfa->n_states = header.n_states;
    dfa->states = dfa_states;

    fclose(dfa_file);
    free(file_dest);

    //TODO double check all of the frees.
    return dfa;
} //load minimized dfa from disk


bool nfa_simulate(const NFA* nfa, const ASCII_CHAR* input, const size_t input_size) { // NOLINT(*-no-recursion)
    uint16_t* mem_ptr = malloc(nfa->n_states*sizeof(uint16_t)*2);
    if (!mem_ptr) return false; // ehhhhhh TODO make better use less malloc if possible. Who cares really
    uint16_t* current_states = mem_ptr;
    uint16_t* next_states = current_states + nfa->n_states;

    current_states[0] = nfa->start_state;
    uint16_t states_set_idx = 1;

    for (size_t char_idx = 0; char_idx < input_size; ++char_idx) {
        uint16_t next_idx = 0;
        if (epsilon_closure(nfa->n_states, nfa->states, nfa->transitions, current_states,  &states_set_idx) != 0) {
            goto ABORT_NFA_SIMULATE;
        }
        for (uint16_t j = 0; j < states_set_idx; ++j) {
            for (uint16_t k = 0; k < nfa->states[current_states[j]].n_transitions; ++k) {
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
        if (nfa->states[current_states[j]].accepting) {
            free(mem_ptr);
            return true;
        }
    }

    ABORT_NFA_SIMULATE:
    free(mem_ptr);
    return false;
}


bool dfa_simulate(const DFA* dfa, const ASCII_CHAR* input, const size_t input_size) {
    // Change this if using bytes and not chars in order to be able to include the null byte
    int32_t current_state = 0;

    for (size_t i = 0; i < input_size; ++i) {
        const ASCII_CHAR current_byte = input[i];
        const int32_t next_state = dfa->states[current_state].transitions[current_byte];
        if (next_state == -1) return false;
        current_state = next_state;
    }
    if (dfa->states[current_state].token_correspondance != nullptr) return true; // If not nullptr then there was a match.

    return false;
}

bool dfa_simulate_tokens(const DFA* dfa, const ASCII_CHAR* input, const size_t input_size, dynamic_array* matched) {
    // Change this if using bytes and not chars in order to be able to include the null byte
    int32_t current_state = 0;

    for (size_t i = 0; i < input_size; ++i) {
        const ASCII_CHAR current_byte = input[i];
        const int32_t next_state = dfa->states[current_state].transitions[current_byte];
        if (next_state == -1) return false;
        current_state = next_state;
    }
    if (dfa->states[current_state].token_correspondance != nullptr) {
        // Go through the matched bitset
        for (size_t w = 0; w < dfa->states[current_state].token_correspondance->length; ++w) {
            dynamic_array* test = dfa->states[current_state].token_correspondance;
            size_t start_idx = w * 64;
            const size_t bits_to_check = (dfa->n_patterns > start_idx + 64) ? 64 : (dfa->n_patterns - start_idx);
            // check for set bits, add corresponding indices to matched array
            for (uint16_t bit = 0; bit < bits_to_check; ++ bit) {
                if ((1ULL<<bit) & ((uint64_t*)dfa->states[current_state].token_correspondance->items)[w]) {
                    uint16_t token_idx = start_idx + bit;
                    array_push(&token_idx, matched);
                }
            }
        }
        return true;
    }

    return false;
} // TODO rename to something better