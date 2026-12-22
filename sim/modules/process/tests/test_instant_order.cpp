// The order of the events of one instant, shape by shape, against what the reference did.
//
// PROVENANCE: ours. The script below is the one ~/netlab-oracles/opnet/ema/src/NLTRmk.em.c (mode 5)
// runs in the reference: ten modules A..J = n0.pa, n0.q, n1.pa, ... n4.q; n3's queue H has module
// priority 10 and node n4 (I, J) has node priority 10; one link n0 -> n1 on which a 1024-bit packet
// sent at 8.0 arrives at exactly 8.001953125. Every "setup" (codes 1001..1083) runs alone at its
// own instant, so the order of the setups decides nothing; what is compared is what ran at each
// shape's instant. `reference` is that instant's lines of
// ~/netlab-oracles/opnet/ema/refroot/tr-k43-k72/o-mode5.txt, in order (finding K72).
//
// A shape this kernel does not reproduce yet carries `ours`: the order it runs here, pinned so that
// the commit which changes it has to say so. A shape with no `ours` is asserted equal.
#include <catch2/catch_test_macros.hpp>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

#include "testnet.hpp"

using namespace netlab;
using namespace netlab::process;
using namespace netlab::process::kp;
using namespace netlab::process::testing;

namespace {

struct Ran {
    SimTime at{};
    std::string what;  // "F:SELF:100", "B:STRM:0", "call:CALL:600"
};

struct Probe {
    std::vector<Ran> ran;
    std::vector<std::string> begsim;
    std::size_t errors = 0;
};

Probe run_probe(std::uint32_t parts = 1, std::uint32_t threads = 1) {
    Probe out;
    Network net({.seed = 11, .partitions = parts, .threads = threads});
    auto plain = add_scripted(net, "probe");
    auto prio = add_scripted(net, "probe_prio");
    prio->priority = 10;
    auto trx = add_scripted(net, "trx");
    trx->take_packets = false;
    std::vector<ObjId> mod(10), tx(5), rx(5), node(5);
    for (std::size_t i = 0; i < 5; ++i) {
        node[i] = *net.add_node("n" + std::to_string(i));
        ModuleAttrs a;
        a.process_model = "probe";
        mod[2 * i] = *net.add_module(node[i], "pa", ModuleKind::Processor, a);
        a.process_model = i == 3 ? "probe_prio" : "probe";
        mod[2 * i + 1] = *net.add_module(node[i], "q", ModuleKind::Queue, a);
        a.process_model = "trx";
        rx[i] = *net.add_module(node[i], "pt_rx", ModuleKind::PtRx, a);
        tx[i] = *net.add_module(node[i], "pt_tx", ModuleKind::PtTx, a);
        REQUIRE(net.add_stream(mod[2 * i], mod[2 * i + 1], StreamAttrs{.src_index = 0, .dest_index = 0}).has_value());
        REQUIRE(net.add_stream(mod[2 * i], mod[2 * i + 1], StreamAttrs{.src_index = 1, .dest_index = 1}).has_value());
        REQUIRE(net.add_stream(mod[2 * i + 1], mod[2 * i], StreamAttrs{.src_index = 0, .dest_index = 0}).has_value());
        REQUIRE(net.add_stream(mod[2 * i + 1], tx[i], StreamAttrs{.src_index = 1, .dest_index = 0}).has_value());
        REQUIRE(net.add_stream(rx[i], mod[2 * i + 1], StreamAttrs{.src_index = 0, .dest_index = 2}).has_value());
    }
    net.set_attr(node[4], "priority", AttrValue{std::int64_t{10}});
    LinkAttrs la;
    la.data_rate = 1048576.0;
    la.delay = SimTime::from_seconds(0.0009765625);
    REQUIRE(net.add_link("l0", LinkEnds{tx[0], rx[0], tx[1], rx[1]}, la).has_value());
    // The transmitter holds a packet for its transmission time and the link adds its delay: ONE
    // event from the send to the far receiver, which is what the reference's link is measured to
    // be (shape E9). The receiver passes it up at once.
    trx->on_intrpt = [&net](Process& p, const Interrupt& in) {
        if (in.type != IntrptType::Stream) return;
        auto pk = op_pk_get(in.strm);
        if (!pk) return;
        if (net.object(p.module().objid()).type == ObjType::PtRx) {
            (void)op_pk_send(std::move(*pk), 0);
        } else {
            const double bits = static_cast<double>(pk->size_bits());
            (void)op_pk_send_delayed(std::move(*pk), 0, bits / 1048576.0);
        }
    };

    std::map<ObjId, int> role;
    for (int r = 0; r < 10; ++r) role[mod[static_cast<std::size_t>(r)]] = r;
    const auto letter = [](int r) { return std::string(1, static_cast<char>('A' + r)); };
    const auto self = [](double t, int code) { (void)op_intrpt_schedule_self(t, code); };
    const auto remote = [&mod](double t, int code, int r) {
        (void)op_intrpt_schedule_remote(t, code, mod[static_cast<std::size_t>(r)]);
    };
    const auto send = [](int strm, std::uint64_t bits) {
        auto pk = op_pk_create(bits);
        if (pk) (void)op_pk_send(std::move(*pk), strm);
    };
    const auto call_at = [&out](SimTime t, int code) {
        (void)op_intrpt_schedule_call(
            t, code,
            [&out, code](void*) {
                out.ran.push_back({op_sim_time().value_or(SimTime{}), "call:CALL:" + std::to_string(code)});
            },
            nullptr);
    };
    const auto call = [&call_at](double t, int code) { call_at(SimTime::from_seconds(t), code); };
    // "for now": the current instant as the kernel holds it, not a double that went there and back
    const auto selfn = [](int code) { (void)op_intrpt_schedule_self(op_sim_time().value_or(SimTime{}), code); };
    const auto remoten = [&mod](int code, int r) {
        (void)op_intrpt_schedule_remote(op_sim_time().value_or(SimTime{}), code, mod[static_cast<std::size_t>(r)]);
    };
    const auto calln = [&call_at](int code) { call_at(op_sim_time().value_or(SimTime{}), code); };
    Evhandle kept{};

    const auto on_init = [&](Process& p) {
        const int r = role.at(p.module().objid());
        out.begsim.push_back(letter(r));
        if (r == 5) for (auto [t, c] : {std::pair{0.10, 1001}, {0.14, 1005}, {0.21, 1011}, {0.43, 1043}, {0.50, 1050}, {0.62, 1062}, {0.64, 1064}}) self(t, c);
        if (r == 3) self(0.11, 1002);
        if (r == 1) for (auto [t, c] : {std::pair{0.12, 1003}, {0.22, 1012}, {0.25, 1015}, {0.31, 1031}, {0.70, 1070}}) self(t, c);
        if (r == 0) for (auto [t, c] : {std::pair{0.13, 1004}, {0.20, 1010}, {0.24, 1014}, {0.27, 1017}, {0.30, 1030}, {0.40, 1040}, {0.42, 1042}, {0.44, 1044}, {0.51, 1051}, {0.60, 1060}, {0.63, 1063}, {0.74, 1074}, {0.2971, 1022}, {0.2974, 1025}, {0.2987, 1027}, {0.80, 1080}, {0.82, 1082}}) self(t, c);
        if (r == 2) for (auto [t, c] : {std::pair{0.23, 1013}, {0.26, 1016}, {0.297, 1021}, {0.32, 1032}, {0.41, 1041}, {0.61, 1061}, {0.71, 1071}, {0.2985, 1026}, {0.2989, 1029}, {0.81, 1081}}) self(t, c);
        if (r == 7) for (auto [t, c] : {std::pair{0.28, 1018}, {0.2972, 1023}}) self(t, c);
        if (r == 9) for (auto [t, c] : {std::pair{0.29, 1019}, {0.2973, 1024}}) self(t, c);
        if (r == 8) self(0.295, 1020);
        if (r == 4) for (auto [t, c] : {std::pair{0.72, 1072}, {0.83, 1083}}) self(t, c);
        if (r == 6) for (auto [t, c] : {std::pair{0.73, 1073}, {0.2988, 1028}}) self(t, c);
    };
    const auto on_intrpt = [&](Process& p, const Interrupt& in) {
        const int r = role.at(p.module().objid());
        const double now = op_sim_time_sec().value_or(0.0);
        const SimTime at = in.time;
        if (in.type == IntrptType::Stream) {
            out.ran.push_back({at, letter(r) + ":STRM:" + std::to_string(in.strm)});
            if (auto pk = op_pk_get(in.strm)) (void)op_pk_destroy(*pk);
            if (r == 3 && now > 7.5) selfn(704);
            return;
        }
        if (in.type != IntrptType::Self && in.type != IntrptType::Remote) return;
        out.ran.push_back({at, letter(r) + (in.type == IntrptType::Self ? ":SELF:" : ":REMOTE:") + std::to_string(in.code)});
        switch (in.code) {
            case 1001: self(1.0, 100); break;
            case 1002: self(1.0, 101); break;
            case 1003: self(1.0, 102); break;
            case 1004: self(1.0, 103); break;
            case 1005: self(1.0, 104); break;
            case 1010: self(2.0, 200); break;
            case 1011: (void)op_intrpt_priority_set(IntrptType::Self, 201, 5); self(2.0, 201); break;
            case 1012: (void)op_intrpt_priority_set(IntrptType::Self, 202, -5); self(2.0, 202); break;
            case 1013: self(2.0, 203); break;
            case 1014: (void)op_intrpt_priority_set(IntrptType::Self, 221, 5); self(2.2, 220); break;
            case 1015: self(2.2, 222); break;
            case 1016: self(2.2, 223); break;
            case 220: selfn(221); selfn(224); break;
            case 1017: self(2.5, 250); break;
            case 1018: self(2.5, 251); break;
            case 1019: self(2.5, 252); break;
            case 1020: self(2.5, 253); break;
            case 1021: self(2.5, 254); break;
            case 1022: (void)op_intrpt_priority_set(IntrptType::Self, 270, 5); self(2.7, 270); break;
            case 1023: self(2.7, 271); break;
            case 1024: self(2.7, 272); break;
            case 1025: (void)op_intrpt_priority_set(IntrptType::Self, 273, 20); self(2.7, 273); break;
            case 1026: self(2.8, 280); break;
            case 1027: remote(2.8, 281, 7); break;
            case 1028: self(2.9, 2900); break;
            case 1029: self(2.9, 290); break;
            case 2900: send(0, 8); selfn(291); break;
            case 1030: self(3.0, 3000); break;
            case 1031: self(3.0, 302); break;
            case 1032: self(3.0, 303); break;
            case 3000: {
                selfn(300);
                send(0, 8);
                selfn(301);
                if (auto pk = op_pk_create(8)) (void)op_pk_send_delayed(std::move(*pk), 1, 0.0);
                selfn(304);
                break;
            }
            case 1040: self(4.0, 4000); break;
            case 1041: self(4.0, 403); break;
            case 4000: remoten(400, 5); selfn(401); remoten(402, 3); break;
            case 1042: remote(4.5, 410, 5); break;
            case 1043: self(4.5, 411); break;
            case 1044: remote(4.5, 412, 5); break;
            case 1050: self(5.0, 5000); break;
            case 1051: self(5.0, 5001); break;
            case 5000: selfn(500); break;
            case 5001: selfn(501); break;
            case 500: remoten(502, 0); break;
            case 501: remoten(503, 5); break;
            case 1060: self(6.0, 6000); break;
            case 1061: self(6.0, 602); break;
            case 6000: calln(600); selfn(601); break;
            case 1062: call(6.5, 610); break;
            case 1063: self(6.5, 611); break;
            case 1064: call(6.5, 612); break;
            case 1070: self(8.0, 8000); break;
            case 8000: send(1, 1024); break;
            case 1071: self(8.001953125, 700); break;
            case 700: selfn(705); break;
            case 701: selfn(706); break;
            case 703: selfn(707); break;
            case 702: selfn(708); break;
            case 1072: self(8.0005, 8001); break;
            case 8001: self(8.001953125, 701); break;
            case 1073: self(8.0015, 8002); break;
            case 8002: self(8.001953125, 702); break;
            case 1074: self(8.0009765625, 8003); break;
            case 8003: self(8.001953125, 703); break;
            case 1080: kept = op_intrpt_schedule_self(9.0, 900).value_or(Evhandle{}); break;
            case 1081: self(9.0, 901); break;
            case 1082: (void)op_ev_cancel(kept); self(9.0, 902); break;
            case 1083: self(9.0, 903); break;
            default: break;
        }
    };
    for (auto* h : {plain.get(), prio.get()}) {
        h->on_init = on_init;
        h->on_intrpt = on_intrpt;
    }
    (void)net.run_until(sec(10));
    out.errors = net.errors().size();
    return out;
}

std::string at_instant(const Probe& p, double t) {
    std::string s;
    for (const Ran& r : p.ran)
        if (r.at == SimTime::from_seconds(t)) s += (s.empty() ? "" : " ") + r.what;
    return s;
}

struct Shape {
    const char* name;
    double at;
    const char* reference;
    const char* ours;  // nullptr: this kernel runs the reference's order
};

const char* const kBegsimReference = "IJHACEGBDF";
const char* const kBegsimOurs = "IJHACEGBDF";

const Shape kShapes[] = {
    {"E1 one future instant, scheduled from five earlier ones against object order", 1.0,
     "F:SELF:100 D:SELF:101 B:SELF:102 A:SELF:103 F:SELF:104", "A:SELF:103 B:SELF:102 D:SELF:101 F:SELF:100 F:SELF:104"},
    {"E2 op_intrpt_priority_set: higher first, FIFO among equals", 2.0,
     "F:SELF:201 A:SELF:200 C:SELF:203 B:SELF:202", nullptr},
    {"E2b a prioritised event scheduled for now jumps what is pending for now", 2.2,
     "A:SELF:220 A:SELF:221 B:SELF:222 C:SELF:223 A:SELF:224", "A:SELF:220 A:SELF:221 A:SELF:224 B:SELF:222 C:SELF:223"},
    {"E2c node priority, then module priority, then FIFO", 2.5,
     "J:SELF:252 I:SELF:253 H:SELF:251 A:SELF:250 C:SELF:254", "I:SELF:253 J:SELF:252 H:SELF:251 A:SELF:250 C:SELF:254"},
    {"E2d node, module and interrupt priority together", 2.7,
     "J:SELF:272 H:SELF:271 A:SELF:273 A:SELF:270", nullptr},
    {"E2e a remote interrupt takes the priority of the module it is delivered to", 2.8,
     "H:REMOTE:281 C:SELF:280", nullptr},
    {"E2e a stream interrupt does too", 2.9,
     "G:SELF:2900 H:STRM:0 C:SELF:290 G:SELF:291", "C:SELF:290 G:SELF:2900 H:STRM:0 G:SELF:291"},
    {"E3 zero-delay stream interrupts are entries in the same FIFO", 3.0,
     "A:SELF:3000 B:SELF:302 C:SELF:303 A:SELF:300 B:STRM:0 A:SELF:301 B:STRM:1 A:SELF:304", "A:SELF:3000 A:SELF:300 B:STRM:0 A:SELF:301 B:STRM:1 A:SELF:304 B:SELF:302 C:SELF:303"},
    {"E4 remote interrupts for now", 4.0,
     "A:SELF:4000 C:SELF:403 F:REMOTE:400 A:SELF:401 D:REMOTE:402", "A:SELF:4000 F:REMOTE:400 A:SELF:401 D:REMOTE:402 C:SELF:403"},
    {"E4 remote interrupts for later", 4.5,
     "F:REMOTE:410 F:SELF:411 F:REMOTE:412", "F:REMOTE:410 F:REMOTE:412 F:SELF:411"},
    {"E5 rounds: children run in their parents' order, not in object order", 5.0,
     "F:SELF:5000 A:SELF:5001 F:SELF:500 A:SELF:501 A:REMOTE:502 F:REMOTE:503", "A:SELF:5001 A:SELF:501 F:REMOTE:503 F:SELF:5000 F:SELF:500 A:REMOTE:502"},
    {"E6 procedure interrupts for now", 6.0,
     "A:SELF:6000 C:SELF:602 call:CALL:600 A:SELF:601", "A:SELF:6000 call:CALL:600 A:SELF:601 C:SELF:602"},
    {"E6 procedure interrupts for later", 6.5,
     "call:CALL:610 A:SELF:611 call:CALL:612", "A:SELF:611 call:CALL:610 call:CALL:612"},
    {"E9 a link's delivery takes its place when the packet is sent", 8.001953125,
     "C:SELF:700 E:SELF:701 A:SELF:703 G:SELF:702 C:SELF:705 D:STRM:2 E:SELF:706 A:SELF:707 G:SELF:708 D:SELF:704", "A:SELF:703 A:SELF:707 C:SELF:700 C:SELF:705 D:STRM:2 D:SELF:704 E:SELF:701 E:SELF:706 G:SELF:702 G:SELF:708"},
    {"E10 an event cancelled and scheduled again takes a new place", 9.0,
     "C:SELF:901 A:SELF:902 E:SELF:903", "A:SELF:902 C:SELF:901 E:SELF:903"},
};

}  // namespace

