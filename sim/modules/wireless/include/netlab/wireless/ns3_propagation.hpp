#pragma once
// PROVENANCE: adapted from ns-3, https://gitlab.com/nsnam/ns-3-dev, commit
// 8e24dcabcfe202dd00184eb362b56cfc3064fcd9 (2026-12-22), files
//   src/propagation/model/propagation-loss-model.{h,cc}
//     Copyright (c) 2005,2006,2007 INRIA; authors Mathieu Lacage, Timo Bingmann, Tom Hewer
//   src/propagation/model/three-gpp-propagation-loss-model.{h,cc}
//     Copyright (c) 2019 SIGNET Lab, Department of Information Engineering, University of Padova
//   src/propagation/model/channel-condition-model.{h,cc}
//     Copyright (c) 2019 SIGNET Lab, Department of Information Engineering, University of Padova
//   src/propagation/model/jakes-process.{h,cc}, jakes-propagation-loss-model.{h,cc}
//     Copyright (c) 2012 Telum (www.telum.ru); authors Kirill Andreev, Alexander Sofronov
//   src/propagation/model/three-gpp-v2v-propagation-loss-model.{h,cc}
//   src/propagation/model/probabilistic-v2v-channel-condition-model.{h,cc}
//     Copyright (c) 2020 SIGNET Lab, Department of Information Engineering, University of Padova
// SPDX-License-Identifier: GPL-2.0-only (the licence of every file above). Used under the
// third-party rule of sim/CONTRACT.md (2026-12-21), which permits copying with provenance marked.
//
// What was changed: the arithmetic of each model's DoCalcRxPower / GetLossLos / GetLossNlos /
// GetShadowingStd / GetShadowingCorrelationDistance / ComputePlos is kept term for term, including
// the ns-3 speed of light (299 792 458 m/s) and ns-3's attribute defaults. Removed: ns-3's Object,
// TypeId, attribute and Ptr<MobilityModel> machinery (positions are passed as values), logging,
// the NS_ASSERT/NS_ABORT range checks (validated once, in netlab::wireless::propagation::validate),
// every RandomVariableStream (a model that draws takes an rng::Rng chosen by the caller, see
// propagation.hpp for how that stream is keyed), the caches (m_shadowingMap,
// m_channelConditionMap, m_environmentHeightMap, m_o2iLossMap, JakesPropagationLossModel's
// m_propagationCache), the vehicular O2I loss, NLOSv, the inter-UE spatial-consistency fields
// and every NTN model. The O2I building penetration loss and the Jakes process were added
// on 2026-12-23 (task 5), and the V2V models and the NLOSv state on 2026-12-24 (the catalogue
// branch): the arithmetic below is ns-3's, the draws are the caller's. The
// per-function comments name the ns-3 function each one replaces. sim/docs/wireless.md section 12
// is the account.
#include <complex>
#include <cstdint>
#include <span>
#include <vector>

#include "netlab/netmodel/geometry.hpp"
#include "netlab/rng/generator.hpp"

