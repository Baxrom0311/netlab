#include "netlab/process/coverage.hpp"

#include <map>

namespace netlab::process {

std::string_view to_string(KpStatusKind k) {
    switch (k) {
        case KpStatusKind::Implemented: return "implemented";
        case KpStatusKind::Partial: return "partial";
        case KpStatusKind::Adapted: return "adapted";
        case KpStatusKind::Unimplemented: return "unimplemented";
    }
    return "?";
}

namespace {
using K = KpStatusKind;
constexpr K I = K::Implemented, P = K::Partial, A = K::Adapted, U = K::Unimplemented;

const std::vector<KpCoverageRow> kRows = {
    // kp (ours)
    {"kp", "op_kp_in_context", A, false, 0, "our addition: true inside an invocation on this thread"},
    {"kp", "op_kp_module", A, false, 0, "our addition: current ProcessorModule"},
    {"kp", "op_kp_network", A, false, 0, "our addition: current Network"},
    {"kp", "op_kp_module_of", A, false, 0, "our addition: module by objid"},
    // intrpt
    {"intrpt", "op_intrpt_type", I, true, 1023, ""},
    {"intrpt", "op_intrpt_code", I, true, 885, ""},
    {"intrpt", "op_intrpt_strm", I, true, 399, "WrongInterrupt unless stream/access"},
    {"intrpt", "op_intrpt_stat", I, true, 26, "WrongInterrupt unless stat"},
    {"intrpt", "op_intrpt_stat_value", A, false, 0, "our addition: value carried by the stat interrupt"},
    {"intrpt", "op_intrpt_source", I, true, 92, "module objid; node objid for fail/recover"},
    {"intrpt", "op_intrpt_ici", I, true, 467, "nullptr when none installed"},
    {"intrpt", "op_intrpt_ici_mut", A, false, 0,
     "our addition: the installer's live ICI during a synchronous delivery, for the force_remote status idiom"},
    {"intrpt", "op_intrpt_state_ptr_get", I, true, 36, ""},
    {"intrpt", "op_intrpt_schedule_self", I, true, 1278, "delivered to the scheduling process (child or root)"},
    {"intrpt", "op_intrpt_schedule_remote", I, true, 201, "cross-partition needs a stream/statwire link and delay >= lookahead"},
    {"intrpt", "op_intrpt_schedule_process", I, true, 284, ""},
    {"intrpt", "op_intrpt_schedule_call", I, true, 437, "runs as the scheduling process; no FSM transition; the ENDSIM marker is schedule_call_at_endsim"},
    {"intrpt", "op_intrpt_force_remote", I, true, 98, "nested; same partition only"},
    {"intrpt", "op_intrpt_disable", A, true, 32, "third argument (discard pending) ignored"},
    {"intrpt", "op_intrpt_priority_set", P, true, 0, "self interrupts only; any other type is refused by name (K72)"},
    {"intrpt", "op_intrpt_enable", I, true, 35, ""},
    {"intrpt", "op_intrpt_enable_all", I, true, 2, ""},
    {"intrpt", "op_intrpt_port_register", I, true, 31, "stream ports only (the only OPC_PORT_TYPE_* the library uses)"},
    {"intrpt", "op_intrpt_port_deregister", I, true, 2, ""},
    {"intrpt", "op_intrpt_type_register", I, true, 25, "a port registration wins over a type one"},
    {"intrpt", "op_intrpt_clear_self", I, true, 1, "cancels the pending self interrupts of the current process"},
    // ev
    {"ev", "op_ev_valid", I, true, 1037, "pending or executing; false once executed or cancelled (measured, K56)"},
    {"ev", "op_ev_pending", P, true, 329, "cross-partition: pending while the kernel can still revoke it"},
    {"ev", "op_ev_cancel", P, true, 631, "cross-partition: only while a cancellation can overtake the event"},
    {"ev", "op_ev_cancel_if_pending", I, true, 95, ""},
    {"ev", "op_ev_cancel_if_valid", I, false, 17, "our addition (OPNET has op_ev_cancel_if_pending)"},
    {"ev", "op_ev_time", I, true, 19, ""},
    {"ev", "op_ev_code", I, true, 2, ""},
    {"ev", "op_ev_type", I, true, 0, ""},
    {"ev", "op_ev_id", I, true, 4, ""},
    {"ev", "op_ev_equal", I, true, 16, ""},
    {"ev", "op_ev_current", I, true, 41, ""},
    {"ev", "op_ev_state_install", A, true, 156, "print procedure ignored; returns the previously installed pointer"},
    {"ev", "op_ev_state", I, true, 21, "the state installed when the event was scheduled"},
    {"ev", "op_ev_src_id", I, true, 2, ""},
    {"ev", "op_ev_ici", I, true, 12, "the ICI installed when the event was scheduled"},
    {"ev", "op_ev_id_str_get", I, true, 29, ""},
    {"ev", "op_ev_count", I, true, 2, "events executed by the kernel so far"},
    // pk
    {"pk", "op_pk_create", I, true, 45, "unformatted packet of a given size"},
    {"pk", "op_pk_create_fmt", I, true, 426, "format from Network::formats()"},
    {"pk", "op_pk_destroy", I, true, 1764, ""},
    {"pk", "op_pk_copy", I, true, 195, "new id; priority/stamp copied"},
    {"pk", "op_pk_id", I, true, 318, ""},
    {"pk", "op_pk_tree_id", A, true, 51, "parent id when cloned, else own id"},
    {"pk", "op_pk_id_str_get", I, true, 24, ""},
    {"pk", "op_pk_creation_time_get", I, true, 68, ""},
    {"pk", "op_pk_creation_mod_get", I, true, 9, ""},
    {"pk", "op_pk_total_size_get", I, true, 936, ""},
    {"pk", "op_pk_total_size_set", I, true, 119, "solves for the bulk; fails below the structural size"},
    {"pk", "op_pk_bulk_size_get", I, true, 5, ""},
    {"pk", "op_pk_bulk_size_set", I, true, 116, "added to the field sizes, not replacing them (K4)"},
    {"pk", "op_pk_format", I, true, 158, "empty string for unformatted"},
    {"pk", "op_pk_format_print_proc_set", I, true, 72, "per (format, field); op_pk_print renders through it"},
    {"pk", "op_pk_print", A, true, 47, "one line into the network log"},
    {"pk", "op_pk_nfd_set", I, true, 1535, "typed packet::Value"},
    {"pk", "op_pk_nfd_set_int32", I, true, 145, ""},
    {"pk", "op_pk_nfd_set_int64", I, true, 15, ""},
    {"pk", "op_pk_nfd_set_dbl", I, true, 6, ""},
    {"pk", "op_pk_nfd_set_objid", I, true, 6, ""},
    {"pk", "op_pk_nfd_set_pkt", I, true, 40, ""},
    {"pk", "op_pk_nfd_set_ptr", A, true, 41, "pointer stored in an unsigned field"},
    {"pk", "op_pk_nfd_get", I, true, 1154, ""},
    {"pk", "op_pk_nfd_get_int32", I, true, 132, ""},
    {"pk", "op_pk_nfd_get_int64", I, true, 33, ""},
    {"pk", "op_pk_nfd_get_dbl", I, true, 8, ""},
    {"pk", "op_pk_nfd_get_objid", I, true, 14, ""},
    {"pk", "op_pk_nfd_get_pkt", I, true, 28, "removes the nested packet from the field"},
    {"pk", "op_pk_nfd_get_ptr", A, true, 18, ""},
    {"pk", "op_pk_nfd_access_pkt", I, false, 0, "our addition: copy, field untouched"},
    {"pk", "op_pk_nfd_access", I, true, 644, ""},
    {"pk", "op_pk_nfd_is_set", A, true, 176, "true when the value differs from the field's default"},
    {"pk", "op_pk_nfd_exists", I, true, 11, ""},
    {"pk", "op_pk_nfd_strip", I, true, 2, "resets to the default value"},
    {"pk", "op_pk_nfd_size", I, true, 16, ""},
    {"pk", "op_pk_nfd_size_set", I, true, 29, "the packet's own size for a declared field, packet::Record::resize_at; the struct form of op_pk_fd_set sets it too"},
    {"pk", "op_pk_nfd_name_to_index", I, true, 71, ""},
    {"pk", "op_pk_nfd_type", I, true, 6, ""},
    {"pk", "op_pk_fd_type", I, true, 0, "the numbered form; no reference source calls it, the K6 probe does"},
    {"pk", "op_pk_fd_set", I, true, 155, "four-argument form creates numbered fields outside the format (K7)"},
    {"pk", "op_pk_fd_get", I, true, 94, ""},
    {"pk", "op_pk_fd_max_index", I, true, 33, "over the format's fields and the numbered ones (K7)"},
    {"pk", "op_pk_fd_size", I, true, 4, ""},
    {"pk", "op_pk_fd_size_set", A, false, 0, "our addition: op_pk_nfd_size_set by index, and a numbered field's size"},
    {"pk", "op_pk_fd_strip", I, true, 10, "deletes a numbered field outright (K7)"},
    {"pk", "op_pk_fd_is_set", A, true, 30, "for a numbered field the flag is its presence (K7)"},
    {"pk", "op_pk_encap", A, false, 0, "our name: OPNET encapsulates through a packet-type field"},
    {"pk", "op_pk_decap", A, false, 0, "our name (OPNET: op_pk_encap_pk_get)"},
    {"pk", "op_pk_encap_pk_get", I, true, 0, "removes and returns the payload (our op_pk_decap)"},
    {"pk", "op_pk_encap_pk_access", I, true, 41, ""},
    {"pk", "op_pk_encap_flag_set", I, true, 30, "bit index 0..31, on this layer"},
    {"pk", "op_pk_encap_flag_is_set", I, true, 153, "true for this layer or any it encapsulates, through the payload or a packet-valued field (oms_rr.h:132)"},
    {"pk", "op_pk_ici_set", I, true, 117, ""},
    {"pk", "op_pk_ici_get", I, true, 301, ""},
    {"pk", "op_pk_priority_set", I, true, 23, ""},
    {"pk", "op_pk_priority_get", A, true, 8, "our addition"},
    {"pk", "op_pk_stamp", I, true, 37, ""},
    {"pk", "op_pk_stamp_time_get", I, true, 53, ""},
    {"pk", "op_pk_stamp_mod_get", I, true, 1, ""},
    {"pk", "op_pk_send", I, true, 404, "stream delay; forced when the stream's method is forced"},
    {"pk", "op_pk_send_delayed", I, true, 69, "extra delay added to the stream delay"},
    {"pk", "op_pk_send_forced", I, true, 94, "nested invocation, same partition only"},
    {"pk", "op_pk_send_quiet", I, true, 10, "deposited without an interrupt"},
    {"pk", "op_pk_deliver", I, true, 36, "to any module's input stream"},
    {"pk", "op_pk_deliver_delayed", I, true, 48, ""},
    {"pk", "op_pk_deliver_forced", I, true, 5, ""},
    {"pk", "op_pk_deliver_quiet", I, true, 2, ""},
    {"pk", "op_pk_get", I, true, 396, ""},
    {"pk", "op_pk_name_to_index", I, true, 18, "field index in a registered format"},
    {"pk", "op_pk_nfd_access_read_only_ptr", I, true, 40, ""},
    {"pk", "op_pk_fd_set_int32", I, true, 62, "four-argument form carries the field size (K7)"},
    {"pk", "op_pk_fd_set_int64", I, true, 0, ""},
    {"pk", "op_pk_fd_set_dbl", I, true, 2, ""},
    {"pk", "op_pk_fd_set_objid", I, true, 0, ""},
    {"pk", "op_pk_fd_set_pkid", I, true, 4, ""},
    {"pk", "op_pk_fd_set_ptr", I, true, 57, "stored as an unsigned field; four-argument form (K7)"},
    {"pk", "op_pk_fd_set_info", I, true, 2, "stored as an unsigned field"},
    {"pk", "op_pk_fd_set_pkt", I, true, 12, ""},
    {"pk", "op_pk_fd_get_int32", I, true, 30, ""},
    {"pk", "op_pk_fd_get_int64", I, true, 0, ""},
    {"pk", "op_pk_fd_get_dbl", I, true, 1, ""},
    {"pk", "op_pk_fd_get_objid", I, true, 0, ""},
    {"pk", "op_pk_fd_get_pkid", I, true, 4, ""},
    {"pk", "op_pk_fd_get_ptr", I, true, 8, ""},
    {"pk", "op_pk_fd_set_struct", A, false, 0, "our name: the reference's op_pk_fd_set_ptr with its copy and deallocation procedures (K6): a packet::StructRef, charged the size given; the C shim's op_pk_fd_set_ptr"},
    {"pk", "op_pk_nfd_set_struct", A, false, 0, "our name: the same by name; the C shim's op_pk_nfd_set_ptr"},
    {"pk", "op_pk_fd_access_struct", A, false, 0, "our name: the stored block; for a write, the packet's own block first if another packet shares it (K6); the C shim's op_pk_fd_access_ptr and _read_only_ptr"},
    {"pk", "op_pk_nfd_access_struct", A, false, 0, "our name: the same by name; the C shim's op_pk_nfd_access and _read_only_ptr"},
    {"pk", "op_pk_fd_get_struct", A, false, 0, "our name: hands the stored block to the caller and strips the field, as the reference does (K6, measured); the C shim's op_pk_fd_get_ptr"},
    {"pk", "op_pk_nfd_get_struct", A, false, 0, "our name: the same by name; the C shim's op_pk_nfd_get_ptr"},
    {"pk", "op_pk_fd_get_pkt", I, true, 13, "removes the nested packet"},
    {"pk", "op_pk_fd_access_ptr", I, true, 31, ""},
    {"pk", "op_pk_fd_access_read_only_ptr", I, true, 34, "no const enforcement beyond the signature"},
    {"pk", "op_pk_bcast_unique", U, true, 4, "names one destination node for a broadcast the whole bus or cell receives (jammers/comm_station.pr.m, docsis_cm.pr.m); the kernel honours it in the transmission itself, which is netmodel's"},
    // strm
    {"strm", "op_strm_empty", I, true, 8, ""},
    {"strm", "op_strm_flush", I, true, 11, ""},
    {"strm", "op_strm_access", I, true, 0, "access interrupt at the source, nested"},
    {"strm", "op_strm_max_index_in", I, true, 4, "-1 when nothing is connected"},
    {"strm", "op_strm_max_index_out", I, true, 4, "-1 when nothing is connected"},
    // ici
    {"ici", "op_ici_create", I, true, 594,
     "Each attribute starts at the default its format declares, as the reference's .ic.m "
     "does. True only since 2026-12-18 (finding K1); before that every attribute started "
     "at zero."},
    {"ici", "op_ici_destroy", I, true, 653, ""},
    {"ici", "op_ici_install", I, true, 941, "stays installed for every later interrupt until replaced"},
    {"ici", "op_ici_attr_set", I, true, 2099, ""},
    {"ici", "op_ici_attr_set_int32", I, true, 113, ""},
    {"ici", "op_ici_attr_set_int64", I, true, 68, ""},
    {"ici", "op_ici_attr_set_dbl", I, true, 8, ""},
    {"ici", "op_ici_attr_set_ptr", A, true, 58, "pointer stored in an unsigned field"},
    {"ici", "op_ici_attr_set_str", I, false, 0, "our addition: OPNET sets ICI strings through op_ici_attr_set"},
    {"ici", "op_ici_attr_get", I, true, 1871,
     "An attribute nobody wrote reads SUCCESS with its declared default, or with the zero of "
     "its kind where the format declares none, as the reference's kernel does (finding K2, "
     "measured). The same for the typed getters below."},
    {"ici", "op_ici_attr_get_int32", I, true, 51, ""},
    {"ici", "op_ici_attr_get_int64", I, true, 56, ""},
    {"ici", "op_ici_attr_get_dbl", I, true, 16, ""},
    {"ici", "op_ici_attr_get_ptr", A, true, 49, ""},
    {"ici", "op_ici_attr_get_str", I, false, 0, "our addition"},
    {"ici", "op_ici_attr_exists", I, true, 92, ""},
    {"ici", "op_ici_format", I, true, 21, ""},
    {"ici", "op_ici_print", A, true, 21, "one line into the network log"},
    {"ici", "op_ici_id", U, true, 1, "packet::Ici carries no identity slot; adding one is a packet-module change for one call site"},
    {"ici", "op_ici_format_print_proc_set", I, true, 22, "per (format, attribute); op_ici_print renders through it"},
    // stat
    {"stat", "op_stat_reg", I, true, 2383, "local / global; dimensioned by index"},
    {"stat", "op_stat_write", I, true, 4030, "drives statistic wires"},
    {"stat", "op_stat_write_t", I, true, 137, ""},
    {"stat", "op_stat_scalar_write", I, true, 0, ""},
    {"stat", "op_stat_annotate", I, true, 349, ""},
    // NOT `implemented`: ours answers "the handle parses", the reference's answers "the user asked
    // for this statistic" and is the only way a model can ask (ip_dispatch.pr.c:11939-11946,
    // oms_dim_stat_support.ex.c:381-400). Findings U1 and K5, both VERIFIED and both blocked on a
    // design decision the register states in full.
    {"stat", "op_stat_valid", A, true, 288, "true for any handle that parses; \"requested\" is not a concept here (U1/K5)"},
    {"stat", "op_stat_local_read", I, true, 32, "OPC_DBL_INVALID before the first delivery; 0.0, and the level of a masked wire, under reference code (K89)"},
    {"stat", "op_stat_obj_reg", I, true, 109, "statistic owned by a topology object, not by the module"},
    {"stat", "op_stat_dim_size_get", A, true, 111, "declared dimension of a statistic; returns the number instead of writing through an int* (U5)"},
    {"stat", "op_stat_obj_dim_size_get", A, true, 3, "the same for one object, local declarations only, as the reference's does (U5)"},
    {"stat", "op_stat_rename", I, true, 82, "sets a display name; the registration name stays the series key"},
    {"stat", "op_stat_read", I, false, 1, "our addition: last value written to our own statistic"},
    // sim
    {"sim", "op_sim_time", I, true, 3636, "SimTime (picoseconds)"},
    {"sim", "op_sim_time_sec", A, false, 0, "our addition: seconds as double"},
    {"sim", "op_sim_end", I, true, 1367, "interrupts after end time + end lookahead are dropped, then endsim"},
    {"sim", "op_sim_message", I, true, 71, "network log"},
    {"sim", "op_sim_error", I, true, 136, "abort ends the simulation; others log/report"},
    {"sim", "op_sim_debug", A, true, 336, "SimE_Debug, as a Network flag rather than a -debug option; off by default"},
    {"sim", "op_sim_at_end", I, true, 2, "endsim phase or the termination blocks"},
    {"sim", "op_sim_info_get", A, true, 17, "OPC_SIM_INFO_OUTPUT_FILE_NAME, from the simulation attribute of that name; the numeric kinds are op_sim_info_get_dbl"},
    {"sim", "op_sim_info_get_dbl", A, false, 0, "our addition: the numeric kinds of op_sim_info_get. ELAPSED_TIME is the fixed 0.0 (no run reads the wall clock); EXECUTED_EVENTS the kernel's count, Unimplemented with more than one partition, as the reference's parallel kernel refuses its event counts"},
    {"sim", "op_sim_base_time_get", I, true, 2, "`base time` simulation attribute; negative when unset"},
    {"sim", "op_sim_anim", I, true, 33, "`animation` simulation attribute"},
    // prg
    {"prg", "op_prg_list_create", I, true, 1818, "kp::List of void* elements"},
    {"prg", "op_prg_list_init", I, true, 316, ""},
    {"prg", "op_prg_list_size", I, true, 4743, ""},
    {"prg", "op_prg_list_insert", I, true, 2125, "OPC_LISTPOS_HEAD/TAIL or index"},
    {"prg", "op_prg_list_access", I, true, 3735, ""},
    {"prg", "op_prg_list_remove", I, true, 1802, ""},
    {"prg", "op_prg_list_free", A, true, 405, "this KP's own List: removes every element and frees none, unlike the kernel's, which frees them (prg_list_funcs.h:31-32, \"prg_list_clear (X, prg_mem_free) is equivalent to prg_list_free\"). The C op_prg_list_free every reference caller uses (refport opnet_c_shim.cpp, prg_list_free) frees them: finding K20"},
    {"prg", "op_prg_list_insert_sorted", I, true, 94, ""},
    {"prg", "op_prg_list_sort", I, true, 58, "stable"},
    {"prg", "op_prg_list_elem_find", A, true, 86, "pointer identity"},
    {"prg", "op_prg_list_elems_copy", I, true, 79, ""},
    {"prg", "op_prg_list_map", I, true, 3, "over a snapshot, so the callback may unlink what it is handed"},
    {"prg", "op_prg_mem_alloc", I, true, 3438, "zero-initialised"},
    {"prg", "op_prg_mem_free", I, true, 4333, ""},
    {"prg", "op_prg_mem_copy", I, true, 451, ""},
    {"prg", "op_prg_mem_copy_create", I, true, 285, ""},
    {"prg", "op_prg_str_decomp", I, true, 86, ""},
    {"prg", "op_prg_random_gen_create", A, true, 2, "seeded rng::Rng independent of the process stream"},
    {"prg", "op_prg_random_integer_gen", I, true, 2, ""},
    {"prg", "op_prg_log_handle_create", I, true, 291, ""},
    {"prg", "op_prg_log_entry_write", I, true, 1038, "network log"},
    {"prg", "op_prg_log_entry_write_t", I, true, 2, "the entry is stamped at the given time"},
    {"prg", "op_prg_log_entry_write_options", A, true, 12, "only NO_NODE changes the line: our entry keeps time and event outside its text"},
    {"prg", "op_prg_log_handle_severity_set", I, true, 29, ""},
    {"prg", "op_prg_odb_print_major", A, true, 4966, "network log"},
    {"prg", "op_prg_odb_print_minor", A, true, 3428, "network log"},
    {"prg", "op_prg_odb_ltrace_active", A, true, 3648, "debug mode AND the label is enabled in Network; no interactive debugger to set it"},
    {"prg", "op_prg_odb_trace_active", A, true, 184, "debug mode AND Network's global event-trace flag"},
    {"prg", "op_prg_odb_pktrace_active", A, true, 15, "true for packets with tracing enabled"},
    {"prg", "op_prg_odb_bkpt", A, true, 56, "no-op"},
    {"prg", "op_prg_odb_command_register", A, true, 3, "registered network-wide; Network::run_odb_command calls it, we have no interactive debugger"},
    {"prg", "op_prg_pmo_define", A, true, 431, "a named size class over our allocator, not a separate heap; redefining a name returns the same handle"},
    {"prg", "op_prg_pmo_live", A, false, 0, "our addition: live blocks of a pool"},
    {"prg", "op_prg_cmo_live", A, false, 0, "our addition: live blocks of a category"},
    {"prg", "op_prg_pmo_alloc", A, true, 620, "zeroed block of the pool size; freed with op_prg_mem_free, as the reference frees it"},
    {"prg", "op_prg_cmo_define", A, true, 6, "a named category over our allocator"},
    {"prg", "op_prg_cmo_alloc", A, true, 133, "the category travels in a header before the block"},
    {"prg", "op_prg_cmo_dealloc", I, true, 50, "takes the block, not the handle"},
    {"prg", "op_prg_gdf_read", A, true, 20, "one string per record line; '#' and blank lines dropped, measured against models/std/eigrp/eigrp_metric_compute_support.gdf. Returns a vector, not a List*. The one-argument form opens the name as given. A second form takes a search path in place of mod_dirs, and the C shim gives it ref/data first, then the working directory; a bare name is tried as .gdf, then .csv (kp.hpp; .gdf before .csv is our choice, not measured)"},
    {"prg", "op_prg_insert_sorted", I, false, 1, "our name (OPNET: op_prg_list_insert_sorted), which it forwards to"},
    {"prg", "op_prg_mt_global_lock", I, true, 4, "recursive"},
    {"prg", "op_prg_mt_global_unlock", I, true, 4, ""},
    {"prg", "op_prg_mem_realloc", I, true, 5, ""},
    {"prg", "op_prg_mt_mutex_create", I, true, 4, "recursive; owned by the shared_ptr returned"},
    {"prg", "op_prg_mt_mutex_lock", I, true, 19, ""},
    {"prg", "op_prg_mt_mutex_unlock", I, true, 4, ""},
    // ima
    {"ima", "op_ima_obj_attr_get", I, true, 5715, "typed overloads; AttrStore interface"},
    {"ima", "op_ima_obj_attr_get_dbl", I, true, 140, ""},
    {"ima", "op_ima_obj_attr_get_int32", I, true, 308, ""},
    {"ima", "op_ima_obj_attr_get_str", I, true, 344, ""},
    {"ima", "op_ima_obj_attr_get_objid", I, true, 162, ""},
    {"ima", "op_ima_obj_attr_get_toggle", I, true, 57, "enabled/disabled/true/false/yes/no or integer"},
    {"ima", "op_ima_obj_attr_set", I, true, 234, ""},
    {"ima", "op_ima_obj_attr_set_dbl", I, true, 6, ""},
    {"ima", "op_ima_obj_attr_set_str", I, true, 4, ""},
    {"ima", "op_ima_obj_attr_exists", I, true, 243, ""},
    {"ima", "op_ima_sim_attr_get", I, true, 273, ""},
    {"ima", "op_ima_sim_attr_get_int32", I, true, 6, ""},
    {"ima", "op_ima_sim_attr_get_str", I, true, 2, ""},
    {"ima", "op_ima_sim_attr_exists", I, true, 209, ""},
    {"ima", "op_ima_obj_hname_get", I, true, 16, "node.module"},
    {"ima", "op_ima_obj_pos_get", A, true, 66, "from the position attributes of the object or an ancestor; x/y/z are metres, no geocentric transform. The C prototype in refport answers the reference's six results instead (finding K84)"},
    {"ima", "op_ima_obj_pos_notification_register", U, true, 2, "nothing moves a process-module object, so no callback could ever fire"},
    {"ima", "op_ima_obj_command", A, true, 3, "a command the transmitter's process model declares (FsmDef::commands) arrives as a forced remote interrupt; \"abort\" on a bus transmitter channel is the one declared"},
    {"ima", "op_ima_obj_event_notify", U, true, 7, "notifies a transceiver channel of an event; no model here takes one"},
    {"ima", "op_ima_obj_state_get", I, true, 25, "one opaque pointer per topology object, not owned"},
    {"ima", "op_ima_obj_state_set", I, true, 24, ""},
    {"ima", "op_ima_obj_svar_get", A, true, 30, "the model exposes its own state variables (Process::svar); the reference resolves them from its symbol table"},
    {"ima", "op_ima_obj_selfdesc_characteristic_get", A, true, 13, "the node model's self description (Network::set_selfdesc); answers value and comparator, the refport shim maps the comparator to the type out-parameter; a non-node object is refused"},
    {"ima", "op_ima_sim_attr_get_dbl", I, true, 1, ""},
    {"ima", "op_ima_obj_attr_get_color", U, true, 12, "objects carry no colour"},
    // id / topo
    {"id", "op_id_self", I, true, 939, ""},
    {"id", "op_id_parent", I, false, 19, "our addition (OPNET: op_topo_parent)"},
    {"id", "op_id_to_type", I, true, 68, ""},
    {"id", "op_id_from_name", I, true, 30, ""},
    {"id", "op_id_check", A, true, 7, "true if the id names an object"},
    {"topo", "op_topo_parent", I, true, 998, ""},
    {"topo", "op_topo_child", I, true, 1725, ""},
    {"topo", "op_topo_child_count", I, true, 607, ""},
    {"topo", "op_topo_assoc", I, true, 585, "any object, any type or meta type; point-to-point links and transceivers since K43"},
    {"topo", "op_topo_assoc_count", I, true, 321, ""},
    {"topo", "op_topo_connect", A, true, 100, "far end of a stream/statwire seen from a module"},
    {"topo", "op_topo_connect_count", A, true, 41, ""},
    {"topo", "op_topo_object", I, true, 55, ""},
    {"topo", "op_topo_object_count", I, true, 62, ""},
    // pro
    {"pro", "op_pro_create", I, true, 317, "parent = creating process"},
    {"pro", "op_pro_invoke", I, true, 781, "direct, nested; same partition"},
    {"pro", "op_pro_destroy", I, true, 222, "deferred until the invocation unwinds; root cannot be destroyed"},
    {"pro", "op_pro_destroy_options", A, true, 4, "options ignored"},
    {"pro", "op_pro_self", I, true, 782, ""},
    {"pro", "op_pro_id", I, true, 509, ""},
    {"pro", "op_pro_parent", I, true, 117, ""},
    {"pro", "op_pro_root", I, true, 5, ""},
    {"pro", "op_pro_valid", P, true, 304, "false for processes of another partition"},
    {"pro", "op_pro_equal", I, true, 5, ""},
    {"pro", "op_pro_invoker", I, true, 175, "mode: direct / indirect"},
    {"pro", "op_pro_argmem_access", I, true, 486, ""},
    {"pro", "op_pro_parmem_access", I, true, 162, ""},
    {"pro", "op_pro_modmem_install", I, true, 27, ""},
    {"pro", "op_pro_modmem_access", I, true, 111, ""},
    {"pro", "op_pro_mod_objid", I, true, 4, ""},
    {"pro", "op_pro_tag_set", I, true, 79, ""},
    {"pro", "op_pro_svar_get", A, true, 2, "see op_ima_obj_svar_get"},
    {"pro", "op_pro_registry_register", A, false, 0, "our addition (OPNET uses oms_pr_process_register)"},
    {"pro", "op_pro_registry_attr_set", A, false, 0, "our addition (OPNET uses oms_pr_attr_set)"},
    {"pro", "op_pro_registry_attr_get", A, false, 0, "our addition (OPNET uses oms_pr_attr_get)"},
    {"pro", "op_pro_registry_discover", A, false, 0, "our addition (OPNET uses oms_pr_process_discover); ordered by handle"},
    // dist
    {"dist", "op_dist_load", A, true, 45, "OPNET names and argument order; an unknown name falls back to constant(arg0) (N7). `scripted` never reaches it: op_dist_load_from_string routes the file form, as oms_dist_load_from_string:298-310 does"},
    {"dist", "op_dist_load_from_string", A, false, 0, "our name (OPNET: oms_dist_load_from_string); parses \"name (a, b)\" and the \"scripted (file)\" form"},
    {"dist", "op_dist_scaled_load_from_string", I, false, 0, "our name (OPNET: oms_dist_scaled_load_from_string); scales arg0, and arg1 for uniform/uniform_int (N5)"},
    {"dist", "op_dist_outcome", I, true, 51, "per-process stream"},
    {"dist", "op_dist_uniform", I, true, 218, ""},
    {"dist", "op_dist_exponential", I, true, 3, ""},
    {"dist", "op_dist_unload", A, true, 3, "no-op"},
    {"dist", "op_dist_qwait_est", A, true, 20, "OPNET's own name, not ours: op_kp_cover.h:312-315 defines it as op_dist_qwait_estimate(..., OPC_TRUE, 0.0, handle), and :319 aliases op_dist_qwait_mg1_est to it"},
    {"dist", "op_dist_qwait_estimate", A, true, 2, "ported from oms_bgutil_qwait_estimate (oms_bgutil.ex.c:9340-9719), which is this procedure with the routed-bgutil arms added; those arms are the ones this takes the static-only side of. Takes no sim context, as the kernel's does not. Refuses a non-advancing inter-arrival instead of spinning"},
    {"dist", "op_dist_qwait_gg1_handle_create", A, true, 6, "returns the handle by value (p_dist_type.h:58-71); refuses a null callback, leaving the handle at SIMC_DIST_QWAIT_HANDLE_INVALID. op_dist_qwait_mg1_handle_create is absent: it has no call site in the library, and the kernel supplies the exponential inter-arrival sampler it does not take"},
    // subq / q
    {"subq", "op_subq_pk_insert", I, true, 48, "HEAD/TAIL/PRIO/index; capacities; returns OPC_QINS_FAIL"},
    {"subq", "op_subq_pk_remove", I, true, 78, ""},
    {"subq", "op_subq_pk_access", I, true, 50, ""},
    {"subq", "op_subq_empty", I, true, 92, ""},
    {"subq", "op_subq_flush", I, true, 2, ""},
    {"subq", "op_subq_stat", I, true, 66, "all OPC_QSTAT_* kinds"},
    {"subq", "op_subq_priority_set", I, false, 0, "our name: rewrites an enqueued priority without moving the entry"},
    {"subq", "op_subq_sort", I, true, 0, "stable; insertion times stay with their entries"},
    {"q", "op_q_empty", I, true, 13, ""},
    {"q", "op_q_flush", I, true, 0, ""},
    {"q", "op_q_stat", I, true, 3, "aggregated over subqueues"},
    {"q", "op_q_insert_time", I, true, 7, "time the packet was last taken into a subqueue"},
    {"q", "op_q_wait_time", I, true, 7, "now - insert time"},
    // declared-only
    {"sar", "op_sar_buf_create", A, true, 171, "the handle owns the buffer (shared_ptr), not a kernel table index"},
    {"sar", "op_sar_buf_destroy", I, true, 120, "empties it and marks it dead, so a stale handle fails"},
    {"sar", "op_sar_buf_options_set", I, true, 16, "adds options; the timeout is in seconds"},
    {"sar", "op_sar_buf_size", I, true, 234, "bits still held"},
    {"sar", "op_sar_pk_is_segment", I, true, 67, "true for a packet of the segment format"},
    {"sar", "op_sar_segbuf_pk_insert", I, true, 70, "id 0 means the packet's own id"},
    {"sar", "op_sar_seg_bitrange_list_get", A, true, 2, "a vector of (label, start bit, count, packet size), one per packet the segment took bits from; what each value is in the kernel is our reading of its property names"},
    {"sar", "op_sar_bitrange_print", A, true, 2, "one log line with the four numbers; the kernel's own layout is not readable"},
    {"sar", "op_sar_srcbuf_seg_remove", A, true, 107, "our segment layout: the pieces it covers, and the SDU on the segment that starts it"},
    {"sar", "op_sar_srcbuf_seg_access", A, true, 12, "as op_sar_srcbuf_seg_remove, leaving the buffer untouched"},
    {"sar", "op_sar_srcbuf_bits_flush", A, true, 20, "(first_bit, num_bits) as sar_prim_prototypes.h:117 names them; a non-zero first_bit is refused, and no library call site passes one"},
    {"sar", "op_sar_rsmbuf_seg_insert", I, true, 90, "credits bits per SDU; a lost segment never completes one"},
    {"sar", "op_sar_rsmbuf_pk_remove", I, true, 82, "completion order"},
    {"sar", "op_sar_rsmbuf_pk_count", I, true, 80, ""},
    {"sar", "op_sar_rsmbuf_pk_flush", I, true, 10, "drops the incomplete SDUs at least that old; 0 drops all"},
    {"anim", "op_anim_macro_create", A, true, 9, "the reference's own kernel built without animation: op_kp_cover.h:182 defines it as (OPC_ANIM_ID_NIL), which it returns; this product has no animation subsystem. Decided 2026-12-23, with the C entry points of every op_anim_* in refport (src/opnet_c_shim.cpp)"},
    {"anim", "op_anim_macro_close", A, true, 9, "does nothing, as op_kp_cover.h:184 defines it without animation"},
    {"apptrack", "op_apptrack_create", U, true, 1, "the ACE application-tracking layer (include/apptrack.h), which this product has no part of. As with op_anim_macro_create, the reference's !OPD_SUPPORT_APPTRACK build prescribes (OPC_NIL) here and OPC_COMPCODE_FAILURE for the rest (op_kp_cover.h:266-280)"},
    {"apptrack", "op_apptrack_destroy", U, true, 1, "as op_apptrack_create"},
    {"radio", "op_radio_txch_rxgroup_get", A, true, 2, "the group of a RATXCH object as the radio medium installed on the network keeps it (Network::set_radio_service; wireless::WirelessShared); a vector here, an array the caller frees in the C shim"},
    {"radio", "op_radio_txch_rxgroup_set", I, true, 2, "replaces the group until the medium next recomputes its groups"},
    {"rte", "op_rte_topo_print", U, true, 1, "prints a routing topology map object, which this module has no type for"},
    {"tbl", "op_tbl_modulation_get", U, true, 10, "modulation curves belong to netmodel"},
    {"tbl", "op_tbl_pat_gain", U, true, 8, "antenna pattern gain belongs to netmodel"},
    {"td", "op_td_get_dbl", A, true, 3, "packet::Attrs::tda, which the radio receiver fills when it hands a reception up; an attribute it does not set (latitude, longitude, geocentric positions, antenna pointing, modulation and code objects) answers NotFound"},
    {"td", "op_td_get_int", A, true, 12, "as op_td_get_dbl, truncated"},
    {"td", "op_td_is_set", I, true, 0, "whether the radio receiver set the attribute"},
    {"td", "op_td_set_dbl", A, false, 0, "our addition: writes packet::Attrs::tda, as the radio receiver does"},
    {"td", "op_td_set_int", A, false, 0, "our addition, as op_td_set_dbl"},
    // esys: refused by name (issue #249). No caller and no esys module anywhere in the studied installation.
    {"esys", "op_esys_interface_value_get", U, true, 0, "refused: the External System Interface needs an esys module and a co-simulation, and this product has neither"},
    {"esys", "op_esys_interface_value_set", U, true, 0, "as op_esys_interface_value_get"},
    {"esys", "op_esys_interface_array_get", U, true, 0, "as op_esys_interface_value_get"},
    {"esys", "op_esys_interface_array_set", U, true, 0, "as op_esys_interface_value_get"},
    {"esys", "op_esys_interface_vector_get", U, true, 0, "as op_esys_interface_value_get"},
    {"esys", "op_esys_interface_vector_set", U, true, 0, "as op_esys_interface_value_get"},
    {"esys", "op_intrpt_esys_interface", U, true, 0, "as op_esys_interface_value_get; no interrupt of an esys type is ever delivered"},
};
}  // namespace

const std::vector<KpCoverageRow>& kp_coverage() { return kRows; }

std::string kp_coverage_markdown() {
    std::map<KpStatusKind, int> counts;
    for (const auto& r : kRows) ++counts[r.status];
    std::string out;
    out += "# Kernel Procedure coverage (netlab::process::kp)\n\n";
    out += "Generated by `netlab_process_kpcov` from `sim/modules/process/src/coverage.cpp`; "
           "`netlab_process_tests` fails when this file is stale.\n\n";
    out += "Status: **implemented** = same name and observable semantics; **adapted** = C++-shaped signature or a "
           "documented difference; **partial** = common cases only; **unimplemented** = declared, returns "
           "`KpError::Unimplemented`.\n\n";
    out += "| status | count |\n|---|---|\n";
    for (K k : {I, A, P, U}) out += "| " + std::string(to_string(k)) + " | " + std::to_string(counts[k]) + " |\n";
    out += "| total | " + std::to_string(kRows.size()) + " |\n\n";
    out += "Provenance (so that name fidelity is not taken on trust): `kernel name` is yes when the simulation "
           "kernel of the studied installation exports that name (704 of them); `model uses` counts the call sites "
           "in the shipped model library. A procedure that is not a kernel name is ours, and its note says so.\n\n";
    out += "| family | procedure | status | kernel name | model uses | note |\n|---|---|---|---|---|---|\n";
    for (const auto& r : kRows) {
        out += "| " + std::string(r.family) + " | `" + std::string(r.name) + "` | " + std::string(to_string(r.status)) +
               " | " + std::string(r.kernel_name ? "yes" : "no") + " | " + std::to_string(r.install_uses) + " | " +
               std::string(r.note) + " |\n";
    }
    out += "\n## The External System Interface: refused by name\n\n";
    out += "The seven `esys` rows above are a refusal, not a backlog (issue #249, decided 2026-12-22). "
           "`op_esys_interface_*` is OPNET's External System Interface, the kernel's door to co-simulated software "
           "and what SITL is built on. On the reference side six are macros over `prim_esys_interface_*` at "
           "`op_kp_cover.h:332-341`, prototyped in `esys_prim_prototypes.h` with the types `Esys_Interface` and "
           "`Esys_Compcode`, and the seventh, `op_intrpt_esys_interface()` at `op_kp_cover.h:652`, is how a process "
           "learns which interface an event arrived from:\n\n";
    out += "| procedure | reference prototype |\n|---|---|\n";
    out += "| `op_esys_interface_value_get` | `Esys_Compcode (Esys_Interface, void* value, int index)` |\n";
    out += "| `op_esys_interface_value_set` | `Evhandle (Esys_Interface, double schedule_time, ...)` |\n";
    out += "| `op_esys_interface_array_get` | `Esys_Compcode (Esys_Interface, void* array, int start_offset)` |\n";
    out += "| `op_esys_interface_array_set` | `Evhandle (Esys_Interface, double schedule_time, void* array, int start_offset)` |\n";
    out += "| `op_esys_interface_vector_get` | `Esys_Compcode (Esys_Interface, SimT_Vvec_Vector, int offset)` |\n";
    out += "| `op_esys_interface_vector_set` | `Evhandle (Esys_Interface, double schedule_time, SimT_Vvec_Vector, int start_offset)` |\n";
    out += "| `op_intrpt_esys_interface` | `Esys_Interface ()` |\n\n";
    out += "**Why refused and not implemented.** Nothing in the studied installation uses it: the count, the "
           "commands that produce it and the date are in `sim/docs/process.md`, section 13.1. With no caller there is "
           "no behaviour to match and nothing to measure an implementation against, and the far side of the "
           "interface is a co-simulator this product does not have.\n\n";
    out += "**Where the refusal is.** Each door the family could come in by answers with its name: the seven "
           "procedures here return `KpError::Unimplemented`; the C surface in `sim/modules/refport/include/opnet.h` "
           "declares the seven and the shim aborts naming the one called; `sim/tools/opnet/nodelib_import.py` stops "
           "on a node model that holds an esys module; and the model JSON reader refuses a module of kind `esys` "
           "by that name. No interrupt of an esys type is ever delivered, because no esys module can be loaded.\n";
    return out;
}

}  // namespace netlab::process
