#pragma once
// Path loss, shadowing and fading in the `power` stage: the seam, and the keyed random draws that
// make the imported ns-3 models deterministic. Our own code; the model arithmetic it calls is
// ns-3's (ns3_propagation.hpp, with its provenance). sim/docs/wireless.md section 12.
//
// The seam is the reference's: `dra_power.ps.c:99-115` and `wlan_power.ps.c:63-87` multiply the
// in-band transmit power and the two antenna gains by ONE `path_loss` factor, which is Friis unless
// the Terrain Modeling Module has already written a raw path loss into OPC_TDA_RA_RCVD_POWER.
// `Config::loss` chooses that factor; `Config::fading` multiplies the result by a Nakagami draw and
// `Config::jakes` by a Jakes process. A default Config is the reference's Friis with no fading, and
// the standard pipeline then installs netmodel's `radio_power` itself, unchanged.
//
// DETERMINISM. ns-3 draws lazily on first query and caches (m_shadowingMap,
// m_channelConditionMap, m_environmentHeightMap), so which number a link gets depends on the order
// links are queried in. Here every draw comes from its own rng::Rng stream,
// Rng(seed, H(salt, link), epoch): a pure function of the run seed, the link and the epoch, so the
// value does not depend on who asked first, how often, or in which partition.
//  - channel condition: link = the unordered node pair, epoch = floor(t / update period)
//    (0 = never updated, ns-3's default), the LOS probability evaluated at the epoch's start;
//  - shadowing: link = the unordered node pair, on a grid of `shadowing_update_period`, with
//    ns-3's autocorrelation S_k = R S_{k-1} + sqrt(1 - R^2) sigma N_k over the grid;
//  - UMa environment height: link = the unordered node pair, epoch 0 (ns-3 keeps it per link);
//  - Nakagami fading: link = the ORDERED (transmitter channel, receiver channel), epoch =
//    floor(start_tx / coherence time), or start_tx itself when the coherence time is 0 (a fresh
//    draw per transmission, which is what ns-3 does);
//  - O2I state and building type: link = the unordered node pair, epoch = the condition's epoch;
//    the O2I indoor distance: the unordered pair, epoch 0 (one per link for the run); the O2I
//    loss's normal deviation: the unordered pair, epoch = 4 x the condition epoch at which the
//    link's LOS state or building type last changed while it was O2I (ns-3 keeps its
//    m_o2iLossMap entry until then) + the state it changed to;
//  - Jakes oscillators: link = the unordered node pair, epoch 0 (ns-3 builds one JakesProcess per
//    path and keeps it); the process is then evaluated at start_tx;
//  - V2V NLOSv blockage (the blocker type and the log-normal's normal draw): link = the unordered
//    node pair, epoch 0 (ns-3 draws them once per link and keeps them, m_nlosvBlockageMap);
//  - RandomPropagationLossModel: link = the ORDERED (transmitter channel, receiver channel), epoch
//    = start_tx (ns-3 draws at every CalcRxPower), as Nakagami with no coherence time.
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "netlab/core/time.hpp"
#include "netlab/netmodel/geometry.hpp"
#include "netlab/netmodel/pipeline.hpp"
#include "netlab/rng/generator.hpp"
#include "netlab/wireless/ns3_propagation.hpp"
#include "netlab/wireless/ns3_propagation_catalogue.hpp"

