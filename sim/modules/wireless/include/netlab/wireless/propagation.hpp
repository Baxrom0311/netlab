#pragma once
// Path loss, shadowing and fading in the `power` stage: the seam, and the keyed random draws that
// make the imported ns-3 models deterministic. Our own code; the model arithmetic it calls is
// ns-3's (ns3_propagation.hpp, with its provenance). sim/docs/wireless.md section 12.
//
// The seam is the reference's: `dra_power.ps.c:99-115` and `wlan_power.ps.c:63-87` multiply the
// in-band transmit power and the two antenna gains by ONE `path_loss` factor, which is Friis unless
// the Terrain Modeling Module has already written a raw path loss into OPC_TDA_RA_RCVD_POWER.
// `Config::loss` chooses that factor; `Config::fading` multiplies the result by a Nakagami draw.
// A default Config is the reference's Friis with no fading, and the standard pipeline then installs
// netmodel's `radio_power` itself, unchanged.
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
//    draw per transmission, which is what ns-3 does).
#include <cstdint>
#include <expected>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <variant>

#include "netlab/core/time.hpp"
#include "netlab/netmodel/geometry.hpp"
#include "netlab/netmodel/pipeline.hpp"
#include "netlab/rng/generator.hpp"
#include "netlab/wireless/ns3_propagation.hpp"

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
};
enum class ConditionMode : std::uint8_t {
    Probabilistic = 0,  // the scenario's TR 38.901 LOS probability (ns-3's default condition model)
    AlwaysLos,          // AlwaysLosChannelConditionModel
    NeverLos,           // NeverLosChannelConditionModel
    Custom,             // ThreeGpp::custom_condition, the counterpart of a user's own ChannelConditionModel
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
};

using PathLoss = std::variant<ReferenceFriis, Friis, TwoRayGround, LogDistance, ThreeGpp>;

struct Fading {
    ns3::NakagamiParams nakagami{};
    // 0: a fresh draw per transmission, as ns-3 does. > 0: one draw per (link, coherence interval).
    SimTime coherence_time{};
};

struct Config {
    PathLoss loss = ReferenceFriis{};
    std::optional<Fading> fading;
    // True when this is exactly the reference's power stage: the standard pipeline then installs
    // netmodel's `radio_power` and nothing of this file runs.
    bool is_reference() const { return std::holds_alternative<ReferenceFriis>(loss) && !fading; }
};

// Refuses a configuration the imported models do not define: a 3GPP frequency outside 0.5 to
// 100 GHz (RMa: 30 GHz), a non-positive shadowing grid, a system loss below 1, a non-positive
// Nakagami m, a non-positive reference distance.
std::expected<void, std::string> validate(const Config& c);

// ---- keyed draws ----------------------------------------------------------------------------------

enum class Salt : std::uint64_t {
    Condition = 0x7072'6f70'636f'6e64ULL,  // "propcond"
    Shadowing = 0x7072'6f70'7368'6164ULL,  // "propshad"
    UmaHeight = 0x7072'6f70'756d'6168ULL,  // "propumah"
    Fading = 0x7072'6f70'6661'6465ULL,     // "propfade"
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
    Position delta{};
};

struct RunContext {
    std::uint64_t seed = 1;
    // Position of a node (ChannelRef::node) at a time. Empty: every node is taken to stand where
    // the caller's TransmissionData says, i.e. static.
    std::function<Position(std::uint64_t node, SimTime t)> position;
    std::map<std::pair<std::uint64_t, std::uint64_t>, ShadowState> shadow_memo;
};

// ---- the 3GPP model -------------------------------------------------------------------------------

class ThreeGppModel {
public:
    explicit ThreeGppModel(ThreeGpp cfg) : cfg_(cfg) {}
    const ThreeGpp& config() const { return cfg_; }

    // TR 38.901 LOS probability of the scenario between two positions.
    double plos(const Position& a, const Position& b) const;
    // The channel condition of link (na, nb) at time t: one uniform per (pair, epoch), compared
    // with the LOS probability at the epoch's start. Reciprocal.
    LosCondition condition(RunContext& ctx, std::uint64_t na, std::uint64_t nb, SimTime t,
                           const Position& pa, const Position& pb) const;
    // Path loss in dB for a condition, without shadowing (GetLossLos / GetLossNlos).
    double path_loss_db(RunContext& ctx, std::uint64_t na, std::uint64_t nb, const Position& pa,
                        const Position& pb, LosCondition c, double frequency_hz) const;
    double shadowing_std(LosCondition c, double frequency_hz, const Position& pa, const Position& pb) const;
    double shadowing_correlation_distance(LosCondition c) const;
    // The shadowing of link (na, nb) at grid point floor(t / shadowing_update_period).
    double shadowing_db(RunContext& ctx, std::uint64_t na, std::uint64_t nb, SimTime t,
                        const Position& pa, const Position& pb, double frequency_hz) const;
    // ThreeGppPropagationLossModel::DoCalcRxPower without O2I: tx - loss - shadowing.
    double rx_dbm(RunContext& ctx, double tx_dbm, std::uint64_t na, std::uint64_t nb, SimTime t,
                  const Position& pa, const Position& pb, double frequency_hz) const;

private:
    struct State {
        LosCondition cond;
        double std_db;
        Position delta;
    };
    State grid_state(RunContext& ctx, std::uint64_t na, std::uint64_t nb, SimTime tk,
                     const Position& pa, const Position& pb, double frequency_hz) const;
    ThreeGpp cfg_;
};

// ---- the power stage --------------------------------------------------------------------------------

// rcvd_power_w = overlap * P_tx * G_t * G_r * (path gain of `c.loss`) [* Nakagami draw]. With a
// reference Config it is netmodel::stages::radio_power() exactly. `run` supplies the run's seed,
// node positions and shadowing memo; when it is empty or answers null, the stage uses a private
// context with seed 1 and the TransmissionData positions.
netmodel::Stage power_stage(const Config& c, std::function<RunContext*()> run = {});

}  // namespace netlab::wireless::propagation
