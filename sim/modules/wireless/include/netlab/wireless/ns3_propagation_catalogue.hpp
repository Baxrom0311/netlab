#pragma once
// PROVENANCE: adapted from ns-3, https://gitlab.com/nsnam/ns-3-dev, commit
// 8e24dcabcfe202dd00184eb362b56cfc3064fcd9 (2026-12-22), files
//   src/propagation/model/propagation-loss-model.{h,cc} (ThreeLogDistancePropagationLossModel,
//     RandomPropagationLossModel, FixedRssLossModel, MatrixPropagationLossModel,
//     RangePropagationLossModel)
//     Copyright (c) 2005,2006,2007 INRIA; authors Mathieu Lacage, Timo Bingmann, Tom Hewer
//   src/propagation/model/itu-r-1411-los-propagation-loss-model.{h,cc}
//   src/propagation/model/itu-r-1411-nlos-over-rooftop-propagation-loss-model.{h,cc}
//   src/propagation/model/kun-2600-mhz-propagation-loss-model.{h,cc}
//   src/propagation/model/okumura-hata-propagation-loss-model.{h,cc}
//   src/propagation/model/propagation-environment.h
//     Copyright (c) 2011, 2012 Centre Tecnologic de Telecomunicacions de Catalunya (CTTC);
//     author Marco Miozzo
//   src/propagation/model/cost231-propagation-loss-model.{h,cc}
//     Copyright (c) 2007,2008, 2009 INRIA, UDcast; author Mohamed Amine Ismail
//   src/buildings/model/itu-r-1238-propagation-loss-model.{h,cc}
//     Copyright (c) 2011, 2012 CTTC; author Marco Miozzo
//   src/buildings/model/building.cc (Building::GetFloor), mobility-building-info.cc (MakeConsistent)
//     Copyright (c) 2011 CTTC; author Marco Miozzo
//   src/buildings/model/buildings-channel-condition-model.{h,cc}
//     Copyright (c) 2015 NYU WIRELESS, Tandon School of Engineering; 2019 SIGNET Lab, Padova
//   src/buildings/model/three-gpp-v2v-channel-condition-model.{h,cc}
//     Copyright (c) 2020 SIGNET Lab, Department of Information Engineering, University of Padova;
//     2020 Centre Tecnologic de Telecomunicacions de Catalunya (CTTC)
//   src/mobility/model/box.cc (Box::IsInside, Box::IsIntersect)
//     Copyright (c) 2009 Dan Broyles; author Dan Broyles
// SPDX-License-Identifier: GPL-2.0-only (the licence of every file above). Used under the
// third-party rule of sim/CONTRACT.md (2026-12-21), which permits copying with provenance marked.
//
// What was changed: each model's GetLoss / DoCalcRxPower is kept term for term, with ns-3's
// attribute defaults and its 299 792 458 m/s. Removed: Object, TypeId, attributes and
// Ptr<MobilityModel> (positions and the 3D distance are passed as values), logging and the
// NS_ASSERT checks (validated once, in netlab::wireless::propagation::validate). ITU-R P.1238
// reads the two nodes' floor numbers from a MobilityBuildingInfo and their Building; here the
// building is a parameter (its type, floors and vertical extent) that every node is inside, and
// the floor of a node is Building::GetFloor of its altitude. RandomPropagationLossModel's
// RandomVariableStream becomes a value drawn by the caller; MatrixPropagationLossModel's map of
// node ids is the caller's. ns-3's global BuildingList becomes a list the caller passes, and
// MobilityBuildingInfo's "inside which building" is the first building of that list that contains
// the position (ns-3 aborts when a node is inside two). The functions name the ns-3 function and lines each one replaces;
// sim/docs/wireless.md section 12.12 is the account.
#include <cstdint>
#include <optional>
#include <span>

#include "netlab/netmodel/geometry.hpp"
#include "netlab/wireless/ns3_propagation.hpp"

