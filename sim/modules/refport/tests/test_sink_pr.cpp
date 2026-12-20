// The reference's own generated process model base/sink.pr.c, compiled into this product and
// run by netlab::process::FsmEngine.
//
// PROVENANCE: ours. Nothing here is copied from the reference. What the cases assert is what the
// reference's file DEFINES -- its four states, the order its condition chains are evaluated in,
// which of two always-true transitions it takes, the five statistics it registers and the
// arithmetic its DISCARD exit executives perform -- and the expected numbers are computed here
// from the packet stream, not read out of a reference run.
//
// What it is for. PR #192 showed that the reference's hand-written C compiles against this
// product. This shows the harder thing: that the reference's GENERATED C, whose control flow is
// a state machine, can be driven by OUR state machine. The evidence is in three parts:
//
//   1. the table read out of the generated FSM_* macros agrees with the generated code at run
//      time -- same initial block, same transition targets, same state block;
//   2. the machine does what the reference's own file says it does, including taking the first
//      of DISCARD's two unconditional transitions and never reaching st_12 or st_13;
//   3. the figures it produces are bit-identical to this product's own hand-written `sink`
//      model on the same packet stream, and bit-identical across thread counts.

#include <catch2/catch_test_macros.hpp>

#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "netlab/process/models.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"

using namespace netlab;
using namespace netlab::process;