namespace netlab::wireless::propagation {

using netmodel::Position;
using ns3::LosCondition;

// ---- configuration ------------------------------------------------------------------------------

// The reference's own power stage (`dra_power.ps.c`): Friis at the transmitter band's centre with
// the reference's 3.0e8 m/s, scaled by the band overlap. The default.
struct ReferenceFriis {};

// ns-3's Friis, two-ray ground and log-distance. `frequency_hz` of the first two is taken from the
// transmitter band's centre when `frequency_from_channel` is set (the default), and from the
// params otherwise.
struct Friis {
    ns3::FriisParams params{};
    bool frequency_from_channel = true;
};
struct TwoRayGround {
    ns3::TwoRayGroundParams params{};
    bool frequency_from_channel = true;
};
struct LogDistance {
    ns3::LogDistanceParams params{};
};

enum class ThreeGppScenario : std::uint8_t {
    RMa = 0,
    UMa,
    UMiStreetCanyon,
    InHOfficeOpen,   // ThreeGppIndoorOfficePropagationLossModel + IndoorOpenOffice condition (ns-3's default)
    InHOfficeMixed,  // the same loss + IndoorMixedOffice condition
    // TR 37.885 sidelink: ThreeGppV2vUrbanPropagationLossModel / ...Highway..., whose
    // probabilistic condition is ProbabilisticV2vUrban/HighwayChannelConditionModel.
    V2vUrban,
    V2vHighway,
};
enum class ConditionMode : std::uint8_t {
    Probabilistic = 0,  // the scenario's TR 38.901 LOS probability (ns-3's default condition model)
    AlwaysLos,          // AlwaysLosChannelConditionModel
    NeverLos,           // NeverLosChannelConditionModel
    Custom,             // ThreeGpp::custom_condition, the counterpart of a user's own ChannelConditionModel
    NeverLosVehicle,    // NeverLosVehicleChannelConditionModel: always NLOSv (V2V scenarios only)
    // ThreeGpp::buildings decide it. Non-V2V scenarios: BuildingsChannelConditionModel, the LOS,
    // O2I/I2I and building type from the geometry at the query's time, no draw and no update
    // period. V2V scenarios: ThreeGppV2v{Urban,Highway}ChannelConditionModel, NLOS when a building
    // blocks the link, otherwise LOS with TR 37.885's buildings-model probability and NLOSv for
    // the rest, drawn per update epoch like Probabilistic.
    Buildings,
};

struct ThreeGpp {
    ThreeGppScenario scenario = ThreeGppScenario::UMa;
    double frequency_hz = 0.0;  // 0: the transmitter band's centre. ns-3 accepts 0.5 to 100 GHz.
    bool shadowing = true;      // "ShadowingEnabled"
    ConditionMode condition = ConditionMode::Probabilistic;
    // ConditionMode::Custom: the condition of the unordered node pair at a time. It must be a pure
    // function of its arguments, or the determinism argument of this file does not hold.
    std::function<LosCondition(std::uint64_t node_a, std::uint64_t node_b, SimTime t)> custom_condition;
    // ThreeGppChannelConditionModel "UpdatePeriod"; 0 = never updated.
    SimTime condition_update_period{};
    // The grid the shadowing is re-drawn and correlated on. Must be > 0. ns-3 re-correlates at
    // every query, which cannot be a pure function of time; see the header comment.
    SimTime shadowing_update_period = SimTime::from_ps(100'000'000'000);  // 100 ms
    double avg_building_height_m = 5.0;  // RMa "AvgBuildingHeight"
    double avg_street_width_m = 20.0;    // RMa "AvgStreetWidth"
    // Outdoor-to-indoor (TR 38.901 section 7.4.3), ConditionMode::Probabilistic only: ns-3's other
    // condition models return O2O links. ThreeGppChannelConditionModel "O2iThreshold" is the share
    // of links that are O2I (ns-3's default 0: none is, and then nothing below runs or draws);
    // "O2iLowLossThreshold" the share of O2I links of the low-loss building type (default 1);
    // "LinkO2iConditionToAntennaHeight" makes a link O2O exactly when its lower end is at 1.5 m and
    // O2I otherwise (default false). ThreeGppPropagationLossModel "BuildingPenetrationLossesEnabled"
    // (default true) is whether an O2I link pays the penetration loss; its shadowing and LOS
    // probability are O2I's either way.
    double o2i_threshold = 0.0;
    double o2i_low_loss_threshold = 1.0;
    bool o2i_from_antenna_height = false;
    bool building_penetration_losses = true;
    // V2V scenarios: ProbabilisticV2v*ChannelConditionModel "Density" (default Low), and
    // ThreeGppV2vUrbanPropagationLossModel "PercType3Vehicles", the percentage of trucks among the
    // vehicles that block a NLOSv link (0 to 100, default 0).
    ns3::VehicleDensity vehicle_density = ns3::VehicleDensity::Low;
    double perc_type3_vehicles = 0.0;
    // ConditionMode::Buildings: ns-3's BuildingList. A node is inside the first building whose
    // bounds contain it. Refused with the probabilistic O2I settings above, which ns-3's
    // buildings-aware models do not have.
    std::vector<ns3::Building> buildings;
};

// The rest of ns-3's catalogue (ns3_propagation_catalogue.hpp). A model with an ns-3 "Frequency"
// attribute takes the transmitter band's centre when `frequency_from_channel` is set (the default,
// as for Friis) and its own `frequency_hz` (ns-3's default) otherwise.
struct ThreeLogDistance {  // ThreeLogDistancePropagationLossModel
    ns3::ThreeLogDistanceParams params{};
};
struct FixedRss {  // FixedRssLossModel: every receiver gets `rss_dbm`
    double rss_dbm = ns3::kFixedRssDefaultDbm;
};
struct Range {  // RangePropagationLossModel: no loss within the range, -1000 dBm beyond it
    double max_range_m = ns3::kRangeDefaultM;
};
// RandomPropagationLossModel: a loss in dB drawn at every transmission from "Variable" (ns-3's
// default ConstantRandomVariable 1.0). Uniform is ns-3's UniformRandomVariable; Normal its
// NormalRandomVariable (mean, VARIANCE, as ns-3's attribute is), drawn without its bound.
struct RandomLoss {
    enum class Kind : std::uint8_t { Constant = 0, Uniform, Normal } kind = Kind::Constant;
    double a = 1.0;  // Constant: the value; Uniform: Min; Normal: Mean
    double b = 0.0;  // Uniform: Max; Normal: Variance
};
// MatrixPropagationLossModel: the loss of an ORDERED node pair (ChannelRef::node), or
// `default_loss_db` ("DefaultLoss", DBL_MAX) for a pair it does not hold. SetLoss's symmetric
// flag is the caller's: store both orders.
struct Matrix {
    std::map<std::pair<std::uint64_t, std::uint64_t>, double> loss_db;
    double default_loss_db = std::numeric_limits<double>::max();
};
struct ItuR1411Los {  // ItuR1411LosPropagationLossModel; heights are the two altitudes
    double frequency_hz = ns3::kItuR1411DefaultFrequencyHz;
    bool frequency_from_channel = true;
};
struct ItuR1411NlosOverRooftop {  // ItuR1411NlosOverRooftopPropagationLossModel
    ns3::ItuR1411NlosParams params{};
    double frequency_hz = ns3::kItuR1411DefaultFrequencyHz;
    bool frequency_from_channel = true;
};
struct ItuR1238 {  // ItuR1238PropagationLossModel: every node inside `building`
    ns3::Building building{};
    double frequency_hz = ns3::kItuR1411DefaultFrequencyHz;
    bool frequency_from_channel = true;
};
struct Kun2600 {};  // Kun2600MhzPropagationLossModel
struct OkumuraHata {  // OkumuraHataPropagationLossModel
    ns3::EnvironmentType environment = ns3::EnvironmentType::Urban;
    ns3::CitySize city_size = ns3::CitySize::Large;
    double frequency_hz = ns3::kItuR1411DefaultFrequencyHz;
    bool frequency_from_channel = true;
};
struct Cost231 {  // Cost231PropagationLossModel; its antenna heights are parameters, not positions
    ns3::Cost231Params params{};
    bool frequency_from_channel = true;
};

using PathLoss = std::variant<ReferenceFriis, Friis, TwoRayGround, LogDistance, ThreeGpp, ThreeLogDistance, FixedRss,
                              Range, RandomLoss, Matrix, ItuR1411Los, ItuR1411NlosOverRooftop, ItuR1238, Kun2600,
                              OkumuraHata, Cost231>;

struct Fading {
    ns3::NakagamiParams nakagami{};
    // 0: a fresh draw per transmission, as ns-3 does. > 0: one draw per (link, coherence interval).
    SimTime coherence_time{};
};

// ns-3's JakesPropagationLossModel: a sum-of-sinusoids Rayleigh process per link, evaluated at the
// transmission's start. JakesProcess "NumberOfOscillators" (ns-3 accepts 4 to 1000, default 20)
// and "DopplerFrequencyHz" (above 0 to 1e4, default 80).
struct Jakes {
    unsigned oscillators = 20;
    double doppler_hz = 80.0;
};

struct Config {
    PathLoss loss = ReferenceFriis{};
    std::optional<Fading> fading;
    // Applied after `fading` when both are set, as a chain loss -> Nakagami -> Jakes would be.
    std::optional<Jakes> jakes;
    // True when this is exactly the reference's power stage: the standard pipeline then installs
    // netmodel's `radio_power` and nothing of this file runs.
    bool is_reference() const { return std::holds_alternative<ReferenceFriis>(loss) && !fading && !jakes; }
};

// Refuses a configuration the imported models do not define: a 3GPP frequency outside 0.5 to
// 100 GHz (RMa: 30 GHz), a non-positive shadowing grid, a system loss below 1, a non-positive
// Nakagami m, a non-positive reference distance, an O2I threshold outside [0, 1], a Jakes
// oscillator count outside [4, 1000] or a Doppler frequency outside (0, 1e4], an NLOSv condition
// mode on a scenario whose loss has no NLOSv form (ns-3 aborts there), or a share of trucks
// outside [0, 100].
std::expected<void, std::string> validate(const Config& c);

// ---- keyed draws ----------------------------------------------------------------------------------

enum class Salt : std::uint64_t {
    Condition = 0x7072'6f70'636f'6e64ULL,  // "propcond"
    Shadowing = 0x7072'6f70'7368'6164ULL,  // "propshad"
    UmaHeight = 0x7072'6f70'756d'6168ULL,  // "propumah"
    Fading = 0x7072'6f70'6661'6465ULL,     // "propfade"
    O2iState = 0x7072'6f70'6f32'6973ULL,   // "propo2is"
    O2iDistance = 0x7072'6f70'6f32'6964ULL,  // "propo2id"
    O2iLoss = 0x7072'6f70'6f32'696cULL,    // "propo2il"
    Jakes = 0x7072'6f70'6a61'6b65ULL,      // "propjake"
    V2vBlockage = 0x7072'6f70'7632'7662ULL,  // "propv2vb"
    RandomLoss = 0x7072'6f70'726e'646cULL,   // "proprndl"
};

// Rng(seed, H(salt, a, b), epoch). H is a splitmix chain over its three inputs.
rng::Rng keyed_stream(std::uint64_t seed, Salt salt, std::uint64_t a, std::uint64_t b, std::uint64_t epoch);
// floor(t / period) for period > 0, and 0 for period == 0. t < 0 counts as 0.
std::uint64_t epoch_of(SimTime t, SimTime period);
// A ChannelRef packed into one integer, for the ordered fading key.
std::uint64_t channel_key(const netmodel::ChannelRef& c);

// ---- per-run state --------------------------------------------------------------------------------

// The shadowing recursion S_k depends on S_{k-1}. The memo holds the last grid point computed per
// link so a run that moves forward in time pays O(1) per query; it never changes a value, because
// a value is recomputed from the same inputs in the same order whatever the memo holds (a query
// earlier than the memo's point restarts the recursion from k = 0). It is per run: WirelessShared
// clears it in reset(), so nothing carries over between runs.
struct ShadowState {
    std::uint64_t k = 0;
    double value_db = 0.0;
    LosCondition cond = LosCondition::Los;
    bool o2i = false;
    Position delta{};
};

// The same kind of memo for the epoch the O2I loss's deviation is keyed by: the last condition
// epoch walked, and the LOS state and building type of the last O2I epoch seen (`seen` false
// before the first), with the epoch they started at.
struct O2iLossState {
    std::uint64_t k = 0;
    bool seen = false;
    LosCondition cond = LosCondition::Los;
    bool low_loss = true;
    std::uint64_t start = 0;
};

struct RunContext {
    std::uint64_t seed = 1;
    // Position of a node (ChannelRef::node) at a time. Empty: every node is taken to stand where
    // the caller's TransmissionData says, i.e. static.
    std::function<Position(std::uint64_t node, SimTime t)> position;
    std::map<std::pair<std::uint64_t, std::uint64_t>, ShadowState> shadow_memo;
    std::map<std::pair<std::uint64_t, std::uint64_t>, O2iLossState> o2i_memo;
};

// ---- the 3GPP model -------------------------------------------------------------------------------

// ns-3's ChannelCondition, as far as these models read it: the LOS state, whether the link is O2I,
// its building type (low or high loss) and the indoor part of its 2D distance, which ns-3 sets
// only for O2I links of RMa, UMa and UMi-Street Canyon under its probabilistic condition models.
struct LinkCondition {
    LosCondition los = LosCondition::Los;
    bool o2i = false;
    bool low_loss = true;
    std::optional<double> d_in;
    // Indoor to indoor (O2iConditionValue::I2I), which only ConditionMode::Buildings produces: an
    // I2I NLOS link pays the penetration loss, with `low_loss`, but keeps the O2O shadowing. Last,
    // so that the positional initialisers written before it keep their meaning.
    bool i2i = false;
};

class ThreeGppModel {
public:
    explicit ThreeGppModel(ThreeGpp cfg) : cfg_(cfg) {}
    const ThreeGpp& config() const { return cfg_; }

