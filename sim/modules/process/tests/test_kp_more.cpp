// The kernel procedures closed after the first process wave: interrupt routing, event records,
// encapsulation flags, format print procedures, the op_prg_* utilities, subqueue reordering and
// the per-object state / state-variable lookups. Each case pins the behaviour the reference's own
// call sites describe, which the comments in kp.cpp cite by file and line.
#include <catch2/catch_test_macros.hpp>
#include <memory>
#include <string>
#include <vector>

#include "testnet.hpp"

using namespace netlab;
using namespace netlab::process;
using namespace netlab::process::kp;
using namespace netlab::process::testing;

namespace {
// A process that exposes two of its state variables by name, which is what op_pro_svar_get and
// op_ima_obj_svar_get resolve against.
class SvarModel final : public Process {
public:
    SvarModel() {
        def_.model = "svar";
        def_.initial = "idle";
        def_.states = {{"idle", false, "", "", ""}};
        def_.transitions = {{"idle", "idle", "", "", "t0"}};
        def_.intrpts.begsim = true;
    }
    const FsmDef& fsm() const override { return def_; }
    void bind(Binder&) override {}
    void* svar(std::string_view name) override {
        if (name == "passive") return &passive_;
        if (name == "group_address") return &group_address_;
        return nullptr;
    }
    int passive_ = 7;
    std::int64_t group_address_ = 0x0102030405;

private:
    FsmDef def_;
};
}  // namespace

TEST_CASE("op_sim_at_end, op_sim_anim, op_sim_base_time_get and op_sim_info_get") {
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    a->endsim = true;
    add_proc(net, "n", "a", "a");
    net.set_sim_attr("base time", AttrValue{1234.5});
    net.set_sim_attr("animation", AttrValue{std::int64_t{1}});
    net.set_sim_attr("output file name", AttrValue{std::string("run-7")});
    bool at_end_in_init = true, at_end_in_endsim = false, anim = false, info_ok = false;
    double base = 0;
    a->on_init = [&](Process&) {
        at_end_in_init = op_sim_at_end();
        anim = op_sim_anim();
        base = op_sim_base_time_get();
        info_ok = op_sim_info_get(SimInfo::OutputFileName).value_or("") == "run-7";
    };
    a->on_intrpt = [&](Process&, const Interrupt& in) {
        if (in.type == IntrptType::EndSim) at_end_in_endsim = op_sim_at_end();
    };
    REQUIRE(net.run_until(sec(1)));
    CHECK(!at_end_in_init);
    CHECK(at_end_in_endsim);
    CHECK(anim);
    CHECK(base == 1234.5);
    CHECK(info_ok);
    // Unset attributes: the reference's callers test a negative base time for "undefined".
    Network net2({.seed = 1});
    auto b = add_scripted(net2, "b");
    add_proc(net2, "n", "b", "b");
    double base2 = 0;
    bool anim2 = true, info_missing = false;
    b->on_init = [&](Process&) {
        base2 = op_sim_base_time_get();
        anim2 = op_sim_anim();
        info_missing = op_sim_info_get(SimInfo::OutputFileName).error() == KpError::NotFound;
    };
    REQUIRE(net2.run_until(sec(1)));
    CHECK(base2 < 0.0);
    CHECK(!anim2);
    CHECK(info_missing);
}

TEST_CASE("op_sim_info_get_dbl: a fixed elapsed time, and the executed events of a one-partition run") {
    // Three self interrupts and the begsim: by the third one, the kernel has executed the begsim
    // and the first two, and is executing the third.
    std::vector<double> events, elapsed;
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    add_proc(net, "n", "a", "a");
    a->on_init = [&](Process&) {
        for (double t : {1.0, 2.0, 3.0}) (void)op_intrpt_schedule_self(t, 0);
    };
    a->on_intrpt = [&](Process&, const Interrupt&) {
        events.push_back(op_sim_info_get_dbl(SimInfo::ExecutedEvents).value_or(-1.0));
        elapsed.push_back(op_sim_info_get_dbl(SimInfo::ElapsedTime).value_or(-1.0));
    };
    REQUIRE(net.run_until(sec(5)));
    REQUIRE(events.size() == 3);
    CHECK(events[1] == events[0] + 1.0);
    CHECK(events[2] == events[0] + 2.0);
    CHECK(elapsed == std::vector<double>{0.0, 0.0, 0.0});
    // With two partitions the count at the moment of a call depends on the threads: refused.
    Network net2({.seed = 1, .partitions = 2, .threads = 2});
    auto b = add_scripted(net2, "b");
    add_proc(net2, "n", "b", "b");
    KpError err = KpError::NotFound;
    b->on_init = [&](Process&) { err = op_sim_info_get_dbl(SimInfo::ExecutedEvents).error(); };
    REQUIRE(net2.run_until(sec(1)));
    CHECK(err == KpError::Unimplemented);
    // The string kind is not a number.
    Network net3({.seed = 1});
    auto c = add_scripted(net3, "c");
    add_proc(net3, "n", "c", "c");
    KpError err3 = KpError::NotFound;
    c->on_init = [&](Process&) { err3 = op_sim_info_get_dbl(SimInfo::OutputFileName).error(); };
    REQUIRE(net3.run_until(sec(1)));
    CHECK(err3 == KpError::InvalidArgument);
}

TEST_CASE("op_ev_state, op_ev_src_id and op_ev_ici read the event's own record") {
    Network net({.seed = 1});
    REQUIRE(net.formats().add(packet::FormatDef{"ic", {packet::FieldDef::real("value")}}));
    auto a = add_scripted(net, "a");
    const ObjId am = add_proc(net, "n", "a", "a");
    int state_object = 42;
    std::vector<int> failed;
    auto check = [&](bool c, int line) {
        if (!c) failed.push_back(line);
    };
#define check(c) check((c), __LINE__)
    Evhandle pending{}, cancelled{};
    a->on_init = [&](Process&) {
        auto ici = *op_ici_create("ic");
        REQUIRE(op_ici_attr_set_dbl(ici, "value", 2.5));
        REQUIRE(op_ici_install(ici));
        REQUIRE(op_ev_state_install(&state_object));
        pending = *op_intrpt_schedule_self(sec(1), 11);
        cancelled = *op_intrpt_schedule_self(sec(2), 12);
        // Still pending: the record is the envelope the kernel is carrying.
        check(*op_ev_state(pending) == &state_object);
        check(*op_ev_src_id(pending) == am);
        check(*op_ev_ici(pending) != nullptr);
        check(*op_ici_attr_get_dbl(**op_ev_ici(pending), "value") == 2.5);
        REQUIRE(op_ev_cancel(cancelled));
        check(op_ev_state(cancelled).error() == KpError::NotFound);
        check(op_ev_state(Evhandle{}).error() == KpError::InvalidHandle);
        REQUIRE(op_ici_install(std::nullopt));
        REQUIRE(op_ev_state_install(nullptr));
    };
    a->on_intrpt = [&](Process&, const Interrupt& in) {
        if (in.type != IntrptType::Self || in.code != 11) return;
        // Delivered: the record is the current interrupt, which is the reference's
        // `op_ev_state (op_ev_current ())` idiom.
        auto cur = *op_ev_current();
        check(*op_ev_state(cur) == &state_object);
        check(*op_ev_src_id(cur) == am);
        check(*op_ici_attr_get_dbl(**op_ev_ici(cur), "value") == 2.5);
        // And the handle the scheduler kept names the same event.
        check(*op_ev_state(pending) == &state_object);
    };
#undef check
    REQUIRE(net.run_until(sec(3)));
    INFO("failed check lines: " << [&] { std::string t; for (int l : failed) t += std::to_string(l) + " "; return t; }());
    CHECK(failed.empty());
}

