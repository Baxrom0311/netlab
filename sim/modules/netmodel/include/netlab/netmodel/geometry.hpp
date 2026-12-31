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

// ---- a network placed on the earth (finding K84, finding W63) ---------------------------------
// PROVENANCE: ours, from measurements of the reference: the mapping is the one
// sim/tools/opnet/probes/geo-pdf/run.txt measured (op_ima_obj_pos_get, 2026-12-23), and that the
// radio pipeline's distance is the chord between those geocentric points is what predicts all
// sixteen roaming times of WLAN-11e_study on the reference to the beacon
// (sim/tools/opnet/probes/wlan-11e-study/w63_earth.py, 2026-12-31).
//
// The reference has no network that is not on its map. A grid in DEGREES gives a point's latitude
// as its y and its longitude as its x. A grid in METRES has an upper-left corner on the earth;
// a point x metres east and y metres SOUTH of it is at latitude corner - y / (R pi / 180) and
// longitude corner + x / (R pi / 180 cos(latitude)) -- the cosine of the point's OWN latitude,
// so the mapping is not a rigid motion: two points that differ in latitude are further apart on
// the earth than on the grid, by about x tan(latitude) dy / R for a point x metres from the corner
// (1 m in 954 at 30 km and 25 degrees). Geocentric points are on a sphere of 6378137 m
// (VOSC_EARTH_RADIUS_METERS, vos.h:339) plus the altitude.
//
// Optional: a network that sets no anchor keeps flat metres and every distance it always had.
inline constexpr double kReferenceEarthRadius = 6378137.0;  // m, VOSC_EARTH_RADIUS_METERS
// The top-level attributes of a network that place it (registry::instantiate copies them from the
// document's `extensions`): `grid unit` "metres" (the default) or "degrees", and for a metre grid
// the latitude and longitude of its upper-left corner, in degrees.
inline constexpr const char* kGridUnitAttr = "grid unit";
inline constexpr const char* kCornerLatitudeAttr = "corner latitude";
inline constexpr const char* kCornerLongitudeAttr = "corner longitude";

struct EarthAnchor {
    bool degrees = false;         // true: x is the longitude, y the latitude, both in degrees
    double corner_lat_deg = 0.0;  // metre grid: its upper-left corner
    double corner_lon_deg = 0.0;
    bool operator==(const EarthAnchor&) const = default;
};
struct LatLong {
    double lat_deg = 0.0;
    double lon_deg = 0.0;
};
struct Geocentric {
    double x = 0.0, y = 0.0, z = 0.0;
};
// Latitude and longitude of a point of a metre grid whose upper-left corner is at
// (corner_lat_deg, corner_lon_deg): the rule above.
LatLong metre_grid_lat_long(double corner_lat_deg, double corner_lon_deg, double x_m, double y_m);
LatLong lat_long(const EarthAnchor& a, const Position& p);
Geocentric geocentric(double lat_deg, double lon_deg, double altitude_m);
// The straight-line distance between the two points' geocentric positions.
double earth_distance(const EarthAnchor& a, const Position& p, const Position& q);
// `earth_distance` when `a` is set, `distance` when it is null.
double distance(const Position& p, const Position& q, const EarthAnchor* a);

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
