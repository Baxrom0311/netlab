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
    REQUIRE(every.size() == 20);
    // Every sample the lazy mode wrote is one the timer wrote too, same instant, same value ...
    for (const auto& sample : few) CHECK(std::count(every.begin(), every.end(), sample) == 1);
    // ... and what the timer wrote besides is a zero for each idle interval and the one interval
    // the lazy mode never got to close.
    std::vector<std::pair<std::int64_t, double>> extra;
    for (const auto& sample : every) {
        if (sample.second != 0.0 && std::count(few.begin(), few.end(), sample) == 0) extra.push_back(sample);
    }
    CHECK(extra == std::vector{at_ms(1000, 1000.0)});
    CHECK(std::count_if(every.begin(), every.end(), [](const auto& x) { return x.second == 0.0; }) == 17);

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
    // (frms_support_v2.ex.c:55-56) does not cover it.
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