namespace netlab::wireless::ns3 {

using netmodel::Position;

// ns-3 writes the speed of light as 299792458.0 in FriisPropagationLossModel::SetFrequency,
// TwoRayGroundPropagationLossModel::SetFrequency and three-gpp-propagation-loss-model.cc's M_C.
// It is NOT the reference's 3.0e8 (finding W21); finding W26 records the consequence.
inline constexpr double kSpeedOfLight = 299792458.0;

// ns-3's Vector::GetLength / CalculateDistance (x, y, z), and ThreeGpp*::Calculate2dDistance.
double distance_3d(const Position& a, const Position& b);
double distance_2d(const Position& a, const Position& b);

// ---- FriisPropagationLossModel ----------------------------------------------------------------
struct FriisParams {
    double frequency_hz = 5.150e9;  // "Frequency"
    double system_loss = 1.0;       // "SystemLoss", linear, >= 1
    double min_loss_db = 0.0;       // "MinLoss"
};
// FriisPropagationLossModel::DoCalcRxPower.
double friis_rx_dbm(const FriisParams& p, double tx_dbm, double distance_m);

// ---- TwoRayGroundPropagationLossModel ---------------------------------------------------------
struct TwoRayGroundParams {
    double frequency_hz = 5.150e9;  // "Frequency"
    double system_loss = 1.0;       // "SystemLoss"
    double min_distance_m = 0.5;    // "MinDistance"
    double height_above_z_m = 0.0;  // "HeightAboveZ"
};
// TwoRayGroundPropagationLossModel::DoCalcRxPower. The antenna heights are the two altitudes plus
// `height_above_z_m`.
double two_ray_ground_rx_dbm(const TwoRayGroundParams& p, double tx_dbm, const Position& a,
                             const Position& b);

// ---- LogDistancePropagationLossModel ----------------------------------------------------------
struct LogDistanceParams {
    double exponent = 3.0;              // "Exponent"
    double reference_distance_m = 1.0;  // "ReferenceDistance"
    double reference_loss_db = 46.6777; // "ReferenceLoss" (Friis at 1 m and 5.15 GHz)
};
// LogDistancePropagationLossModel::DoCalcRxPower.
double log_distance_rx_dbm(const LogDistanceParams& p, double tx_dbm, double distance_m);

// ---- NakagamiPropagationLossModel -------------------------------------------------------------
struct NakagamiParams {
    double distance1_m = 80.0;   // "Distance1"
    double distance2_m = 200.0;  // "Distance2"
    double m0 = 1.5;             // "m0"
    double m1 = 0.75;            // "m1"
    double m2 = 0.75;            // "m2"
};
// The m parameter NakagamiPropagationLossModel::DoCalcRxPower selects for a distance.
double nakagami_m(const NakagamiParams& p, double distance_m);
// NakagamiPropagationLossModel::DoCalcRxPower, in watts: an Erlang(m, P/m) draw when m is an
// integer and a Gamma(m, P/m) draw otherwise, mean P. ns-3 converts dBm to W and back around the
// draw; the pipeline works in watts, so the two conversions are dropped. Draws from `r` only.
double nakagami_rx_w(const NakagamiParams& p, double mean_rx_w, double distance_m, rng::Rng& r);

// ---- 3GPP TR 38.901 ----------------------------------------------------------------------------
// ChannelCondition::LosConditionValue. NLOSv (a link blocked by vehicles) comes only from the
// vehicular condition models, and only the V2V loss models can take it.
enum class LosCondition : std::uint8_t { Los = 0, Nlos, Nlosv };

// ThreeGppPropagationLossModel::GetBsUtDistancesAndHeights, with ns-3's fallback of
// ChannelConditionModel::GetBsAndUt for a link that is not known to be BS-UT: the higher node is
// the BS. This simulator has no notion of a site device, so the fallback is the rule.
struct BsUt {
    double distance_2d = 0.0;
    double distance_3d = 0.0;
    double h_bs = 0.0;
    double h_ut = 0.0;
};
BsUt bs_ut(const Position& a, const Position& b);

// ThreeGppRmaPropagationLossModel. `h` and `w` are "AvgBuildingHeight" (5 m) and
// "AvgStreetWidth" (20 m).
double rma_bp_distance(double frequency_hz, double h_a, double h_b);  // GetBpDistance
double rma_pl1(double frequency_hz, double distance_3d, double h);    // Pl1
double rma_loss_los(double frequency_hz, const BsUt& g, double h);    // GetLossLos
double rma_loss_nlos(double frequency_hz, const BsUt& g, double h, double w);  // GetLossNlos
// GetShadowingStd: needs the raw altitudes, because ns-3 computes this breakpoint from
// a->GetPosition().z and b->GetPosition().z rather than from the BS/UT split.
double rma_shadowing_std(LosCondition c, double frequency_hz, const Position& a, const Position& b);
double rma_shadowing_correlation_distance(LosCondition c);

// ThreeGppUmaPropagationLossModel. The breakpoint distance draws hE from two uniforms that ns-3
// keeps per link in m_environmentHeightMap; here the caller supplies them.
double uma_bp_distance(double frequency_hz, const BsUt& g, double ground_draw, double height_draw);
double uma_loss_los(double frequency_hz, const BsUt& g, double distance_bp);
double uma_loss_nlos(double frequency_hz, const BsUt& g, double distance_bp);
double uma_shadowing_std(LosCondition c);
double uma_shadowing_correlation_distance(LosCondition c);

// ThreeGppUmiStreetCanyonPropagationLossModel.
double umi_bp_distance(double frequency_hz, double h_ut, double h_bs);
double umi_loss_los(double frequency_hz, const BsUt& g);
double umi_loss_nlos(double frequency_hz, const BsUt& g);
double umi_shadowing_std(LosCondition c);
double umi_shadowing_correlation_distance(LosCondition c);

// ThreeGppIndoorOfficePropagationLossModel (3D distance only).
double inh_loss_los(double frequency_hz, double distance_3d);
double inh_loss_nlos(double frequency_hz, double distance_3d);
double inh_shadowing_std(LosCondition c);
double inh_shadowing_correlation_distance(LosCondition c);

// The LOS probabilities of TR 38.901 Table 7.4.2-1, as the ns-3 channel condition models compute
// them: ComputePlosO2i, whose 2D distance is the link's minus its indoor part `d_in` (floored at
// 0); ComputePlos is d_in = 0. The two indoor-office models have no O2I form.
double rma_plos(const Position& a, const Position& b, double d_in = 0.0);  // ThreeGppRmaChannelConditionModel
double uma_plos(const Position& a, const Position& b, double d_in = 0.0);  // ThreeGppUmaChannelConditionModel
double umi_plos(const Position& a, const Position& b, double d_in = 0.0);  // ...UmiStreetCanyon...
double inh_mixed_office_plos(const Position& a, const Position& b);  // ...IndoorMixedOffice...
double inh_open_office_plos(const Position& a, const Position& b);   // ...IndoorOpenOffice...

// ---- 3GPP TR 37.885 V2V (three-gpp-v2v-propagation-loss-model.cc) -------------------------------
// ThreeGppV2vUrbanPropagationLossModel and ThreeGppV2vHighwayPropagationLossModel (which
// overrides GetLossLos only). Both take the 3D distance; the NLOSv loss is the LOS loss plus the
// vehicle blockage loss.
double v2v_urban_loss_los(double frequency_hz, double distance_3d);    // Urban GetLossLos
double v2v_highway_loss_los(double frequency_hz, double distance_3d);  // Highway GetLossLos
double v2v_loss_nlos(double frequency_hz, double distance_3d);         // GetLossNlos (both)
// GetAdditionalNlosvLoss. `blocker_draw` is ns-3's uniform times 100 and `normal_draw` its
// standard normal, both drawn once per link and kept (m_nlosvBlockageMap); `perc_type3` is
// "PercType3Vehicles". The heights are the two altitudes.
double v2v_additional_nlosv_loss(double h_a, double h_b, double distance_3d, double perc_type3,
                                 double blocker_draw, double normal_draw);
double v2v_shadowing_std(LosCondition c);                   // GetShadowingStd
double v2v_shadowing_correlation_distance(LosCondition c);  // GetShadowingCorrelationDistance

// ProbabilisticV2vUrbanChannelConditionModel / ...Highway... (TR 37.885 Table 6.2-1): the LOS
// probability and ComputePnlos, the NLOS one; NLOSv is the rest. "Density" Low, Medium, High.
enum class VehicleDensity : std::uint8_t { Low = 0, Medium, High };
double v2v_urban_plos(const Position& a, const Position& b, VehicleDensity d);
double v2v_urban_pnlos(const Position& a, const Position& b, VehicleDensity d);
double v2v_highway_plos(const Position& a, const Position& b, VehicleDensity d);
double v2v_highway_pnlos(const Position& a, const Position& b, VehicleDensity d);

// ---- O2I building penetration loss (TR 38.901 section 7.4.3) -------------------------------------
// three-gpp-propagation-loss-model.cc:50-80: the external-wall loss of the low-loss and high-loss
// building types (Table 7.4.3-2) and the standard deviation of their normal deviation. ns-3.46
// passed these deviations as variances (fixed in ns-3.47, !2593); this is the import commit's
// form, a standard deviation, which is TR 38.901's.
inline constexpr double kO2iLowLossStd = 4.4;
inline constexpr double kO2iHighLossStd = 6.5;
double o2i_low_loss_tw(double frequency_hz);   // O2iLowLossTw
double o2i_high_loss_tw(double frequency_hz);  // O2iHighLossTw
// The sub-6 GHz loss of Table 7.4.3-3 (GetO2iSub6GhzPenetrationLoss, :590-665): 20 + 0.5 d_in.
double o2i_sub6ghz_loss(double d_in);
// The low/high loss (GetO2iLowPenetrationLoss :668-748 / GetO2iHighPenetrationLoss :751-833):
// Tw + 0.5 d_in + std * N, with `normal` the caller's standard normal draw.
double o2i_low_high_loss(bool low, double frequency_hz, double d_in, double normal);
// GetO2iShadowingStd / GetO2iShadowingCorrelationDistance of RMa (:1348-1363), UMa (:1645-1661)
// and UMi-Street Canyon (:1902-1918), TR 38.901 Table 7.5-6, O2I column. The indoor office model
// keeps the base class's (:951-966): its LOS/NLOS std, and the NLOS correlation distance.
inline constexpr double kRmaO2iShadowingStd = 8.0, kRmaO2iShadowingCorrelationDistance = 120.0;
inline constexpr double kUmaO2iShadowingStd = 7.0, kUmaO2iShadowingCorrelationDistance = 7.0;
inline constexpr double kUmiO2iShadowingStd = 7.0, kUmiO2iShadowingCorrelationDistance = 7.0;

// ---- Jakes fading (jakes-process.cc, jakes-propagation-loss-model.cc) ----------------------------
// One oscillator of JakesProcess::Oscillator (jakes-process.cc:25-38).
struct JakesOscillator {
    std::complex<double> amplitude;
    double phase = 0.0;
    double omega = 0.0;
};
// JakesProcess::ConstructOscillators (jakes-process.cc:89-112): `phi` and `theta` are the two
// common draws and `psi` the per-oscillator one, each uniform on [-pi, pi] as ns-3's model draws
// them, in the order ns-3 draws them. psi.size() is the number of oscillators.
std::vector<JakesOscillator> jakes_oscillators(double doppler_hz, double phi, double theta,
                                               std::span<const double> psi);
// JakesProcess::GetChannelGainDb (jakes-process.cc:133-149) at time `t_s` seconds:
// 10 log10(|sum of the oscillators at t|^2 / 2).
double jakes_gain_db(std::span<const JakesOscillator> oscillators, double t_s);

// ThreeGppPropagationLossModel::GetVectorDifference: the position difference oriented by node
// identity, so that the shadowing displacement is reciprocal.
Position vector_difference(std::uint64_t id_a, const Position& a, std::uint64_t id_b, const Position& b);

}  // namespace netlab::wireless::ns3
