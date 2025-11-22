//
// Created by PC on 2025-11-15.
//

#include "automata.h"

#include <string.h>

#include "convert_postfix.h"
#include "utils.h"

void pop_frag();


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

        const ASCII_CHAR _op_char = OP_CHAR_BASE_MAP[_current];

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
                    start.transitions = &transitions[current_transition_idx];
                    f.start = current_state_idx;
                    states[current_state_idx++] = start;

                    STATE accept;
                    accept.n_transitions = 0;
                    accept.transitions = nullptr;
                    f.accept = current_state_idx;
                    states[current_state_idx++] = accept;

                    TRANSITION t;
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
                    start.transitions = &transitions[current_transition_idx];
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
                    states[A->accept].transitions = &transitions[current_transition_idx];
                    states[A->accept].n_transitions = 1;
                    transitions[current_transition_idx++] = tf1;

                    TRANSITION tf2;
                    tf2.type = EPSILON;
                    tf2.next = current_state_idx;
                    states[B->accept].transitions = &transitions[current_transition_idx];
                    states[B->accept].n_transitions = 1;
                    transitions[current_transition_idx++] = tf2;

                    STATE accept;
                    accept.n_transitions = 0;
                    accept.transitions = nullptr;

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
                    TRANSITION* old_transitions = states[_frag.accept].transitions;

                    states[_frag.accept].transitions = &transitions[current_transition_idx];

                    for (uint8_t t = 0; t < old_n; t++) {
                        transitions[current_transition_idx++] = old_transitions[t];
                    }

                    TRANSITION loop;
                    loop.next = _frag.start;
                    loop.type = EPSILON;
                    transitions[current_transition_idx++] = loop;

                    STATE accept;
                    accept.n_transitions = 0;
                    accept.transitions = nullptr;
                    f.accept = current_state_idx;
                    states[current_state_idx++] = accept;

                    TRANSITION e3;
                    e3.next = f.accept;
                    e3.type = EPSILON;
                    transitions[current_transition_idx++] = e3;

                    states[_frag.accept].n_transitions +=2;

                    STATE start;
                    start.n_transitions = 2;
                    start.transitions = &transitions[current_transition_idx];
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
                    TRANSITION* old_transitions = states[_frag.accept].transitions;

                    states[_frag.accept].transitions = &transitions[current_transition_idx];

                    for (uint8_t t = 0; t < old_n; t++) {
                        transitions[current_transition_idx++] = old_transitions[t];
                    }

                    TRANSITION loop;
                    loop.next = _frag.start;
                    loop.type = EPSILON;
                    transitions[current_transition_idx++] = loop;

                    STATE accept;
                    accept.n_transitions = 0;
                    accept.transitions = nullptr;
                    f.accept = current_state_idx;
                    states[current_state_idx++] = accept;

                    TRANSITION e3;
                    e3.next = f.accept;
                    e3.type = EPSILON;
                    transitions[current_transition_idx++] = e3;

                    states[_frag.accept].n_transitions +=2;

                    STATE start;
                    start.n_transitions = 1;
                    start.transitions = &transitions[current_transition_idx];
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
                    start.transitions = &transitions[current_transition_idx];
                    f.start = current_state_idx;
                    states[current_state_idx++] = start;

                    TRANSITION e1;
                    e1.next = _frag.start;
                    e1.type = EPSILON;
                    transitions[current_transition_idx++] = e1;

                    STATE accept;
                    accept.n_transitions = 0;
                    accept.transitions = nullptr;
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
                    states[_frag.accept].transitions = &transitions[current_transition_idx];
                    transitions[current_transition_idx++] = e3;

                    frag_stack[current_frag_idx++] = f;

                    break;
            }
                case RE_OP_ANY_EXCEPT: {
                    NFA_FRAGMENT _frag = frag_stack[--current_frag_idx];

                    STATE start;
                    start.n_transitions = 1;
                    start.transitions = &transitions[current_transition_idx];
                    f.start = current_state_idx;
                    states[current_state_idx++] = start;

                    STATE accept;
                    accept.n_transitions = 0;
                    accept.transitions = nullptr;
                    f.accept = current_state_idx;
                    states[current_state_idx++] = accept;

                    TRANSITION t;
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
                    start.transitions = &transitions[current_transition_idx];
                    f.start = current_state_idx;
                    states[current_state_idx++] = start;

                    TRANSITION t;
                    t.next = current_state_idx;
                    t.type = ANY;
                    transitions[current_transition_idx++] = t;

                    STATE accept;
                    accept.transitions = nullptr;
                    accept.n_transitions = 0;
                    f.accept = current_state_idx;
                    states[current_state_idx++] = accept;

                    frag_stack[current_frag_idx++] = f;
                    break;
                }
                default:
                    STATE start;
                    start.n_transitions = 1;
                    start.transitions = &transitions[current_transition_idx];
                    f.start = current_state_idx;
                    states[current_state_idx++] = start;

                    STATE accept;
                    accept.n_transitions = 0;
                    accept.transitions = nullptr;
                    f.accept = current_state_idx;

                    TRANSITION t;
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
                s.transitions = &transitions[current_transition_idx];
                states[current_state_idx++] = s;

                TRANSITION t;
                t.type = CHAR;
                t.ch = postfix->items[i+j];
                t.next = current_state_idx;
                transitions[current_transition_idx++] = t;
            }

            STATE accept;
            accept.n_transitions = 0;
            accept.transitions = nullptr;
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
void combine_nfa(){}
void nfa_to_dfa(){}
void dfa_minimize(){}

void save_to_disk(){} //save minimized dfa to disk
void load_from_disk(){} //load minimized dfa from disk


// TODO redo from scratch on my own without AI
void _epsilon_closure(const uint32_t MAX_STATES, const STATE* states, uint32_t* state_set, uint32_t* n_set_states) {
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
            if (states[current].transitions[i].type == EPSILON)
                stack[stack_size++] = states[current].transitions[i].next;
        }
    }


    free(stack);
}

bool match(const NFA* nfa, const TRANSITION* transition, const ASCII_CHAR* byte) {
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
        _epsilon_closure(nfa->n_states, nfa->states, current_states,  &states_set_idx);
        for (uint32_t j = 0; j < states_set_idx; ++j) {
            for (uint8_t k = 0; k < nfa->states[current_states[j]].n_transitions; ++k) {
                if (match(nfa, &nfa->states[current_states[j]].transitions[k], &input[char_idx]))
                    next_states[next_idx++] = nfa->states[current_states[j]].transitions[k].next;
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

    _epsilon_closure(nfa->n_states, nfa->states, current_states,  &states_set_idx);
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