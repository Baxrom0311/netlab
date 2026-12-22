// PROVENANCE: adapted from ns-3, https://gitlab.com/nsnam/ns-3-dev, commit
// 8e24dcabcfe202dd00184eb362b56cfc3064fcd9 (2026-12-22):
//   src/propagation/model/propagation-loss-model.cc       Copyright (c) 2005,2006,2007 INRIA
//   src/propagation/model/three-gpp-propagation-loss-model.cc
//   src/propagation/model/channel-condition-model.cc      Copyright (c) 2019 SIGNET Lab, University of Padova
// SPDX-License-Identifier: GPL-2.0-only. Not our work except for the changes listed in
// ns3_propagation.hpp; each function names the ns-3 function and line it was taken from.
#include "netlab/wireless/ns3_propagation.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "netlab/rng/distributions.hpp"

namespace netlab::wireless::ns3 {
namespace {
constexpr double kPi = std::numbers::pi;  // ns-3's M_PI
}  // namespace

double distance_3d(const Position& a, const Position& b) {
    const double x = a.x - b.x;
    const double y = a.y - b.y;
    const double z = a.altitude - b.altitude;
    return std::sqrt(x * x + y * y + z * z);
}

double distance_2d(const Position& a, const Position& b) {
    const double x = a.x - b.x;
    const double y = a.y - b.y;
    return std::sqrt(x * x + y * y);
}

// propagation-loss-model.cc:212-260, FriisPropagationLossModel::DoCalcRxPower; lambda from
// SetFrequency at :198-203.
double friis_rx_dbm(const FriisParams& p, double tx_dbm, double distance_m) {
    const double lambda = kSpeedOfLight / p.frequency_hz;
    if (distance_m <= 0) return tx_dbm - p.min_loss_db;
    const double numerator = lambda * lambda;
    const double denominator = 16 * kPi * kPi * distance_m * distance_m * p.system_loss;
    const double loss_db = -10 * std::log10(numerator / denominator);
    return tx_dbm - std::max(loss_db, p.min_loss_db);
}

// propagation-loss-model.cc:359-429, TwoRayGroundPropagationLossModel::DoCalcRxPower.
double two_ray_ground_rx_dbm(const TwoRayGroundParams& p, double tx_dbm, const Position& a,
                             const Position& b) {
    const double lambda = kSpeedOfLight / p.frequency_hz;
    const double distance = distance_3d(a, b);
    if (distance <= p.min_distance_m) return tx_dbm;
    const double tx_ant_height = a.altitude + p.height_above_z_m;
    const double rx_ant_height = b.altitude + p.height_above_z_m;
    // dCross = (4 * pi * Ht * Hr) / lambda
    const double d_cross = (4 * kPi * tx_ant_height * rx_ant_height) / lambda;
    double tmp = 0;
    if (distance <= d_cross) {
        // Friis inside the crossover distance.
        const double numerator = lambda * lambda;
        tmp = kPi * distance;
        const double denominator = 16 * tmp * tmp * p.system_loss;
        const double pr = 10 * std::log10(numerator / denominator);
        return tx_dbm + pr;
    }
    tmp = tx_ant_height * rx_ant_height;
    const double ray_numerator = tmp * tmp;
    tmp = distance * distance;
    const double ray_denominator = tmp * tmp * p.system_loss;
    const double ray_pr = 10 * std::log10(ray_numerator / ray_denominator);
    return tx_dbm + ray_pr;
}

// propagation-loss-model.cc:492-523, LogDistancePropagationLossModel::DoCalcRxPower.
double log_distance_rx_dbm(const LogDistanceParams& p, double tx_dbm, double distance_m) {
    if (distance_m <= p.reference_distance_m) return tx_dbm - p.reference_loss_db;
    // rx = rx0(tx) - 10 * n * log (d/d0)
    const double path_loss_db = 10 * p.exponent * std::log10(distance_m / p.reference_distance_m);
    const double rxc = -p.reference_loss_db - path_loss_db;
    return tx_dbm + rxc;
}

// propagation-loss-model.cc:687-707, the m selection of NakagamiPropagationLossModel::DoCalcRxPower.
double nakagami_m(const NakagamiParams& p, double distance_m) {
    if (distance_m < p.distance1_m) return p.m0;
    if (distance_m < p.distance2_m) return p.m1;
    return p.m2;
}

// propagation-loss-model.cc:709-728, the draw of NakagamiPropagationLossModel::DoCalcRxPower.
double nakagami_rx_w(const NakagamiParams& p, double mean_rx_w, double distance_m, rng::Rng& r) {
    const double m = nakagami_m(p, distance_m);
    // "switch between Erlang- and Gamma distributions: this is only for speed. (Gamma is equal to
    // Erlang for any positive integer m.)"
    const auto int_m = static_cast<unsigned int>(std::floor(m));
    if (static_cast<double>(int_m) == m) return rng::erlang(r, int_m, mean_rx_w / m);
    return rng::gamma(r, m, mean_rx_w / m);
}

// three-gpp-propagation-loss-model.cc:1008-1015 (GetBsUtDistancesAndHeights) with
// channel-condition-model.cc:381-395 (GetBsAndUt): the higher node is the BS when neither end is
// known to be a site.
BsUt bs_ut(const Position& a, const Position& b) {
    const Position& bs = a.altitude >= b.altitude ? a : b;
    const Position& ut = a.altitude >= b.altitude ? b : a;
    return BsUt{distance_2d(bs, ut), distance_3d(bs, ut), bs.altitude, ut.altitude};
}

// ---- RMa: three-gpp-propagation-loss-model.cc:1196-1406 ---------------------------------------

double rma_bp_distance(double frequency_hz, double h_a, double h_b) {
    return 2.0 * kPi * h_a * h_b * frequency_hz / kSpeedOfLight;  // :1400-1404
}

double rma_pl1(double frequency_hz, double distance_3d, double h) {
    // :1391-1397
    return 20.0 * std::log10(40.0 * kPi * distance_3d * frequency_hz / 1e9 / 3.0) +
           std::min(0.03 * std::pow(h, 1.72), 10.0) * std::log10(distance_3d) -
           std::min(0.044 * std::pow(h, 1.72), 14.77) + 0.002 * std::log10(h) * distance_3d;
}

double rma_loss_los(double frequency_hz, const BsUt& g, double h) {
    // :1196-1256
    const double distance_bp = rma_bp_distance(frequency_hz, g.h_bs, g.h_ut);
    if (g.distance_2d <= distance_bp) return rma_pl1(frequency_hz, g.distance_3d, h);
    return rma_pl1(frequency_hz, distance_bp, h) + 40 * std::log10(g.distance_3d / distance_bp);
}

double rma_loss_nlos(double frequency_hz, const BsUt& g, double h, double w) {
    // :1259-1308
    const double pl_nlos = 161.04 - 7.1 * std::log10(w) + 7.5 * std::log10(h) -
                           (24.37 - 3.7 * std::pow((h / g.h_bs), 2)) * std::log10(g.h_bs) +
                           (43.42 - 3.1 * std::log10(g.h_bs)) * (std::log10(g.distance_3d) - 3.0) +
                           20.0 * std::log10(frequency_hz / 1e9) -
                           (3.2 * std::pow(std::log10(11.75 * g.h_ut), 2) - 4.97);
    return std::max(rma_loss_los(frequency_hz, g, h), pl_nlos);
}

double rma_shadowing_std(LosCondition c, double frequency_hz, const Position& a, const Position& b) {
    // :1311-1345
    if (c == LosCondition::Nlos) return 8.0;
    const double distance_2d_ab = distance_2d(a, b);
    const double distance_bp = rma_bp_distance(frequency_hz, a.altitude, b.altitude);
    return distance_2d_ab <= distance_bp ? 4.0 : 6.0;
}

double rma_shadowing_correlation_distance(LosCondition c) {
    return c == LosCondition::Los ? 37 : 120;  // :1367-1388, TR 38.901 Table 7.5-6
}

// ---- UMa: three-gpp-propagation-loss-model.cc:1442-1686 ---------------------------------------

double uma_bp_distance(double frequency_hz, const BsUt& g, double ground_draw, double height_draw) {
    // :1442-1488
    double gd = 0.0;
    if (g.distance_2d > 18.0)
        gd = 5.0 / 4.0 * std::pow(g.distance_2d / 100.0, 3) * std::exp(-g.distance_2d / 150.0);
    double c = 0.0;
    if (g.h_ut >= 13.0) c = std::pow((g.h_ut - 13.0) / 10.0, 1.5) * gd;
    const double prob = 1.0 / (1.0 + c);
    double h_e = 1.0;
    if (ground_draw >= prob) {
        // discrete uniform variable over 12, 15, ..., hUt - 1.5
        const double min_height = 12.0;
        const double step = 3.0;
        const double num_heights = std::max(std::floor((g.h_ut - 1.5 - min_height) / step) + 1.0, 1.0);
        h_e = min_height + step * std::floor(height_draw * num_heights);
    }
    return 4 * (g.h_bs - h_e) * (g.h_ut - h_e) * frequency_hz / kSpeedOfLight;
}

double uma_loss_los(double frequency_hz, const BsUt& g, double distance_bp) {
    // :1491-1547
    if (g.distance_2d <= distance_bp)
        return 28.0 + 22.0 * std::log10(g.distance_3d) + 20.0 * std::log10(frequency_hz / 1e9);
    return 28.0 + 40.0 * std::log10(g.distance_3d) + 20.0 * std::log10(frequency_hz / 1e9) -
           9.0 * std::log10(std::pow(distance_bp, 2) + std::pow(g.h_bs - g.h_ut, 2));
}

double uma_loss_nlos(double frequency_hz, const BsUt& g, double distance_bp) {
    // :1578-1620
    const double pl_nlos = 13.54 + 39.08 * std::log10(g.distance_3d) +
                           20.0 * std::log10(frequency_hz / 1e9) - 0.6 * (g.h_ut - 1.5);
    return std::max(uma_loss_los(frequency_hz, g, distance_bp), pl_nlos);
}

double uma_shadowing_std(LosCondition c) { return c == LosCondition::Los ? 4.0 : 6.0; }  // :1623-1642
double uma_shadowing_correlation_distance(LosCondition c) { return c == LosCondition::Los ? 37 : 50; }  // :1665-1686

// ---- UMi street canyon: three-gpp-propagation-loss-model.cc:1727-1945 --------------------------

double umi_bp_distance(double frequency_hz, double h_ut, double h_bs) {
    const double h_e = 1.0;  // :1727-1740
    return 4 * (h_bs - h_e) * (h_ut - h_e) * frequency_hz / kSpeedOfLight;
}

double umi_loss_los(double frequency_hz, const BsUt& g) {
    // :1771-1829
    const double distance_bp = umi_bp_distance(frequency_hz, g.h_ut, g.h_bs);
    if (g.distance_2d <= distance_bp)
        return 32.4 + 21.0 * std::log10(g.distance_3d) + 20.0 * std::log10(frequency_hz / 1e9);
    return 32.4 + 40.0 * std::log10(g.distance_3d) + 20.0 * std::log10(frequency_hz / 1e9) -
           9.5 * std::log10(std::pow(distance_bp, 2) + std::pow(g.h_bs - g.h_ut, 2));
}

double umi_loss_nlos(double frequency_hz, const BsUt& g) {
    // :1832-1876
    const double pl_nlos = 22.4 + 35.3 * std::log10(g.distance_3d) +
                           21.3 * std::log10(frequency_hz / 1e9) - 0.3 * (g.h_ut - 1.5);
    return std::max(umi_loss_los(frequency_hz, g), pl_nlos);
}

double umi_shadowing_std(LosCondition c) { return c == LosCondition::Los ? 4.0 : 7.82; }  // :1879-1899
double umi_shadowing_correlation_distance(LosCondition c) { return c == LosCondition::Los ? 10 : 13; }  // :1922-1943

// ---- InH office: three-gpp-propagation-loss-model.cc:1980-2075 ----------------------------------

double inh_loss_los(double frequency_hz, double distance_3d) {
    return 32.4 + 17.3 * std::log10(distance_3d) + 20.0 * std::log10(frequency_hz / 1e9);  // :1980-2001
}

double inh_loss_nlos(double frequency_hz, double distance_3d) {
    // :2004-2026
    const double pl_nlos = 17.3 + 38.3 * std::log10(distance_3d) + 24.9 * std::log10(frequency_hz / 1e9);
    return std::max(inh_loss_los(frequency_hz, distance_3d), pl_nlos);
}

double inh_shadowing_std(LosCondition c) { return c == LosCondition::Los ? 3.0 : 8.03; }  // :2029-2051
double inh_shadowing_correlation_distance(LosCondition c) { return c == LosCondition::Los ? 10 : 6; }  // :2054-2075

// ---- LOS probabilities: channel-condition-model.cc ----------------------------------------------

double rma_plos(const Position& a, const Position& b) {
    // :965-998 (ComputePlos, which calls ComputePlosO2i at :973 with no indoor distance)
    const double d = distance_2d(a, b);
    if (d <= 10.0) return 1.0;
    return std::exp(-(d - 10.0) / 1000.0);
}

double uma_plos(const Position& a, const Position& b) {
    // :1028-1088 (ComputePlos -> ComputePlosO2i at :1036)
    const double d = distance_2d(a, b);
    const double h_ut = bs_ut(a, b).h_ut;
    if (d <= 18.0) return 1.0;
    double c = 0.0;
    if (h_ut > 13.0) c = std::pow((h_ut - 13.0) / 10.0, 1.5);
    return (18.0 / d + std::exp(-d / 63.0) * (1.0 - 18.0 / d)) *
           (1.0 + c * 5.0 / 4.0 * std::pow(d / 100.0, 3.0) * std::exp(-d / 150.0));
}

double umi_plos(const Position& a, const Position& b) {
    // :1118-1158 (ComputePlos -> ComputePlosO2i at :1126)
    const double d = distance_2d(a, b);
    if (d <= 18.0) return 1.0;
    return 18.0 / d + std::exp(-d / 36.0) * (1.0 - 18.0 / d);
}

double inh_mixed_office_plos(const Position& a, const Position& b) {
    // :1189-1224
    const double d = distance_2d(a, b);
    if (d <= 1.2) return 1.0;
    if (d > 1.2 && d < 6.5) return std::exp(-(d - 1.2) / 4.7);
    return std::exp(-(d - 6.5) / 32.6) * 0.32;
}

double inh_open_office_plos(const Position& a, const Position& b) {
    // :1254-1289
    const double d = distance_2d(a, b);
    if (d <= 5.0) return 1.0;
    if (d > 5.0 && d <= 49.0) return std::exp(-(d - 5.0) / 70.8);
    return std::exp(-(d - 49.0) / 211.7) * 0.54;
}

Position vector_difference(std::uint64_t id_a, const Position& a, std::uint64_t id_b, const Position& b) {
    // three-gpp-propagation-loss-model.cc:1032-1045
    if (id_a < id_b) return Position{b.x - a.x, b.y - a.y, b.altitude - a.altitude};
    return Position{a.x - b.x, a.y - b.y, a.altitude - b.altitude};
}

}  // namespace netlab::wireless::ns3