TEST_CASE("op_ev_state of a forced interrupt, read through op_ev_current, is the state installed for it") {
    // The IP observer's idiom (ip/ip_observer.pr.c:314-316) and rrp_mgr's reading of it
    // (refport/ref/src/rrp_mgr.pr.c:267-270).
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    auto b = add_scripted(net, "b");
    (void)add_proc(net, "n", "a", "a");
    const ObjId bm = add_proc(net, "n", "b", "b");
    int state_object = 7;
    void* seen = nullptr;
    KpError other = KpError::NotFound;
    bool forced_ok = false;
    // From a self interrupt after begsim, so that b has left its initial state.
    a->on_init = [&](Process&) { REQUIRE(op_intrpt_schedule_self(ms(500), 1)); };
    a->on_intrpt = [&](Process&, const Interrupt& in) {
        if (in.type != IntrptType::Self) return;
        REQUIRE(op_ev_state_install(&state_object));
        forced_ok = op_intrpt_force_remote(-9001, bm).has_value();
        REQUIRE(op_ev_state_install(nullptr));
    };
    b->on_intrpt = [&](Process&, const Interrupt& in) {
        if (in.type != IntrptType::Remote) return;
        seen = op_ev_state(*op_ev_current()).value_or(nullptr);
        other = op_ev_state(Evhandle{}).error();
    };
    REQUIRE(net.run_until(sec(1)));
    CHECK(forced_ok);
    CHECK(seen == &state_object);
    CHECK(other == KpError::InvalidHandle);  // only the current event's own handle answers
}

TEST_CASE("op_intrpt_port_register and op_intrpt_type_register route to a child process") {
    // A process created with op_pro_create enters its own forced initial state on its first
    // invocation, so each child here is invoked once before the routed interrupts arrive.
    Network net({.seed = 1});
    auto src = add_scripted(net, "src");
    auto dst = add_scripted(net, "dst");
    auto child = add_scripted(net, "child");
    child->begsim = false;
    const ObjId sm = add_proc(net, "n", "src", "src");
    const ObjId dm = add_proc(net, "n", "dst", "dst");
    REQUIRE(net.add_stream(sm, dm, StreamAttrs{.src_index = 0, .dest_index = 0, .delay = ms(500)}));
    int root_stream = 0, child_stream = 0, root_remote = 0, child_remote = 0;
    bool bad_index = false, bad_process = false;
    dst->on_init = [&](Process&) {
        ProHandle kid = *op_pro_create("child", nullptr);
        REQUIRE(op_pro_invoke(kid, nullptr));
        REQUIRE(op_intrpt_port_register(OPC_PORT_TYPE_STRM, 0, kid));
        REQUIRE(op_intrpt_type_register(OPC_INTRPT_REMOTE, kid));
        bad_index = op_intrpt_port_register(OPC_PORT_TYPE_STRM, -1, kid).error() == KpError::InvalidArgument;
        bad_process = op_intrpt_type_register(OPC_INTRPT_REMOTE, ProHandle{}).error() == KpError::InvalidProcess;
    };
    dst->on_intrpt = [&](Process&, const Interrupt& in) {
        if (in.type == IntrptType::Stream) ++root_stream;
        if (in.type == IntrptType::Remote) ++root_remote;
    };
    child->on_intrpt = [&](Process&, const Interrupt& in) {
        if (in.type == IntrptType::Stream) ++child_stream;
        if (in.type == IntrptType::Remote) ++child_remote;
    };
    src->on_init = [&](Process&) {
        REQUIRE(op_pk_send(*op_pk_create(64), 0));
        REQUIRE(op_intrpt_schedule_remote(sec(1), 5, dm));
    };
    REQUIRE(net.run_until(sec(3)));
    CHECK(root_stream == 0);
    CHECK(child_stream == 1);
    CHECK(root_remote == 0);
    CHECK(child_remote == 1);
    CHECK(bad_index);
    CHECK(bad_process);

    // Deregistering puts the stream back on the root.
    Network net2({.seed = 1});
    auto src2 = add_scripted(net2, "src");
    auto dst2 = add_scripted(net2, "dst");
    auto child2 = add_scripted(net2, "child");
    child2->begsim = false;
    const ObjId sm2 = add_proc(net2, "n", "src", "src");
    const ObjId dm2 = add_proc(net2, "n", "dst", "dst");
    REQUIRE(net2.add_stream(sm2, dm2, StreamAttrs{.src_index = 0, .dest_index = 0, .delay = ms(500)}));
    int root2 = 0, kid2 = 0;
    bool dereg_ok = false, dereg_twice = false;
    dst2->on_init = [&](Process&) {
        ProHandle k = *op_pro_create("child", nullptr);
        REQUIRE(op_pro_invoke(k, nullptr));
        REQUIRE(op_intrpt_port_register(OPC_PORT_TYPE_STRM, 0, k));
        dereg_ok = op_intrpt_port_deregister(OPC_PORT_TYPE_STRM, 0).has_value();
        dereg_twice = op_intrpt_port_deregister(OPC_PORT_TYPE_STRM, 0).error() == KpError::NotFound;
    };
    dst2->on_intrpt = [&](Process&, const Interrupt& in) {
        if (in.type == IntrptType::Stream) ++root2;
    };
    child2->on_intrpt = [&](Process&, const Interrupt& in) {
        if (in.type == IntrptType::Stream) ++kid2;
    };
    src2->on_init = [&](Process&) { REQUIRE(op_pk_send(*op_pk_create(64), 0)); };
    REQUIRE(net2.run_until(sec(2)));
    CHECK(dereg_ok);
    CHECK(dereg_twice);
    CHECK(root2 == 1);
    CHECK(kid2 == 0);
}

