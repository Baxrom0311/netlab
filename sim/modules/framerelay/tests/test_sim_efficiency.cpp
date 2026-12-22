// Finding F13: the reference's Frame Relay models run in "Timer Management Efficiency" unless a
// scenario says otherwise, and in that mode a policing PVC has no Tc timer at all. The measurement
// interval is closed by the conformance test of the next frame, the `Bit Usage Counter` sample is
// written then and dated at the boundary that went by, and an idle PVC costs nothing.
//
// What is asserted here is what the reference's source does (frms_support_v2.ex.c:40-112,
// frms_frad_conn_v2.pr.c:1173-1203, :1318-1363, :1985-2020), in both modes, and what is and is
// not the same between them.
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "frnet.hpp"

using namespace netlab::framerelay;
using namespace netlab::framerelay::testing;

namespace {

// One FRAD with one PVC, a switch, and a zero-CIR FRAD at the far end to count what arrives.
struct Rig {
    Net net;
    ObjId a = kInvalidObjId, b = kInvalidObjId, s = kInvalidObjId;

    Rig(const AccessPvc& a_pvc, std::vector<SendSpec> sends, std::optional<std::string> mode = std::nullopt) {
        AccessConfig ca;
        ca.pvcs = {a_pvc};
        ca.default_rate_bps = kRateT1;
        AccessConfig cb;
        cb.pvcs = {pvc(100, 0, 0, 0, 0)};
        cb.default_rate_bps = kRateT1;
        SwitchConfig cs;
        cs.port_count = 2;
        cs.default_rate_bps = kRateT1;
        cs.table = {{0, a_pvc.dlci, 1, 100}, {1, 100, 0, a_pvc.dlci}};
        a = net.add_access("a", ca, 1, std::move(sends)).fr;
        b = net.add_access("b", cb, 1).fr;
        s = net.add_switch("s", cs);
        REQUIRE(net.link(a, 0, s, 0, SimTime{}));
        REQUIRE(net.link(s, 1, b, 0, SimTime{}));
        // The attribute is written as the STRING a scenario would carry, not through our enum, so
        // that what is tested is what the model makes of the reference's own values.
        if (mode) net.network().set_sim_attr(kSimAttrEfficiencyMode, netlab::process::AttrValue{*mode});
    }
    const FrAccess* acc() const { return net.access_process("a"); }
    std::vector<std::pair<std::int64_t, double>> buc() const {
        std::vector<std::pair<std::int64_t, double>> out;
        for (const Sample& x : net.stat(a, stat_name::kPvcBitUsageCounter, 0)) out.emplace_back(x.time.ps(), x.value);
        return out;
    }
};

constexpr std::int64_t kPsPerMs = 1'000'000'000;
std::pair<std::int64_t, double> at_ms(std::int64_t ms, double v) { return {ms * kPsPerMs, v}; }

}  // namespace

TEST_CASE("F13 the four mode names, and what any other string means", "[framerelay][efficiency]") {
    CHECK(parse_sim_efficiency("Timer Management Efficiency") == SimEfficiency::TimerManagement);
    CHECK(parse_sim_efficiency("Transmission Efficiency") == SimEfficiency::Transmission);
    CHECK(parse_sim_efficiency("All Sim Efficiencies") == SimEfficiency::All);
    CHECK(parse_sim_efficiency("No Sim Efficiency") == SimEfficiency::None);
    // `frms_sim_eff_mode_determine` ends in a bare `else`: whatever is not one of the other three
    // names turns every efficiency OFF. A misspelt "Timer Management Efficiency" is therefore not
    // the default, it is the opposite of it.
    CHECK(parse_sim_efficiency("timer management efficiency") == SimEfficiency::None);
    CHECK(parse_sim_efficiency("") == SimEfficiency::None);
    for (const SimEfficiency m : {SimEfficiency::TimerManagement, SimEfficiency::Transmission, SimEfficiency::All,
                                  SimEfficiency::None}) {
        CHECK(parse_sim_efficiency(to_string(m)) == m);
    }
    // The lazy interval is what the two modes at frms_frad_conn_v2.pr.c:1178-1179 select.
    CHECK(timer_efficiency(SimEfficiency::TimerManagement));
    CHECK(timer_efficiency(SimEfficiency::All));
    CHECK_FALSE(timer_efficiency(SimEfficiency::Transmission));
    CHECK_FALSE(timer_efficiency(SimEfficiency::None));
}

