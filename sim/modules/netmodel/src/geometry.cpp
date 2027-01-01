#include "netlab/netmodel/geometry.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace netlab::netmodel {

double distance(const Position& a, const Position& b) {
    const double dx = a.x - b.x, dy = a.y - b.y, dz = a.altitude - b.altitude;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

LatLong metre_grid_lat_long(double corner_lat_deg, double corner_lon_deg, double x_m, double y_m) {
    constexpr double kPi = 3.14159265358979323846;
    const double metres_per_degree = kReferenceEarthRadius * kPi / 180.0;
    LatLong r;
    r.lat_deg = corner_lat_deg - y_m / metres_per_degree;
    r.lon_deg = corner_lon_deg + x_m / (metres_per_degree * std::cos(r.lat_deg * kPi / 180.0));
    return r;
}

LatLong lat_long(const EarthAnchor& a, const Position& p) {
    if (a.degrees) return LatLong{p.y, p.x};
    return metre_grid_lat_long(a.corner_lat_deg, a.corner_lon_deg, p.x, p.y);
}

Geocentric geocentric(double lat_deg, double lon_deg, double altitude_m) {
    constexpr double kPi = 3.14159265358979323846;
    const double r = kReferenceEarthRadius + altitude_m;
    const double la = lat_deg * kPi / 180.0, lo = lon_deg * kPi / 180.0;
    return Geocentric{r * std::cos(la) * std::cos(lo), r * std::cos(la) * std::sin(lo), r * std::sin(la)};
}

double earth_distance(const EarthAnchor& a, const Position& p, const Position& q) {
    const LatLong lp = lat_long(a, p), lq = lat_long(a, q);
    const Geocentric gp = geocentric(lp.lat_deg, lp.lon_deg, p.altitude);
    const Geocentric gq = geocentric(lq.lat_deg, lq.lon_deg, q.altitude);
    const double dx = gp.x - gq.x, dy = gp.y - gq.y, dz = gp.z - gq.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

double distance(const Position& p, const Position& q, const EarthAnchor* a) {
    return a != nullptr ? earth_distance(*a, p, q) : distance(p, q);
}

std::expected<Trajectory, std::string> Trajectory::make(std::vector<Waypoint> wps) {
    SimTime prev;
    for (std::size_t i = 0; i < wps.size(); ++i) {
        if (wps[i].time <= prev) return std::unexpected("trajectory times must be strictly increasing and > 0");
        if (!std::isfinite(wps[i].pos.x) || !std::isfinite(wps[i].pos.y) || !std::isfinite(wps[i].pos.altitude))
            return std::unexpected("trajectory positions must be finite");
        prev = wps[i].time;
    }
    Trajectory t;
    t.wps_ = std::move(wps);
    return t;
}

Position Trajectory::at(SimTime t, const Position& initial) const {
    if (wps_.empty() || t.ps() <= 0) return initial;
    // The first waypoint with t <= its time, found by binary search (times are strictly
    // increasing, Trajectory::make) rather than by the linear scan this replaced: the same leg,
    // and the same arithmetic on it, so the same bits -- but O(log n), which a generated mobility
    // trajectory of thousands of legs needs (sim/docs/wireless.md section 13).
    const auto it = std::lower_bound(wps_.begin(), wps_.end(), t,
                                     [](const Waypoint& w, SimTime v) { return w.time < v; });
    if (it == wps_.end()) return wps_.back().pos;
    const Position from = it == wps_.begin() ? initial : std::prev(it)->pos;
    const SimTime t_from = it == wps_.begin() ? SimTime{} : std::prev(it)->time;
    const Waypoint& w = *it;
    const double span = static_cast<double>((w.time - t_from).ps());
    const double f = span > 0.0 ? static_cast<double>((t - t_from).ps()) / span : 1.0;
    return Position{from.x + (w.pos.x - from.x) * f, from.y + (w.pos.y - from.y) * f,
                    from.altitude + (w.pos.altitude - from.altitude) * f};
}

}  // namespace netlab::netmodel
