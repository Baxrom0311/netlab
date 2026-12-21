#pragma once
// Node positions and piecewise-linear timed trajectories. Units: metres, metres per second.
#include <expected>
#include <string>
#include <vector>

#include "netlab/core/time.hpp"

namespace netlab::netmodel {

// Physics, exact by the SI definition of the metre. Used where this simulator is not reproducing
// the reference's radio pipeline -- notably as the fallback propagation speed of a WIRED link,
// where the reference hard-codes nothing at all and reads a `"Propagation Speed"` attribute off
// the link object instead (`utilities/oms/oms_pipeline.ex.c:120`). That fallback stands in for
// the attribute's default, not for the constant below, which is why finding W21 left it alone.
inline constexpr double kSpeedOfLight = 299'792'458.0;  // m/s

// FROM THE REFERENCE (finding W21), and deliberately not the physical constant: every one of the
// reference's radio pipeline stages hard-codes 3.0E+08 m/s --
// `pipeline_stages/dra_propdel.ps.c:19` and `wimax_propdel.ps.c:24` as `PROP_VELOCITY`,
// `dra_power.ps.c:25`, `dra_power_no_rxstate.ps.c:25`, `mil_power.ps.c:29` and
// `mil_power_jam.ps.c:29` as `C`, and `wlan_propdel.ps.c:20` as `PROP_VELOCITY`.
//
// It is NOT a rounding the reference gets away with: it builds other constants on it.
// `wlan_propdel.ps.c:23-24` is `/* i.e. PROP_VELOCITY * 1 usec = 300 m */  #define MAX_DISTANCE 300`,
// which is the 802.11 one-microsecond rule the stage warns about, and that identity holds EXACTLY
// at 3.0E+08 and not at 299 792 458 (where one microsecond is 299.792458 m). A radio figure
// computed with the physical constant therefore disagrees with the reference's own arithmetic by
// construction, so this value is the reference's and is named as the reference's -- it is not a
// typo for the constant above.
inline constexpr double kReferencePropagationVelocity = 3.0e8;  // m/s

struct Position {
    double x = 0.0;
    double y = 0.0;
    double altitude = 0.0;
    bool operator==(const Position&) const = default;
};

// Euclidean distance in metres (x, y, altitude).
double distance(const Position& a, const Position& b);

struct Waypoint {
    SimTime time;
    Position pos;
};

// The node starts at its initial position at time 0, moves linearly towards each waypoint in
// turn (reaching waypoint k exactly at waypoints[k].time) and stays at the last one afterwards.
class Trajectory {
public:
    Trajectory() = default;
    // Waypoint times must be strictly increasing and > 0.
    static std::expected<Trajectory, std::string> make(std::vector<Waypoint> wps);

    bool empty() const { return wps_.empty(); }
    const std::vector<Waypoint>& waypoints() const { return wps_; }
    Position at(SimTime t, const Position& initial) const;

private:
    std::vector<Waypoint> wps_;
};

}  // namespace netlab::netmodel