TEST_CASE("op_pk_encap_flag_is_set looks through the encapsulation chain") {
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    add_proc(net, "n", "a", "a");
    std::vector<int> failed;
    auto check = [&](bool c, int line) {
        if (!c) failed.push_back(line);
    };
#define check(c) check((c), __LINE__)
    a->on_init = [&](Process&) {
        auto inner = *op_pk_create(64);
        // OMSC_RR_ENCAP_FLAG_INDEX is 25 (include/oms_rr.h:44); OMSC_BGUTIL is 31.
        check(!*op_pk_encap_flag_is_set(inner, 25));
        check(op_pk_encap_flag_set(inner, 25).has_value());
        check(*op_pk_encap_flag_is_set(inner, 25));
        check(!*op_pk_encap_flag_is_set(inner, 31));
        // A copy carries the flags with it.
        auto copy = *op_pk_copy(inner);
        check(*op_pk_encap_flag_is_set(copy, 25));
        // Set on the inner packet, asked of the outer: oms_rr.h:132-135 says both qualify.
        auto outer = *op_pk_create(32);
        check(op_pk_encap(outer, std::move(inner)).has_value());
        check(*op_pk_encap_flag_is_set(outer, 25));
        check(!*op_pk_encap_flag_is_set(outer, 31));
        // And set on the outer, the inner does not see it.
        check(op_pk_encap_flag_set(outer, 31).has_value());
        check(*op_pk_encap_flag_is_set(outer, 31));
        check(!*op_pk_encap_flag_is_set(**op_pk_encap_pk_access(outer), 31));
        check(op_pk_encap_flag_set(outer, 32).error() == KpError::InvalidArgument);
        check(op_pk_encap_flag_is_set(outer, -1).error() == KpError::InvalidArgument);
        check(op_pk_destroy(outer).has_value());
        check(op_pk_destroy(copy).has_value());
    };
#undef check
    REQUIRE(net.run_until(sec(1)));
    INFO("failed check lines: " << [&] { std::string t; for (int l : failed) t += std::to_string(l) + " "; return t; }());
    CHECK(failed.empty());
}

TEST_CASE("op_pk_format_print_proc_set and op_ici_format_print_proc_set render one field") {
    Network net({.seed = 1});
    REQUIRE(net.formats().add(packet::FormatDef{"hdr", {packet::FieldDef::uint_("src", 16)}}));
    REQUIRE(net.formats().add(packet::FormatDef{"ic", {packet::FieldDef::real("value")}}));
    auto a = add_scripted(net, "a");
    add_proc(net, "n", "a", "a");
    bool unknown_format = false, unknown_field = false;
    a->on_init = [&](Process&) {
        unknown_format = op_pk_format_print_proc_set("nope", "src", [](const packet::Value&) {
                             return std::string("x");
                         }).error() == KpError::InvalidFormat;
        unknown_field = op_pk_format_print_proc_set("hdr", "nope", [](const packet::Value&) {
                            return std::string("x");
                        }).error() == KpError::NotFound;
        REQUIRE(op_pk_format_print_proc_set("hdr", "src", [](const packet::Value& v) {
            return "src<" + std::to_string(std::get<0>(v)) + ">";
        }));
        REQUIRE(op_ici_format_print_proc_set("ic", "value", [](const packet::Value& v) {
            return "v<" + std::to_string(static_cast<int>(std::get<2>(v))) + ">";
        }));
        auto pk = *op_pk_create_fmt("hdr");
        REQUIRE(op_pk_nfd_set_int32(pk, "src", 7));
        REQUIRE(op_pk_print(pk));
        auto ici = *op_ici_create("ic");
        REQUIRE(op_ici_attr_set_dbl(ici, "value", 3.0));
        REQUIRE(op_ici_print(ici));
        REQUIRE(op_pk_destroy(pk));
    };
    REQUIRE(net.run_until(sec(1)));
    CHECK(unknown_format);
    CHECK(unknown_field);
    const auto logs = net.logs();
    bool saw_pk = false, saw_ici = false;
    for (const auto& l : logs) {
        if (l.find("src=src<7>") != std::string::npos) saw_pk = true;
        if (l.find("value=v<3>") != std::string::npos) saw_ici = true;
    }
    CHECK(saw_pk);
    CHECK(saw_ici);
}

TEST_CASE("op_prg_list_map, op_prg_insert_sorted, the memory pools and the locks") {
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    add_proc(net, "n", "a", "a");
    std::vector<int> failed;
    auto check = [&](bool c, int line) {
        if (!c) failed.push_back(line);
    };
#define check(c) check((c), __LINE__)
    a->on_init = [&](Process&) {
        int v[4] = {3, 1, 4, 1};
        auto l = op_prg_list_create();
        // op_prg_insert_sorted is our spelling of op_prg_list_insert_sorted and forwards to it.
        auto cmp = [](const void* x, const void* y) {
            const int a2 = *static_cast<const int*>(x), b2 = *static_cast<const int*>(y);
            return a2 < b2 ? -1 : (a2 > b2 ? 1 : 0);
        };
        for (int& e : v) check(op_prg_insert_sorted(*l, &e, cmp).has_value());
        check(op_prg_list_size(*l) == 4);
        check(*static_cast<int*>(*op_prg_list_access(*l, 0)) == 1);
        check(*static_cast<int*>(*op_prg_list_access(*l, 3)) == 4);
        // op_prg_list_map: fn(arg, element) for every element, over a snapshot.
        int sum = 0;
        check(op_prg_list_map(*l,
                              [](void* arg, void* elem) {
                                  *static_cast<int*>(arg) += *static_cast<int*>(elem);
                                  return 0;
                              },
                              &sum)
                  .has_value());
        check(sum == 9);
        check(op_prg_list_map(*l, nullptr, &sum).error() == KpError::InvalidArgument);

        // Pooled memory: a named size class, idempotent in its name.
        auto pmh = *op_prg_pmo_define("test fields", sizeof(double), 16);
        check(*op_prg_pmo_define("test fields", 1, 1) == pmh);
        check(op_prg_pmo_define("zero", 0, 1).error() == KpError::InvalidArgument);
        const std::size_t before = op_prg_pmo_live(pmh);
        void* block = op_prg_pmo_alloc(pmh);
        check(block != nullptr);
        check(*static_cast<double*>(block) == 0.0);  // zero-initialised
        check(op_prg_pmo_live(pmh) == before + 1);
        op_prg_mem_free(block);  // as rip/udp_dgram_sup.ex.c:92 frees a pooled block
        check(op_prg_pmo_alloc(PmoHandle{}) == nullptr);

        // Categorised memory: the category travels with the block, so dealloc needs only the block.
        auto cmh = *op_prg_cmo_define("test category");
        check(*op_prg_cmo_define("test category") == cmh);
        const std::size_t clive = op_prg_cmo_live(cmh);
        void* c1 = op_prg_cmo_alloc(cmh, 32);
        void* c2 = op_prg_cmo_alloc(cmh, 32);
        check(c1 != nullptr && c2 != nullptr && c1 != c2);
        check(op_prg_cmo_live(cmh) == clive + 2);
        op_prg_cmo_dealloc(c1);
        check(op_prg_cmo_live(cmh) == clive + 1);
        op_prg_cmo_dealloc(c2);
        check(op_prg_cmo_live(cmh) == clive);
        op_prg_cmo_dealloc(nullptr);  // tolerated
        check(op_prg_cmo_alloc(CmoHandle{}, 8) == nullptr);

        // Locks: recursive, so the one-time-setup idiom of ospf_pkt_sup.ex.c:44-75 nests safely.
        check(op_prg_mt_global_lock().has_value());
        check(op_prg_mt_global_lock().has_value());
        check(op_prg_mt_global_unlock().has_value());
        check(op_prg_mt_global_unlock().has_value());
        auto mu = *op_prg_mt_mutex_create();
        check(mu != nullptr);
        check(op_prg_mt_mutex_lock(*mu).has_value());
        check(op_prg_mt_mutex_lock(*mu).has_value());
        check(op_prg_mt_mutex_unlock(*mu).has_value());
        check(op_prg_mt_mutex_unlock(*mu).has_value());
    };
#undef check
    REQUIRE(net.run_until(sec(1)));
    INFO("failed check lines: " << [&] { std::string t; for (int l : failed) t += std::to_string(l) + " "; return t; }());
    CHECK(failed.empty());
}