namespace {

bool same_bits(double a, double b) { return std::memcmp(&a, &b, sizeof a) == 0; }

constexpr std::string_view kBits = "Traffic Sink.Traffic Received (bits)";
constexpr std::string_view kBitsSec = "Traffic Sink.Traffic Received (bits/sec)";
constexpr std::string_view kPkts = "Traffic Sink.Traffic Received (packets)";
constexpr std::string_view kPktsSec = "Traffic Sink.Traffic Received (packets/sec)";
constexpr std::string_view kDelay = "Traffic Sink.End-to-End Delay (seconds)";

// One packet per entry: (time the source sends it, size in bits). A packet's creation time is
// the time op_pk_create ran and nothing may rewrite it, so the end-to-end delay the sink
// computes is the stream's propagation delay -- which is why the stream below has one. The
// delay is the same for every packet and the arrival times differ, so the two series the test
// checks still differ from each other.
struct Shot {
    double send;
    std::uint64_t bits;
};
const Shot kStream[] = {{1.0, 1024}, {2.5, 512}, {3.0, 4096}, {7.25, 64}, {9.0, 8192}};
// 250 ms: a round number of picoseconds, so (arrival - creation).seconds() is exact.
const SimTime kStreamDelay = SimTime::from_ms(250);

// A source that sends the stream above into stream 0 of its only output, and nothing else. It is
// a netlab model, not a reference one: the point of the test is the sink.
class Shooter final : public Process {
public:
    static const FsmDef& table() {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "shooter";
            d.initial = "init";
            d.states = {{"init", true, "init", "", ""}, {"fire", false, "", "fire", ""}};
            d.transitions = {{"init", "fire", "default", "", "tr_0"}, {"fire", "fire", "", "", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    const FsmDef& fsm() const override { return table(); }
    void bind(Binder& b) override {
        b.exec("init", &Shooter::init_enter);
        b.exec("fire", &Shooter::fire_exit);
    }

private:
    void init_enter() {
        for (std::size_t i = 0; i < std::size(kStream); ++i)
            (void)kp::op_intrpt_schedule_self(SimTime::from_seconds(kStream[i].send), static_cast<int>(i));
    }
    void fire_exit() {
        const int code = intrpt().code;
        if (code < 0 || code >= static_cast<int>(std::size(kStream))) return;
        const Shot& s = kStream[static_cast<std::size_t>(code)];
        auto pk = kp::op_pk_create(s.bits);
        if (!pk) return;
        (void)kp::op_pk_send(std::move(*pk), 0);
    }
};

struct Built {
    ObjId src = kInvalidObjId, sink = kInvalidObjId;
};

// src -> sink, with the sink running `model`. Returns the two module objids.
Built build(Network& net, const std::string& model) {
    const ObjId node = *net.add_node("n");
    ModuleAttrs a;
    a.process_model = "shooter";
    const ObjId src = *net.add_module(node, "src", ModuleKind::Processor, a);
    a.process_model = model;
    const ObjId snk = *net.add_module(node, "snk", ModuleKind::Processor, a);
    StreamAttrs sa;
    sa.delay = kStreamDelay;
    (void)net.add_stream(src, snk, sa);
    return {src, snk};
}

// The five local series of a sink module, keyed by statistic name.
std::map<std::string, std::vector<Sample>> local_series(const Network& net, ObjId module) {
    std::map<std::string, std::vector<Sample>> out;
    for (std::string_view name : {kBits, kBitsSec, kPkts, kPktsSec, kDelay}) {
        const std::vector<Sample>* s = net.local_stat(module, name);
        out[std::string(name)] = s ? *s : std::vector<Sample>{};
    }
    return out;
}

}  // namespace

TEST_CASE("the table read out of sink.pr.c is the reference's own machine", "[refport][pr]") {
    const FsmDef& d = *refport::sink_model().def;
    REQUIRE(d.model == "sink");
    // Four states: the shipped model carries two the author left behind.
    REQUIRE(d.states.size() == 4);
    CHECK(d.states[0].name == "DISCARD");
    CHECK(d.states[1].name == "INIT");
    CHECK(d.states[2].name == "st_12");
    CHECK(d.states[3].name == "st_13");
    // INIT is the only forced state and the initial one; _op_sink_init's `*init_block_ptr = 2`
    // is block 2, which is state 1's enter executives. RefProcess checks that at construction.
    CHECK(d.initial == "INIT");
    CHECK(d.states[1].forced);
    CHECK_FALSE(d.states[0].forced);
    CHECK_FALSE(d.states[2].forced);
    CHECK_FALSE(d.states[3].forced);
    // DISCARD's two transitions, in the order the generated chain evaluates them. Both
    // conditions are the literal (1), so the first always wins and st_12 is unreachable.
    REQUIRE(d.transitions.size() == 6);
    CHECK(d.transitions[0].from == "DISCARD");
    CHECK(d.transitions[0].to == "DISCARD");
    CHECK(d.transitions[1].to == "st_12");
    CHECK(d.transitions[2].condition == "default");  // INIT -> DISCARD
    // The five statistics, local and global, group "Traffic Sink", undimensioned.
    REQUIRE(d.statistics.size() == 10);
    for (const StatDef& s : d.statistics) {
        CHECK(s.group == "Traffic Sink");
        CHECK(s.dimension == 0);
    }
    CHECK(d.statistics[0].scope == StatScope::Local);
    CHECK(d.statistics[5].scope == StatScope::Global);
    CHECK(d.intrpts.begsim);

    // The model compiles against our engine's compiler: unknown states, duplicate defaults and
    // unbound names are all refused there, so this is also the check that every executive and
    // condition the table names is one RefProcess binds.
    refport::RefProcess p{refport::sink_model()};
    REQUIRE(p.driver_errors().empty());
    REQUIRE(p.state_block() != nullptr);
    Binder b{&p};
    p.bind(b);
    auto engine = FsmEngine::compile(d, b);
    REQUIRE(engine.has_value());
}

TEST_CASE("_op_sink_svar hands out the state variables the generated file declares", "[refport][pr]") {
    refport::RefProcess p{refport::sink_model()};
    REQUIRE(p.state_block() != nullptr);
    // Every one of the ten, and nothing else. The addresses are inside the state block and all
    // distinct, which is what says the generated struct is laid out as it declares itself.
    const char* const names[] = {
        "bits_rcvd_stathandle",      "bitssec_rcvd_stathandle",  "pkts_rcvd_stathandle",
        "pktssec_rcvd_stathandle",   "ete_delay_stathandle",     "bits_rcvd_gstathandle",
        "bitssec_rcvd_gstathandle",  "pkts_rcvd_gstathandle",    "pktssec_rcvd_gstathandle",
        "ete_delay_gstathandle",
    };
    std::vector<void*> seen;
    for (const char* n : names) {
        void* v = p.svar(n);
        INFO(n);
        REQUIRE(v != nullptr);
        CHECK(v >= p.state_block());
        for (void* other : seen) CHECK(other != v);
        seen.push_back(v);
    }
    CHECK(p.svar("no_such_variable") == nullptr);
    CHECK(p.driver_errors().empty());
}

TEST_CASE("the reference's sink runs on our engine and counts what it says it counts", "[refport][pr]") {
    Network net({.seed = 1});
    (void)net.models().add("shooter", [] { return std::unique_ptr<Process>(std::make_unique<Shooter>()); });
    (void)net.models().add("ref_sink", [] {
        return std::unique_ptr<Process>(std::make_unique<refport::RefProcess>(refport::sink_model()));
    });
    const Built b = build(net, "ref_sink");

    // The engine's own trace, collected from the first invocation on: this is the state sequence
    // the reference's file describes, and it is produced by our engine, not by the file's own
    // block switch.
    std::vector<std::string> trace;
    ProcessorModule* snk = net.module(b.sink);
    REQUIRE(snk != nullptr);
    Process* proc = snk->process(snk->root());
    REQUIRE(proc != nullptr);
    auto* ref = dynamic_cast<refport::RefProcess*>(proc);
    REQUIRE(ref != nullptr);
    proc->engine().trace = [&trace](std::string_view what, std::string_view name) {
        trace.emplace_back(std::string(what) + ":" + std::string(name));
    };

    REQUIRE(net.run_until(SimTime::from_seconds(20)));
    CHECK(net.errors().empty());
    CHECK(ref->driver_errors().empty());

    // begsim enters the forced INIT, leaves it at once, takes its default transition and blocks
    // in DISCARD. That is one invocation; each of the five packets is another.
    CHECK(proc->engine().invocations() == 1 + std::size(kStream));
    // One call into sink.pr.c per invocation: the engine's step is a whole invocation, so the
    // forced INIT and the unforced DISCARD it falls into share one C frame, as they do under the
    // reference's own kernel. See the chain section of netlab/process/fsm.hpp.
    CHECK(ref->generated_calls() == proc->engine().invocations());
    CHECK(proc->engine().chain_mode());
    CHECK(proc->engine().state_name() == "DISCARD");
    // Each arrival evaluates DISCARD's chain and finds BOTH conditions true. The engine takes the
    // first and counts the ambiguity; the reference's own generated chain reaches case 0 the same
    // way, which is why st_12 is dead code in the shipped model.
    CHECK(proc->engine().ambiguous_transitions() == std::size(kStream));

    REQUIRE(trace.size() >= 4);
    CHECK(trace[0] == "enter:INIT");
    CHECK(trace[1] == "exit:INIT");
    CHECK(trace[2] == "trans:tr_12");
    CHECK(trace[3] == "enter:DISCARD");
    CHECK(trace[4] == "block:DISCARD");
    for (const std::string& line : trace) {
        CHECK(line.find("st_12") == std::string::npos);
        CHECK(line.find("st_13") == std::string::npos);
    }

    // The arithmetic of the DISCARD exit executives, sample for sample: the bits series carries
    // the packet's total size, the delay series op_sim_time() - op_pk_creation_time_get(), and
    // the per-second series the reference's own double write (the value, then a zero).
    const auto series = local_series(net, b.sink);
    REQUIRE(series.at(std::string(kPkts)).size() == std::size(kStream));
    REQUIRE(series.at(std::string(kBits)).size() == std::size(kStream));
    REQUIRE(series.at(std::string(kDelay)).size() == std::size(kStream));
    REQUIRE(series.at(std::string(kBitsSec)).size() == 2 * std::size(kStream));
    REQUIRE(series.at(std::string(kPktsSec)).size() == 2 * std::size(kStream));
    for (std::size_t i = 0; i < std::size(kStream); ++i) {
        const Shot& s = kStream[i];
        INFO("packet " << i);
        const SimTime arrival = SimTime::from_seconds(s.send) + kStreamDelay;
        const Sample& bits = series.at(std::string(kBits))[i];
        CHECK(bits.time == arrival);
        CHECK(same_bits(bits.value, static_cast<double>(s.bits)));
        CHECK(same_bits(series.at(std::string(kPkts))[i].value, 1.0));
        CHECK(same_bits(series.at(std::string(kDelay))[i].value, kStreamDelay.seconds()));
        CHECK(same_bits(series.at(std::string(kBitsSec))[2 * i].value, static_cast<double>(s.bits)));
        CHECK(same_bits(series.at(std::string(kBitsSec))[2 * i + 1].value, 0.0));
        CHECK(same_bits(series.at(std::string(kPktsSec))[2 * i].value, 1.0));
        CHECK(same_bits(series.at(std::string(kPktsSec))[2 * i + 1].value, 0.0));
    }
    // And the global copies, which the reference registers under the same names.
    CHECK(net.global_stat(kPkts).size() == std::size(kStream));
    CHECK(net.global_stat(kBits).size() == std::size(kStream));
}

TEST_CASE("the reference's sink and this product's own agree sample for sample", "[refport][pr]") {
    // Two runs of the same network, one with the generated model and one with
    // netlab::process::models::Sink, which was written from the same .pr.m by hand before the
    // file could be compiled. The series have to be identical bit for bit. Where they are not,
    // one of the two is wrong about the reference, and this is what says which.
    auto run = [](const std::string& model) {
        Network net({.seed = 1});
        (void)net.models().add("shooter", [] { return std::unique_ptr<Process>(std::make_unique<Shooter>()); });
        (void)net.models().add("ref_sink", [] {
            return std::unique_ptr<Process>(std::make_unique<refport::RefProcess>(refport::sink_model()));
        });
        (void)net.models().add("cpp_sink", [] { return std::unique_ptr<Process>(std::make_unique<models::Sink>()); });
        const Built b = build(net, model);
        REQUIRE(net.run_until(SimTime::from_seconds(20)));
        CHECK(net.errors().empty());
        return local_series(net, b.sink);
    };
    const auto ported = run("ref_sink");
    const auto ours = run("cpp_sink");
    REQUIRE(ported.size() == ours.size());
    for (const auto& [name, samples] : ported) {
        INFO(name);
        const auto& mine = ours.at(name);
        REQUIRE(samples.size() == mine.size());
        for (std::size_t i = 0; i < samples.size(); ++i) {
            INFO("sample " << i);
            CHECK(samples[i].time == mine[i].time);
            CHECK(same_bits(samples[i].value, mine[i].value));
        }
    }
}

TEST_CASE("the ported model is bit-identical across thread counts", "[refport][pr][determinism]") {
    // Determinism is a contract and ported code is held to it. The sink draws nothing from the
    // rng and orders no container, so what this tests is the seam: the state-variable block is
    // per process and per thread, and the FSM driver's own frame is thread-local. Get either
    // wrong and two partitions running at once read each other's state.
    //
    // Two nodes, each with its own source and sink, in two partitions, over 1/2/4/8 worker
    // threads. The cross-partition streams need a delay, which is why each node keeps its pair.
    auto run = [](unsigned threads) {
        NetworkConfig cfg;
        cfg.seed = 1;
        cfg.partitions = 2;
        cfg.threads = threads;
        Network net(cfg);
        (void)net.models().add("shooter", [] { return std::unique_ptr<Process>(std::make_unique<Shooter>()); });
        (void)net.models().add("ref_sink", [] {
            return std::unique_ptr<Process>(std::make_unique<refport::RefProcess>(refport::sink_model()));
        });
        std::vector<ObjId> sinks;
        for (int p = 0; p < 2; ++p) {
            const ObjId node = *net.add_node("n" + std::to_string(p), static_cast<kernel::PartitionId>(p));
            ModuleAttrs a;
            a.process_model = "shooter";
            const ObjId src = *net.add_module(node, "src", ModuleKind::Processor, a);
            a.process_model = "ref_sink";
            const ObjId snk = *net.add_module(node, "snk", ModuleKind::Processor, a);
            StreamAttrs sa;
            sa.delay = kStreamDelay;
            (void)net.add_stream(src, snk, sa);
            sinks.push_back(snk);
        }
        REQUIRE(net.run_until(SimTime::from_seconds(20)));
        CHECK(net.errors().empty());
        std::vector<Sample> all;
        for (ObjId s : sinks)
            for (const auto& [name, samples] : local_series(net, s))
                all.insert(all.end(), samples.begin(), samples.end());
        for (std::string_view name : {kBits, kBitsSec, kPkts, kPktsSec, kDelay}) {
            const auto g = net.global_stat(name);
            all.insert(all.end(), g.begin(), g.end());
        }
        return all;
    };

    const auto expected = run(1);
    REQUIRE_FALSE(expected.empty());
    for (unsigned threads : {2u, 4u, 8u}) {
        const auto got = run(threads);
        INFO("threads " << threads);
        REQUIRE(got.size() == expected.size());
        for (std::size_t i = 0; i < got.size(); ++i) {
            CHECK(got[i].time == expected[i].time);
            CHECK(same_bits(got[i].value, expected[i].value));
        }
    }
}

TEST_CASE("register_ref_models publishes the model, and says so when the name is taken",
          "[refport][pr]") {
    process::ProcessModelRegistry reg;
    REQUIRE(netlab::refport::register_ref_models(reg).has_value());
    REQUIRE(reg.find("sink") != nullptr);

    // The hand-written model of the same name wins if it is registered first, because add()
    // refuses a duplicate. The caller has to be able to see that, which is why the function
    // returns a status: a device that asked for the reference's sink and silently got the other
    // one is the failure mode this guards.
    process::ProcessModelRegistry taken;
    process::models::register_std_models(taken);
    REQUIRE(taken.find("sink") != nullptr);
    const auto status = netlab::refport::register_ref_models(taken);
    REQUIRE_FALSE(status.has_value());
    CHECK(status.error() == process::KpError::Duplicate);

    // ...and the refusal of ONE model must not hide the rest. register_ref_models used to return
    // on the first failure, so with register_std_models called first -- which every module that
    // builds a network does, through its own register_models -- add("sink") refused, the function
    // returned, and "ip_encap_v4" was never reached. The 213 devices that name it stayed blocked
    // while the registry looked as though it held the model. This is the assertion that pins it.
    CHECK(taken.find("ip_encap_v4") != nullptr);
}