TEST_CASE("K72 the order of one instant, shape by shape, against the reference", "[order][k72]") {
    const Probe p = run_probe();
    REQUIRE(p.errors == 0);
    for (const Shape& s : kShapes) {
        INFO(s.name);
        const std::string got = at_instant(p, s.at);
        if (s.ours == nullptr) {
            CHECK(got == std::string(s.reference));
        } else {
            CHECK(got != std::string(s.reference));  // the day it matches, delete `ours`
            CHECK(got == std::string(s.ours));
        }
    }
    // Begsim in the reference: node priority, module priority, processors before queues, object id.
    std::string b;
    for (const std::string& x : p.begsim) b += x;
    if (std::string(kBegsimOurs) == kBegsimReference) {
        CHECK(b == kBegsimReference);
    } else {
        CHECK(b == kBegsimOurs);
    }
}
// What this kernel runs at each shape's instant, printed: the producer of every `ours` above.
//   netlab_process_tests "[.][k72-print]"
TEST_CASE("K72 print what runs at each shape's instant", "[.][k72-print]") {
    const Probe p = run_probe();
    for (const Shape& s : kShapes) std::printf("%s\n  %s\n", s.name, at_instant(p, s.at).c_str());
    std::string b;
    for (const std::string& x : p.begsim) b += x;
    std::printf("begsim %s, errors %zu\n", b.c_str(), p.errors);
}