TEST_CASE("the log KPs: a stamped entry, suppressed node name, and a severity change") {
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    add_proc(net, "n", "a", "a");
    int severity_after = -1;
    a->on_init = [&](Process&) {
        auto h = *op_prg_log_handle_create(0, "BGP", "Config");
        REQUIRE(op_prg_log_entry_write(h, "now"));
        REQUIRE(op_prg_log_entry_write_t(h, sec(5), "later"));
        REQUIRE(op_prg_log_entry_write_options(h, OPC_LOG_ENTRY_OPTION_NO_NODE, "anon"));
        REQUIRE(op_prg_log_entry_write_options(h, OPC_LOG_ENTRY_OPTION_NONE, "named"));
        REQUIRE(op_prg_log_handle_severity_set(h, 3));
        severity_after = h.severity;
    };
    REQUIRE(net.run_until(sec(1)));
    CHECK(severity_after == 3);
    const auto logs = net.logs();
    // The stamped entry sorts at its own time, which is after everything written at t = 0.
    std::size_t now_at = logs.size(), later_at = logs.size();
    bool anon_bare = false, named_prefixed = false;
    for (std::size_t i = 0; i < logs.size(); ++i) {
        if (logs[i].find("now") != std::string::npos) now_at = i;
        if (logs[i].find("later") != std::string::npos) later_at = i;
        if (logs[i] == "[BGP/Config] anon") anon_bare = true;
        if (logs[i] == "n.a [BGP/Config] named") named_prefixed = true;
    }
    CHECK(now_at < later_at);
    CHECK(anon_bare);
    CHECK(named_prefixed);
}

TEST_CASE("op_prg_odb_command_register makes a model's debugger command callable") {
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    add_proc(net, "n", "a", "a");
    int state = 5;
    bool empty_refused = false;
    a->on_init = [&](Process&) {
        REQUIRE(op_prg_odb_command_register("manet_tora", "manet_tora", "",
                                            [](std::string_view arg, void* s) {
                                                return static_cast<int>(arg.size()) + *static_cast<int*>(s);
                                            },
                                            &state));
        empty_refused = op_prg_odb_command_register("l", "", "", [](std::string_view, void*) { return 0; }, nullptr)
                            .error() == KpError::InvalidArgument;
    };
    REQUIRE(net.run_until(sec(1)));
    CHECK(empty_refused);
    CHECK(net.odb_commands() == std::vector<std::string>{"manet_tora"});
    CHECK(*net.run_odb_command("manet_tora", "abc") == 8);
    CHECK(net.run_odb_command("nope", "").error() == KpError::NotFound);
}

TEST_CASE("op_subq_priority_set and op_subq_sort reorder a subqueue without losing its timestamps") {
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    ModuleAttrs ma;
    ma.process_model = "a";
    ma.subqueues = 1;
    const ObjId node = *net.add_node("n");
    (void)*net.add_module(node, "q", ModuleKind::Queue, ma);
    std::vector<int> failed;
    auto check = [&](bool c, int line) {
        if (!c) failed.push_back(line);
    };
#define check(c) check((c), __LINE__)
    a->on_init = [&](Process&) {
        for (std::uint64_t bits : {300u, 100u, 200u}) {
            auto pk = *op_pk_create(bits);
            check(*op_subq_pk_insert(0, std::move(pk), OPC_QPOS_TAIL) == OPC_QINS_OK);
        }
        // Sorted ascending by size: a stable reorder of the three.
        check(op_subq_sort(0, [](const packet::Packet& x, const packet::Packet& y) {
                  const auto bx = x.size_bits(), by = y.size_bits();
                  return bx < by ? -1 : (bx > by ? 1 : 0);
              }).has_value());
        check((*op_subq_pk_access(0, 0))->size_bits() == 100);
        check((*op_subq_pk_access(0, 2))->size_bits() == 300);
        check(op_subq_sort(0, nullptr).error() == KpError::InvalidArgument);
        check(op_subq_sort(9, [](const packet::Packet&, const packet::Packet&) { return 0; }).error() ==
              KpError::InvalidSubqueue);
        // A priority rewritten in place does not move the entry; the insertion order stands.
        check(op_subq_priority_set(0, 0, 9.0).has_value());
        check((*op_subq_pk_access(0, 0))->size_bits() == 100);
        check(op_subq_priority_set(0, 7, 1.0).error() == KpError::InvalidArgument);
        check(op_subq_flush(0).has_value());
    };
#undef check
    REQUIRE(net.run_until(sec(1)));
    INFO("failed check lines: " << [&] { std::string t; for (int l : failed) t += std::to_string(l) + " "; return t; }());
    CHECK(failed.empty());
}

