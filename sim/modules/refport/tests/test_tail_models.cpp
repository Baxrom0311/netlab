// The reference process models that each complete one or two devices of the library, compiled
// into this product and run through its kernel (src/refport_tail_models.cpp).
//
// PROVENANCE: ours. Nothing here is copied from the reference. What each case asserts is what the
// reference's generated file says must hold, and the line numbers name where in OUR copy
// (ref/src/<model>.pr.c, ten lines on from the generated file's own numbering).
//
// Several of these are configuration objects with one state, and the cases say so: such a model
// is run and what it publishes is read back, and nothing is claimed about traffic.
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"
#include "tail_c_probe.h"

#include <fcntl.h>
#include <unistd.h>

using namespace netlab;
using namespace netlab::process;

namespace {

struct Arrival {
    std::int64_t ns = 0;
    std::int64_t bits = 0;
    bool jammer_flag = false;
    int strm = 0;  // the Catcher's input stream
    bool operator==(const Arrival&) const = default;
};
std::ostream& operator<<(std::ostream& os, const Arrival& a) {
    return os << "{" << a.ns << " ns, " << a.bits << " bits, flag " << a.jammer_flag << ", strm " << a.strm
              << "}";
}

// What stands where a device's transmitter would: it takes each packet off stream 0, records it,
// and -- as a transmitter's busy statistic does -- writes a 1 on its own "busy" statistic and a 0
// one transmission time later, at `g_rate` bits per second. One instance per run.
std::vector<Arrival> g_arrivals;
double g_rate = 1.0e6;
ObjId g_kick_target = kInvalidObjId;
std::vector<double> g_kick_times;

class Catcher final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_tail_catcher";
            d.initial = "init";
            d.states = {{"init", true, "init", "", "register the statistic, schedule the kicks"},
                        {"idle", false, "", "", "record what arrives"}};
            d.transitions = {{"init", "idle", "", "", "tr_0"}, {"idle", "idle", "", "on", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(Binder& b) override {
        b.exec("init", &Catcher::init);
        b.exec("on", &Catcher::on);
    }

private:
    void init() {
        busy_ = *kp::op_stat_reg("test.busy", kStatIndexNone, StatScope::Local);
        for (std::size_t i = 0; i < g_kick_times.size(); ++i)
            (void)kp::op_intrpt_schedule_remote(g_kick_times[i], 100 + static_cast<int>(i), g_kick_target);
    }
    void on() {
        const Interrupt& in = intrpt();
        if (in.type == IntrptType::Stream) {
            auto pk = kp::op_pk_get(in.strm);
            if (!pk) return;
            const auto bits = static_cast<std::int64_t>(*kp::op_pk_total_size_get(*pk));
            Arrival a{(kp::op_sim_time()->ps() + 500) / 1000, bits,
                      kp::op_pk_encap_flag_is_set(*pk, 24).value_or(false), in.strm};
            g_arrivals.push_back(a);
            (void)kp::op_pk_destroy(*pk);
            (void)kp::op_stat_write(busy_, 1.0);
            (void)kp::op_intrpt_schedule_self(kp::op_sim_time()->seconds() + static_cast<double>(bits) / g_rate, 7);
        } else if (in.type == IntrptType::Self) {
            (void)kp::op_stat_write(busy_, 0.0);
        }
    }
    Stathandle busy_{};
};

// What stands where a device's receiver or lower layer would: it sends the planned packets into
// the model.
struct Feed {
    double at = 0.0;
    int strm = 0;
    std::uint64_t bits = 0;
};
std::vector<Feed> g_feeds;

class Feeder final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_tail_feeder";
            d.initial = "init";
            d.states = {{"init", true, "init", "", "schedule the feeds"}, {"idle", false, "", "", "send one"}};
            d.transitions = {{"init", "idle", "", "", "tr_0"}, {"idle", "idle", "", "on", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(Binder& b) override {
        b.exec("init", &Feeder::init);
        b.exec("on", &Feeder::on);
    }

private:
    void init() {
        for (std::size_t i = 0; i < g_feeds.size(); ++i) (void)kp::op_intrpt_schedule_self(g_feeds[i].at, static_cast<int>(i));
    }
    void on() {
        const Interrupt& in = intrpt();
        if (in.type != IntrptType::Self) return;
        const Feed& f = g_feeds[static_cast<std::size_t>(in.code)];
        auto pk = kp::op_pk_create(f.bits);
        if (!pk) return;
        (void)kp::op_pk_send(std::move(*pk), f.strm);
    }
};

struct Run {
    std::string state;
    std::uint64_t invocations = 0;
    std::uint64_t calls = 0;
    std::uint64_t ends = 0;
    std::vector<std::string> driver_errors;
    std::vector<std::string> errors;
    std::string end_message;
    std::vector<Arrival> arrivals;
    ObjId node = kInvalidObjId;
    ObjId module = kInvalidObjId;
};

struct Plan {
    const char* model = "";
    double seconds = 10.0;
    std::vector<double> kicks{};          // remote interrupts sent to the model, by time
    bool catcher = false;                 // stream 0 of the model into a Catcher
    bool busy_wire = false;               // and the Catcher's busy statistic back to the model
    bool falling_only = false;
    bool catch_both = false;              // stream 1 of the model into the Catcher's stream 1 as well
    std::vector<Feed> feeds{};            // packets sent into the model, feeder stream k to model stream k
    std::uint32_t partitions = 1;
    std::uint32_t threads = 1;
    std::uint64_t seed = 1;
    std::function<void(Network&, ObjId module)> setup{};
    std::function<void(Network&, const Run&)> after{};
    bool final = false;  // end the run (endsim interrupts), not only stop at `seconds`
};

Run run(const Plan& plan) {
    Run r;
    g_arrivals.clear();
    g_kick_times = plan.kicks;
    g_feeds = plan.feeds;
    Network net({.seed = plan.seed, .partitions = plan.partitions, .threads = plan.threads});
    REQUIRE(refport::register_ref_models(net.models()).has_value());
    REQUIRE(net.models()
                .add("test_tail_catcher", [] { return std::unique_ptr<Process>(std::make_unique<Catcher>()); })
                .has_value());
    REQUIRE(net.models()
                .add("test_tail_feeder", [] { return std::unique_ptr<Process>(std::make_unique<Feeder>()); })
                .has_value());
    r.node = *net.add_node("device");
    ModuleAttrs a;
    a.process_model = plan.model;
    r.module = *net.add_module(r.node, "proc", ModuleKind::Processor, a);
    g_kick_target = r.module;
    if (plan.catcher || !plan.kicks.empty()) {
        a.process_model = "test_tail_catcher";
        const ObjId c = *net.add_module(r.node, "catcher", ModuleKind::Processor, a);
        if (plan.catcher)
            REQUIRE(net.add_stream(r.module, c, StreamAttrs{.src_index = 0, .dest_index = 0}).has_value());
        if (plan.catch_both)
            REQUIRE(net.add_stream(r.module, c, StreamAttrs{.src_index = 1, .dest_index = 1}).has_value());
        if (plan.busy_wire) {
            StatwireAttrs w;
            w.src_stat = "test.busy";
            w.triggers.rising = !plan.falling_only;
            REQUIRE(net.add_statwire(c, r.module, w).has_value());
        }
    }
    if (!plan.feeds.empty()) {
        a.process_model = "test_tail_feeder";
        const ObjId f = *net.add_module(r.node, "feeder", ModuleKind::Processor, a);
        int widest = 0;
        for (const Feed& x : plan.feeds) widest = std::max(widest, x.strm);
        for (int k = 0; k <= widest; ++k)
            REQUIRE(net.add_stream(f, r.module, StreamAttrs{.src_index = k, .dest_index = k}).has_value());
    }
    if (plan.setup) plan.setup(net, r.module);

    ProcessorModule* m = net.module(r.module);
    REQUIRE(m != nullptr);
    Process* p = m->process(m->root());
    REQUIRE(p != nullptr);
    auto* rp = dynamic_cast<refport::RefProcess*>(p);
    REQUIRE(rp != nullptr);
    (void)net.run_until(SimTime::from_seconds(plan.seconds), plan.final);
    r.state = std::string(p->engine().state_name());
    r.invocations = p->engine().invocations();
    r.calls = rp->generated_calls();
    r.ends = rp->generated_ends();
    r.driver_errors = rp->driver_errors();
    for (const auto& e : net.errors()) r.errors.push_back(e.message);
    r.end_message = net.end_message();
    r.arrivals = g_arrivals;
    if (plan.after) plan.after(net, r);
    g_kick_target = kInvalidObjId;
    return r;
}

std::string joined(const std::vector<std::string>& v) {
    std::string s;
    for (const auto& x : v) s += x + " | ";
    return s;
}

}  // namespace

// ---- test_flow_parameters -----------------------------------------------------------------------

TEST_CASE("test_flow_parameters is never entered in its device, and has no way out of its one state",
          "[refport][tail][test_flow_parameters]") {
    {
        // begsim is off in the .pr.m and the node has no stream: nothing ever invokes it.
        const Run r = run({.model = "test_flow_parameters"});
        CHECK(r.invocations == 0);
        CHECK(r.calls == 0);
        CHECK(r.errors.empty());
    }
    {
        const Run r = run({.model = "test_flow_parameters", .kicks = {1.0}});
        CHECK(r.invocations == 1);
        CHECK(r.state == "st_1");
        CHECK(r.driver_errors.empty());
        CHECK(r.errors.empty());
    }
    {
        // test_flow_parameters.pr.c:120 is FSM_TRANSIT_MISSING ("st_1"): a second interrupt stops
        // the reference, and is reported by the state's name here.
        const Run r = run({.model = "test_flow_parameters", .kicks = {1.0, 2.0}});
        CHECK(r.calls == 2);
        bool named = false;
        for (const auto& e : r.errors)
            if (e.find("st_1") != std::string::npos) named = true;
        CHECK(named);
    }
}

// ---- no_attributes ------------------------------------------------------------------------------

TEST_CASE("no_attributes ends the simulation at the start of the run, in the reference's words",
          "[refport][tail][no_attributes]") {
    // no_attributes.pr.c:112-114, and `begsim intrpt` is on in the .pr.m.
    const Run r = run({.model = "no_attributes"});
    CHECK(r.invocations == 1);
    CHECK(r.ends == 1);
    INFO(r.end_message);
    CHECK(r.end_message.find("This network contains special nodes that do not support discrete event simulations.") !=
          std::string::npos);
    CHECK(r.end_message.find("Please remove such nodes from the network before attempting to run a simulation.") !=
          std::string::npos);
    CHECK(r.driver_errors.empty());
}

// ---- at_attribute_definer -----------------------------------------------------------------------

namespace {
std::optional<AttrValue> ra_export_status(Network& net, const Run& r) {
    for (const auto& e : net.registry().entries_of(r.node))
        if (e.name == "Reachability Analysis" && e.module == r.module) {
            const auto it = e.attrs.find("RA Export Status");
            if (it != e.attrs.end()) return it->second;
        }
    return std::nullopt;
}
}  // namespace

TEST_CASE("at_attribute_definer publishes its export toggle in the process registry",
          "[refport][tail][at_attribute_definer]") {
    // at_attribute_definer.pr.c:127-136: registered as "Reachability Analysis", and the toggle
    // published as a NUMBER.
    std::optional<AttrValue> off, on;
    const Run a = run({.model = "at_attribute_definer",
                       .after = [&](Network& net, const Run& r) { off = ra_export_status(net, r); }});
    CHECK(a.invocations == 1);
    CHECK(a.state == "Init");
    CHECK(a.errors.empty());
    CHECK(a.driver_errors.empty());
    REQUIRE(off.has_value());
    CHECK(*off == AttrValue{0.0});  // the .pr.m's default: off

    const Run b = run({.model = "at_attribute_definer",
                       .setup = [](Network& net, ObjId mod) {
                           net.set_attr(mod, "Reachability Info Export", AttrValue{std::int64_t{1}});
                       },
                       .after = [&](Network& net, const Run& r) { on = ra_export_status(net, r); }});
    CHECK(b.errors.empty());
    REQUIRE(on.has_value());
    CHECK(*on == AttrValue{1.0});
}

// ---- dist_source --------------------------------------------------------------------------------

TEST_CASE("dist_source writes each configured distribution's outcomes to its own statistic index",
          "[refport][tail][dist_source]") {
    // dist_source.pr.c:160-184 and :228-250. Two rows: a constant, and a uniform that is not
    // restricted to positive outcomes.
    std::vector<Sample> first, second;
    const Run r = run({.model = "dist_source",
                       .setup =
                           [](Network& net, ObjId mod) {
                               net.set_attr(mod, "Number of Samples/Distribution", AttrValue{std::int64_t{1000}});
                               const ObjId spec = *net.add_compound(mod, "Distribution Specification");
                               const ObjId r0 = *net.add_row(spec);
                               net.set_attr(r0, "Distribution Parameters", AttrValue{std::string("constant (7.5)")});
                               net.set_attr(r0, "Restriction on Outcome Values", AttrValue{std::int64_t{0}});
                               const ObjId r1 = *net.add_row(spec);
                               net.set_attr(r1, "Distribution Parameters", AttrValue{std::string("uniform (-3, -1)")});
                               net.set_attr(r1, "Restriction on Outcome Values", AttrValue{std::int64_t{1}});
                           },
                       .after =
                           [&](Network& net, const Run& rr) {
                               if (const auto* s = net.local_stat(rr.module, "Distribution.Distribution Outcomes", 0))
                                   first = *s;
                               if (const auto* s = net.local_stat(rr.module, "Distribution.Distribution Outcomes", 1))
                                   second = *s;
                           }});
    INFO(joined(r.errors));
    CHECK(r.errors.empty());
    CHECK(r.driver_errors.empty());
    CHECK(r.invocations == 1);
    CHECK(r.state == "init");
    REQUIRE(first.size() == 1000);
    REQUIRE(second.size() == 1000);
    bool all_const = true, in_range = true, all_at_zero = true;
    for (const Sample& s : first) {
        if (s.value != 7.5) all_const = false;
        if (s.time != SimTime{}) all_at_zero = false;
    }
    for (const Sample& s : second)
        if (!(s.value >= -3.0 && s.value < -1.0)) in_range = false;
    CHECK(all_const);
    CHECK(all_at_zero);  // every sample is written in the begsim invocation
    CHECK(in_range);     // negative outcomes pass when the row allows them (:241-245)
}

TEST_CASE("dist_source with nothing set runs the .pr.m's defaults: ten thousand of uniform (10, 100)",
          "[refport][tail][dist_source]") {
    std::vector<Sample> out;
    const Run r = run({.model = "dist_source", .after = [&](Network& net, const Run& rr) {
                           if (const auto* s = net.local_stat(rr.module, "Distribution.Distribution Outcomes", 0))
                               out = *s;
                       }});
    CHECK(r.errors.empty());
    REQUIRE(out.size() == 10000);
    double lo = 1e9, hi = -1e9, sum = 0;
    for (const Sample& s : out) {
        lo = std::min(lo, s.value);
        hi = std::max(hi, s.value);
        sum += s.value;
    }
    CHECK(lo >= 10.0);
    CHECK(hi < 100.0);
    CHECK(std::abs(sum / 10000.0 - 55.0) < 1.0);
}

TEST_CASE("dist_source draws the same outcomes at every thread count", "[refport][tail][dist_source][determinism]") {
    auto outcomes = [](std::uint32_t partitions, std::uint32_t threads) {
        std::vector<Sample> out;
        const Run r = run({.model = "dist_source", .partitions = partitions, .threads = threads,
                           .after = [&](Network& net, const Run& rr) {
                               if (const auto* s = net.local_stat(rr.module, "Distribution.Distribution Outcomes", 0))
                                   out = *s;
                           }});
        CHECK(r.errors.empty());
        return out;
    };
    const auto base = outcomes(1, 1);
    REQUIRE(base.size() == 10000);
    for (std::uint32_t partitions : {1u, 2u})
        for (std::uint32_t threads : {1u, 2u, 4u, 8u}) {
            INFO("partitions " << partitions << ", threads " << threads);
            CHECK(outcomes(partitions, threads) == base);
        }
}

// ---- jam_pulse_proc -----------------------------------------------------------------------------

TEST_CASE("jam_pulse_proc sends one flagged packet per pulse, a silence after the transmitter falls idle",
          "[refport][tail][jam_pulse_proc]") {
    // Defaults of the .pr.m: on 1.0 s, off 2.0 s. jam_pulse_proc.pr.c:174 schedules the end of
    // the first silence at 2.0; :183 sizes the packet for 1 Mbit/s, 1000000 bits; :218 sets flag
    // 24; :246 schedules the next pulse a silence after the transmitter's statistic interrupt.
    // The Catcher is busy for 1 s per packet, so pulses start at 2, 5 and 8.
    const Run r = run({.model = "jam_pulse_proc", .catcher = true, .busy_wire = true, .falling_only = true});
    INFO(joined(r.errors));
    CHECK(r.errors.empty());
    CHECK(r.driver_errors.empty());
    CHECK(r.arrivals == std::vector<Arrival>{{2'000'000'000, 1'000'000, true},
                                             {5'000'000'000, 1'000'000, true},
                                             {8'000'000'000, 1'000'000, true}});
    CHECK(r.state == "TX_OFF");
}

TEST_CASE("jam_pulse_proc follows its two attributes", "[refport][tail][jam_pulse_proc]") {
    const Run r = run({.model = "jam_pulse_proc", .seconds = 1.9, .catcher = true, .busy_wire = true,
                       .falling_only = true, .setup = [](Network& net, ObjId mod) {
                           net.set_attr(mod, "pulse on time", AttrValue{0.25});
                           net.set_attr(mod, "pulse off time", AttrValue{0.5});
                       }});
    CHECK(r.errors.empty());
    CHECK(r.arrivals == std::vector<Arrival>{{500'000'000, 250'000, true}, {1'250'000'000, 250'000, true}});
}

TEST_CASE("jam_pulse_proc has no default: an interrupt its state does not wait for stops it by name",
          "[refport][tail][jam_pulse_proc]") {
    // `wait for first pulse` waits for a SELF interrupt only (FSM_TRANSIT_ONLY at :287); a remote
    // one at t=1, before the first pulse, is the reference's "no true transition".
    const Run r = run({.model = "jam_pulse_proc", .kicks = {1.0}, .catcher = true});
    bool named = false;
    for (const auto& e : r.errors)
        if (e.find("wait for first pulse") != std::string::npos) named = true;
    INFO(joined(r.errors));
    CHECK(named);
}

// ---- simple_jammer_source -----------------------------------------------------------------------

TEST_CASE("simple_jammer_source generates flagged packets from its start time at its interarrival",
          "[refport][tail][simple_jammer_source]") {
    // Defaults of the .pr.m: start 10.0, stop Infinity, constant (1.0) apart, constant (1024)
    // bits. simple_jammer_source.pr.c:260 schedules SSC_START at 10; the START transition runs
    // ss_packet_generate (:121-156); `generate` schedules the next one interarrival later (:323).
    std::vector<Sample> size, pps;
    const Run r = run({.model = "simple_jammer_source", .seconds = 13.5, .catcher = true,
                       .after = [&](Network& net, const Run& rr) {
                           if (const auto* s = net.local_stat(rr.module, "Generator.Packet Size (bits)")) size = *s;
                           if (const auto* s = net.local_stat(rr.module, "Generator.Traffic Sent (packets/sec)")) pps = *s;
                       }});
    INFO(joined(r.errors));
    CHECK(r.errors.empty());
    CHECK(r.driver_errors.empty());
    CHECK(r.arrivals == std::vector<Arrival>{{10'000'000'000, 1024, true},
                                             {11'000'000'000, 1024, true},
                                             {12'000'000'000, 1024, true},
                                             {13'000'000'000, 1024, true}});
    CHECK(r.state == "generate");
    REQUIRE(size.size() == 4);
    CHECK(size[0].value == 1024.0);
    REQUIRE(pps.size() == 8);  // a 1 and a 0 per packet (:143-144)
    CHECK(pps[0].value == 1.0);
    CHECK(pps[1].value == 0.0);
}

TEST_CASE("simple_jammer_source stops at its stop time and stays stopped", "[refport][tail][simple_jammer_source]") {
    // :267 schedules SSC_STOP; `stop` cancels the pending packet (:374-377) and has no way out.
    const Run r = run({.model = "simple_jammer_source", .seconds = 10.0, .catcher = true,
                       .setup = [](Network& net, ObjId mod) {
                           net.set_attr(mod, "Start Time", AttrValue{1.0});
                           net.set_attr(mod, "Stop Time", AttrValue{3.5});
                           net.set_attr(mod, "Packet Size", AttrValue{std::string("constant (99.2)")});
                       }});
    CHECK(r.errors.empty());
    // ceil of the size outcome (:132): 99.2 -> 100 bits.
    CHECK(r.arrivals == std::vector<Arrival>{{1'000'000'000, 100, true}, {2'000'000'000, 100, true}, {3'000'000'000, 100, true}});
    CHECK(r.state == "stop");
}

TEST_CASE("simple_jammer_source whose stop is not after its start never sends", "[refport][tail][simple_jammer_source]") {
    // :239-256: the source disables itself and goes to `stop` through SSC_STOP at once.
    const Run r = run({.model = "simple_jammer_source", .catcher = true, .setup = [](Network& net, ObjId mod) {
                           net.set_attr(mod, "Start Time", AttrValue{5.0});
                           net.set_attr(mod, "Stop Time", AttrValue{5.0});
                       }});
    CHECK(r.errors.empty());
    CHECK(r.arrivals.empty());
    CHECK(r.state == "stop");
}

TEST_CASE("simple_jammer_source sends the same packets at every thread count",
          "[refport][tail][simple_jammer_source][determinism]") {
    auto go = [](std::uint32_t partitions, std::uint32_t threads) {
        const Run r = run({.model = "simple_jammer_source", .seconds = 40.0, .catcher = true,
                           .partitions = partitions, .threads = threads, .setup = [](Network& net, ObjId mod) {
                               net.set_attr(mod, "Start Time", AttrValue{0.5});
                               net.set_attr(mod, "Packet Interarrival Time", AttrValue{std::string("exponential (1.0)")});
                               net.set_attr(mod, "Packet Size", AttrValue{std::string("uniform (100, 2000)")});
                           }});
        CHECK(r.errors.empty());
        return r.arrivals;
    };
    const auto base = go(1, 1);
    REQUIRE(base.size() > 20);
    for (std::uint32_t partitions : {1u, 2u})
        for (std::uint32_t threads : {1u, 2u, 4u, 8u}) {
            INFO("partitions " << partitions << ", threads " << threads);
            CHECK(go(partitions, threads) == base);
        }
}

// ---- oms_packet_discarder -----------------------------------------------------------------------

namespace {
// One row of `Packet Discard Configuration`.
void discard_row(Network& net, ObjId table, double start, double end, std::int64_t count) {
    const ObjId row = *net.add_row(table);
    net.set_attr(row, "Start Time", AttrValue{start});
    net.set_attr(row, "End Time", AttrValue{end});
    net.set_attr(row, "Discard Count", AttrValue{count});
}
std::vector<Arrival> passed(std::initializer_list<std::pair<std::int64_t, int>> at_ns_and_strm) {
    std::vector<Arrival> v;
    for (const auto& [ns, strm] : at_ns_and_strm) v.push_back({ns, 800, false, strm});
    return v;
}
}  // namespace

TEST_CASE("oms_packet_discarder with nothing configured crosses every packet to the other stream",
          "[refport][tail][oms_packet_discarder]") {
    // The .pr.m's defaults: `Packet Discard Modeling` Enabled, no row. oms_packet_discarder.pr.c
    // :488-496: what comes in on stream 0 leaves on stream 1, and stream 1 leaves on stream 0.
    const Run r = run({.model = "oms_packet_discarder", .catcher = true, .catch_both = true,
                       .feeds = {{1.0, 0, 800}, {2.0, 1, 800}, {3.0, 0, 800}}});
    INFO(joined(r.errors));
    CHECK(r.errors.empty());
    CHECK(r.driver_errors.empty());
    CHECK(r.arrivals == passed({{1'000'000'000, 1}, {2'000'000'000, 0}, {3'000'000'000, 1}}));
    CHECK(r.state == "WAIT");
}

TEST_CASE("oms_packet_discarder destroys the configured count inside the row's window and no more",
          "[refport][tail][oms_packet_discarder]") {
    // :346-349 schedule the window's two ends; :449 and :454 raise and lower the flag; :522-535
    // destroy while the count lasts; :538-545 forward once it is used up, window still open.
    const Run r = run({.model = "oms_packet_discarder", .catcher = true, .catch_both = true,
                       .feeds = {{1.0, 0, 800}, {2.5, 0, 800}, {3.0, 1, 800}, {3.5, 0, 800}, {5.0, 0, 800}},
                       .setup = [](Network& net, ObjId mod) {
                           const ObjId t = *net.add_compound(mod, "Packet Discard Configuration");
                           discard_row(net, t, 2.0, 4.0, 2);
                       }});
    INFO(joined(r.errors));
    CHECK(r.errors.empty());
    CHECK(r.arrivals == passed({{1'000'000'000, 1}, {3'500'000'000, 1}, {5'000'000'000, 1}}));
}

TEST_CASE("oms_packet_discarder: the symbol All is a negative count, and discards the whole window",
          "[refport][tail][oms_packet_discarder]") {
    // `Discard Count`'s symbol "All" is -1 in the .pr.m; :522 tests `< 0 || > 0`.
    const Run r = run({.model = "oms_packet_discarder", .catcher = true, .catch_both = true,
                       .feeds = {{1.0, 0, 800}, {2.5, 0, 800}, {3.0, 0, 800}, {3.5, 0, 800}, {5.0, 0, 800}},
                       .setup = [](Network& net, ObjId mod) {
                           const ObjId t = *net.add_compound(mod, "Packet Discard Configuration");
                           discard_row(net, t, 2.0, 4.0, -1);
                       }});
    CHECK(r.errors.empty());
    CHECK(r.arrivals == passed({{1'000'000'000, 1}, {5'000'000'000, 1}}));
}

TEST_CASE("oms_packet_discarder puts rows given out of order into time order, and skips a row that ends before it starts",
          "[refport][tail][oms_packet_discarder]") {
    // :203-207 skip the row; :217-233 and :240-246 sort. Taken in the order given, the second window
    // would be scheduled at t=7 for t=2, in the past.
    const Run r = run({.model = "oms_packet_discarder", .catcher = true, .catch_both = true,
                       .feeds = {{3.0, 0, 800}, {5.0, 0, 800}, {6.5, 0, 800}, {8.0, 0, 800}},
                       .setup = [](Network& net, ObjId mod) {
                           const ObjId t = *net.add_compound(mod, "Packet Discard Configuration");
                           discard_row(net, t, 6.0, 7.0, 1);
                           discard_row(net, t, 4.5, 1.0, -1);
                           discard_row(net, t, 2.0, 4.0, 1);
                       }});
    INFO(joined(r.errors));
    CHECK(r.errors.empty());
    CHECK(r.arrivals == passed({{5'000'000'000, 1}, {8'000'000'000, 1}}));
}

TEST_CASE("oms_packet_discarder with modeling disabled ignores its rows", "[refport][tail][oms_packet_discarder]") {
    // :404 reads the toggle and :421 guards everything else on it.
    const Run r = run({.model = "oms_packet_discarder", .catcher = true, .catch_both = true,
                       .feeds = {{3.0, 0, 800}},
                       .setup = [](Network& net, ObjId mod) {
                           net.set_attr(mod, "Packet Discard Modeling", AttrValue{std::int64_t{0}});
                           const ObjId t = *net.add_compound(mod, "Packet Discard Configuration");
                           discard_row(net, t, 2.0, 4.0, -1);
                       }});
    CHECK(r.errors.empty());
    CHECK(r.arrivals == passed({{3'000'000'000, 1}}));
}

TEST_CASE("oms_packet_discarder sorts only when a row starts before the FIRST row (finding K86)",
          "[refport][tail][oms_packet_discarder]") {
    // ref/src/oms_packet_discarder.pr.c:217-233 compare every row with `previous_start_time`, which
    // only the first row sets: rows starting at 1, 5, 3 are never sorted. :240 reads
    // `list_reordering_required`, assigned only inside the loop.
    const Run r = run({.model = "oms_packet_discarder", .catcher = true, .catch_both = true,
                       .feeds = {{1.5, 0, 800}, {3.5, 0, 800}, {5.5, 0, 800}, {8.0, 0, 800}},
                       .setup = [](Network& net, ObjId mod) {
                           const ObjId t = *net.add_compound(mod, "Packet Discard Configuration");
                           discard_row(net, t, 1.0, 2.0, 1);
                           discard_row(net, t, 5.0, 6.0, 1);
                           discard_row(net, t, 3.0, 4.0, 1);
                       }});
    // Taken as given, the third window (3-4) is scheduled when the second closes, at t=6: both of
    // its interrupts are in the past, and the packet at 3.5 crosses. Sorted, it would be destroyed.
    CHECK(r.errors == std::vector<std::string>{"device.proc: interrupt scheduled in the past",
                                               "device.proc: interrupt scheduled in the past"});
    CHECK(r.arrivals == passed({{3'500'000'000, 1}, {8'000'000'000, 1}}));
}

// ---- pnni_overload_proc -------------------------------------------------------------------------

namespace {
// Where a node's PNNI process would be: registered in the process registry under protocol "pnni"
// with its module, and recording the remote interrupts it is sent.
std::vector<std::pair<std::int64_t, int>> g_remote;
class PnniTarget final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_tail_pnni";
            d.initial = "init";
            d.states = {{"init", true, "init", "", "register as pnni"}, {"idle", false, "", "", "record"}};
            d.transitions = {{"init", "idle", "", "", "tr_0"}, {"idle", "idle", "", "on", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(Binder& b) override {
        b.exec("init", &PnniTarget::init);
        b.exec("on", &PnniTarget::on);
    }

private:
    void init() {
        const ObjId module = kp::op_id_self().value_or(kInvalidObjId);
        const ObjId node = kp::op_id_parent(module).value_or(kInvalidObjId);
        auto h = oms::oms_pr_process_register(node, module, self(), "pnni");
        if (!h) return;
        (void)oms::oms_pr_attr_set(*h, "protocol", AttrValue{std::string("pnni")});
        (void)oms::oms_pr_attr_set(*h, "node objid", AttrValue{node});
        (void)oms::oms_pr_attr_set(*h, "module objid", AttrValue{module});
    }
    void on() {
        const Interrupt& in = intrpt();
        if (in.type == IntrptType::Remote) g_remote.emplace_back((kp::op_sim_time()->ps() + 500) / 1000, in.code);
    }
};

void overload_row(Network& net, ObjId table, const char* node, double start, double stop) {
    const ObjId row = *net.add_row(table);
    net.set_attr(row, "Node Name", AttrValue{std::string(node)});
    net.set_attr(row, "Overload Start Time", AttrValue{start});
    net.set_attr(row, "Overload Stop Time", AttrValue{stop});
}

// The overload object on its own node, the PNNI target on a node named "target".
std::vector<std::pair<std::int64_t, int>> overload_run(std::int64_t routing, bool rows, Run* out = nullptr,
                                                       std::uint32_t partitions = 1, std::uint32_t threads = 1) {
    g_remote.clear();
    const Run r = run({.model = "pnni_overload_proc", .seconds = 20.0, .partitions = partitions, .threads = threads,
                       .setup = [&](Network& net, ObjId mod) {
                           REQUIRE(net.models()
                                       .add("test_tail_pnni",
                                            [] { return std::unique_ptr<Process>(std::make_unique<PnniTarget>()); })
                                       .has_value());
                           const ObjId t = *net.add_node("target");
                           ModuleAttrs a;
                           a.process_model = "test_tail_pnni";
                           REQUIRE(net.add_module(t, "atm_rte", ModuleKind::Processor, a).has_value());
                           if (routing >= 0) net.set_sim_attr("ATM Dynamic Routing Protocol", AttrValue{routing});
                           if (!rows) return;
                           const ObjId c = *net.add_compound(mod, "PNNI Overload Config");
                           overload_row(net, c, "target", 2.0, 4.0);
                           overload_row(net, c, "target", 3.0, 5.0);     // starts inside 2-4: refused
                           overload_row(net, c, "target", 1.0, 3.0);     // ends inside 2-4: refused
                           overload_row(net, c, "Unassigned", 6.0, 7.0); // the row's default: skipped
                           overload_row(net, c, "nosuch", 6.0, 7.0);     // no such node: skipped
                           overload_row(net, c, "target", 10.0, -2.0);   // "End of Simulation": no stop
                       }});
    if (out) *out = r;
    return g_remote;
}
}  // namespace

TEST_CASE("pnni_overload_proc schedules each valid row's start and stop at the node's PNNI module",
          "[refport][tail][pnni_overload_proc]") {
    // AmsC_Rte_Protocol_Exp_PNNI is 1. Codes 20 and 21 are PNNI_OVERLOAD_START and _STOP (pnni.h).
    Run r;
    const auto got = overload_run(1, true, &r);
    INFO(joined(r.errors) << " | " << joined(r.driver_errors));
    CHECK(r.errors.empty());
    CHECK(r.state == "Init");
    CHECK(got == std::vector<std::pair<std::int64_t, int>>{{2'000'000'000, 20}, {4'000'000'000, 21}, {10'000'000'000, 20}});
}

TEST_CASE("pnni_overload_proc schedules nothing unless the routing protocol is PNNI",
          "[refport][tail][pnni_overload_proc]") {
    // ref/src/pnni_overload_proc.pr.c:428-438: the rows are not even read.
    Run r;
    CHECK(overload_run(0, true, &r).empty());
    CHECK(r.errors.empty());
    CHECK(r.state == "Init");
}

TEST_CASE("pnni_overload_proc with nothing configured schedules nothing", "[refport][tail][pnni_overload_proc]") {
    // The .pr.m's default for `PNNI Overload Config` is "None", which the declarer creates empty.
    Run r;
    CHECK(overload_run(1, false, &r).empty());
    CHECK(r.errors.empty());
}

TEST_CASE("pnni_overload_proc schedules the same at every thread count", "[refport][tail][pnni_overload_proc][determinism]") {
    const auto base = overload_run(1, true);
    REQUIRE(base.size() == 3);
    for (std::uint32_t partitions : {1u, 2u})
        for (std::uint32_t threads : {1u, 2u, 4u, 8u}) {
            INFO("partitions " << partitions << ", threads " << threads);
            CHECK(overload_run(1, true, nullptr, partitions, threads) == base);
        }
}

// ---- the .pr.m defaults (src/ref_prm_defaults.inc) ---------------------------------------------

namespace {
// The value of `name` on `obj`, as an int64; nullopt if absent or not an integer.
std::optional<std::int64_t> int_attr(const Network& net, ObjId obj, std::string_view name) {
    auto v = net.attr(obj, name);
    if (!v) return std::nullopt;
    if (const auto* i = std::get_if<std::int64_t>(&*v)) return *i;
    return std::nullopt;
}
}  // namespace

TEST_CASE("a compound attribute's declared default rows are created from the .pr.m, nested included",
          "[refport][tail][prm]") {
    // atv/at_attribute_definer.pr.m declares `OSPF Config` with one row whose `Fill Length` is 25
    // and whose `Range File` has no default; round 1 declared only `Reachability Info Export`.
    run({.model = "at_attribute_definer", .seconds = 1.0, .after = [](Network& net, const Run& rr) {
             auto c = net.attr(rr.module, "OSPF Config");
             REQUIRE(c);
             const ObjId comp = std::get<ObjId>(*c);
             REQUIRE(net.object(comp).children.size() == 1);
             const ObjId row = net.object(comp).children[0];
             CHECK(int_attr(net, row, "Fill Length") == 25);
             CHECK(int_attr(net, row, "Fill Holes") == 1);
             CHECK(net.attr(row, "Range File") == std::optional<AttrValue>{AttrValue{std::string()}});
             CHECK(int_attr(net, rr.module, "Include Default Route") == 1);
         }});
    // oms_bgutil_attr_definer.pr.m: `Congestion Areas` is one row holding a compound of its own.
    run({.model = "oms_bgutil_attr_definer", .seconds = 1.0, .after = [](Network& net, const Run& rr) {
             const ObjId areas = std::get<ObjId>(*net.attr(rr.module, "Congestion Areas"));
             REQUIRE(net.object(areas).children.size() == 1);
             const ObjId area = net.object(areas).children[0];
             const ObjId th = std::get<ObjId>(*net.attr(area, "Congestion Thresholds"));
             REQUIRE(net.object(th).children.size() == 1);
             CHECK(int_attr(net, net.object(th).children[0], "Number of Flows") == 10);
         }});
}

TEST_CASE("a compound attribute the module already carries is left as it is", "[refport][tail][prm]") {
    run({.model = "at_attribute_definer",
         .seconds = 1.0,
         .setup = [](Network& net, ObjId mod) { REQUIRE(net.add_compound(mod, "OSPF Config").has_value()); },
         .after = [](Network& net, const Run& rr) {
             CHECK(net.object(std::get<ObjId>(*net.attr(rr.module, "OSPF Config"))).children.empty());
         }});
}

// ---- oms_bgutil_attr_definer --------------------------------------------------------------------

TEST_CASE("oms_bgutil_attr_definer publishes the background traffic configuration its attributes say",
          "[refport][tail][oms_bgutil_attr_definer]") {
    TailBgutilSeen seen{};
    const Run r = run({.model = "oms_bgutil_attr_definer", .seconds = 1.0,
                       .after = [&](Network&, const Run&) { tail_bgutil_probe(&seen); }});
    INFO(joined(r.errors) << " | " << joined(r.driver_errors));
    CHECK(r.errors.empty());
    CHECK(r.state == "parse");
    CHECK(r.invocations == 1);
    REQUIRE(seen.found == 1);
    // The declared defaults, as ref/src/oms_bgutil_attr_definer.pr.c:130-262 turns them into the
    // record: thresholds as they are (150 is not BGUTILC_USE_MICROSIM, and is not below 100),
    // tolerances divided by 100 with the std-dev's -1.0 meaning "the mean's", the PDFs parsed from
    // "exponential (Auto_Calculated, Not_Used)" -- the name trimmed of its last character, which
    // is the space before `(` -- so variance over mean squared is 1, the congestion utilization a
    // fraction, and the flow count kept because 10 is not negative.
    CHECK(seen.long_duration == 150);
    CHECK(seen.micro_duration == 100);
    CHECK(seen.cnvg_intvl_incr_limit == 17);
    CHECK(seen.mean_tolerance == 0.1);
    CHECK(seen.std_dev_tolerance == 0.1);
    CHECK(seen.do_scaling == 1);
    CHECK(seen.ip_flow_mixing_enabled == 1);
    CHECK(seen.atm_flow_mixing_enabled == 0);
    CHECK(seen.flow_mixing_enabled == 0);
    CHECK(std::string(seen.pk_pdf_name) == "exponential");
    CHECK(std::string(seen.ia_pdf_name) == "exponential");
    CHECK(seen.pk_pdf_is_exponential == 1);
    CHECK(seen.ia_pdf_is_exponential == 1);
    CHECK(seen.pk_var_over_mean_sq == 1.0);
    CHECK(seen.ia_var_over_mean_sq == 1.0);
    CHECK(seen.pk_variance == -1.0);
    CHECK(seen.congestion_areas_enabled == 0);
    CHECK(seen.report_time_bucket == 300.0);
    CHECK(seen.match_all == 0);
    CHECK(seen.utilization == 70.0 * 0.01);  // :257-258, the percentage times 0.01
    CHECK(seen.num_flows == 10);
}

TEST_CASE("oms_bgutil_attr_definer reads what a scenario sets instead", "[refport][tail][oms_bgutil_attr_definer]") {
    // `Analytical Threshold` -1 is BGUTILC_USE_MICROSIM, read as OPC_INT_INFINITY (:154-157); a
    // uniform packet size gives its minimum in bits (:395-410); a std-dev tolerance of 20 is 0.2.
    TailBgutilSeen seen{};
    const Run r = run({.model = "oms_bgutil_attr_definer",
                       .seconds = 1.0,
                       .setup = [](Network& net, ObjId mod) {
                           const ObjId c = *net.add_compound(mod, "Traffic Modeling Approach");
                           const ObjId row = *net.add_row(c);
                           net.set_attr(row, "Analytical Threshold", AttrValue{std::int64_t{-1}});
                           net.set_attr(row, "Micro-simulation Interval", AttrValue{std::int64_t{100}});
                           const ObjId v = *net.add_compound(mod, "Convergence Detection");
                           const ObjId vr = *net.add_row(v);
                           net.set_attr(vr, "Mean Value Tolerance", AttrValue{5.0});
                           net.set_attr(vr, "Std Dev Value Tolerance", AttrValue{20.0});
                           net.set_attr(vr, "Number of Attempts", AttrValue{std::int64_t{3}});
                           net.set_attr(mod, "Packet Size Variability", AttrValue{std::string("uniform (100, 900)")});
                       },
                       .after = [&](Network&, const Run&) { tail_bgutil_probe(&seen); }});
    INFO(joined(r.errors) << " | " << joined(r.driver_errors));
    CHECK(r.errors.empty());
    REQUIRE(seen.found == 1);
    CHECK(seen.long_duration == 2147483647);  // OPC_INT_INFINITY
    CHECK(seen.mean_tolerance == 0.05);
    CHECK(seen.std_dev_tolerance == 0.2);
    CHECK(seen.cnvg_intvl_incr_limit == 3);
    CHECK(std::string(seen.pk_pdf_name) == "uniform");
    CHECK(seen.pk_min == 800.0);
    CHECK(seen.pk_variance == 800.0);
    // What the scenario did not set is still the declared default.
    CHECK(seen.utilization == 70.0 * 0.01);  // :257-258, the percentage times 0.01
}

// ---- oms_buffer_pool_demo -----------------------------------------------------------------------

namespace {
std::vector<std::pair<std::int64_t, double>> samples_ns(const std::vector<Sample>* s) {
    std::vector<std::pair<std::int64_t, double>> out;
    if (s)
        for (const Sample& x : *s) out.emplace_back((x.time.ps() + 500) / 1000, x.value);
    return out;
}
Plan buffer_plan() {
    // On stream 0, at the declared 10000 bit/s: A (2000 bits, "big" against the 1024 of
    // `Packet Priority Size`) is served at once and holds the buffer until 1.2 s; B (3000, big)
    // and then C (500, small) wait, and C is put AHEAD of B (small_packets_first, walking from
    // the tail, ref/src/oms_buffer_pool_demo.pr.c:244-283); D (12000) is over the 10000 of
    // `Maximum Allowed Packet Size` and is refused. C is served at 1.2 s, B at 1.25 s.
    return Plan{.model = "oms_buffer_pool_demo",
                .seconds = 3.0,
                .feeds = {{1.00, 0, 2000}, {1.05, 0, 3000}, {1.10, 0, 500}, {1.15, 0, 12000}, {2.0, 1, 700}}};
}
}  // namespace

TEST_CASE("oms_buffer_pool_demo serves small packets ahead of big ones and refuses oversized ones",
          "[refport][tail][oms_buffer_pool_demo]") {
    std::vector<std::pair<std::int64_t, double>> delay0, delay1;
    std::vector<std::string> logs;
    Plan plan = buffer_plan();
    plan.after = [&](Network& net, const Run& rr) {
        delay0 = samples_ns(net.local_stat(rr.module, "Strm Queuing Delay", 0));
        delay1 = samples_ns(net.local_stat(rr.module, "Strm Queuing Delay", 1));
        logs = net.logs();
    };
    const Run r = run(plan);
    INFO(joined(r.errors) << " | " << joined(r.driver_errors) << " | " << joined(logs));
    CHECK(r.errors.empty());
    CHECK(r.state == "wait");
    // A waited 0, C 1.2 - 1.1, B 1.25 - 1.05: C left before B although it came after it.
    REQUIRE(delay0.size() == 3);
    CHECK(delay0[0] == std::pair<std::int64_t, double>{1'000'000'000, 0.0});
    CHECK(delay0[1].first == 1'200'000'000);
    CHECK(delay0[1].second == Catch::Approx(0.1));
    CHECK(delay0[2].first == 1'250'000'000);
    CHECK(delay0[2].second == Catch::Approx(0.2));
    // Stream 1 has its own buffer, idle when the packet arrives.
    CHECK(delay1 == std::vector<std::pair<std::int64_t, double>>{{2'000'000'000, 0.0}});
    const auto refused = std::count_if(logs.begin(), logs.end(), [](const std::string& l) {
        return l.find("not queued to queue #0") != std::string::npos &&
               l.find("larger than maximum allowed (10000)") != std::string::npos;
    });
    CHECK(refused == 1);
}

TEST_CASE("oms_buffer_pool_demo deletes its pool at a positive Destruction Time", "[refport][tail][oms_buffer_pool_demo]") {
    Plan plan = buffer_plan();
    std::vector<std::string> logs;
    plan.setup = [](Network& net, ObjId mod) { net.set_attr(mod, "Destruction Time", AttrValue{1.5}); };
    plan.after = [&](Network& net, const Run&) { logs = net.logs(); };
    const Run r = run(plan);
    INFO(joined(r.errors) << " | " << joined(r.driver_errors));
    CHECK(r.state == "end");
    CHECK(std::count_if(logs.begin(), logs.end(),
                        [](const std::string& l) { return l.find("Deleting buffer pool") != std::string::npos; }) == 1);
}

TEST_CASE("oms_buffer_pool_demo serves the same at every thread count",
          "[refport][tail][oms_buffer_pool_demo][determinism]") {
    auto delays = [](std::uint32_t partitions, std::uint32_t threads) {
        std::vector<std::pair<std::int64_t, double>> d;
        Plan plan = buffer_plan();
        plan.partitions = partitions;
        plan.threads = threads;
        plan.after = [&](Network& net, const Run& rr) { d = samples_ns(net.local_stat(rr.module, "Strm Queuing Delay", 0)); };
        (void)run(plan);
        return d;
    };
    const auto base = delays(1, 1);
    REQUIRE(base.size() == 3);
    for (std::uint32_t partitions : {1u, 2u})
        for (std::uint32_t threads : {1u, 2u, 4u, 8u}) {
            INFO("partitions " << partitions << ", threads " << threads);
            CHECK(delays(partitions, threads) == base);
        }
}

// ---- starburst_end_sim_info ---------------------------------------------------------------------

namespace {
// What `fn` writes to standard output (file descriptor 1), the model's printf included.
std::string captured_stdout(const std::function<void()>& fn) {
    const auto path = std::filesystem::temp_directory_path() /
                      ("netlab_tail_stdout_" + std::to_string(::getpid()) + ".txt");
    std::fflush(stdout);
    const int saved = ::dup(1);
    const int fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    REQUIRE(saved >= 0);
    REQUIRE(fd >= 0);
    ::dup2(fd, 1);
    ::close(fd);
    fn();
    std::fflush(stdout);
    ::dup2(saved, 1);
    ::close(saved);
    std::ifstream in(path);
    std::stringstream ss;
    ss << in.rdbuf();
    std::filesystem::remove(path);
    return ss.str();
}
}  // namespace

TEST_CASE("starburst_end_sim_info prints its benchmark line at the end of the run, and only then",
          "[refport][tail][starburst_end_sim_info]") {
    // `begsim intrpt` is off, so the first invocation, which runs the initial state's enter
    // executives, is the endsim interrupt. The Catcher's begsim is an event the kernel executes
    // before it. The line: title, elapsed 0 (a run reads no wall clock), the executed events --
    // the Catcher's begsim and the endsim itself, which the reference's count includes -- and a
    // rate of 0, the model's own guard for an elapsed time of 0.
    Run r;
    const std::string out = captured_stdout([&] {
        r = run({.model = "starburst_end_sim_info",
                 .seconds = 5.0,
                 .catcher = true,
                 .setup = [](Network& net, ObjId) { net.set_sim_attr("bench_title", AttrValue{std::string("star")}); },
                 .final = true});
    });
    INFO(out << " | " << joined(r.errors) << " | " << joined(r.driver_errors));
    CHECK(r.errors.empty());
    CHECK(r.invocations == 1);
    CHECK(out == "BENCHMARK\tstar\t0\t2\t0\n");
}

TEST_CASE("starburst_end_sim_info falls back on net_name, and prints the same however it is run",
          "[refport][tail][starburst_end_sim_info][determinism]") {
    const std::string a = captured_stdout([] {
        (void)run({.model = "starburst_end_sim_info",
                   .seconds = 5.0,
                   .setup = [](Network& net, ObjId) { net.set_sim_attr("net_name", AttrValue{std::string("hub")}); },
                   .final = true});
    });
    CHECK(a.rfind("BENCHMARK\thub\t0\t", 0) == 0);
    for (std::uint32_t threads : {1u, 2u, 4u, 8u}) {
        INFO("threads " << threads);
        CHECK(captured_stdout([&] {
                  (void)run({.model = "starburst_end_sim_info",
                             .seconds = 5.0,
                             .threads = threads,
                             .setup =
                                 [](Network& net, ObjId) {
                                     net.set_sim_attr("net_name", AttrValue{std::string("hub")});
                                 },
                             .final = true});
              }) == a);
    }
}

// Two partitions: the executed-event count read at one partition's endsim depends on how far the
// other has got, so op_sim_info_get refuses it by name (ctest netlab_refport_refuses_starburst_two).
TEST_CASE("starburst_end_sim_info in a run of two partitions is refused by name", "[.starburst_two_abort]") {
    (void)run({.model = "starburst_end_sim_info", .seconds = 1.0, .partitions = 2, .threads = 2, .final = true});
}

// ---- smart_mac_config ---------------------------------------------------------------------------

namespace {
// Where a SMART MAC module would be: registered as the reference's smart_mac registers
// ("mac_type" wireless_smac, "protocol" mac, "mobile node", and its contention record by address),
// with the MAC address and mobility its module's test attributes give. The one marked "test
// reader" reads, at 1 s, the domain the configuration object published.
std::vector<void*> g_smac_members;
std::optional<TailSmacSeen> g_smac_seen;
class SmacMember final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_tail_smac";
            d.initial = "init";
            d.states = {{"init", true, "init", "", "register as a SMART MAC"}, {"idle", false, "", "", "read"}};
            d.transitions = {{"init", "idle", "", "", "tr_0"}, {"idle", "idle", "", "read", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(Binder& b) override {
        b.exec("init", &SmacMember::init);
        b.exec("read", &SmacMember::read);
    }

private:
    std::int64_t own(std::string_view name) {
        auto v = kp::op_ima_obj_attr_get(*kp::op_id_self(), name);
        return v ? std::get<std::int64_t>(*v) : 0;
    }
    void init() {
        const ObjId module = *kp::op_id_self();
        const ObjId node = *kp::op_id_parent(module);
        auto h = oms::oms_pr_process_register(node, module, self(), "smart_mac");
        REQUIRE(h.has_value());
        void* rec = tail_smac_member_new(static_cast<unsigned>(own("test mac")), "member");
        g_smac_members.push_back(rec);
        (void)oms::oms_pr_attr_set(*h, "mac_type", AttrValue{std::string("wireless_smac")});
        (void)oms::oms_pr_attr_set(*h, "protocol", AttrValue{std::string("mac")});
        (void)oms::oms_pr_attr_set(*h, "mobile node", AttrValue{own("test mobile")});
        (void)oms::oms_pr_pointer_set(*h, "contention record", rec);
        if (own("test reader") != 0) (void)kp::op_intrpt_schedule_self(1.0, 0);
    }
    void read() {
        auto found = oms::oms_pr_process_discover(kInvalidObjId, "smart_mac_config",
                                                  {{"protocol", AttrValue{std::string("smart_mac_config")}}});
        REQUIRE(found.has_value());
        REQUIRE(found->size() == 1);
        auto p = oms::oms_pr_pointer_get(found->front(), "contention_domain_info");
        REQUIRE(p.has_value());
        TailSmacSeen s;
        tail_smac_domain_probe(*p, &s);
        g_smac_seen = s;
    }
};

// The configuration object on its own node and, on the same node so that every partitioning
// keeps them together (the K49 rule), one member per (MAC address, mobile) pair.
Run smac_run(const std::vector<std::pair<unsigned, int>>& members, std::uint32_t partitions = 1,
             std::uint32_t threads = 1, const std::function<void(Network&, ObjId)>& extra = {}) {
    g_smac_seen.reset();
    Run r = run({.model = "smart_mac_config", .seconds = 5.0, .partitions = partitions, .threads = threads,
                 .setup = [&](Network& net, ObjId mod) {
                     REQUIRE(net.models()
                                 .add("test_tail_smac",
                                      [] { return std::unique_ptr<Process>(std::make_unique<SmacMember>()); })
                                 .has_value());
                     const ObjId node = net.object(mod).parent;
                     ModuleAttrs a;
                     a.process_model = "test_tail_smac";
                     int k = 0;
                     for (const auto& [mac, mobile] : members) {
                         const ObjId m = *net.add_module(node, "smac_" + std::to_string(k), ModuleKind::Processor, a);
                         net.set_attr(m, "test mac", AttrValue{std::int64_t{mac}});
                         net.set_attr(m, "test mobile", AttrValue{std::int64_t{mobile}});
                         net.set_attr(m, "test reader", AttrValue{std::int64_t{k == 0}});
                         ++k;
                     }
                     if (extra) extra(net, mod);
                 }});
    for (void* m : g_smac_members) tail_smac_member_free(m);
    g_smac_members.clear();
    return r;
}
}  // namespace

TEST_CASE("smart_mac_config builds the contention domain: each set sorted by MAC address, fixed first",
          "[refport][tail][smart_mac_config]") {
    Run r = smac_run({{40, 0}, {7, 1}, {12, 0}, {3, 1}, {25, 0}});
    INFO(joined(r.errors) << " | " << joined(r.driver_errors) << " | " << r.end_message);
    CHECK(r.errors.empty());
    CHECK(r.state == "idle");
    REQUIRE(g_smac_seen.has_value());
    const TailSmacSeen& s = *g_smac_seen;
    CHECK(s.total_nodes == 5);
    REQUIRE(s.fix_count == 3);
    REQUIRE(s.mobile_count == 2);
    // ref/src/smart_mac_support.ex.c's comparator puts the lower address nearer the head.
    CHECK(std::vector<unsigned>(s.fix_mac, s.fix_mac + 3) == std::vector<unsigned>{12, 25, 40});
    CHECK(std::vector<int>(s.fix_index, s.fix_index + 3) == std::vector<int>{0, 1, 2});
    CHECK(std::vector<unsigned>(s.mobile_mac, s.mobile_mac + 2) == std::vector<unsigned>{3, 7});
    CHECK(std::vector<int>(s.mobile_index, s.mobile_index + 2) == std::vector<int>{3, 4});
    // :318-357: three fixed nodes are bits 0-2 of segment 0; five nodes fill one segment.
    CHECK(s.last_fix_nodes_segment_index == 0);
    CHECK(s.last_fix_nodes_segment_mask == 7u);
    CHECK(s.bitmap_segments_count == 1);
    // The .pr.m's declared defaults, read by smac_sv_init: 19 rows, the table's own drop
    // probabilities because the global ones are -1, and Mbps turned into bits per second.
    CHECK(s.avg_num_contenders == -1);
    CHECK(s.table_rows == 19);
    CHECK(s.row0_nodes == 1);
    CHECK(s.row0_rate_bps == Catch::Approx(782508.0));
    CHECK(s.row5_unicast_drop == Catch::Approx(4.48e-05));
    CHECK(s.row5_retx_avg == Catch::Approx(0.2584));
    CHECK(s.reach_update_time == 10.0);
    CHECK(s.hidden_node_check_flag == 0);
    CHECK(s.phy_overhead == 416);
    CHECK(s.ack_overhead == 112);
    CHECK(s.max_retransmission_count == 7);
    CHECK(s.phy_chnl_data_rate == 1000000.0);
}

TEST_CASE("smart_mac_config with only mobile nodes marks no fixed segment, and a global drop probability wins",
          "[refport][tail][smart_mac_config]") {
    Run r = smac_run({{9, 1}, {4, 1}}, 1, 1, [](Network& net, ObjId mod) {
        // :162-168: a global probability other than -1 replaces every row's. The declared default
        // is created here, ahead of the run, so that one value of it can be changed.
        REQUIRE((*net.models().declarer("smart_mac_config"))(net, mod).has_value());
        const ObjId c =
            net.object(std::get<ObjId>(*net.attr(mod, "Contention Configuration Parameters"))).children.front();
        net.set_attr(c, "Unicast Dropping Probability", AttrValue{0.25});
    });
    INFO(joined(r.errors) << " | " << joined(r.driver_errors));
    REQUIRE(g_smac_seen.has_value());
    CHECK(g_smac_seen->fix_count == 0);
    CHECK(g_smac_seen->mobile_count == 2);
    CHECK(std::vector<int>(g_smac_seen->mobile_index, g_smac_seen->mobile_index + 2) == std::vector<int>{0, 1});
    CHECK(g_smac_seen->last_fix_nodes_segment_index == -1);
    CHECK(g_smac_seen->row5_unicast_drop == 0.25);
}

TEST_CASE("smart_mac_config ends the run when the network has no SMART MAC module", "[refport][tail][smart_mac_config]") {
    Run r = smac_run({});
    CHECK(r.end_message.find("No Smart MAC modules/nodes located in the network.") != std::string::npos);
}

TEST_CASE("smart_mac_config builds the same domain at every partitioning and thread count",
          "[refport][tail][smart_mac_config][determinism]") {
    const std::vector<std::pair<unsigned, int>> members{{40, 0}, {7, 1}, {12, 0}, {3, 1}, {25, 0}};
    (void)smac_run(members);
    REQUIRE(g_smac_seen.has_value());
    const TailSmacSeen base = *g_smac_seen;
    for (std::uint32_t partitions : {1u, 2u})
        for (std::uint32_t threads : {1u, 2u, 4u, 8u}) {
            INFO("partitions " << partitions << ", threads " << threads);
            (void)smac_run(members, partitions, threads);
            REQUIRE(g_smac_seen.has_value());
            CHECK(std::memcmp(&*g_smac_seen, &base, sizeof base) == 0);
        }
}

// ---- docsis_attribute_definer -------------------------------------------------------------------

TEST_CASE("docsis_attribute_definer publishes its declared profiles in oms_data_def",
          "[refport][tail][docsis_attribute_definer]") {
    TailDocsisSeen s{};
    const Run r = run({.model = "docsis_attribute_definer", .seconds = 1.0,
                       .after = [&](Network&, const Run&) { tail_docsis_probe(nullptr, &s); }});
    INFO(joined(r.errors) << " | " << joined(r.driver_errors) << " | " << r.end_message);
    CHECK(r.errors.empty());
    CHECK(r.end_message.empty());
    CHECK(r.state == "parse");
    // ref/src/docsis_attribute_definer.pr.c:224-241: 20 bytes for TCP, 8 for UDP, 20 for IP, 14
    // for Ethernet, in bits. "Suppress All" is TCP and IP and not Ethernet: the .pr.m gives the
    // Ethernet Header toggle's symbol "Suppress Ethernet" the value 0, the same as "Not
    // Suppressed" (finding K92).
    CHECK(s.phs_default == 0.0);
    CHECK(s.phs_all == 320.0);
    CHECK(s.phs_tcp == 160.0);
    CHECK(s.phs_udp == 64.0);
    CHECK(s.phs_fallback == 0.0);  // :250-259, the entry for a name no row has
    CHECK(s.pmd_req_preamble == 56);
    CHECK(s.pmd_long_codeword == 226);
    // :985-988 and :998-1062: the modulation profile points at the overhead profiles it names.
    CHECK(s.mod_points_at_pmd == 1);
    CHECK(s.dn_64qam_rate == 31200000.0);
    CHECK(s.dn_64qam_width == 6000000.0);
}

TEST_CASE("docsis_attribute_definer truncates a profile name past its limit", "[refport][tail][docsis_attribute_definer]") {
    // :176-192: a name longer than DOCSISC_MAX_PROFILE_NAME_LENGTH (80) is cut to 79 characters.
    // The warning it writes (docsis_log_support.ex.c:900) goes to a log handle only docsis_cmts
    // creates (docsis_notif_log_handles_init, :463), so with no CMTS in the network it is lost:
    // the reference's own order dependence, and nothing is logged here.
    const std::string long_name(85, 'p');
    TailDocsisSeen s{};
    std::size_t logs = 0;
    const Run r = run({.model = "docsis_attribute_definer", .seconds = 1.0,
                       .setup =
                           [&](Network& net, ObjId mod) {
                               REQUIRE((*net.models().declarer("docsis_attribute_definer"))(net, mod).has_value());
                               const ObjId phs = std::get<ObjId>(*net.attr(mod, "PHS Profiles"));
                               const ObjId row = net.object(phs).children.at(1);  // "Suppress All"
                               net.set_attr(row, "Profile Name", AttrValue{long_name});
                           },
                       .after =
                           [&](Network& net, const Run&) {
                               tail_docsis_probe(long_name.substr(0, 79).c_str(), &s);
                               logs = net.logs().size();
                           }});
    INFO(joined(r.errors) << " | " << joined(r.driver_errors));
    CHECK(r.errors.empty());
    CHECK(std::string(s.long_name) == long_name.substr(0, 79));
    CHECK(s.long_name_bits == 320.0);
    CHECK(s.phs_all == -1.0);
    CHECK(logs == 0);
}

TEST_CASE("docsis_attribute_definer publishes the same at every thread count",
          "[refport][tail][docsis_attribute_definer][determinism]") {
    auto once = [](std::uint32_t threads) {
        TailDocsisSeen s{};
        (void)run({.model = "docsis_attribute_definer", .seconds = 1.0, .threads = threads,
                   .after = [&](Network&, const Run&) { tail_docsis_probe(nullptr, &s); }});
        return s;
    };
    const TailDocsisSeen base = once(1);
    for (std::uint32_t threads : {2u, 4u, 8u}) {
        INFO("threads " << threads);
        const TailDocsisSeen got = once(threads);
        CHECK(std::memcmp(&got, &base, sizeof base) == 0);
    }
}

// ---- manet_rte_mgr ------------------------------------------------------------------------------
// The reference's own manet_rte_mgr (manet/manet_rte_mgr.pr.m, C form by op_mko): the module above
// UDP in the fourteen library devices that can run a MANET routing protocol. PROVENANCE of these
// cases: ours. What is asserted is what ref/src/manet_rte_mgr.pr.c says.
//
// What its default configuration does is wait: `init` registers the process and goes to
// `wait_for_ip` (:74-104, :281-294), and IP's notification comes only on a node with OLSR enabled
// (ip/ip_dispatch.pr.c:4436-4446). What is NOT run here, because nothing in this product reaches
// it: the notification itself (our IP does not send it, and the reference-layout view of IP's
// module data carries no MANET information), and so the creation of the child `olsr_rte`, which
// is not ported.

namespace {

// What another module of the node sees of manet_rte_mgr in the model-wide registry, read at 1 s.
struct ManetSeen {
    std::size_t found = 0;
    ObjId module_id = kInvalidObjId;
    bool operator==(const ManetSeen&) const = default;
};
ManetSeen g_manet_seen;

class ManetReader final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_tail_manet_reader";
            d.initial = "init";
            d.states = {{"init", true, "init", "", "ask for the reading"}, {"idle", false, "", "", "read"}};
            d.transitions = {{"init", "idle", "", "", "tr_0"}, {"idle", "idle", "", "read", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(Binder& b) override {
        b.exec("init", &ManetReader::init);
        b.exec("read", &ManetReader::read);
    }

private:
    void init() { (void)kp::op_intrpt_schedule_self(1.0, 0); }
    void read() {
        // As ip_manet_rte_mgr_init looks for it (ip/ip_dispatch.pr.c:10589-10592, :10610).
        const ObjId node = *kp::op_id_parent(*kp::op_id_self());
        auto found = oms::oms_pr_process_discover(kInvalidObjId, "",
                                                  {{"node objid", AttrValue{node}},
                                                   {"protocol", AttrValue{std::string("manet_rte_mgr")}}});
        REQUIRE(found.has_value());
        g_manet_seen.found = found->size();
        if (found->size() == 1) {
            auto id = oms::oms_pr_attr_get(found->front(), "module id");
            REQUIRE(id.has_value());
            g_manet_seen.module_id = std::get<ObjId>(*id);
        }
    }
};

Run manet_run(std::uint32_t partitions = 1, std::uint32_t threads = 1, std::vector<double> kicks = {},
              std::vector<Feed> feeds = {}) {
    g_manet_seen = {};
    return run({.model = "manet_rte_mgr", .seconds = 5.0, .kicks = std::move(kicks), .feeds = std::move(feeds),
                .partitions = partitions, .threads = threads,
                .setup = [](Network& net, ObjId mod) {
                    REQUIRE(net.models()
                                .add("test_tail_manet_reader",
                                     [] { return std::unique_ptr<Process>(std::make_unique<ManetReader>()); })
                                .has_value());
                    ModuleAttrs a;
                    a.process_model = "test_tail_manet_reader";
                    REQUIRE(net.add_module(net.object(mod).parent, "reader", ModuleKind::Processor, a).has_value());
                }});
}

}  // namespace

TEST_CASE("manet_rte_mgr with its defaults registers itself and waits for IP for the whole run",
          "[refport][tail][manet_rte_mgr]") {
    const Run r = manet_run();
    INFO(joined(r.errors) << " | " << joined(r.driver_errors));
    CHECK(r.errors.empty());
    CHECK(r.driver_errors.empty());
    // One invocation, the begin-simulation interrupt: `init` is forced and falls into wait_for_ip.
    CHECK(r.invocations == 1);
    CHECK(r.state == "wait_for_ip");
    CHECK(r.ends == 0);
    // :97-102 -- one record for the node, under protocol "manet_rte_mgr", carrying the module's id.
    CHECK(g_manet_seen.found == 1);
    CHECK(g_manet_seen.module_id == r.module);
}

TEST_CASE("manet_rte_mgr declares the .pr.m's OLSR Parameters with their defaults",
          "[refport][tail][manet_rte_mgr]") {
    std::vector<AttrValue> got;
    std::size_t rows = 0;
    (void)run({.model = "manet_rte_mgr", .seconds = 1.0,
               .setup = [&](Network& net, ObjId mod) {
                   REQUIRE((*net.models().declarer("manet_rte_mgr"))(net, mod).has_value());
                   const ObjId olsr = std::get<ObjId>(*net.attr(mod, "OLSR Parameters"));
                   rows = net.object(olsr).children.size();
                   REQUIRE(rows == 1);
                   const ObjId row = net.object(olsr).children.at(0);
                   for (const char* name : {"Willingness", "Hello Interval", "TC Interval", "Neighbor Hold Time",
                                            "Topology Hold Time", "Duplicate Message Hold Time", "Addressing Mode"})
                       got.push_back(*net.attr(row, name));
               }});
    REQUIRE(got.size() == 7);
    CHECK(std::get<std::int64_t>(got[0]) == 3);
    CHECK(std::get<double>(got[1]) == 2.0);
    CHECK(std::get<double>(got[2]) == 5.0);
    CHECK(std::get<double>(got[3]) == 6.0);
    CHECK(std::get<double>(got[4]) == 15.0);
    CHECK(std::get<double>(got[5]) == 30.0);
    CHECK(std::get<std::int64_t>(got[6]) == 0);
}

TEST_CASE("manet_rte_mgr before IP's notification has no transition for anything but failure and recovery",
          "[refport][tail][manet_rte_mgr]") {
    // :369-372 -- wait_for_ip tests IP_NOTIFICATION (a remote interrupt of code 0) and
    // FAILURE_RECOVERY and nothing else. The harness's remote interrupt has code 100, and a packet
    // from UDP is a stream interrupt: each is the reference's "no transition" stop, reported here
    // by the state's name.
    auto named = [](const Run& r) {
        for (const auto& e : r.errors)
            if (e.find("wait_for_ip") != std::string::npos) return true;
        return false;
    };
    {
        const Run r = manet_run(1, 1, {2.0});
        INFO(joined(r.errors) << " | " << joined(r.driver_errors));
        CHECK(r.calls == 2);
        CHECK(named(r));
    }
    {
        const Run r = manet_run(1, 1, {}, {{2.0, 0, 64}});
        INFO(joined(r.errors) << " | " << joined(r.driver_errors));
        CHECK(r.calls == 2);
        CHECK(named(r));
    }
}

TEST_CASE("manet_rte_mgr does the same at every thread count and partitioning",
          "[refport][tail][manet_rte_mgr][determinism]") {
    struct Key {
        std::string state;
        std::uint64_t invocations, calls;
        std::size_t found;
        bool own_module;
        std::vector<std::string> errors;
        bool operator==(const Key&) const = default;
    };
    auto once = [](std::uint32_t partitions, std::uint32_t threads) {
        const Run r = manet_run(partitions, threads);
        return Key{r.state, r.invocations, r.calls, g_manet_seen.found, g_manet_seen.module_id == r.module, r.errors};
    };
    const Key base = once(1, 1);
    REQUIRE(base.state == "wait_for_ip");
    for (std::uint32_t partitions : {1u, 2u})
        for (std::uint32_t threads : {1u, 2u, 4u}) {
            INFO("partitions " << partitions << ", threads " << threads);
            CHECK(once(partitions, threads) == base);
        }
}

// ---- mobile_ip_reg_mgr --------------------------------------------------------------------------
// The reference's own mobile_ip_reg_mgr (mobile_ip/mobile_ip_reg_mgr.pr.m, C form by op_mko): the
// module above UDP that carries Mobile IP's registration messages. PROVENANCE of these cases:
// ours. What is asserted is what ref/src/mobile_ip_reg_mgr.pr.c says.
//
// What its default configuration does is wait in its initial state: it registers the process and
// the protocol "ip-ip (MIP)" and "will not enable itself unless it is invoked by Mobile IP manager
// process in the node" (:367-390). What is NOT run here: the wake-up and everything after it,
// which needs the node's `mobile_ip_mgr` -- a child of the reference's IP that this product does
// not have -- and is unguarded without one (src/refport_tail_models.cpp says how).

namespace {

struct MipSeen {
    std::size_t found = 0;
    bool own_process = false;
    bool operator==(const MipSeen&) const = default;
};
MipSeen g_mip_seen;

// Another module of the node, looking for the registration manager at 1 s as the reference's
// Mobile IP manager would: by node and process name.
class MipReader final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_tail_mip_reader";
            d.initial = "init";
            d.states = {{"init", true, "init", "", "ask for the reading"}, {"idle", false, "", "", "read"}};
            d.transitions = {{"init", "idle", "", "", "tr_0"}, {"idle", "idle", "", "read", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(Binder& b) override {
        b.exec("init", &MipReader::init);
        b.exec("read", &MipReader::read);
    }

private:
    void init() { (void)kp::op_intrpt_schedule_self(1.0, 0); }
    void read() {
        const ObjId node = *kp::op_id_parent(*kp::op_id_self());
        auto found = oms::oms_pr_process_discover(kInvalidObjId, "",
                                                  {{"node objid", AttrValue{node}},
                                                   {"process name", AttrValue{std::string("mobile_ip_reg_mgr")}}});
        REQUIRE(found.has_value());
        g_mip_seen.found = found->size();
        if (found->size() == 1) g_mip_seen.own_process = found->front().module == g_kick_target;
    }
};

Run mip_run(std::uint32_t partitions = 1, std::uint32_t threads = 1) {
    g_mip_seen = {};
    return run({.model = "mobile_ip_reg_mgr", .seconds = 5.0, .partitions = partitions, .threads = threads,
                .setup = [](Network& net, ObjId mod) {
                    REQUIRE(net.models()
                                .add("test_tail_mip_reader",
                                     [] { return std::unique_ptr<Process>(std::make_unique<MipReader>()); })
                                .has_value());
                    ModuleAttrs a;
                    a.process_model = "test_tail_mip_reader";
                    REQUIRE(net.add_module(net.object(mod).parent, "reader", ModuleKind::Processor, a).has_value());
                }});
}

}  // namespace

TEST_CASE("mobile_ip_reg_mgr with its defaults registers itself and waits for the Mobile IP manager",
          "[refport][tail][mobile_ip_reg_mgr]") {
    const Run r = mip_run();
    INFO(joined(r.errors) << " | " << joined(r.driver_errors));
    CHECK(r.errors.empty());
    CHECK(r.driver_errors.empty());
    // One invocation, the begin-simulation interrupt: `Wait` is the initial state and blocks.
    CHECK(r.invocations == 1);
    CHECK(r.state == "Wait");
    CHECK(r.ends == 0);
    // :379-380 -- registered for the node under its own name, where the manager looks for it.
    CHECK(g_mip_seen.found == 1);
    CHECK(g_mip_seen.own_process);
}

TEST_CASE("mobile_ip_reg_mgr registers in every run of one program, not only the first",
          "[refport][tail][mobile_ip_reg_mgr]") {
    // `proto_reg_done` (:370) is a function static. The reference runs once a process; here the
    // reference's statics start over with each network (finding K50), so a second run takes the
    // same path as the first.
    const Run a = mip_run();
    const MipSeen first = g_mip_seen;
    const Run b = mip_run();
    CHECK(a.errors.empty());
    CHECK(b.errors.empty());
    CHECK(b.state == "Wait");
    CHECK(b.calls == a.calls);
    CHECK(g_mip_seen == first);
}

TEST_CASE("mobile_ip_reg_mgr declares the .pr.m's four Mobile IP compounds with their defaults",
          "[refport][tail][mobile_ip_reg_mgr]") {
    std::vector<AttrValue> got;
    std::size_t v6_router_rows = 99;
    (void)run({.model = "mobile_ip_reg_mgr", .seconds = 1.0,
               .setup = [&](Network& net, ObjId mod) {
                   REQUIRE((*net.models().declarer("mobile_ip_reg_mgr"))(net, mod).has_value());
                   const ObjId host = std::get<ObjId>(*net.attr(mod, "Mobile IP Host Parameters"));
                   REQUIRE(net.object(host).children.size() == 1);
                   const ObjId row = net.object(host).children.at(0);
                   got.push_back(*net.attr(row, "Home Agent IP Address"));
                   const ObjId reg = std::get<ObjId>(*net.attr(row, "Registration Parameters"));
                   REQUIRE(net.object(reg).children.size() == 1);
                   got.push_back(*net.attr(net.object(reg).children.at(0), "Lifetime Request"));
                   const ObjId v6 = std::get<ObjId>(*net.attr(mod, "Mobile IPv6 Host Parameters"));
                   REQUIRE(net.object(v6).children.size() == 1);
                   got.push_back(*net.attr(net.object(v6).children.at(0), "Home Agent Address"));
                   v6_router_rows =
                       net.object(std::get<ObjId>(*net.attr(mod, "Mobile IPv6 Router Parameters"))).children.size();
                   REQUIRE(net.attr(mod, "Mobile IP Router Parameters").has_value());
               }});
    REQUIRE(got.size() == 3);
    CHECK(std::get<std::string>(got[0]) == "Unassigned");
    CHECK(std::get<std::int64_t>(got[1]) == 1800);
    CHECK(std::get<std::string>(got[2]) == "-1");
    CHECK(v6_router_rows == 0);
}

TEST_CASE("mobile_ip_reg_mgr does the same at every thread count and partitioning",
          "[refport][tail][mobile_ip_reg_mgr][determinism]") {
    struct Key {
        std::string state;
        std::uint64_t invocations, calls;
        MipSeen seen;
        std::vector<std::string> errors;
        bool operator==(const Key&) const = default;
    };
    auto once = [](std::uint32_t partitions, std::uint32_t threads) {
        const Run r = mip_run(partitions, threads);
        return Key{r.state, r.invocations, r.calls, g_mip_seen, r.errors};
    };
    const Key base = once(1, 1);
    REQUIRE(base.state == "Wait");
    for (std::uint32_t partitions : {1u, 2u})
        for (std::uint32_t threads : {1u, 2u, 4u}) {
            INFO("partitions " << partitions << ", threads " << threads);
            CHECK(once(partitions, threads) == base);
        }
}