    // TR 38.901 LOS probability of the scenario between two positions, with the indoor part
    // `d_in` taken off the 2D distance (ComputePlosO2i; the indoor-office models ignore it).
    double plos(const Position& a, const Position& b, double d_in = 0.0) const;
    // The channel condition of link (na, nb) at time t: one uniform per (pair, epoch), compared
    // with the LOS probability at the epoch's start, after the O2I state when O2I is on. Reciprocal.
    // `frequency_hz` decides the indoor distance's distribution below 6 GHz; it matters only for an
    // O2I link.
    LinkCondition link_condition(RunContext& ctx, std::uint64_t na, std::uint64_t nb, SimTime t,
                                 const Position& pa, const Position& pb, double frequency_hz) const;
    // link_condition(...).los at the configured frequency (0: the above-6-GHz form).
    LosCondition condition(RunContext& ctx, std::uint64_t na, std::uint64_t nb, SimTime t,
                           const Position& pa, const Position& pb) const;
    // The building penetration loss of an O2I link in dB (0 for an O2O one), whether or not
    // building_penetration_losses is set: the sub-6 GHz form of Table 7.4.3-3 for UMa, UMi and the
    // indoor office below 6 GHz, otherwise the low- or high-loss form of Table 7.4.3-2 (RMa: always
    // low), with its deviation drawn as described in the header.
    double o2i_loss_db(RunContext& ctx, std::uint64_t na, std::uint64_t nb, SimTime t, const Position& pa,
                       const Position& pb, double frequency_hz, const LinkCondition& now) const;
    // Path loss in dB for a condition, without shadowing (GetLossLos / GetLossNlos).
    double path_loss_db(RunContext& ctx, std::uint64_t na, std::uint64_t nb, const Position& pa,
                        const Position& pb, LosCondition c, double frequency_hz) const;
    double shadowing_std(LosCondition c, double frequency_hz, const Position& pa, const Position& pb) const;
    double shadowing_correlation_distance(LosCondition c) const;
    // The same for an O2I link (GetO2iShadowingStd / GetO2iShadowingCorrelationDistance).
    double o2i_shadowing_std(LosCondition c, double frequency_hz, const Position& pa, const Position& pb) const;
    double o2i_shadowing_correlation_distance() const;
    // The shadowing of link (na, nb) at grid point floor(t / shadowing_update_period).
    double shadowing_db(RunContext& ctx, std::uint64_t na, std::uint64_t nb, SimTime t,
                        const Position& pa, const Position& pb, double frequency_hz) const;
    // ThreeGppPropagationLossModel::DoCalcRxPower without the vehicular term:
    // tx - loss - shadowing - O2I penetration.
    double rx_dbm(RunContext& ctx, double tx_dbm, std::uint64_t na, std::uint64_t nb, SimTime t,
                  const Position& pa, const Position& pb, double frequency_hz) const;

private:
    struct State {
        LosCondition cond;
        bool o2i;
        double std_db;
        Position delta;
    };
    State grid_state(RunContext& ctx, std::uint64_t na, std::uint64_t nb, SimTime tk,
                     const Position& pa, const Position& pb, double frequency_hz) const;
    ThreeGpp cfg_;
};

// ---- the power stage --------------------------------------------------------------------------------

// rcvd_power_w = overlap * P_tx * G_t * G_r * (path gain of `c.loss`) [* Nakagami draw]
// [* Jakes gain]. With a
// reference Config it is netmodel::stages::radio_power() exactly. `run` supplies the run's seed,
// node positions and shadowing memo; when it is empty or answers null, the stage uses a private
// context with seed 1 and the TransmissionData positions.
netmodel::Stage power_stage(const Config& c, std::function<RunContext*()> run = {});

}  // namespace netlab::wireless::propagation
