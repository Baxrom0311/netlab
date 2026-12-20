/* opnet_fsm.h -- the FSM macros a generated .pr.c is written against, WIRED TO OUR ENGINE.
 *
 * PROVENANCE. This file is NOT copied from OPNET Modeler. Like include/opnet.h beside it, the
 * NAMES and the CALL SHAPES are the reference's and were read off its own generated sources:
 * 22 FSM_* spellings across the 172 .pr.c files of ~/opnet_std/std, with the arity of every one
 * settled by counting arguments at all 7,000-odd call sites (FSM_TRANSIT_FORCE 9 at 527 sites,
 * FSM_CASE_TRANSIT 10 at 1404, FSM_TRANSIT_ONLY 11 at 48, and so on). The TEXT and, much more
 * importantly, what each one expands to are ours.
 *
 * WHAT THE REFERENCE'S MACROS DO, as read off the generated code
 * -------------------------------------------------------------
 * A .pr.c is one C function per process model whose control flow IS the state machine. The
 * state block carries `_op_current_block`; the function opens with `switch (_op_current_block)`
 * (FSM_BLOCK_SWITCH); each state contributes two case labels, 2*i for its enter executives and
 * 2*i+1 for its exit executives. That numbering is pinned by the generated code itself: an
 * unforced state's enter block ends in `FSM_EXIT (2*i+1, model)`, and all 172 files set an EVEN
 * `*init_block_ptr`. An unforced state returns to the kernel after its enter executives and the
 * next interrupt resumes at 2*i+1; a forced state falls straight from its enter executives into
 * its exit executives, its condition chain and a `goto` to the target's enter label. The
 * condition chain is FSM_INIT_COND / FSM_TEST_COND / FSM_DFLT_COND, which between them compute
 * the ordinal of the FIRST TRUE condition, and FSM_TRANSIT_SWITCH switches on that ordinal.
 *
 * WHAT OURS DO INSTEAD, AND WHY
 * -----------------------------
 * `netlab::process::FsmEngine` already runs that algorithm - enter, block if unforced, exit,
 * conditions in declaration order with `default` last, transition executive, enter the target,
 * repeat while forced - from a table, and it is the engine every other model in this product
 * runs on. The question a port answers is whether the engine and the generated form agree, so
 * the table stays the authority on WHERE THE MACHINE GOES and the generated code stays the
 * authority on WHAT EACH STATE DOES.
 *
 * Until PR #200 these macros cut the generated function into a BLOCK DISPATCHER - one call per
 * phase, with the engine deciding the next - and dropped the generated `goto`s entirely. That
 * cost one thing, and the measurement said how much: a generated model's TEMPORARY VARIABLES are
 * C locals of its one function, so in the reference they live for a whole invocation and a
 * forced chain crossing several states shares them. One call per phase is one C frame per phase,
 * and a temporary written while leaving state A is gone when state B is entered in the same
 * invocation. In 75 of the reference's 172 generated models, 474 reads in all, the last earlier
 * write is in a different state (sim/tools/opnet/pr_temp_scope.py).
 *
 * So the step is now A WHOLE INVOCATION, which is the unit the reference's own kernel uses, and
 * these macros hand the within-invocation sequencing back to the generated code's `goto`s:
 *
 *   the engine asks for          the generated code runs, in ONE call and ONE C frame
 *   -----------------------------------------------------------------------------------------
 *   block 2*i, state i's         unforced: enter execs, then returns (FSM_EXIT)
 *   enter executives             forced:   enter execs, exit execs, condition chain, the chosen
 *                                          transition's executive, then `goto` the target's
 *                                          enter label and keep going
 *   block 2*i+1, state i's       exit execs, condition chain, the chosen transition's
 *   exit executives              executive, then `goto` the target's enter label and keep going
 *                                until some unforced state's enter executives return
 *
 * which is, line for line, what the reference's kernel gets when it invokes a process. Each
 * invocation is one C frame again, so every temporary the generated code writes in one state of
 * a chain is still there in the next.
 *
 * WHAT THE ENGINE IS NOW, AND THE PRICE OF IT
 * -------------------------------------------
 * Between the blocks of one invocation the engine is no longer the driver. It is the CHECKER
 * there, and the checks are the whole reason the trade is acceptable:
 *
 *   * op_netlab_fsm_select asks the ENGINE which transition to take. The engine runs its own
 *     `choose` over its own table, reading the generated chain's condition values through the
 *     bound conditions, and answers with the ordinal of the case the generated switch must jump
 *     to. The generated code does not pick; it is told.
 *   * op_netlab_fsm_transit then reports the state the generated code is about to `goto`, and
 *     that is checked against the state the engine's table sends it to. #200 made that check and
 *     it is kept, because it is what keeps the engine honest once it is no longer driving: a
 *     disagreement between the table and the generated text fails the process instead of being
 *     averaged out. It is also the stop lever - it answers 0 when the chain must not continue,
 *     which is how the engine's forced-step limit still bites a chain built from `goto`s.
 *   * op_netlab_fsm_enter / op_netlab_fsm_exit report every phase as it starts, and the engine
 *     refuses one it is not at, one that follows the invocation's blocking state, and an
 *     invocation that returns without blocking in an unforced state at all.
 *
 * What is given up is real and is not hidden: within one invocation the order of the executives
 * is the generated code's, and if its `goto`s were wrong the engine would learn of it only from
 * the reports above rather than by refusing to make the call.
 *
 * This header must stay compilable by a C compiler: no C++ in it.
 */

