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
    NFA_TRANSITION* transitions = arena_alloc(2*postfix->length*sizeof(NFA_TRANSITION));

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

                    NFA_TRANSITION t;
                    t.a = range_start;
                    t.b = range_end;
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

                    NFA_TRANSITION ts1;
                    ts1.type = EPSILON;
                    ts1.next = A->start;
                    transitions[current_transition_idx++] = ts1;

                    NFA_TRANSITION ts2;
                    ts2.type = EPSILON;
                    ts2.next = B->start;
                    transitions[current_transition_idx++] = ts2;

                    NFA_TRANSITION tf1;
                    tf1.type = EPSILON;
                    tf1.next = current_state_idx;
                    states[A->accept].transitions_start = (int32_t)current_transition_idx;
                    states[A->accept].n_transitions = 1;
                    transitions[current_transition_idx++] = tf1;

                    NFA_TRANSITION tf2;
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
                    NFA_TRANSITION* old_transitions = &transitions[states[_frag.accept].transitions_start];

                    states[_frag.accept].transitions_start = (int32_t)current_transition_idx;

                    for (uint8_t t = 0; t < old_n; t++) {
                        transitions[current_transition_idx++] = old_transitions[t];
                    }

                    NFA_TRANSITION loop;
                    loop.next = _frag.start;
                    loop.type = EPSILON;
                    transitions[current_transition_idx++] = loop;

                    STATE accept;
                    accept.n_transitions = 0;
                    accept.transitions_start = -1;
                    f.accept = current_state_idx;
                    states[current_state_idx++] = accept;

                    NFA_TRANSITION e3;
                    e3.next = f.accept;
                    e3.type = EPSILON;
                    transitions[current_transition_idx++] = e3;

                    states[_frag.accept].n_transitions +=2;

                    STATE start;
                    start.n_transitions = 2;
                    start.transitions_start = (int32_t)current_transition_idx;
                    f.start = current_state_idx;
                    states[current_state_idx++] = start;

                    NFA_TRANSITION e1;
                    e1.next = _frag.start;
                    e1.type = EPSILON;
                    transitions[current_transition_idx++] = e1;

                    NFA_TRANSITION e2;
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
                    NFA_TRANSITION* old_transitions = &transitions[states[_frag.accept].transitions_start];

                    states[_frag.accept].transitions_start = (int32_t)current_transition_idx;

                    for (uint8_t t = 0; t < old_n; t++) {
                        transitions[current_transition_idx++] = old_transitions[t];
                    }

                    NFA_TRANSITION loop;
                    loop.next = _frag.start;
                    loop.type = EPSILON;
                    transitions[current_transition_idx++] = loop;

                    STATE accept;
                    accept.n_transitions = 0;
                    accept.transitions_start = -1;
                    f.accept = current_state_idx;
                    states[current_state_idx++] = accept;

                    NFA_TRANSITION e3;
                    e3.next = f.accept;
                    e3.type = EPSILON;
                    transitions[current_transition_idx++] = e3;

                    states[_frag.accept].n_transitions +=2;

                    STATE start;
                    start.n_transitions = 1;
                    start.transitions_start = (int32_t)current_transition_idx;
                    f.start = current_state_idx;
                    states[current_state_idx++] = start;

                    NFA_TRANSITION e1;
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

                    NFA_TRANSITION e1;
                    e1.next = _frag.start;
                    e1.type = EPSILON;
                    transitions[current_transition_idx++] = e1;

                    STATE accept;
                    accept.n_transitions = 0;
                    accept.transitions_start = -1;
                    f.accept = current_state_idx;

                    NFA_TRANSITION e2;
                    e2.next = f.accept;
                    e2.type = EPSILON;
                    transitions[current_transition_idx++] = e2;
                    states[current_state_idx++] = accept;

                    NFA_TRANSITION e3;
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

                    NFA_TRANSITION t;
                    t.type = ANY_EXCEPT;
                    t.next = f.accept;
                    t.fragment_start = _frag.start;
                    t.fragment_accept = _frag.accept;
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

                    NFA_TRANSITION t;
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

                    NFA_TRANSITION t;
                    t.next = current_state_idx;
                    if (_current == RE_EMPTY) {
                        t.type = EPSILON;
                    } else {
                        t.type = CHAR;
                        t.ch = _current;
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

                NFA_TRANSITION t;
                t.type = CHAR;
                t.ch = postfix->items[i+j];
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

bool match(const NFA* nfa, const NFA_TRANSITION* transition, const ASCII_CHAR* byte) {
    switch (transition->type) {
        case EPSILON:
            return false;
        case ANY:
            return true;
        case ANY_EXCEPT:
            NFA negated;
            negated.n_states = nfa->n_states;
            negated.states = nfa->states;
            negated.transitions = nfa->transitions;
            negated.transitions = nfa->transitions;
            negated.nfa.start = transition->fragment_start;
            negated.nfa.accept = transition->fragment_accept;

            ASCII_CHAR sim_input[2];
            sim_input[0] = byte[0];
            sim_input[1] = 0x00;
            const bool inner_result = nfa_simulate(&negated, sim_input);
            return !inner_result;
        case RANGE:
            return *byte >= transition->a && *byte <= transition->b;
        case CHAR:
            return transition->ch == *byte;
        default:
            return false;
    }
}

// TODO redo from scratch on my own without AI
void epsilon_closure(const uint32_t MAX_STATES, const STATE* states, uint32_t* state_set, uint32_t* n_set_states, const NFA_TRANSITION* transitions) {
    uint32_t* stack = malloc(sizeof(uint32_t)*MAX_STATES*2); // ehhhhhh TODO make better use less malloc if possible.
    if (!stack) return; // blow up
    uint32_t* visited = stack + MAX_STATES; // bitset
    memset(visited, 0, MAX_STATES * sizeof(uint32_t));

    uint32_t stack_size = 0;
    for (size_t i = 0; i < *n_set_states; ++i) {
        stack[i] = state_set[i];
    }

    stack_size += *n_set_states;
    *n_set_states = 0;

    while (stack_size > 0) {
        const uint32_t current = stack[--stack_size];
        if (visited[current/32] & 1U << (current%32)) continue;
        visited[current/32] |= 1U << (current%32);
        state_set[(*n_set_states)++] = current;
        for (size_t i = 0; i < states[current].n_transitions; ++i) {
            const uint32_t transition_idx = states[current].transitions_start + i;
                if (transitions[transition_idx].type == EPSILON)
                    stack[stack_size++] = transitions[transition_idx].next;
        }
    }


    free(stack);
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
    const NFA_TRANSITION* in_transitions,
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
            const NFA_TRANSITION* t = &in_transitions[t_idx];
            transition_tuple start;
            transition_tuple end;
            switch (t->type) {
                case EPSILON:
                    continue;
                case CHAR:
                    start.val = t->ch;
                    start.dest = t->next;
                    start.limit = START;
                    end.val = t->ch+1;
                    end.dest = t->next;
                    end.limit = END;
                    break;
                case RANGE:
                    start.val = t->a;
                    start.dest = t->next;
                    start.limit = START;
                    end.val = t->b+1;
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
                    // Check which bytes match using the existing match function
                    bool matches[256];
                    NFA temp_nfa;
                    temp_nfa.n_states = MAX_STATES;
                    temp_nfa.states = (STATE*)all_nfa_states;
                    temp_nfa.transitions = (NFA_TRANSITION*)in_transitions;

                    for (uint16_t ch = 0; ch < 256; ch++) {
                        ASCII_CHAR byte = (ASCII_CHAR)ch;
                        matches[ch] = match(&temp_nfa, t, &byte);
                    }

                    // Create intervals from consecutive matching bytes
                    bool in_range = false;
                    uint16_t range_start = 0;

                    for (uint16_t ch = 0; ch <= 256; ch++) {
                        bool m = (ch < 256) ? matches[ch] : false;

                        if (m && !in_range) {
                            range_start = ch;
                            in_range = true;
                        } else if (!m && in_range) {
                            start.val = range_start;
                            start.dest = t->next;
                            start.limit = START;
                            end.val = ch;
                            end.dest = t->next;
                            end.limit = END;
                            scratch[n_transitions++] = start;
                            scratch[n_transitions++] = end;
                            in_range = false;
                        }
                    }
                    break;
                } // TODO unwrap the values of the any except transitions and invert (get their complement) them for the DFA transitions
            }
            scratch[n_transitions++] = start;
            scratch[n_transitions++] = end;
        }
    }

    qsort(scratch, n_transitions, sizeof(transition_tuple), &cmp);

    memset(bitset_scratch, 0, bitset_words * sizeof(uint32_t));

    uint16_t prev_pos = 0;

    for (uint32_t i = 0; i < n_transitions; ++i) {
        if (scratch[i].val != prev_pos) {
            if (i > 0) {
                bool has_active = false;
                for (size_t w = 0; w < bitset_words; w++) {
                    if (bitset_scratch[w]) {
                        has_active = true;
                        break;
                    }
                }

                if (has_active) {
                    assert(out_transitions);
                    out_transitions[*n_out].lo = prev_pos;
                    out_transitions[*n_out].hi = scratch[i].val;
                    out_transitions[*n_out].dest_bitset = &bitset_scratch[(*n_out + 1) * bitset_words];
                    memcpy(out_transitions[*n_out].dest_bitset, bitset_scratch, bitset_words * sizeof(uint32_t));
                    (*n_out)++;
                }
            }
            prev_pos = scratch[i].val;
        }

        const uint32_t state = scratch[i].dest;
        const uint32_t word_idx = state / 32;
        const uint32_t bit_idx = state % 32;

        if (scratch[i].limit == START) {
            bitset_scratch[word_idx] |= 1U << bit_idx;
        } else {
            bitset_scratch[word_idx] &= ~(1U << bit_idx);
        }
    }

    // Emit final interval if there are still active bits
    bool has_active = false;
    for (size_t w = 0; w < bitset_words; w++) {
        if (bitset_scratch[w]) {
            has_active = true;
            break;
        }
    }

    if (has_active) {
        out_transitions[*n_out].lo = prev_pos;
        out_transitions[*n_out].hi = 256;
        out_transitions[*n_out].dest_bitset = &bitset_scratch[(*n_out + 1) * bitset_words];
        memcpy(out_transitions[*n_out].dest_bitset, bitset_scratch, bitset_words * sizeof(uint32_t));
        (*n_out)++;
    }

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
//         4*nfa.n_transitions*sizeof(DFA_TRANSITION) + // for the dfa transitions
//         sizeof(uint32_t)*nfa.n_states + // for epsilon closure set
//         sizeof(uint32_t) * bitset_words  +   // bitset scratch dfa
//         sizeof(uint32_t) * bitset_words     // bitset scratch e_transitions
//         );
//     if (!mem) return -1;
//
//     auto dfa_states = (STATE*)mem;
//     uint32_t n_states = 0;
//
//     auto dfa_transitions = (NFA_TRANSITION*)(dfa_states + 4*nfa.n_states);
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