TEST_CASE("op_ima_obj_state_*, op_ima_obj_svar_get, op_pro_svar_get and the self-description") {
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    (void)net.models().add("svar", [] { return std::unique_ptr<Process>(std::make_unique<SvarModel>()); });
    const ObjId am = add_proc(net, "router", "a", "a");
    const ObjId node = *net.find_child(0, ObjType::Node, "router");
    ModuleAttrs mb;
    mb.process_model = "svar";
    const ObjId bm = *net.add_module(node, "ip", ModuleKind::Processor, mb);
    net.set_attr(node, "Vendor", AttrValue{std::string("an attribute, not a characteristic")});
    REQUIRE(net.set_selfdesc(node, {{"machine type", 0, "router"}, {"Vendor", 0, "Cisco Systems"}, {"Model Attributes", 4, "14.5.A"}}).has_value());
    REQUIRE(net.set_selfdesc(am, {}).error() == KpError::InvalidObject);
    net.set_attr(node, "x position", AttrValue{10.0});
    net.set_attr(node, "y position", AttrValue{-4.0});
    net.set_attr(node, "altitude", AttrValue{std::int64_t{3}});
    int owned = 99;
    std::vector<int> failed;
    auto check = [&](bool c, int line) {
        if (!c) failed.push_back(line);
    };
#define check(c) check((c), __LINE__)
    a->on_init = [&](Process&) {
        // One opaque pointer per topology object, read back by objid from another module.
        check(*op_ima_obj_state_get(bm) == nullptr);
        check(op_ima_obj_state_set(bm, &owned).has_value());
        check(*op_ima_obj_state_get(bm) == &owned);
        check(op_ima_obj_state_set(9999, &owned).error() == KpError::InvalidObject);
        check(op_ima_obj_state_get(9999).error() == KpError::InvalidObject);
        // A named state variable of another module's root process.
        check(*static_cast<int*>(*op_ima_obj_svar_get(bm, "passive")) == 7);
        check(*static_cast<std::int64_t*>(*op_ima_obj_svar_get(bm, "group_address")) == 0x0102030405);
        check(op_ima_obj_svar_get(bm, "nope").error() == KpError::NotFound);
        check(op_ima_obj_svar_get(am, "passive").error() == KpError::NotFound);  // Scripted exposes none
        // The same lookup addressed by process handle rather than by module objid.
        ProHandle kid = *op_pro_create("svar", nullptr);
        check(*static_cast<int*>(*op_pro_svar_get(kid, "passive")) == 7);
        check(op_pro_svar_get(kid, "nope").error() == KpError::NotFound);
        check(op_pro_svar_get(ProHandle{}, "x").error() == KpError::InvalidObject);
        // Self-description characteristics come from the node's self description, never from an
        // attribute, by exact name; a module's is refused rather than borrowed from its node.
        check(op_ima_obj_selfdesc_characteristic_get(node, "Vendor")->value == "Cisco Systems");
        check(op_ima_obj_selfdesc_characteristic_get(node, "Vendor")->comparator == 0);
        check(op_ima_obj_selfdesc_characteristic_get(node, "Model Attributes")->comparator == 4);
        check(op_ima_obj_selfdesc_characteristic_get(node, "vendor").error() == KpError::NotFound);
        check(op_ima_obj_selfdesc_characteristic_get(node, "System Object ID").error() == KpError::NotFound);
        check(op_ima_obj_selfdesc_characteristic_get(am, "Vendor").error() == KpError::Unimplemented);
        check(op_ima_obj_selfdesc_characteristic_get(9999, "Vendor").error() == KpError::InvalidObject);
        // Position: metres, inherited from the node.
        auto p = *op_ima_obj_pos_get(am);
        check(p.x == 10.0 && p.y == -4.0 && p.altitude == 3.0 && p.z == 3.0);
        check(p.latitude == 0.0 && p.longitude == 0.0);
        check(op_ima_obj_pos_get(9999).error() == KpError::InvalidObject);
    };
#undef check
    REQUIRE(net.run_until(sec(1)));
    INFO("failed check lines: " << [&] { std::string t; for (int l : failed) t += std::to_string(l) + " "; return t; }());
    CHECK(failed.empty());
}

TEST_CASE("op_sar_seg_bitrange_list_get: the ranges of each segment of two labelled packets") {
    // The kernel names a range's four properties (kernel_include/p_sr_type.h:45-54: LABEL,
    // STARTBIT, COUNT, PKSIZE) and its constructor's arguments (sar_prim_prototypes.h:39-41). The
    // values asserted are our reading of those names (sar.hpp, SarBitrange): 1000 bits inserted
    // under label 7 and 600 under label 0, taken off 400 bits at a time.
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    add_proc(net, "n", "a", "a");
    using R = std::vector<SarBitrange>;
    std::vector<R> got, got_bndry;
    std::vector<std::uint64_t> sizes;
    bool peek_same = false, not_a_segment_refused = false, reassembled = false;
    a->on_init = [&](Process&) {
        auto drain = [](unsigned options, std::vector<R>& out, std::vector<std::uint64_t>* bits) {
            auto buf = *op_sar_buf_create(SarBufType::Segment, options);
            REQUIRE(op_sar_segbuf_pk_insert(buf, *op_pk_create(1000), 7));
            REQUIRE(op_sar_segbuf_pk_insert(buf, *op_pk_create(600), 0));
            std::vector<packet::Packet> segs;
            int guard = 0;
            while (*op_sar_buf_size(buf) > 0 && ++guard < 10) {
                auto seg = *op_sar_srcbuf_seg_remove(buf, 400);
                out.push_back(*op_sar_seg_bitrange_list_get(seg));
                if (bits) bits->push_back(seg.size_bits());
                segs.push_back(std::move(seg));
            }
            return segs;
        };
        auto segs = drain(OPC_SAR_BUF_OPT_DEFAULT, got, &sizes);
        (void)drain(OPC_SAR_BUF_OPT_PK_BNDRY, got_bndry, nullptr);

        // A peek carries the ranges the removal that follows it does.
        auto buf = *op_sar_buf_create(SarBufType::Segment, OPC_SAR_BUF_OPT_DEFAULT);
        REQUIRE(op_sar_segbuf_pk_insert(buf, *op_pk_create(1000), 7));
        auto peek = *op_sar_seg_bitrange_list_get(*op_sar_srcbuf_seg_access(buf, 300));
        auto take = *op_sar_seg_bitrange_list_get(*op_sar_srcbuf_seg_remove(buf, 300));
        peek_same = peek == take && take == R{{7, 0, 300, 1000}};

        not_a_segment_refused = op_sar_seg_bitrange_list_get(*op_pk_create(64)).error() == KpError::InvalidArgument;

        // The label is beside the reassembly key and does not replace it: two packets under one
        // label of 0 still come back as two.
        auto rsm = *op_sar_buf_create(SarBufType::Reassembly, OPC_SAR_BUF_OPT_DEFAULT);
        for (const auto& s : segs) REQUIRE(op_sar_rsmbuf_seg_insert(rsm, s));
        reassembled = *op_sar_rsmbuf_pk_count(rsm) == 2;
        for (const R& r : got)
            for (const SarBitrange& b : r) REQUIRE(op_sar_bitrange_print(b));
    };
    REQUIRE(net.run_until(sec(1)));
    REQUIRE(got.size() == 4);
    CHECK(got[0] == R{{7, 0, 400, 1000}});
    CHECK(got[1] == R{{7, 400, 400, 1000}});
    // The third segment finishes the first packet and starts the second: two ranges, 400 bits.
    CHECK(got[2] == R{{7, 800, 200, 1000}, {0, 0, 200, 600}});
    CHECK(got[3] == R{{0, 200, 400, 600}});
    CHECK(sizes == std::vector<std::uint64_t>{400, 400, 400, 400});
    // With PK_BNDRY a segment stops at the packet's end: one range each, the third only 200 bits.
    REQUIRE(got_bndry.size() == 5);
    CHECK(got_bndry[2] == R{{7, 800, 200, 1000}});
    CHECK(got_bndry[3] == R{{0, 0, 400, 600}});
    CHECK(got_bndry[4] == R{{0, 400, 200, 600}});
    CHECK(peek_same);
    CHECK(not_a_segment_refused);
    CHECK(reassembled);
    std::size_t printed = 0;
    for (const std::string& l : net.logs())
        if (l.find("bitrange: label ") != std::string::npos) ++printed;
    CHECK(printed == 5);
}

