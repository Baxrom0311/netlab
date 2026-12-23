// PROVENANCE: adapted from ns-3, https://gitlab.com/nsnam/ns-3-dev, commit
// 8e24dcabcfe202dd00184eb362b56cfc3064fcd9 (2026-12-22); the files, copyright holders and the
// changes are listed in ns3_propagation_catalogue.hpp. SPDX-License-Identifier: GPL-2.0-only. Not
// our work except for those changes; each function names the ns-3 function and lines it was
// taken from.
#include "netlab/wireless/ns3_propagation_catalogue.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <numbers>

namespace netlab::wireless::ns3 {
namespace {
constexpr double kPi = std::numbers::pi;  // ns-3's M_PI
constexpr double kC = 299792458.0;        // ns-3's SetFrequency constant in these models
}  // namespace

double three_log_distance_rx_dbm(const ThreeLogDistanceParams& p, double tx_dbm, double distance) {
    // propagation-loss-model.cc:587-622, ThreeLogDistancePropagationLossModel::DoCalcRxPower
    double path_loss_db;
    if (distance < p.distance0_m) {
        path_loss_db = 0;
    } else if (distance < p.distance1_m) {
        path_loss_db = p.reference_loss_db + 10 * p.exponent0 * std::log10(distance / p.distance0_m);
    } else if (distance < p.distance2_m) {
        path_loss_db = p.reference_loss_db + 10 * p.exponent0 * std::log10(p.distance1_m / p.distance0_m) +
                       10 * p.exponent1 * std::log10(distance / p.distance1_m);
    } else {
        path_loss_db = p.reference_loss_db + 10 * p.exponent0 * std::log10(p.distance1_m / p.distance0_m) +
                       10 * p.exponent1 * std::log10(p.distance2_m / p.distance1_m) +
                       10 * p.exponent2 * std::log10(distance / p.distance2_m);
    }
    return tx_dbm - path_loss_db;
}

double range_rx_dbm(double max_range_m, double tx_dbm, double distance) {
    // propagation-loss-model.cc:907-920, RangePropagationLossModel::DoCalcRxPower
    if (distance <= max_range_m) return tx_dbm;
    return -1000;
}

double random_rx_dbm(double tx_dbm, double variable_value) {
    // propagation-loss-model.cc:118-125, RandomPropagationLossModel::DoCalcRxPower
    const double rxc = -variable_value;
    return tx_dbm + rxc;
}

double matrix_rx_dbm(double tx_dbm, double loss_db) {
    // propagation-loss-model.cc:859-875, MatrixPropagationLossModel::DoCalcRxPower, after the lookup
    return tx_dbm - loss_db;
}

double itu_r1411_los_loss(double frequency_hz, const Position& a, const Position& b, double dist) {
    // itu-r-1411-los-propagation-loss-model.cc:53-79 (GetLoss), m_lambda from SetFrequency (:82-86)
    const double lambda = kC / frequency_hz;
    double loss_low = 0.0;
    double loss_up = 0.0;
    const double lbp = std::fabs(20 * std::log10((lambda * lambda) / (8 * kPi * a.altitude * b.altitude)));
    const double rbp = (4 * a.altitude * b.altitude) / lambda;
    if (dist <= rbp) {
        loss_low = lbp + 20 * std::log10(dist / rbp);
        loss_up = lbp + 20 + 25 * std::log10(dist / rbp);
    } else {
        loss_low = lbp + 40 * std::log10(dist / rbp);
        loss_up = lbp + 20 + 40 * std::log10(dist / rbp);
    }
    return (loss_up + loss_low) / 2;
}

double itu_r1411_nlos_loss(const ItuR1411NlosParams& p, double frequency_hz, const Position& a, const Position& b,
                           double distance) {
    // itu-r-1411-nlos-over-rooftop-propagation-loss-model.cc:103-215 (GetLoss), the @issueid{1164}
    // corrections of the import commit included; m_lambda from SetFrequency (:218-222).
    const double lambda = kC / frequency_hz;
    double lori = 0.0;
    const double fmhz = frequency_hz / 1e6;
    if (p.streets_orientation_deg < 35) {
        lori = -10.0 + 0.354 * p.streets_orientation_deg;
    } else if ((p.streets_orientation_deg >= 35) && (p.streets_orientation_deg < 55)) {
        lori = 2.5 + 0.075 * (p.streets_orientation_deg - 35);
    } else {
        // ITU-R P.1411 eq. (13) for 55 <= phi <= 90
        lori = 4.0 - 0.114 * (p.streets_orientation_deg - 55);
    }
    const double hb = (a.altitude > b.altitude ? a.altitude : b.altitude);
    const double hm = (a.altitude < b.altitude ? a.altitude : b.altitude);
    const double dhb = hb - p.rooftop_height_m;
    const double ds = (lambda * distance * distance) / (dhb * dhb);
    double lmsd = 0.0;
    if (ds < p.buildings_extend_m) {
        double lbsh = 0.0;
        double ka = 0.0;
        double kd = 0.0;
        double kf = 0.0;
        if (hb > p.rooftop_height_m) {
            lbsh = -18 * std::log10(1 + dhb);
            ka = (fmhz > 2000 ? 71.4 : 54.0);
            kd = 18.0;
        } else {
            lbsh = 0;
            // ITU-R P.1411 eq. (20): kd = 18 - 15 * Dhb / hr, hr the rooftop height
            kd = 18.0 - 15 * dhb / p.rooftop_height_m;
            if (distance < 500) {
                ka = 54.0 - 1.6 * dhb * distance / 1000;
            } else {
                ka = 54.0 - 0.8 * dhb;
            }
        }
        if (fmhz > 2000) {
            kf = -8;
        } else if ((p.environment == EnvironmentType::Urban) && (p.city_size == CitySize::Large)) {
            // metropolitan centres use 1.5, medium-sized cities / suburban centres 0.7
            kf = -4 + 1.5 * (fmhz / 925.0 - 1);
        } else {
            kf = -4 + 0.7 * (fmhz / 925.0 - 1);
        }
        lmsd = lbsh + ka + kd * std::log10(distance / 1000.0) + kf * std::log10(fmhz) -
               9.0 * std::log10(p.building_separation_m);
    } else {
        const double theta = std::atan(dhb / p.building_separation_m);
        const double rho = std::sqrt(dhb * dhb + p.building_separation_m * p.building_separation_m);
        double qm = 0.0;
        if ((hb > p.rooftop_height_m - 1.0) && (hb < p.rooftop_height_m + 1.0)) {
            qm = p.building_separation_m / distance;
        } else if (hb > p.rooftop_height_m) {
            qm = 2.35 * std::pow(dhb / distance * std::sqrt(p.building_separation_m / lambda), 0.9);
        } else {
            qm = p.building_separation_m / (2 * kPi * distance) * std::sqrt(lambda / rho) *
                 (1 / theta - (1 / (2 * kPi + theta)));
        }
        lmsd = -10 * std::log10(qm * qm);
    }
    const double lbf = 32.4 + 20 * std::log10(distance / 1000) + 20 * std::log10(fmhz);
    const double dhm = p.rooftop_height_m - hm;
    const double lrts =
        -8.2 - 10 * std::log10(p.streets_width_m) + 10 * std::log10(fmhz) + 20 * std::log10(dhm) + lori;
    double loss = 0.0;
    if (lrts + lmsd > 0) {
        loss = lbf + lrts + lmsd;
    } else {
        loss = lbf;
    }
    return loss;
}

double kun_2600_loss(double dist) {
    // kun-2600-mhz-propagation-loss-model.cc:47-52
    return 36 + 26 * std::log10(dist);
}

double okumura_hata_loss(EnvironmentType environment, CitySize city_size, double frequency_hz, const Position& a,
                         const Position& b, double distance) {
    // okumura-hata-propagation-loss-model.cc:70-147 (GetLoss)
    double loss = 0.0;
    const double fmhz = frequency_hz / 1e6;
    const double log_fmhz = std::log10(fmhz);
    // the distance in kilometers, other lengths in meters
    const double dist_km = distance / 1000.0;
    const double hb = std::max(a.altitude, b.altitude);
    const double hm = std::min(a.altitude, b.altitude);
    const double log_hb = std::log10(hb);
    const double log_a_height = 13.82 * log_hb;
    double log_b_height = 0.0;
    if (frequency_hz <= 1.500e9) {
        // standard Okumura Hata, eq. (4.4.1) in the COST 231 final report
        if (city_size == CitySize::Large) {
            if (fmhz < 200) {
                log_b_height = 8.29 * std::pow(std::log10(1.54 * hm), 2) - 1.1;
            } else {
                log_b_height = 3.2 * std::pow(std::log10(11.75 * hm), 2) - 4.97;
            }
        } else {
            log_b_height = 0.8 + (1.1 * log_fmhz - 0.7) * hm - 1.56 * log_fmhz;
        }
        loss = 69.55 + (26.16 * log_fmhz) - log_a_height + ((44.9 - (6.55 * log_hb)) * std::log10(dist_km)) -
               log_b_height;
        if (environment == EnvironmentType::SubUrban) {
            loss += -2 * (std::pow(std::log10(fmhz / 28), 2)) - 5.4;
        } else if (environment == EnvironmentType::OpenAreas) {
            loss += -4.78 * std::pow(log_fmhz, 2) + 18.33 * log_fmhz - 40.94;
        }
    } else {
        // COST 231 Okumura model, eq. (4.4.3) in the COST 231 final report
        double c = 0.0;
        if (city_size == CitySize::Large) {
            log_b_height = 3.2 * std::pow(std::log10(11.75 * hm), 2);
            c = 3;
        } else {
            log_b_height = (1.1 * log_fmhz - 0.7) * hm - (1.56 * log_fmhz - 0.8);
        }
        loss = 46.3 + (33.9 * log_fmhz) - log_a_height + ((44.9 - (6.55 * log_hb)) * std::log10(dist_km)) -
               log_b_height + c;
    }
    return loss;
}

double cost231_get_loss(const Cost231Params& p, double distance) {
    // cost231-propagation-loss-model.cc:140-165 (GetLoss)
    if (distance <= p.min_distance_m) return 0.0;
    const double log_frequency_mhz = std::log10(p.frequency_hz * 1e-6);
    const double log_distance_km = std::log10(distance * 1e-3);
    const double log_bs_antenna_height = std::log10(p.bs_antenna_height_m);
    const double c_h = 0.8 + ((1.11 * log_frequency_mhz) - 0.7) * p.ss_antenna_height_m - (1.56 * log_frequency_mhz);
    const double loss_in_db = 46.3 + (33.9 * log_frequency_mhz) - (13.82 * log_bs_antenna_height) - c_h +
                              ((44.9 - 6.55 * log_bs_antenna_height) * log_distance_km) + p.shadowing_db;
    return (0 - loss_in_db);
}

unsigned building_floor(const Building& b, double z) {
    // building.cc:259-277, Building::GetFloor
    unsigned n;
    if (z == b.bounds.z_max) {
        n = b.floors;
    } else {
        const double z_length = b.bounds.z_max - b.bounds.z_min;
        const double zz = z - b.bounds.z_min;
        n = static_cast<unsigned>(std::floor(b.floors * zz / z_length) + 1);
    }
    return n;
}

double itu_r1238_loss(const Building& bd, double frequency_hz, const Position& a, const Position& b, double distance) {
    // itu-r-1238-propagation-loss-model.cc:47-98 (GetLoss)
    double nn = 0.0;
    const int n = std::abs(static_cast<int>(building_floor(bd, a.altitude)) - static_cast<int>(building_floor(bd, b.altitude)));
    double lf = 0.0;
    if (bd.type == BuildingType::Residential) {
        nn = 28;
        if (n >= 1) lf = 4 * n;
    } else if (bd.type == BuildingType::Office) {
        nn = 30;
        if (n >= 1) lf = 15 + (4 * (n - 1));
    } else if (bd.type == BuildingType::Commercial) {
        nn = 22;
        if (n >= 1) lf = 6 + (3 * (n - 1));
    }
    return 20 * std::log10(frequency_hz / 1e6 /*MHz*/) + nn * std::log10(distance) + lf - 28.0;
}

bool box_is_inside(const Box& b, const Position& p) {
    // box.cc:43-47
    return p.x <= b.x_max && p.x >= b.x_min && p.y <= b.y_max && p.y >= b.y_min && p.altitude <= b.z_max &&
           p.altitude >= b.z_min;
}

bool box_is_intersect(const Box& b, const Position& l1, const Position& l2) {
    // box.cc:133-189, Box::IsIntersect: the separating-axis test of a segment against the box.
    if (box_is_inside(b, l1) || box_is_inside(b, l2)) return true;
    const double sx = 0.5 * (b.x_max - b.x_min), sy = 0.5 * (b.y_max - b.y_min), sz = 0.5 * (b.z_max - b.z_min);
    const double cx = b.x_min + sx, cy = b.y_min + sy, cz = b.z_min + sz;
    const double b1x = l1.x - cx, b1y = l1.y - cy, b1z = l1.altitude - cz;
    const double b2x = l2.x - cx, b2y = l2.y - cy, b2z = l2.altitude - cz;
    const double mx = 0.5 * (b1x + b2x), my = 0.5 * (b1y + b2y), mz = 0.5 * (b1z + b2z);
    const double lx = b1x - mx, ly = b1y - my, lz = b1z - mz;
    const double ex = std::abs(lx), ey = std::abs(ly), ez = std::abs(lz);
    if (std::abs(mx) > sx + ex) return false;
    if (std::abs(my) > sy + ey) return false;
    if (std::abs(mz) > sz + ez) return false;
    if (std::abs(my * lz - mz * ly) > (sy * ez + sz * ey)) return false;
    if (std::abs(mx * lz - mz * lx) > (sx * ez + sz * ex)) return false;
    if (std::abs(mx * ly - my * lx) > (sx * ey + sy * ex)) return false;
    return true;
}

std::optional<std::size_t> building_of(std::span<const Building> buildings, const Position& p) {
    // mobility-building-info.cc:156-185 (MakeConsistent), the first match instead of an abort on two
    for (std::size_t i = 0; i < buildings.size(); ++i)
        if (box_is_inside(buildings[i].bounds, p)) return i;
    return std::nullopt;
}

namespace {
// Low losses for Wood or ConcreteWithWindows, high for ConcreteWithoutWindows and StoneBlocks
// (buildings-channel-condition-model.cc:86-99).
bool low_loss_walls(const Building& b) {
    return b.ext_walls == ExtWallsType::Wood || b.ext_walls == ExtWallsType::ConcreteWithWindows;
}
}  // namespace

BuildingsCondition buildings_condition(std::span<const Building> buildings, const Position& a, const Position& b) {
    // buildings-channel-condition-model.cc:45-157 (GetChannelCondition)
    BuildingsCondition c;
    const auto ia = building_of(buildings, a);
    const auto ib = building_of(buildings, b);
    if (!ia && !ib) {
        c.o2i = O2iCondition::O2O;
        // :160-176, IsLineOfSightBlocked: blocked when the segment intersects any building.
        bool blocked = false;
        for (const Building& x : buildings)
            if (box_is_intersect(x.bounds, a, b)) {
                blocked = true;
                break;
            }
        c.los = blocked ? LosCondition::Nlos : LosCondition::Los;
    } else if (ia && ib) {
        c.o2i = O2iCondition::I2I;
        if (*ia == *ib) {
            c.los = LosCondition::Los;
        } else {
            c.los = LosCondition::Nlos;
            // HIGH when either building is high loss
            c.low_loss = low_loss_walls(buildings[*ia]) && low_loss_walls(buildings[*ib]);
        }
    } else {
        c.o2i = O2iCondition::O2I;
        c.los = LosCondition::Nlos;
        c.low_loss = low_loss_walls(buildings[ia ? *ia : *ib]);
    }
    return c;
}

double v2v_buildings_urban_plos(double distance_2d) {
    // three-gpp-v2v-channel-condition-model.cc:44-64 (ThreeGppV2vUrbanChannelConditionModel::ComputePlos)
    return std::min(1.0, 1.05 * std::exp(-0.0114 * distance_2d));
}

double v2v_buildings_highway_plos(double distance_2d) {
    // three-gpp-v2v-channel-condition-model.cc:114-141 (ThreeGppV2vHighwayChannelConditionModel::ComputePlos)
    if (distance_2d <= 475.0) return std::min(1.0, 2.1013e-6 * distance_2d * distance_2d - 0.002 * distance_2d + 1.0193);
    return std::max(0.0, 0.54 - 0.001 * (distance_2d - 475.0));
}

}  // namespace netlab::wireless::ns3