TEST_CASE("F13 a run that does not set the attribute is in timer management efficiency",
          "[framerelay][efficiency]") {
    const AccessPvc p = pvc(16, 64'000, 6400, 3200);
    {
        Rig r(p, {});
        REQUIRE(r.net.run(sec(0.5)));
        REQUIRE(r.acc() != nullptr);
        CHECK(r.acc()->sim_efficiency() == SimEfficiency::TimerManagement);
    }
    const std::pair<const char*, SimEfficiency> named[] = {
        {"Timer Management Efficiency", SimEfficiency::TimerManagement},
        {"Transmission Efficiency", SimEfficiency::Transmission},
        {"All Sim Efficiencies", SimEfficiency::All},
        {"No Sim Efficiency", SimEfficiency::None},
        {"Timer Management Efficency", SimEfficiency::None},  // misspelt
    };
    for (const auto& [text, mode] : named) {
        INFO(text);
        Rig r(p, {}, std::string(text));
        REQUIRE(r.net.run(sec(0.5)));
        REQUIRE(r.acc() != nullptr);
        CHECK(r.acc()->sim_efficiency() == mode);
    }
}

TEST_CASE("F13 an idle policed PVC schedules nothing and writes nothing", "[framerelay][efficiency]") {
    // CIR 64 kbit/s, Bc 6400: Tc = 0.1 s. Nothing is ever sent. 10.05 s is 100 whole intervals.
    const AccessPvc p = pvc(16, 64'000, 6400, 3200);

    Rig lazy(p, {});
    REQUIRE(lazy.net.run(sec(10.05)));
    REQUIRE(lazy.acc() != nullptr);
    CHECK(lazy.acc()->interval_timers_scheduled() == 0);
    CHECK(lazy.buc().empty());
    CHECK(lazy.acc()->policer_counters(0).intervals_closed == 0);
    const std::uint64_t lazy_events = lazy.net.network().sim().events_executed();

    Rig timed(p, {}, std::string(kSimEffNone));
    REQUIRE(timed.net.run(sec(10.05)));
    REQUIRE(timed.acc() != nullptr);
    // One at start-up and one re-armed by each of the 100 that fired.
    CHECK(timed.acc()->interval_timers_scheduled() == 101);
    CHECK(timed.buc().size() == 100);
    CHECK(timed.acc()->policer_counters(0).intervals_closed == 100);
    // And the timer is the ONLY thing the two runs differ by: one event per interval.
    CHECK(timed.net.network().sim().events_executed() == lazy_events + 100);
}

TEST_CASE("F13 the Bit Usage Counter is written by the next frame and dated at the boundary gone by",
          "[framerelay][efficiency]") {
    // Tc = 0.1 s, 1000-bit frames, nothing near a boundary. Three frames in the first interval,
    // then nothing for two whole intervals, two frames in (0.3, 0.4], nothing for five, one frame
    // at 0.95 and then nothing to the end of the run at 2 s.
    const AccessPvc p = pvc(16, 64'000, 6400, 3200);
    const std::vector<SendSpec> sends = {SendSpec{0.0103, 3, 0.001, 928, 0}, SendSpec{0.3507, 2, 0.001, 928, 0},
                                         SendSpec{0.95, 1, 0, 928, 0}};

    Rig lazy(p, sends);
    REQUIRE(lazy.net.run(sec(2.0)));
    // `op_stat_write_t (frms_buc_lhandle, (double) bit_usage_counter, next_meas_intvl_start_time)`:
    // the frame at 0.3507 finds the boundary at 0.1 behind it and writes what the counter had
    // reached, 3000, dated 0.1 -- not 0.3507, and with nothing for the idle intervals ending at
    // 0.2 and 0.3. The frame at 0.95 does the same for the interval ending at 0.4. The interval
    // the last frame is in is never written: no frame comes after it.
    CHECK(lazy.buc() == std::vector{at_ms(100, 3000.0), at_ms(400, 2000.0)});
    REQUIRE(lazy.acc() != nullptr);
    CHECK(lazy.acc()->interval_timers_scheduled() == 0);
    // The lattice is recomputed from the start time, not stepped from the last frame: after the
    // frame at 0.95 the interval in progress is the one that began at 0.9.
    CHECK(lazy.acc()->policer(0)->interval_start() == sec(0.9));
    CHECK(lazy.acc()->policer(0)->bit_usage_counter() == 1000);

    Rig timed(p, sends, std::string(kSimEffNone));
    REQUIRE(timed.net.run(sec(2.0)));
    const auto every = timed.buc();
    const auto few = lazy.buc();
    // 19, not 20: the timer writes at 0.1 s .. 1.9 s. The one due at 2.0 s, exactly the duration,
    // is never executed (finding K60: the reference runs no event at the duration), so the
    // interval ending there is not written. It was 20 until K60 landed, and the twentieth was a
    // zero -- which is why the count of zeros below went from 17 to 16 and nothing else moved.
    REQUIRE(every.size() == 19);
    // Every sample the lazy mode wrote is one the timer wrote too, same instant, same value ...
    for (const auto& sample : few) CHECK(std::count(every.begin(), every.end(), sample) == 1);
    // ... and what the timer wrote besides is a zero for each idle interval and the one interval
    // the lazy mode never got to close.
    std::vector<std::pair<std::int64_t, double>> extra;
    for (const auto& sample : every) {
        if (sample.second != 0.0 && std::count(few.begin(), few.end(), sample) == 0) extra.push_back(sample);
    }
    CHECK(extra == std::vector{at_ms(1000, 1000.0)});
    CHECK(std::count_if(every.begin(), every.end(), [](const auto& x) { return x.second == 0.0; }) == 16);

    // What was decided about each frame is the same.
    const PolicerCounters& lc = lazy.acc()->policer_counters(0);
    REQUIRE(timed.acc() != nullptr);
    const PolicerCounters& tc = timed.acc()->policer_counters(0);
    CHECK(lc.frames_conforming == 6);
    CHECK(lc.frames_conforming == tc.frames_conforming);
    CHECK(lc.frames_tagged == tc.frames_tagged);
    CHECK(lc.frames_discarded == tc.frames_discarded);
    CHECK(lazy.net.access("b").hooks->rx.size() == 6);
    CHECK(timed.net.access("b").hooks->rx.size() == 6);
}

TEST_CASE("F13 with no timer a frame exactly on a boundary belongs to the interval that ends there",
          "[framerelay][efficiency]") {
    // Bc = 6400, Be = 0, Tc = 0.1 s. Six 1000-bit frames from 0.05 s fill the first interval; a
    // seventh arrives at exactly 0.1 s and an eighth just after.
    //
    // The reference's lazy test is `curr_time > next_meas_intvl_start_time`, strictly: at 0.1 s
    // the boundary has not gone by, the seventh frame is the 7000th bit of the interval that ends
    // there, and it is destroyed. With a timer the interval was closed at 0.1 s and the same frame
    // is the first of the next one. This is the one place the two modes decide a frame
    // differently, and the reference's comment that the mode "has not impact on results"
    // (frms_support_v2.ex.c:53-54) does not cover it.
    const AccessPvc p = pvc(16, 64'000, 6400, 0);
    const std::vector<SendSpec> sends = {SendSpec{0.05, 6, 0.001, 928, 0}, SendSpec{0.1, 1, 0, 928, 0},
                                         SendSpec{0.1001, 1, 0, 928, 0}};

    Rig lazy(p, sends);
    REQUIRE(lazy.net.run(sec(0.5)));
    REQUIRE(lazy.acc() != nullptr);
    CHECK(lazy.acc()->policer_counters(0).frames_conforming == 7);
    CHECK(lazy.acc()->policer_counters(0).frames_discarded == 1);
    CHECK(lazy.buc() == std::vector{at_ms(100, 7000.0)});

    Rig timed(p, sends, std::string(kSimEffNone));
    REQUIRE(timed.net.run(sec(0.5)));
    REQUIRE(timed.acc() != nullptr);
    CHECK(timed.acc()->policer_counters(0).frames_conforming == 8);
    CHECK(timed.acc()->policer_counters(0).frames_discarded == 0);
    REQUIRE(timed.buc().size() >= 2);
    CHECK(timed.buc()[0] == at_ms(100, 6000.0));
    CHECK(timed.buc()[1] == at_ms(200, 2000.0));
}

TEST_CASE("F13 the lazy lattice is the one a timer would have walked", "[framerelay][efficiency][policer]") {
    // `frms_next_meas_intvl_start_time_calculate` (`:1318-1363`), on the policer alone. Start at
    // 0.25 s so the lattice is not the multiples of Tc.
    const SimTime start = sec(0.25);
    Policer p(PvcRate{64'000, 6400, 3200}, start);
    REQUIRE(p.interval() == sec(0.1));
    std::optional<ClosedInterval> closed;

    // Inside the first interval, and exactly at its end: nothing closes.
    CHECK(p.offer_lazy(sec(0.30), 1000, closed) == PolicerVerdict::Conforming);
    CHECK_FALSE(closed.has_value());
    CHECK(p.offer_lazy(sec(0.35), 1000, closed) == PolicerVerdict::Conforming);
    CHECK_FALSE(closed.has_value());
    CHECK(p.bit_usage_counter() == 2000);

    // Less than one Tc past the boundary: the reference's "+ Tc" branch.
    CHECK(p.offer_lazy(sec(0.40), 1000, closed) == PolicerVerdict::Conforming);
    REQUIRE(closed.has_value());
    CHECK(closed->reached == 2000);
    CHECK(closed->at == sec(0.35));
    CHECK(p.interval_start() == sec(0.35));
    CHECK(p.next_interval_start() == sec(0.45));
    CHECK(p.bit_usage_counter() == 1000);

    // Many intervals past it: the "ceil" branch. 1.07 is in (1.05, 1.15].
    CHECK(p.offer_lazy(sec(1.07), 1000, closed) == PolicerVerdict::Conforming);
    REQUIRE(closed.has_value());
    CHECK(closed->reached == 1000);
    CHECK(closed->at == sec(0.45));  // the end of the interval the counter was last reset in
    CHECK(p.interval_start() == sec(1.05));
    CHECK(p.next_interval_start() == sec(1.15));

    // Many intervals past it and exactly ON a lattice point: `ceil` of a whole number is that
    // number, so the next boundary is `now` itself and the frame is the last of the interval that
    // ends there, not the first of the next.
    CHECK(p.offer_lazy(sec(2.05), 1000, closed) == PolicerVerdict::Conforming);
    REQUIRE(closed.has_value());
    CHECK(closed->at == sec(1.15));
    CHECK(p.interval_start() == sec(1.95));
    CHECK(p.next_interval_start() == sec(2.05));
    CHECK(p.bit_usage_counter() == 1000);
    // Seventeen boundaries were walked over in all -- 0.35 on the first close, 0.45 to 1.05 on the
    // second, 1.15 to 1.95 on the third -- and every one of them without a timer.
    CHECK(p.counters().intervals_closed == 1 + 7 + 9);
    CHECK(p.counters().efficient_intervals == p.counters().intervals_closed);

    // A zero-CIR PVC has no interval to close.
    Policer z(PvcRate{0, 0, 0}, start);
    CHECK(z.offer_lazy(sec(5.0), 1000, closed) == PolicerVerdict::Excess);
    CHECK_FALSE(closed.has_value());
}

namespace {

// Every statistic series of every module, as text, keyed by "module / statistic [index]".
std::map<std::string, std::string> all_series(Net& net) {
    std::map<std::string, std::string> out;
    for (const auto& m : net.network().modules()) {
        for (const auto& st : m->stats()) {
            std::string body;
            for (const auto& sm : st.samples) body += std::to_string(sm.time.ps()) + " " + std::to_string(sm.value) + "\n";
            out[m->hname() + " / " + st.name + " [" + std::to_string(st.dim_index) + "]"] = std::move(body);
        }
    }
    return out;
}

// Two FRADs and a switch, five PVCs covering every rate-enforcement mode, traffic both ways, and
// NO frame tested on a measurement-interval boundary: every Tc here is 0.1 s or 1 s, every source
// starts 0.37 ms after a multiple of 10 ms and sends on a 5 ms or 10 ms grid, and a frame that
// waits for the line is tested a whole number of 647.67 us or 1295.3 us frame times later.
struct TwoWay {
    Net net;
    ObjId a = kInvalidObjId, b = kInvalidObjId;

    explicit TwoWay(SimEfficiency mode) {
        AccessConfig ca;
        AccessPvc shaped = pvc(19, 64'000, 6400, 3200, 0, "shaped");
        shaped.traffic_shaping = true;
        shaped.shaping_queue_frames = 8;
        ca.pvcs = {pvc(16, 64'000, 6400, 3200, 0, "tags and drops"), pvc(17, 0, 0, 0, 0, "zero CIR"),
                   pvc(18, 0, 8000, 8000, 0, "zero CIR with a burst"), shaped,
                   pvc(20, 64'000, 6400, 0, 0, "bursts and stalls")};
        ca.default_rate_bps = kRateT1;
        AccessConfig cb;
        cb.pvcs = {pvc(116, 1'000'000, 100'000, 0, 0, "generous"), pvc(117, 0, 0, 0, 0), pvc(118, 0, 0, 0, 0),
                   pvc(119, 0, 0, 0, 0), pvc(120, 64'000, 6400, 3200, 0, "idle")};
        cb.default_rate_bps = kRateT1;
        SwitchConfig cs;
        cs.port_count = 2;
        cs.default_rate_bps = kRateT1;
        for (std::int32_t k = 0; k < 5; ++k) {
            cs.table.push_back({0, 16 + k, 1, 116 + k});
            cs.table.push_back({1, 116 + k, 0, 16 + k});
        }
        a = net.add_access("a", ca, 1,
                           {SendSpec{1.00037, 300, 0.005, 928, 0},  // 3.1x CIR for 1.5 s, then idle
                            SendSpec{1.00137, 100, 0.01, 1928, 1},
                            SendSpec{1.00237, 100, 0.01, 428, 2},
                            SendSpec{1.00337, 60, 0.02, 928, 3},
                            SendSpec{1.05037, 10, 0, 928, 4},        // a burst that stalls ...
                            SendSpec{1.25037, 10, 0, 928, 4},        // ... and is moved on by the next
                            SendSpec{4.00037, 20, 0.005, 928, 0}})   // after 1.5 s of silence
                .fr;
        b = net.add_access("b", cb, 1, {SendSpec{1.00437, 200, 0.005, 428, 0}}).fr;
        const ObjId s = net.add_switch("s", cs);
        REQUIRE(net.link(a, 0, s, 0, sec(0.001)));
        REQUIRE(net.link(s, 1, b, 0, sec(0.001)));
        set_sim_efficiency(net.network(), mode);
    }
};

}  // namespace

TEST_CASE("F13 the two modes differ in the Bit Usage Counter of a policing PVC and in nothing else",
          "[framerelay][efficiency]") {
    TwoWay timed(SimEfficiency::None);
    REQUIRE(timed.net.run(sec(6.0)));
    TwoWay lazy(SimEfficiency::TimerManagement);
    REQUIRE(lazy.net.run(sec(6.0)));

    const auto t = all_series(timed.net);
    const auto l = all_series(lazy.net);
    REQUIRE(t.size() == l.size());
    // 2 FRADs x 5 PVCs x 17 per-PVC statistics, the 11 network-wide ones on each FRAD, and the
    // switch's own: the comparison is over all of them, not a sample.
    CHECK(t.size() >= 2 * 5 * 17 + 2 * 11);

    std::vector<std::string> differ;
    std::size_t non_empty = 0;
    for (const auto& [name, body] : t) {
        REQUIRE(l.count(name) == 1);
        if (!body.empty()) non_empty += 1;
        if (l.at(name) != body) differ.push_back(name);
    }
    CHECK(non_empty >= 100);
    // The three policing PVCs that are not shaped: a's "tags and drops" and "bursts and stalls",
    // b's "generous". (b's "idle" one has no sample in the lazy mode and a zero per interval with
    // a timer, so it differs too.) The zero-CIR PVCs count nothing in either mode, and the shaped
    // one keeps its timer in both (F15).
    const std::string buc(stat_name::kPvcBitUsageCounter);
    CHECK(differ == std::vector<std::string>{"a.fr / " + buc + " [0]", "a.fr / " + buc + " [4]",
                                             "b.fr / " + buc + " [0]", "b.fr / " + buc + " [4]"});

    // And how they differ: every sample the lazy mode wrote is in the timer's series, same instant
    // and same value; what the timer wrote besides is zeros and, at most, the one interval the
    // lazy mode never closed because no frame came after it.
    for (const std::string& name : differ) {
        INFO(name);
        std::vector<std::string> ts, ls;
        for (std::size_t i = 0, j; i < t.at(name).size(); i = j + 1) {
            j = t.at(name).find('\n', i);
            ts.push_back(t.at(name).substr(i, j - i));
        }
        for (std::size_t i = 0, j; i < l.at(name).size(); i = j + 1) {
            j = l.at(name).find('\n', i);
            ls.push_back(l.at(name).substr(i, j - i));
        }
        CHECK(ls.size() < ts.size());
        std::size_t extra_non_zero = 0;
        for (const std::string& x : ls) CHECK(std::count(ts.begin(), ts.end(), x) == 1);
        for (const std::string& x : ts) {
            if (std::count(ls.begin(), ls.end(), x) == 0 && !x.ends_with(" 0.000000")) extra_non_zero += 1;
        }
        CHECK(extra_non_zero <= 1);
    }

    // The counters no statistic carries agree as well, PVC by PVC, and so does what arrived.
    for (const char* node : {"a", "b"}) {
        for (std::size_t k = 0; k < 5; ++k) {
            INFO(node << " PVC " << k);
            const PolicerCounters& tc = timed.net.access_process(node)->policer_counters(k);
            const PolicerCounters& lc = lazy.net.access_process(node)->policer_counters(k);
            CHECK(tc.frames_offered == lc.frames_offered);
            CHECK(tc.frames_conforming == lc.frames_conforming);
            CHECK(tc.frames_tagged == lc.frames_tagged);
            CHECK(tc.frames_discarded == lc.frames_discarded);
            CHECK(tc.bits_forwarded == lc.bits_forwarded);
        }
        CHECK(timed.net.access(node).hooks->rx.size() == lazy.net.access(node).hooks->rx.size());
    }
    // The scenario does what its comment says: drops, tags, a stall, and traffic both ways.
    const PolicerCounters& hot = lazy.net.access_process("a")->policer_counters(0);
    CHECK(hot.frames_discarded > 100);
    CHECK(hot.frames_tagged > 30);
    CHECK(lazy.net.access_process("a")->policer_counters(4).frames_discarded >= 1);
    CHECK(lazy.net.access("a").hooks->rx.size() == 200);

    // What the mode buys. With a timer: a's two policing PVCs and b's two, 59 intervals each in
    // 6 s less the start-up one... counted, not derived: one timer per 0.1 s per policing PVC.
    const std::uint64_t shaped_only = lazy.net.access_process("a")->interval_timers_scheduled();
    CHECK(lazy.net.access_process("b")->interval_timers_scheduled() == 0);
    // K60 moved all four figures, and by exactly its rule. A timer due at 6.0 s, the duration, is
    // armed and never executed, so it does not arm the one for 6.1 s: 60 are scheduled per PVC
    // (0.1 s .. 6.0 s) where 61 were, and 59 execute (0.1 s .. 5.9 s) where 60 did. The shaped
    // PVC loses its 6.0 s timer in both modes, so the difference between the modes is the four
    // policing PVCs' 59 each.
    CHECK(shaped_only == 60);  // the shaped PVC's, armed for 0.1 s .. 6.0 s; the last never runs
    CHECK(timed.net.access_process("a")->interval_timers_scheduled() == 3 * 60);
    CHECK(timed.net.access_process("b")->interval_timers_scheduled() == 2 * 60);
    CHECK(timed.net.network().sim().events_executed() ==
          lazy.net.network().sim().events_executed() + 4 * 59);
}

TEST_CASE("F14 a zero-CIR PVC has no Tc timer in either mode, burst configured or not",
          "[framerelay][efficiency]") {
    // The reference schedules a connection's first timer inside `if (zero_cir_approach_used !=
    // OPC_TRUE)` (frms_frad_conn_v2.pr.c:1988), and CIR == 0 with a burst sets that flag just as
    // the all-zero case does (`:776-787`), although it is given a 1 s interval. We ran a timer on
    // it, and it wrote a zero to `Bit Usage Counter` every second.
    for (const std::string_view mode : {kSimEffTimerManagement, kSimEffNone}) {
        INFO(mode);
        Rig r(pvc(16, 0, 8000, 8000), {SendSpec{0.5003, 20, 0.01, 928, 0}}, std::string(mode));
        REQUIRE(r.net.run(sec(5.05)));
        REQUIRE(r.acc() != nullptr);
        CHECK(r.acc()->policer(0)->mode() == RateMode::ZeroCir);
        CHECK(r.acc()->policer(0)->interval() == sec(1.0));
        CHECK(r.acc()->interval_timers_scheduled() == 0);
        CHECK(r.buc().empty());
        CHECK(r.acc()->policer_counters(0).frames_tagged == 20);
        CHECK(r.net.access("b").hooks->rx.size() == 20);
    }
}

TEST_CASE("F15 a shaping PVC keeps its Tc timer in every mode", "[framerelay][efficiency]") {
    // OURS, and recorded as finding F15: the reference's shaping connection has no periodic timer
    // under timer management efficiency either -- it brings its credit up to date when a frame is
    // about to be sent and schedules the timer only while a frame is waiting for credit
    // (frms_frad_conn_v2.pr.c:936-942, :1004-1057). Here the credit still grows on a timer, so a
    // shaping PVC is not made cheaper by the mode. This case pins that so the day it changes is a
    // decision and not an accident.
    AccessPvc p = pvc(16, 64'000, 6400, 3200);
    p.traffic_shaping = true;
    Rig r(p, {});
    REQUIRE(r.net.run(sec(1.05)));
    REQUIRE(r.acc() != nullptr);
    CHECK(r.acc()->sim_efficiency() == SimEfficiency::TimerManagement);
    CHECK(r.acc()->interval_timers_scheduled() == 11);
    CHECK(r.buc().size() == 10);
}
