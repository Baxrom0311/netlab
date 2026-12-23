// PROVENANCE: adapted from ns-3, https://gitlab.com/nsnam/ns-3-dev, commit
// 8e24dcabcfe202dd00184eb362b56cfc3064fcd9 (2026-12-22):
//   src/propagation/model/propagation-loss-model.cc       Copyright (c) 2005,2006,2007 INRIA
//   src/propagation/model/three-gpp-propagation-loss-model.cc
//   src/propagation/model/channel-condition-model.cc      Copyright (c) 2019 SIGNET Lab, University of Padova
//   src/propagation/model/jakes-process.cc                Copyright (c) 2012 Telum (www.telum.ru)
//   src/propagation/model/three-gpp-v2v-propagation-loss-model.cc, probabilistic-v2v-channel-condition-model.cc
//                                                         Copyright (c) 2020 SIGNET Lab, University of Padova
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

double rma_plos(const Position& a, const Position& b, double d_in) {
    // :965-998 (ComputePlos, which calls ComputePlosO2i at :973 with no indoor distance;
    // ComputePlosO2i subtracts the indoor part and floors at 0, :978-979)
    const double d = std::max(distance_2d(a, b) - d_in, 0.0);
    if (d <= 10.0) return 1.0;
    return std::exp(-(d - 10.0) / 1000.0);
}

double uma_plos(const Position& a, const Position& b, double d_in) {
    // :1028-1088 (ComputePlos -> ComputePlosO2i at :1036; the indoor part at :1041-1042)
    const double d = std::max(distance_2d(a, b) - d_in, 0.0);
    const double h_ut = bs_ut(a, b).h_ut;
    if (d <= 18.0) return 1.0;
    double c = 0.0;
    if (h_ut > 13.0) c = std::pow((h_ut - 13.0) / 10.0, 1.5);
    return (18.0 / d + std::exp(-d / 63.0) * (1.0 - 18.0 / d)) *
           (1.0 + c * 5.0 / 4.0 * std::pow(d / 100.0, 3.0) * std::exp(-d / 150.0));
}