#ifndef NETLAB_OPNET_FSM_H_INCL_
#define NETLAB_OPNET_FSM_H_INCL_

#if defined(__cplusplus)
extern "C" {
#endif

/* ------------------------------------------------------------------------------------------
 * The driver. Implemented in src/refport_fsm.cpp over netlab::process::FsmEngine; a generated
 * .pr.c reaches it only through the macros below.
 * ---------------------------------------------------------------------------------------- */

/* Which block to run now. The engine sets it before every call into a generated model. */
extern int  op_netlab_fsm_block   (void);
/* First statement of a state's enter/exit block: says which phase actually started, so that a
 * block the engine asked for and the generated code does not have is an error rather than a
 * silent no-op. */
extern void op_netlab_fsm_enter   (int state_index, const char* state_name);
extern void op_netlab_fsm_exit    (int state_index, const char* state_name);
/* The condition chain. `first` restarts it (FSM_INIT_COND); the default is always true and its
 * ordinal is the one after the last tested condition. */
extern void op_netlab_fsm_cond    (int first, int truth);
extern void op_netlab_fsm_dflt    (void);
extern void op_netlab_fsm_logic   (const char* state_name);
/* Which case of the generated transition switch to take: the ENGINE's answer, from the engine's
 * own table and the condition values the chain above recorded, numbered the way the generated
 * cases are (the default one past the last tested condition). -1 when the engine's table admits
 * no transition at all, which matches no case and ends the invocation. */
extern int  op_netlab_fsm_select  (void);
/* The state the generated code is about to `goto`, checked against the one the engine's table
 * sends it to. Answers non-zero to go on and 0 to stop the chain and return, which is what lets
 * the engine stop a runaway `goto` loop and what reports a disagreement. */
extern int  op_netlab_fsm_transit (int to_state_index);
/* A state with no outgoing transitions (the reference's deliberate dead ends). Asks the engine
 * for a transition it has not got, so the process fails with FsmErrc::NoTransition at the point
 * the generated code reaches the dead end rather than one invocation later. */
extern void op_netlab_fsm_missing (const char* state_name);
/* The state-variable block as the GENERATED CODE computed it, from
 * op_sim_context_ptr()->_op_mod_state_ptr. Checked against the block the driver allocated for
 * this process, which is the one assertion that the binding of state variables is right: get it
 * wrong and a model reads another process's state and nothing else notices. */
extern void op_netlab_fsm_sv      (void* sv);
/* The state-variable block of the process currently running a generated model, or NULL. This is
 * what op_sim_context_ptr()->_op_mod_state_ptr has to be while a .pr.c runs, because
 * FIN_PREAMBLE_CODE casts it to the model's own <model>_state. */
extern void* op_netlab_sv_current (void);

/* The three Vos_* names every .pr.c calls to allocate its state block are declared in opnet.h,
 * next to the kernel procedures. src/refport_fsm.cpp defines them: a .pr.c cannot run without
 * them, so they are the one group that stopped being an abort when the FSM driver arrived.
 */

/* ------------------------------------------------------------------------------------------
 * FSM_SYS_STATE: what the generated <model>_state struct begins with. Only three members are
 * ever named by generated code: `_op_current_block` (172 sites, in _op_<model>_alloc),
 * `_op_current_state` (172, all inside `#if defined (OPD_ALLOW_ODB)`, which is off here) and
 * `_op_last_line_passed` (344, all inside the `#if !defined (VOSD_NO_FIN)` block that defines
 * BIN/BOUT - and VOSD_NO_FIN is defined below, so none of them is reached).
 *
 * `_op_current_block` is written by _op_<model>_alloc and then not read by us: the engine owns
 * where the machine is, and hands the block to run through op_netlab_fsm_block. It is kept
 * because the generated code assigns it, and the driver reads it once, to learn the model's
 * initial block.
 * ---------------------------------------------------------------------------------------- */
#define FSM_SYS_STATE                                                                              \
    int         _op_current_block;                                                                 \
    const char* _op_current_state;

/* VOSD_NO_FIN drops the generated per-line tracing: the `enum { _op_block_origin = __LINE__ };`
 * at file scope, the `int _op_block_origin = 0;` inside each entry point that shadows it, and
 * the BIN/BOUT redefinitions that are the only readers of _op_last_line_passed. It is the
 * reference's own switch for this - every one of those three is already inside
 * `#if !defined (VOSD_NO_FIN)` in the generated text - and without it a .pr.c cannot meet this
 * project's warning bar: the file-scope enumerator and the function-local int of the same name
 * are a -Wshadow error, and the int is then also unused. */
#define VOSD_NO_FIN

/* ------------------------------------------------------------------------------------------
 * The machine.
 *
 * `break;` in front of every case label is what keeps -Wimplicit-fallthrough (which -Wextra
 * turns on) satisfied. Every block ends in a `return` or a `goto`, so each of those breaks is
 * unreachable in practice - except the one after a FSM_TRANSIT_SWITCH, where the compiler cannot
 * see that the engine only ever hands out an ordinal the switch has a case for. That path leaves
 * the block switch and returns without the invocation ever having blocked, which the engine
 * reports as FsmErrc::ChainBroken.
 *
 * The `goto` labels the reference emits (state0_enter_exec and friends) ARE EMITTED, and the
 * transition macros jump to them, which is what makes an invocation one C frame. That is safe
 * for the whole corpus rather than for this one file: across all 172 generated models every
 * label a FSM_STATE_ENTER_* names is the target of at least one FSM_CASE_TRANSIT,
 * FSM_TRANSIT_FORCE or FSM_TRANSIT_ONLY, no label is emitted twice, and no transition names a
 * label that is not emitted - so -Wunused-label has nothing to say about any of them, and the
 * generator's choice of the _NOLABEL spelling is exactly "no transition targets this state".
 * ---------------------------------------------------------------------------------------- */

/* FSM_ENTER opens the machine, after the temporary-variable declarations. It hands the driver
 * the `op_sv_ptr` that FIN_MT computed a few lines above it, which is both the check described
 * at op_netlab_fsm_sv and the reason a model with no state variables compiles: such a model
 * still declares and assigns op_sv_ptr, and -Wall's -Wunused-but-set-variable refuses it
 * otherwise. 5 of the 172 .pr.c files declare no state variables and are in that position. */
#define FSM_ENTER(_model)                       op_netlab_fsm_sv ((void*) op_sv_ptr);
#define FSM_ENTER_NO_VARS(_model)               op_netlab_fsm_sv ((void*) op_sv_ptr);
#define FSM_BLOCK_SWITCH                        switch (op_netlab_fsm_block ())

#define FSM_STATE_ENTER_FORCED(_i, _name, _label, _trace)                                          \
    break;                                                                                         \
    case (2 * (_i)):                                                                               \
    _label:                                                                                        \
        op_netlab_fsm_enter ((_i), (_name));
#define FSM_STATE_ENTER_FORCED_NOLABEL(_i, _name, _trace)                                          \
    break;                                                                                         \
    case (2 * (_i)):                                                                               \
        op_netlab_fsm_enter ((_i), (_name));
#define FSM_STATE_ENTER_UNFORCED(_i, _name, _label, _trace)                                        \
    break;                                                                                         \
    case (2 * (_i)):                                                                               \
    _label:                                                                                        \
        op_netlab_fsm_enter ((_i), (_name));
#define FSM_STATE_ENTER_UNFORCED_NOLABEL(_i, _name, _trace)                                        \
    break;                                                                                         \
    case (2 * (_i)):                                                                               \
        op_netlab_fsm_enter ((_i), (_name));

/* An unforced state's exit executives are a resume point and get their own case label; a forced
 * state's are reached by falling through from its enter executives, as the generated text does,
 * so they get only the marker. */
#define FSM_STATE_EXIT_UNFORCED(_i, _name, _trace)                                                 \
    break;                                                                                         \
    case (2 * (_i) + 1):                                                                           \
        op_netlab_fsm_exit ((_i), (_name));
#define FSM_STATE_EXIT_FORCED(_i, _name, _trace)                                                   \
    op_netlab_fsm_exit ((_i), (_name));

/* Leaving the invocation. The reference's argument is the block to resume at; here the engine
 * knows where the machine is, so it is discarded. Both uses of the macro - blocking after an
 * unforced state's enter executives, and the fall-out after the block switch - are a return, and
 * they are told apart by whether the engine saw an unforced state entered: the second does not
 * reach one, and the engine refuses the invocation. */
#define FSM_EXIT(_block, _model)                 return;

/* The condition chain. ((expr) ? 1 : 0) rather than (expr) because a condition may be a pointer
 * or a floating-point comparison and -Wconversion would refuse the narrowing. */
#define FSM_INIT_COND(_cond)                     op_netlab_fsm_cond (1, ((_cond)) ? 1 : 0);
#define FSM_TEST_COND(_cond)                     op_netlab_fsm_cond (0, ((_cond)) ? 1 : 0);
#define FSM_DFLT_COND                            op_netlab_fsm_dflt ();
#define FSM_TEST_LOGIC(_state)                   op_netlab_fsm_logic ((_state));

/* The three transition macros all have the same shape now: run the transition's executive, tell
 * the engine where the generated code is going, and `goto` there if the engine agrees. The
 * `goto` is the point of the whole arrangement - it is what keeps one invocation in one C frame,
 * and so what keeps the model's temporary variables alive across a forced chain. */
#define FSM_TRANSIT_SWITCH                       switch (op_netlab_fsm_select ())
#define FSM_CASE_TRANSIT(_case, _to, _label, _exec, _cond_s, _exec_s, _from_s, _to_s, _tr, _trace)  \
    case (_case):                                                                                  \
        { _exec }                                                                                  \
        if (op_netlab_fsm_transit ((_to)) == 0) return;                                            \
        goto _label;

/* The single unconditional transition of a state that has one. The engine is not asked to select
 * here, because there is nothing to select between; it is still asked to agree, which is what
 * applies its forced-step limit to a chain the generated `goto`s are walking by themselves. */
#define FSM_TRANSIT_FORCE(_to, _label, _exec, _cond_s, _exec_s, _from_s, _to_s, _tr, _trace)        \
    { _exec }                                                                                      \
    if (op_netlab_fsm_transit ((_to)) == 0) return;                                                \
    goto _label;

/* The single CONDITIONAL transition of a state that has one and no default: the condition is
 * reported like any other, and taken only if it is the one the engine selects. */
#define FSM_TRANSIT_ONLY(_cond, _to, _label, _exec, _from, _cond_s, _exec_s, _from_s, _to_s, _tr,   \
                         _trace)                                                                   \
    op_netlab_fsm_cond (1, ((_cond)) ? 1 : 0);                                                     \
    op_netlab_fsm_logic ((_from_s));                                                               \
    if (op_netlab_fsm_select () == 0)                                                               \
        {                                                                                          \
        { _exec }                                                                                  \
        if (op_netlab_fsm_transit ((_to)) != 0) goto _label;                                       \
        }                                                                                          \
    return;

#define FSM_TRANSIT_MISSING(_state)                                                                \
    op_netlab_fsm_missing ((_state));                                                              \
    return;

/* Profiling brackets: the reference pairs an "in" with an "out" around every executive and every
 * condition chain, naming a section. Nothing here profiles, and the bodies between them are
 * ordinary compound statements, so both are empty. */
#define FSM_PROFILE_SECTION_IN(_name, _tag)
#define FSM_PROFILE_SECTION_OUT(_tag)

#if defined(__cplusplus)
} /* extern "C" */
#endif

#endif /* NETLAB_OPNET_FSM_H_INCL_ */