namespace netlab::wireless::ns3 {

using netmodel::Position;

// ---- propagation-environment.h -------------------------------------------------------------------
enum class EnvironmentType : std::uint8_t { Urban = 0, SubUrban, OpenAreas };
enum class CitySize : std::uint8_t { Small = 0, Medium, Large };

// ---- ThreeLogDistancePropagationLossModel (propagation-loss-model.cc) ----------------------------
struct ThreeLogDistanceParams {
    double distance0_m = 1.0;          // "Distance0"
    double distance1_m = 200.0;        // "Distance1"
    double distance2_m = 500.0;        // "Distance2"
    double exponent0 = 1.9;            // "Exponent0"
    double exponent1 = 3.8;            // "Exponent1"
    double exponent2 = 3.8;            // "Exponent2"
    double reference_loss_db = 46.6777;  // "ReferenceLoss"
};
double three_log_distance_rx_dbm(const ThreeLogDistanceParams& p, double tx_dbm, double distance_m);

// ---- FixedRssLossModel, RangePropagationLossModel, RandomPropagationLossModel ---------------------
inline constexpr double kFixedRssDefaultDbm = -150.0;  // FixedRssLossModel "Rss"
inline constexpr double kRangeDefaultM = 250.0;        // RangePropagationLossModel "MaxRange"
// RangePropagationLossModel::DoCalcRxPower: tx within the range, -1000 dBm beyond it.
double range_rx_dbm(double max_range_m, double tx_dbm, double distance_m);
// RandomPropagationLossModel::DoCalcRxPower: tx minus the variable's value.
double random_rx_dbm(double tx_dbm, double variable_value);
// MatrixPropagationLossModel::DoCalcRxPower: tx minus the stored loss, or the default loss
// ("DefaultLoss", DBL_MAX) for a pair with none.
double matrix_rx_dbm(double tx_dbm, double loss_db);

// ---- ItuR1411LosPropagationLossModel ---------------------------------------------------------------
inline constexpr double kItuR1411DefaultFrequencyHz = 2160e6;  // "Frequency" of every ITU / OH model
// GetLoss: the mean of the lower and upper bounds of ITU-R P.1411's LOS loss.
double itu_r1411_los_loss(double frequency_hz, const Position& a, const Position& b, double distance_m);

// ---- ItuR1411NlosOverRooftopPropagationLossModel ---------------------------------------------------
struct ItuR1411NlosParams {
    EnvironmentType environment = EnvironmentType::Urban;  // "Environment"
    CitySize city_size = CitySize::Large;                   // "CitySize"
    double rooftop_height_m = 20.0;                         // "RooftopLevel"
    double streets_orientation_deg = 45.0;                  // "StreetsOrientation"
    double streets_width_m = 20.0;                          // "StreetsWidth"
    double buildings_extend_m = 80.0;                       // "BuildingsExtend"
    double building_separation_m = 50.0;                    // "BuildingSeparation"
};
double itu_r1411_nlos_loss(const ItuR1411NlosParams& p, double frequency_hz, const Position& a, const Position& b,
                           double distance_m);

// ---- Kun2600MhzPropagationLossModel -----------------------------------------------------------------
double kun_2600_loss(double distance_m);

// ---- OkumuraHataPropagationLossModel ----------------------------------------------------------------
double okumura_hata_loss(EnvironmentType environment, CitySize city_size, double frequency_hz, const Position& a,
                         const Position& b, double distance_m);

// ---- Cost231PropagationLossModel --------------------------------------------------------------------
struct Cost231Params {
    double frequency_hz = 2.3e9;     // "Frequency"
    double bs_antenna_height_m = 50.0;  // "BSAntennaHeight"
    double ss_antenna_height_m = 3.0;   // "SSAntennaHeight"
    double min_distance_m = 0.5;        // "MinDistance"
    double shadowing_db = 10.0;         // m_shadowing, set by SetShadowing (no attribute)
};
// GetLoss, which returns the NEGATIVE of the loss (0 - loss_in_db), and 0 at or below the
// minimum distance; DoCalcRxPower adds it to the transmit power.
double cost231_get_loss(const Cost231Params& p, double distance_m);

// ---- Box (src/mobility/model/box.cc) and Building (src/buildings) -------------------------------
struct Box {  // ns-3's Box: x, y, z bounds, inclusive
    double x_min = 0.0, x_max = 0.0, y_min = 0.0, y_max = 0.0, z_min = 0.0, z_max = 0.0;
};
bool box_is_inside(const Box& b, const Position& p);                            // Box::IsInside
bool box_is_intersect(const Box& b, const Position& l1, const Position& l2);  // Box::IsIntersect

enum class BuildingType : std::uint8_t { Residential = 0, Office, Commercial };
enum class ExtWallsType : std::uint8_t { Wood = 0, ConcreteWithWindows, ConcreteWithoutWindows, StoneBlocks };
struct Building {
    BuildingType type = BuildingType::Residential;            // Building "Type"
    ExtWallsType ext_walls = ExtWallsType::ConcreteWithWindows;  // "ExternalWallsType"
    unsigned floors = 1;                                       // "NFloors"
    // "Boundaries". ns-3's default Box() is empty; ours is a one-floor, 3 m tall footprint of
    // zero area, which only ITU-R P.1238 (which reads z alone) can use as it stands.
    Box bounds{0.0, 0.0, 0.0, 0.0, 0.0, 3.0};
};
// Building::GetFloor (building.cc:259-277) of a node at altitude z, inside the building.
unsigned building_floor(const Building& b, double z);
// ItuR1238PropagationLossModel::GetLoss: two nodes in the same building. Only the altitudes are
// read (for the floors), so every node is taken to be inside `b`.
double itu_r1238_loss(const Building& b, double frequency_hz, const Position& a, const Position& b_pos,
                      double distance_m);

// ---- BuildingsChannelConditionModel ---------------------------------------------------------------
enum class O2iCondition : std::uint8_t { O2O = 0, O2I, I2I };  // ChannelCondition::O2iConditionValue
struct BuildingsCondition {
    LosCondition los = LosCondition::Los;
    O2iCondition o2i = O2iCondition::O2O;
    std::optional<bool> low_loss;  // O2iLowHighConditionValue: set for O2I, and for I2I across buildings
};
// The index in `buildings` of the first one containing p (MobilityBuildingInfo::MakeConsistent), if any.
std::optional<std::size_t> building_of(std::span<const Building> buildings, const Position& p);
// GetChannelCondition (buildings-channel-condition-model.cc:45-157), with IsLineOfSightBlocked
// (:160-176): no update period, no random draw.
BuildingsCondition buildings_condition(std::span<const Building> buildings, const Position& a, const Position& b);

// ---- ThreeGppV2v{Urban,Highway}ChannelConditionModel (the buildings-aware V2V models) --------------
// ComputePlos of a link the buildings do not block, from the 2D distance (TR 37.885 Table 6.2-1).
double v2v_buildings_urban_plos(double distance_2d);
double v2v_buildings_highway_plos(double distance_2d);

}  // namespace netlab::wireless::ns3