//TODO: below written by AI. trash and restart from scratch
int nfa_to_dfa(NFA* nfas, const size_t n_nfas, int16_t* token_ids, DFA* output_dfa) {
    NFA nfa;
    // if (n_nfas > 1) combine_nfas(nfas, &nfa); else nfa = nfas[0]; //TODO implement later
    nfa = nfas[0];

    const size_t bitset_words = (nfa.n_states + 31) / 32;

    void* mem = malloc(
        16*nfa.n_states*sizeof(STATE) +
        32*nfa.n_transitions*sizeof(DFA_TRANSITION) +
        sizeof(uint32_t)*nfa.n_states +
        sizeof(uint32_t) * bitset_words +
        sizeof(uint32_t) * bitset_words//*1024
    );
    if (!mem) return -1;

    auto dfa_states = (STATE*)mem;
    uint32_t n_dfa_states = 0;

    auto dfa_transitions = (DFA_TRANSITION*)(dfa_states + 4*nfa.n_states);
    uint32_t n_dfa_transitions = 0;

    auto closure_scratch = (uint32_t*)(dfa_transitions + 4*nfa.n_transitions);
    uint32_t* bitset_working = closure_scratch + nfa.n_states;
    uint32_t* bitset_intervals = bitset_working + bitset_words;

    uint32_t* dfa_bitsets = malloc(4 * nfa.n_states * bitset_words * sizeof(uint32_t));
    uint32_t* worklist = malloc(4 * nfa.n_states * sizeof(uint32_t));
    transition_intermediary* intervals = malloc(512 * sizeof(transition_intermediary));

    HASH_TABLE table;
    hash_table_init(&table, 4 * nfa.n_states * 2);

    STATE garbage;
    garbage.n_transitions = 1;
    garbage.transitions_start = 0;
    dfa_states[n_dfa_states++] = garbage;

    DFA_TRANSITION garbage_loop;
    garbage_loop.type = RANGE;
    garbage_loop.lo = 0;
    garbage_loop.hi = 255;
    garbage_loop.dest = 0;
    dfa_transitions[n_dfa_transitions++] = garbage_loop;

    closure_scratch[0] = nfa.nfa.start;
    uint32_t n_closure = 1;
    epsilon_closure(nfa.n_states, nfa.states, closure_scratch, &n_closure, nfa.transitions);

    memset(bitset_working, 0, bitset_words * sizeof(uint32_t));
    for (uint32_t i = 0; i < n_closure; i++) {
        uint32_t s = closure_scratch[i];
        bitset_working[s / 32] |= (1U << (s % 32));
    }

    uint64_t initial_hash = hash_bitset(bitset_working, bitset_words);
    hash_table_lookup_or_insert(&table, initial_hash, 1);
    memcpy(&dfa_bitsets[1 * bitset_words], bitset_working, bitset_words * sizeof(uint32_t));

    STATE start_state;
    start_state.n_transitions = 0;
    start_state.transitions_start = (int32_t)n_dfa_transitions;
    dfa_states[n_dfa_states++] = start_state;

    uint32_t worklist_head = 0;
    uint32_t worklist_tail = 0;
    worklist[worklist_tail++] = 1;

    while (worklist_head < worklist_tail) {
        uint32_t current_dfa_idx = worklist[worklist_head++];
        uint32_t* current_bitset = &dfa_bitsets[current_dfa_idx * bitset_words];

        uint32_t nfa_state_indices[nfa.n_states];
        uint32_t n_nfa_states = 0;
        for (uint32_t word = 0; word < bitset_words; word++) {
            uint32_t bits = current_bitset[word];
            while (bits) {
                uint32_t pos = __builtin_ctz(bits);
                nfa_state_indices[n_nfa_states++] = word * 32 + pos;
                bits &= bits - 1;
            }
        }

        uint32_t n_intervals = 0;
        get_dfa_transitions(nfa_state_indices, n_nfa_states, nfa.states, nfa.n_states,
                           nfa.transitions, bitset_intervals, bitset_words,
                           intervals, &n_intervals);

        uint32_t transition_start = n_dfa_transitions;

        for (uint32_t j = 0; j < n_intervals; j++) {
            n_closure = 0;
            for (uint32_t k = 0; k < bitset_words; k++) {
                uint32_t bits = intervals[j].dest_bitset[k];
                while (bits) {
                    uint32_t pos = __builtin_ctz(bits);
                    closure_scratch[n_closure++] = k * 32 + pos;
                    bits &= bits - 1;
                }
            }

            if (n_closure == 0) {
                DFA_TRANSITION t;
                t.type = RANGE;
                t.lo = intervals[j].lo;
                t.hi = intervals[j].hi - 1;
                t.dest = 0;
                dfa_transitions[n_dfa_transitions++] = t;
                continue;
            }

            epsilon_closure(nfa.n_states, nfa.states, closure_scratch, &n_closure, nfa.transitions);

            memset(bitset_working, 0, bitset_words * sizeof(uint32_t));
            for (uint32_t m = 0; m < n_closure; m++) {
                uint32_t s = closure_scratch[m];
                bitset_working[s / 32] |= (1U << (s % 32));
            }

            uint64_t hash = hash_bitset(bitset_working, bitset_words);
            int32_t existing = hash_table_lookup_or_insert(&table, hash, n_dfa_states);

            uint32_t dest_state;
            if (existing >= 0) {
                dest_state = existing;
            } else {
                dest_state = n_dfa_states;
                memcpy(&dfa_bitsets[n_dfa_states * bitset_words], bitset_working, bitset_words * sizeof(uint32_t));

                for (uint32_t w = 0; w < bitset_words; w++) {
                    uint32_t bits = bitset_working[w];
                    while (bits) {
                        uint32_t pos = __builtin_ctz(bits);
                        bits &= bits - 1;
                    }
                }

                STATE new_state;
                new_state.n_transitions = 0;
                new_state.transitions_start = 0;
                dfa_states[n_dfa_states++] = new_state;

                worklist[worklist_tail++] = dest_state;
            }

            DFA_TRANSITION t;
            if (intervals[j].lo == intervals[j].hi - 1) {
                t.type = CHAR;
                t.ch = intervals[j].lo;
            } else if (intervals[j].lo == 0 && intervals[j].hi == 256) {
                t.type = ANY;
            } else {
                t.type = RANGE;
                t.lo = intervals[j].lo;
                t.hi = intervals[j].hi - 1;
            }
            t.dest = dest_state;
            dfa_transitions[n_dfa_transitions++] = t;
        }
        dfa_states[current_dfa_idx].transitions_start = (int32_t)transition_start;
        dfa_states[current_dfa_idx].n_transitions = n_dfa_transitions - transition_start;
    }

    output_dfa->n_states = n_dfa_states;
    output_dfa->n_transitions = n_dfa_transitions;
    output_dfa->states = malloc(n_dfa_states * sizeof(STATE));
    output_dfa->transitions = malloc(n_dfa_transitions * sizeof(DFA_TRANSITION));

    memcpy(output_dfa->states, dfa_states, n_dfa_states * sizeof(STATE));
    memcpy(output_dfa->transitions, dfa_transitions, n_dfa_transitions * sizeof(DFA_TRANSITION));

    output_dfa->accepting_states = malloc(n_dfa_states * sizeof(uint32_t));
    memset(output_dfa->accepting_states, 0, n_dfa_states * sizeof(uint32_t));
    for (uint32_t i = 0; i < n_dfa_states; i++) {
        uint32_t* state_bitset = &dfa_bitsets[i * bitset_words];
        uint32_t accept_idx = nfa.nfa.accept;
        if (state_bitset[accept_idx / 32] & (1U << (accept_idx % 32))) {
            output_dfa->accepting_states[i] = 1;
        }
    }

    free(dfa_bitsets);
    free(worklist);
    free(intervals);
    hash_table_free(&table);
    free(mem);
    return 0;
}