double umi_plos(const Position& a, const Position& b, double d_in) {
    // :1118-1158 (ComputePlos -> ComputePlosO2i at :1126; the indoor part at :1131-1132)
    const double d = std::max(distance_2d(a, b) - d_in, 0.0);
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

// ---- V2V: three-gpp-v2v-propagation-loss-model.cc ----------------------------------------------------

double v2v_urban_loss_los(double frequency_hz, double distance_3d) {
    // :58-66 (TR 37.885 Table 6.2.1-1)
    return 38.77 + 16.7 * std::log10(distance_3d) + 18.2 * std::log10(frequency_hz / 1e9);
}

double v2v_highway_loss_los(double frequency_hz, double distance_3d) {
    // :271-279
    return 32.4 + 20 * std::log10(distance_3d) + 20 * std::log10(frequency_hz / 1e9);
}

double v2v_loss_nlos(double frequency_hz, double distance_3d) {
    // :165-172
    return 36.85 + 30 * std::log10(distance_3d) + 18.9 * std::log10(frequency_hz / 1e9);
}

double v2v_additional_nlosv_loss(double h_a, double h_b, double distance_3d, double perc_type3,
                                 double blocker_draw, double normal_draw) {
    // :99-162, GetAdditionalNlosvLoss; GetLossNlosv (:90-96) adds it to GetLossLos, the per-link draws supplied by the caller.
    const double h_bs = std::max(h_a, h_b);
    const double h_ut = std::min(h_a, h_b);
    double additional_loss = 0;
    double blocker_height = 0;
    double mu_a = 0;
    double sigma_a = 0;
    // vehicles of type 3 have height 3 meters; of type 1 and 2, 1.6 meters
    blocker_height = blocker_draw < perc_type3 ? 3.0 : 1.6;
    // The additional blockage loss is max {0 dB, a log-normal random variable}
    if (std::min(h_ut, h_bs) > blocker_height) {
        // Case 1: Minimum antenna height value of TX and RX > Blocker height
        return 0;
    } else if (std::max(h_ut, h_bs) < blocker_height) {
        // Case 2: Maximum antenna height value of TX and RX < Blocker height
        mu_a = 9.0 + std::max(0.0, 15 * std::log10(distance_3d) - 41.0);
        sigma_a = 4.5;
    } else {
        // Case 3: Otherwise
        mu_a = 5.0 + std::max(0.0, 15 * std::log10(distance_3d) - 41.0);
        sigma_a = 4.0;
    }
    // log-normal variable with mean mu_a and standard deviation sigma_a
    const double mu = std::log(std::pow(mu_a, 2) / std::sqrt(std::pow(sigma_a, 2) + std::pow(mu_a, 2)));
    const double sigma = std::sqrt(std::log(std::pow(sigma_a, 2) / std::pow(mu_a, 2) + 1));
    additional_loss = std::max(0.0, std::exp(mu + sigma * normal_draw));
    return additional_loss;
}

double v2v_shadowing_std(LosCondition c) {
    // :177-200
    return c == LosCondition::Nlos ? 4.0 : 3.0;
}

double v2v_shadowing_correlation_distance(LosCondition c) {
    // :203-226 (TR 37.885 Table 6.2.3-1)
    return c == LosCondition::Los ? 10 : 13;
}

// ---- V2V: probabilistic-v2v-channel-condition-model.cc ---------------------------------------------

double v2v_urban_plos(const Position& a, const Position& b, VehicleDensity d) {
    // :55-78
    const double distance2d = distance_2d(a, b);
    switch (d) {
        case VehicleDensity::Low: return std::min(1.0, std::max(0.0, 0.8548 * std::exp(-0.0064 * distance2d)));
        case VehicleDensity::Medium: return std::min(1.0, std::max(0.0, 0.8372 * std::exp(-0.0114 * distance2d)));
        case VehicleDensity::High: return std::min(1.0, std::max(0.0, 0.8962 * std::exp(-0.017 * distance2d)));
    }
    return 0.0;
}

double v2v_urban_pnlos(const Position& a, const Position& b, VehicleDensity d) {
    // :81-119: the NLOSv probability, then pNlos = 1 - pLos - pNlosv.
    const double distance2d = distance_2d(a, b);
    const double l = std::log(distance2d);
    double p_nlosv = 0.0;
    switch (d) {
        case VehicleDensity::Low:
            p_nlosv = std::min(1.0, std::max(0.0, 1 / (0.0396 * distance2d) * std::exp(-(l - 5.2718) * (l - 5.2718) / 3.4827)));
            break;
        case VehicleDensity::Medium:
            p_nlosv = std::min(1.0, std::max(0.0, 1 / (0.0312 * distance2d) * std::exp(-(l - 5.0063) * (l - 5.0063) / 2.4544)));
            break;
        case VehicleDensity::High:
            p_nlosv = std::min(1.0, std::max(0.0, 1 / (0.0242 * distance2d) * std::exp(-(l - 5.0115) * (l - 5.0115) / 2.2092)));
            break;
    }
    return 1 - v2v_urban_plos(a, b, d) - p_nlosv;
}

double v2v_highway_plos(const Position& a, const Position& b, VehicleDensity d) {
    // :158-192
    const double distance2d = distance_2d(a, b);
    double a_los = 0.0, b_los = 0.0, c_los = 0.0;
    switch (d) {
        case VehicleDensity::Low: a_los = 1.5e-6; b_los = -0.0015; c_los = 1.0; break;
        case VehicleDensity::Medium: a_los = 2.7e-6; b_los = -0.0025; c_los = 1.0; break;
        case VehicleDensity::High: a_los = 3.2e-6; b_los = -0.003; c_los = 1.0; break;
    }
    return std::min(1.0, std::max(0.0, a_los * distance2d * distance2d + b_los * distance2d + c_los));
}

double v2v_highway_pnlos(const Position& a, const Position& b, VehicleDensity d) {
    // :195-229
    const double distance2d = distance_2d(a, b);
    double a_nlos = 0.0, b_nlos = 0.0, c_nlos = 0.0;
    switch (d) {
        case VehicleDensity::Low: a_nlos = -2.9e-7; b_nlos = 0.00059; c_nlos = 0.0017; break;
        case VehicleDensity::Medium: a_nlos = -3.7e-7; b_nlos = 0.00061; c_nlos = 0.015; break;
        case VehicleDensity::High: a_nlos = -4.1e-7; b_nlos = 0.00067; c_nlos = 0.0; break;
    }
    return std::min(1.0, std::max(0.0, a_nlos * std::pow(distance2d, 2) + b_nlos * distance2d + c_nlos));
}

// ---- O2I building penetration loss: three-gpp-propagation-loss-model.cc ---------------------------

double o2i_low_loss_tw(double frequency_hz) {
    // :60-66, O2iLowLossTw
    const double l_glass = 2 + 0.2 * frequency_hz / 1e9;
    const double l_concrete = 5 + 4 * frequency_hz / 1e9;
    return 5 - 10 * std::log10(0.3 * std::pow(10, -l_glass / 10) + 0.7 * std::pow(10, -l_concrete / 10));
}

double o2i_high_loss_tw(double frequency_hz) {
    // :73-80, O2iHighLossTw
    const double l_iir_glass = 23 + 0.3 * frequency_hz / 1e9;
    const double l_concrete = 5 + 4 * frequency_hz / 1e9;
    return 5 - 10 * std::log10(0.7 * std::pow(10, -l_iir_glass / 10) + 0.3 * std::pow(10, -l_concrete / 10));
}

double o2i_sub6ghz_loss(double d_in) {
    // :639-652: lossTw = 20, lossIn = 0.5 * distance2dIn, no normal deviation.
    const double loss_tw = 20;
    const double loss_in = 0.5 * d_in;
    const double loss_normal_variate = 0;
    return loss_tw + loss_in + loss_normal_variate;
}

double o2i_low_high_loss(bool low, double frequency_hz, double d_in, double normal) {
    // :719-735 (low) and :804-820 (high): Tw + 0.5 * distance2dIn + a normal deviation, the
    // deviation drawn by m_normalO2iLowLossVar / m_normalO2iHighLossVar (mean 0, std 4.4 / 6.5,
    // :390-396), here the caller's standard normal times that std.
    const double tw = low ? o2i_low_loss_tw(frequency_hz) : o2i_high_loss_tw(frequency_hz);
    const double loss_in = 0.5 * d_in;
    const double normal_variate = (low ? kO2iLowLossStd : kO2iHighLossStd) * normal;
    return tw + loss_in + normal_variate;
}

// ---- Jakes fading: jakes-process.cc ---------------------------------------------------------------

std::vector<JakesOscillator> jakes_oscillators(double doppler_hz, double phi, double theta,
                                               std::span<const double> psi) {
    // SetDopplerFrequencyHz (:83-86): m_omegaDopplerMax = 2 * dopplerFrequencyHz * M_PI.
    const double omega_doppler_max = 2 * doppler_hz * kPi;
    const auto n_oscillators = static_cast<unsigned int>(psi.size());
    std::vector<JakesOscillator> out;
    out.reserve(psi.size());
    // ConstructOscillators (:89-112), the three draws supplied by the caller.
    for (unsigned int i = 0; i < n_oscillators; i++) {
        const unsigned int n = i + 1;
        // 1a. alpha_n = (2 pi n - pi + theta) / (4 M)
        const double alpha = (2.0 * kPi * n - kPi + theta) / (4.0 * n_oscillators);
        // 1b. rotation speed
        const double omega = omega_doppler_max * std::cos(alpha);
        // 2. complex amplitude
        const std::complex<double> amplitude =
            std::complex<double>(std::cos(psi[i]), std::sin(psi[i])) * 2.0 / std::sqrt(n_oscillators);
        // 3. the oscillator; the initial phase is common to all
        out.push_back(JakesOscillator{amplitude, phi, omega});
    }
    return out;
}

double jakes_gain_db(std::span<const JakesOscillator> oscillators, double t_s) {
    // GetComplexGain (:133-141) with Oscillator::GetValueAt (:35-38), then GetChannelGainDb (:144-149).
    std::complex<double> sum_amplitude = std::complex<double>(0, 0);
    for (const JakesOscillator& o : oscillators) sum_amplitude += o.amplitude * std::cos(t_s * o.omega + o.phase);
    return 10 * std::log10((std::pow(sum_amplitude.real(), 2) + std::pow(sum_amplitude.imag(), 2)) / 2);
}

Position vector_difference(std::uint64_t id_a, const Position& a, std::uint64_t id_b, const Position& b) {
    // three-gpp-propagation-loss-model.cc:1032-1045
    if (id_a < id_b) return Position{b.x - a.x, b.y - a.y, b.altitude - a.altitude};
    return Position{a.x - b.x, a.y - b.y, a.altitude - b.altitude};
}

}  // namespace netlab::wireless::ns3