TEST_CASE("op_sar_*: AAL5-style segmentation and reassembly of one PDU") {
    // `atm/ams_aal5_conn_v3.pr.c:247-290` inserts one CPCS PDU and drains it into cell payloads
    // until op_sar_buf_size reports zero; `:973-986` reassembles it with its fields intact.
    Network net({.seed = 1});
    REQUIRE(net.formats().add(
        packet::FormatDef{"pdu", {packet::FieldDef::uint_("uu", 8), packet::FieldDef::packet("payload")}}));
    auto a = add_scripted(net, "a");
    add_proc(net, "n", "a", "a");
    std::vector<int> failed;
    auto check = [&](bool c, int line) {
        if (!c) failed.push_back(line);
    };
#define check(c) check((c), __LINE__)
    a->on_init = [&](Process&) {
        auto seg_buf = *op_sar_buf_create(SarBufType::Segment, OPC_SAR_BUF_OPT_SEG_PAD);
        auto rsm_buf = *op_sar_buf_create(SarBufType::Reassembly, OPC_SAR_BUF_OPT_DEFAULT);
        REQUIRE(op_sar_buf_options_set(rsm_buf, OPC_SAR_BUF_OPT_FLUSH_TIMED | OPC_SAR_BUF_OPT_FLUSH_AUTO, 600.0));

        auto pdu = *op_pk_create_fmt("pdu");
        REQUIRE(op_pk_nfd_set_int32(pdu, "uu", 3));
        REQUIRE(op_pk_nfd_set_pkt(pdu, "payload", *op_pk_create(1000 - 8)));
        const auto pdu_id = pdu.id();
        const std::uint64_t pdu_bits = pdu.size_bits();
        check(pdu_bits == 1000);
        check(op_sar_segbuf_pk_insert(seg_buf, pdu, 0).has_value());
        check(*op_sar_buf_size(seg_buf) == 1000.0);

        // 384 bits is an ATM cell payload (AMSC_ATM_CELL_DATA_SIZE).
        std::vector<packet::Packet> cells;
        int guard = 0;
        while (*op_sar_buf_size(seg_buf) > 0 && ++guard < 10) {
            auto cell = *op_sar_srcbuf_seg_remove(seg_buf, 384);
            check(op_sar_pk_is_segment(cell));
            // SEG_PAD: every cell is a full payload, including the last.
            check(cell.size_bits() == 384);
            cells.push_back(std::move(cell));
        }
        check(cells.size() == 3);
        check(*op_sar_buf_size(seg_buf) == 0.0);
        check(op_sar_srcbuf_seg_remove(seg_buf, 384).error() == KpError::NotFound);

        // The PDU is only whole when the last cell has arrived.
        for (std::size_t i = 0; i < cells.size(); ++i) {
            check(op_sar_rsmbuf_seg_insert(rsm_buf, cells[i]).has_value());
            check(*op_sar_rsmbuf_pk_count(rsm_buf) == (i + 1 == cells.size() ? 1u : 0u));
        }
        auto back = *op_sar_rsmbuf_pk_remove(rsm_buf);
        check(back.id() == pdu_id);
        check(back.size_bits() == 1000);
        check(*op_pk_nfd_get_int32(back, "uu") == 3);
        check(*op_pk_nfd_is_set(back, "payload"));
        check(*op_sar_rsmbuf_pk_count(rsm_buf) == 0u);
        check(op_sar_rsmbuf_pk_remove(rsm_buf).error() == KpError::NotFound);

        // A destroyed buffer refuses every further call, even through a copy of the handle.
        auto copy = seg_buf;
        check(op_sar_buf_destroy(seg_buf).has_value());
        check(op_sar_buf_size(copy).error() == KpError::InvalidHandle);
        check(op_sar_buf_destroy(copy).error() == KpError::InvalidHandle);
        check(op_sar_buf_destroy(Sbhandle{}).error() == KpError::InvalidHandle);
        check(!op_sar_pk_is_segment(*op_pk_create(8)));
        check(op_sar_rsmbuf_seg_insert(rsm_buf, *op_pk_create(8)).error() == KpError::InvalidArgument);
        check(op_sar_buf_destroy(rsm_buf).has_value());
    };
#undef check
    REQUIRE(net.run_until(sec(1)));
    INFO("failed check lines: " << [&] { std::string t; for (int l : failed) t += std::to_string(l) + " "; return t; }());
    CHECK(failed.empty());
}

TEST_CASE("op_sar_*: a source buffer as a byte stream, with and without PK_BNDRY") {
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    add_proc(net, "n", "a", "a");
    std::vector<int> failed;
    auto check = [&](bool c, int line) {
        if (!c) failed.push_back(line);
    };
#define check(c) check((c), __LINE__)
    a->on_init = [&](Process&) {
        // Default: a segment packs across SDU boundaries, which is what a TCP retransmission
        // buffer needs (`tcp/tcp_conn_v3.pr.c:1618` holds many sends and cuts MSS-sized segments).
        auto una = *op_sar_buf_create(SarBufType::Segment, OPC_SAR_BUF_OPT_DEFAULT);
        for (int i = 0; i < 3; ++i) check(op_sar_segbuf_pk_insert(una, *op_pk_create(800), 0).has_value());
        check(*op_sar_buf_size(una) == 2400.0);
        // A peek leaves the buffer alone; the removal that follows yields the same bits.
        auto peek = *op_sar_srcbuf_seg_access(una, 1000);
        check(peek.size_bits() == 1000);  // no SEG_PAD, and 1000 bits are available
        check(*op_sar_buf_size(una) == 2400.0);
        auto seg = *op_sar_srcbuf_seg_remove(una, 1000);
        check(seg.size_bits() == 1000);
        check(*op_sar_buf_size(una) == 1400.0);
        // The tail is shorter than asked for and, without SEG_PAD, is charged only what it carries.
        auto rest = *op_sar_srcbuf_seg_remove(una, 4000);
        check(rest.size_bits() == 1400);
        check(*op_sar_buf_size(una) == 0.0);

        // op_sar_srcbuf_bits_flush discards from the head, and refuses more than is held.
        auto dup = *op_sar_buf_create(SarBufType::Segment, OPC_SAR_BUF_OPT_DEFAULT);
        for (int i = 0; i < 2; ++i) check(op_sar_segbuf_pk_insert(dup, *op_pk_create(800), 0).has_value());
        check(op_sar_srcbuf_bits_flush(dup, 0, 8 * 100).has_value());
        check(*op_sar_buf_size(dup) == 1600.0 - 800.0);
        check(op_sar_srcbuf_bits_flush(dup, 0, 0).has_value());
        check(op_sar_srcbuf_bits_flush(dup, 0, 10000).error() == KpError::InvalidArgument);
        check(*op_sar_buf_size(dup) == 800.0);  // the refusal discarded nothing
        check(op_sar_srcbuf_bits_flush(dup, 8, 16).error() == KpError::InvalidArgument);
        check(op_sar_srcbuf_bits_flush(dup, 0, 800).has_value());
        check(*op_sar_buf_size(dup) == 0.0);

        // PK_BNDRY: a segment stops at the SDU boundary however much was asked for.
        auto bnd = *op_sar_buf_create(SarBufType::Segment, OPC_SAR_BUF_OPT_PK_BNDRY);
        for (int i = 0; i < 3; ++i) check(op_sar_segbuf_pk_insert(bnd, *op_pk_create(800), 0).has_value());
        auto one = *op_sar_srcbuf_seg_remove(bnd, 4000);
        check(one.size_bits() == 800);
        check(*op_sar_buf_size(bnd) == 1600.0);

        check(op_sar_segbuf_pk_insert(bnd, *op_pk_create(8), 0).has_value());
        check(op_sar_srcbuf_seg_remove(bnd, 0).error() == KpError::InvalidArgument);
    };
#undef check
    REQUIRE(net.run_until(sec(1)));
    INFO("failed check lines: " << [&] { std::string t; for (int l : failed) t += std::to_string(l) + " "; return t; }());
    CHECK(failed.empty());
}