void dfa_minimize(){}

void save_to_disk(){} //save minimized dfa to disk
void load_from_disk(){} //load minimized dfa from disk


// bool dfa_match(const DFA* dfa, const DFA_TRANSITION* transition, const ASCII_CHAR* byte) {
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
                if (match(nfa, &nfa->transitions[nfa->states[current_states[j]].transitions_start+k], &input[char_idx]))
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


// //dfa construction algorithm from powerset algorithm
// void powerset_dfa(NFA* nfa, NFA* dfa_out) {
//
// }

//TODO: below written by AI. trash and restart from scratch

bool dfa_simulate(const DFA* dfa, const ASCII_CHAR* input) {
    uint32_t current = 1;

    const size_t input_len = strlen((char*)input);
    for (size_t i = 0; i < input_len; i++) {
        ASCII_CHAR byte = input[i];

        const STATE* state = &dfa->states[current];
        bool found = false;

        for (uint8_t t = 0; t < state->n_transitions; t++) {
            const DFA_TRANSITION* transition = &dfa->transitions[state->transitions_start + t];

            bool matches = false;
            switch (transition->type) {
                case ANY:
                    matches = true;
                    break;
                case CHAR:
                    matches = (byte == transition->ch);
                    break;
                case RANGE:
                    matches = (byte >= transition->lo && byte <= transition->hi);
                    break;
                default:
                    break;
            }

            if (matches) {
                current = transition->dest;
                found = true;
                break;
            }
        }

        if (!found || current == 0) {
            return false;
        }
    }

    return dfa->accepting_states[current] != 0;
}