// Finding W65. The reference's kernel stamps every packet when it creates it, with the time and the
// creating module, so a packet nothing stamped reads its creation time; a segment is a packet the
// buffer creates when it is taken out, and carries that time; reassembling a whole segment returns
// the inserted packet with its own stamp. Each check names the case of the reference probe
// (sim/tools/opnet/probes/w65-pk-stamp/run.txt, 2026-12-31) whose answer it holds.
TEST_CASE("op_pk_stamp_time_get: a packet is stamped when it is created, as the reference's kernel does (W65)") {
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    add_proc(net, "n", "a", "a");
    std::vector<int> failed;
    auto check = [&](bool c, int line) {
        if (!c) failed.push_back(line);
    };
#define check(c) check((c), __LINE__)
    const SimTime t1 = SimTime::from_seconds(1.25), t2 = SimTime::from_seconds(2.5);
    ObjId me = kInvalidObjId;
    packet::Packet fresh, seg1;
    Sbhandle late{};
    a->on_init = [&](Process&) {
        me = *op_id_self();
        REQUIRE(op_intrpt_schedule_self(t1, 1));
        REQUIRE(op_intrpt_schedule_self(t2, 2));
    };
    a->on_intrpt = [&](Process&, const Interrupt& in) {
        if (in.type != IntrptType::Self) return;
        if (in.code == 1) {
            auto p = *op_pk_create(8000);
            // A1: never stamped, it reads its creation time and module.
            check(op_pk_stamp_time_get(p).value_or(SimTime{}) == t1);
            check(op_pk_stamp_mod_get(p).value_or(kInvalidObjId) == me);
            fresh = *op_pk_create(8000);
            check(op_pk_stamp(p).has_value());
            check(op_pk_stamp_time_get(p).value_or(SimTime{}) == t1);  // A3
            // A4: a copy keeps the stamp. UNVERIFIED in the reference: its probe copied at the
            // instant of the stamp, which cannot tell a kept stamp from a new one.
            auto cp = *op_pk_copy(p);
            check(op_pk_stamp_time_get(cp).value_or(SimTime{}) == t1);
            auto sb = *op_sar_buf_create(SarBufType::Segment, OPC_SAR_BUF_OPT_PK_BNDRY);
            check(op_sar_segbuf_pk_insert(sb, p, 0).has_value());
            auto q = *op_pk_create(8000);
            check(op_pk_stamp(q).has_value());
            check(op_sar_segbuf_pk_insert(sb, q, 0).has_value());
            seg1 = *op_sar_srcbuf_seg_remove(sb, 8000);
            check(op_pk_stamp_time_get(seg1).value_or(SimTime{}) == t1);  // B1
            check(op_pk_stamp_mod_get(seg1).value_or(kInvalidObjId) == me);
            auto part = *op_sar_srcbuf_seg_remove(sb, 3000);
            check(op_pk_stamp_time_get(part).value_or(SimTime{}) == t1);  // B2
            auto rsm = *op_sar_buf_create(SarBufType::Reassembly, OPC_SAR_BUF_OPT_DEFAULT);
            check(op_sar_rsmbuf_seg_insert(rsm, *op_pk_copy(seg1)).has_value());
            auto back = op_sar_rsmbuf_pk_remove(rsm);
            check(back.has_value() && op_pk_stamp_time_get(*back).value_or(SimTime{}) == t1);  // B3
            late = *op_sar_buf_create(SarBufType::Segment, OPC_SAR_BUF_OPT_PK_BNDRY);
            auto r = *op_pk_create(8000);
            check(op_pk_stamp(r).has_value());
            check(op_sar_segbuf_pk_insert(late, r, 0).has_value());
        } else if (in.code == 2) {
            // C1: created at 1.25 s and never stamped, it still reads 1.25 s, not the time now.
            check(op_pk_stamp_time_get(fresh).value_or(SimTime{}) == t1);
            // C2: a segment taken now carries its own time, not its packet's 1.25 s stamp.
            auto c2 = *op_sar_srcbuf_seg_remove(late, 8000);
            check(op_pk_stamp_time_get(c2).value_or(SimTime{}) == t2);
            // D1: the 1.25 s segment segmented again is a new segment, of now.
            auto sb2 = *op_sar_buf_create(SarBufType::Segment, OPC_SAR_BUF_OPT_PK_BNDRY);
            const auto bits = seg1.size_bits();
            const auto seg1_id = seg1.id();
            check(op_sar_segbuf_pk_insert(sb2, seg1, 0).has_value());
            auto d1 = *op_sar_srcbuf_seg_remove(sb2, bits);
            check(op_pk_stamp_time_get(d1).value_or(SimTime{}) == t2);
            // D2: reassembling it gives back the 1.25 s segment itself, with its own stamp.
            auto rsm2 = *op_sar_buf_create(SarBufType::Reassembly, OPC_SAR_BUF_OPT_DEFAULT);
            check(op_sar_rsmbuf_seg_insert(rsm2, d1).has_value());
            auto d3 = op_sar_rsmbuf_pk_remove(rsm2);
            check(d3.has_value() && d3->id() == seg1_id);
            check(d3.has_value() && op_pk_stamp_time_get(*d3).value_or(SimTime{}) == t1);
            check(!op_sar_rsmbuf_pk_remove(rsm2).has_value());  // D4
        }
    };
#undef check
    REQUIRE(net.run_until(sec(3)));
    INFO("failed check lines: " << [&] { std::string t; for (int l : failed) t += std::to_string(l) + " "; return t; }());
    CHECK(failed.empty());
}

TEST_CASE("op_sar_rsmbuf_pk_flush drops the SDUs a lost segment left incomplete") {
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    add_proc(net, "n", "a", "a");
    std::vector<int> failed;
    auto check = [&](bool c, int line) {
        if (!c) failed.push_back(line);
    };
#define check(c) check((c), __LINE__)
    a->on_init = [&](Process&) {
        auto seg_buf = *op_sar_buf_create(SarBufType::Segment, OPC_SAR_BUF_OPT_PK_BNDRY);
        auto rsm_buf = *op_sar_buf_create(SarBufType::Reassembly, OPC_SAR_BUF_OPT_DEFAULT);
        check(op_sar_segbuf_pk_insert(seg_buf, *op_pk_create(1000), 0).has_value());
        auto s0 = *op_sar_srcbuf_seg_remove(seg_buf, 384);
        auto s1 = *op_sar_srcbuf_seg_remove(seg_buf, 384);
        auto s2 = *op_sar_srcbuf_seg_remove(seg_buf, 384);
        // The middle segment is lost: the PDU never completes.
        check(op_sar_rsmbuf_seg_insert(rsm_buf, s0).has_value());
        check(op_sar_rsmbuf_seg_insert(rsm_buf, s2).has_value());
        check(*op_sar_rsmbuf_pk_count(rsm_buf) == 0u);
        check(*op_sar_buf_size(rsm_buf) == 384.0 + 232.0);
        // `atm/ams_aal34_conn_v3.pr.c:673` flushes with an age of zero, which drops every partial.
        check(*op_sar_rsmbuf_pk_flush(rsm_buf, 0.0) == 1u);
        check(*op_sar_buf_size(rsm_buf) == 0.0);
        check(*op_sar_rsmbuf_pk_flush(rsm_buf, 0.0) == 0u);
        // Replaying all three now rebuilds it.
        check(op_sar_rsmbuf_seg_insert(rsm_buf, s0).has_value());
        check(op_sar_rsmbuf_seg_insert(rsm_buf, s1).has_value());
        check(op_sar_rsmbuf_seg_insert(rsm_buf, s2).has_value());
        check(*op_sar_rsmbuf_pk_count(rsm_buf) == 1u);
        check((*op_sar_rsmbuf_pk_remove(rsm_buf)).size_bits() == 1000);
    };
#undef check
    REQUIRE(net.run_until(sec(1)));
    INFO("failed check lines: " << [&] { std::string t; for (int l : failed) t += std::to_string(l) + " "; return t; }());
    CHECK(failed.empty());
}

TEST_CASE("a network init runs once, after the declarers and before any begsim, and read_as reads as the module will") {
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    const ObjId am = add_proc(net, "n", "a", "a");
    const ObjId bm = add_proc(net, "n2", "b", "a");
    net.set_attr(am, "given", AttrValue{std::int64_t{5}});
    // A declarer writes a default the init must see.
    REQUIRE(net.models().add_declarer("a", [](Network& n, ObjId m) -> KpStatus {
        if (!n.attr_exists(m, "declared")) n.set_attr(m, "declared", AttrValue{std::string("yes")});
        return {};
    }));
    int begsims = 0, inits = 0, begsims_at_init = -1;
    std::string declared;
    std::int64_t given = 0;
    int nodes_seen = -1;
    KpError schedule_error = KpError::Unimplemented, after_start = KpError::Unimplemented;
    bool outside = false;
    a->on_init = [&](Process&) { ++begsims; };
    REQUIRE(net.models().add_network_init("test", [&](Network& n) -> KpStatus {
        ++inits;
        begsims_at_init = begsims;
        outside = op_ima_obj_attr_get_str(am, "declared").has_value();  // no module current: refused
        return n.read_as(am, [&] {
            declared = op_ima_obj_attr_get_str(am, "declared").value_or("");
            given = op_ima_obj_attr_get_int32(am, "given").value_or(0);
            nodes_seen = op_topo_object_count(ObjType::Node).value_or(-1);
            schedule_error = op_intrpt_schedule_self(ms(1), 1).error();
        });
    }));
    CHECK(net.models().add_network_init("test", [](Network&) -> KpStatus { return {}; }).error() == KpError::Duplicate);
    REQUIRE(net.run_until(sec(1)));
    after_start = net.read_as(bm, [] {}).error();
    CHECK(inits == 1);
    CHECK(begsims_at_init == 0);
    CHECK(begsims == 2);
    CHECK_FALSE(outside);
    CHECK(declared == "yes");
    CHECK(given == 5);
    CHECK(nodes_seen == 2);
    CHECK(schedule_error == KpError::NoContext);
    CHECK(after_start == KpError::Running);
}

TEST_CASE("begsim_order is the order the begin-simulation interrupts are delivered in") {
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    std::vector<ObjId> delivered;
    a->on_init = [&](Process&) { delivered.push_back(*op_id_self()); };
    const ObjId m0 = add_proc(net, "n0", "a", "a");
    const ObjId m1 = add_proc(net, "n1", "a", "a");
    const ObjId q1 = add_proc(net, "n1", "q", "a", 0, ModuleKind::Queue);
    const ObjId m2 = add_proc(net, "n2", "a", "a");
    // n2 first by node priority; then n0 and n1 by object id, n1's queue after every processor.
    net.set_attr(*net.find_child(0, ObjType::Node, "n2"), "priority", AttrValue{std::int64_t{3}});
    std::vector<ObjId> before;
    for (const ProcessorModule* m : net.begsim_order()) before.push_back(m->objid());
    REQUIRE(net.run_until(sec(1)));
    CHECK(before == std::vector<ObjId>{m2, m0, m1, q1});
    CHECK(delivered == before);
}

TEST_CASE("the MAC Addresses table takes entries before the run and only answers once frozen") {
    MacAddressTable t;
    REQUIRE(t.add({5, 10, true}));
    REQUIRE(t.add({2, 11, false}));
    CHECK(t.add({5, 12, true}).error() == KpError::InvalidArgument);  // an address twice
    CHECK(t.add({-1, 13, true}).error() == KpError::InvalidArgument);
    CHECK(t.entries().empty());  // nothing answers while it is being filled
    CHECK_FALSE(t.find(2).has_value());
    t.freeze();
    CHECK(t.add({7, 14, true}).error() == KpError::Running);
    REQUIRE(t.entries().size() == 2);
    CHECK(t.entries()[0] == MacAddressTable::Entry{2, 11, false});  // in address order
    CHECK(t.find(5)->module == 10);
    CHECK_FALSE(t.find(7).has_value());

    // A network's table is filled by its network initialisations and frozen by run_until after
    // the last of them, before the run.
    Network net(NetworkConfig{});
    bool open_during_init = false;
    const auto init = [&open_during_init](Network& n) -> KpStatus {
        open_during_init = !n.mac_addresses().frozen();
        return n.mac_addresses().add({3, kInvalidObjId, true});
    };
    REQUIRE(net.models().add_network_init("test: one address", init));
    CHECK_FALSE(net.mac_addresses().frozen());
    REQUIRE(net.run_until(SimTime::from_seconds(1)));
    CHECK(open_during_init);
    CHECK(net.mac_addresses().frozen());
    CHECK(net.mac_addresses().find(3).has_value());
}
