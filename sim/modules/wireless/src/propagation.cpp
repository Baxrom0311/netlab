// The path-loss / shadowing / fading seam of the power stage. Our own code: the model arithmetic
// is ns-3's and lives in ns3_propagation.cpp with its provenance. sim/docs/wireless.md section 12.
#include "netlab/wireless/propagation.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <numbers>
#include <vector>

#include "netlab/rng/distributions.hpp"

namespace netlab::wireless::propagation {
namespace {

double w_to_dbm(double w) { return 10.0 * std::log10(w) + 30.0; }
double dbm_to_w(double dbm) { return std::pow(10.0, (dbm - 30.0) / 10.0); }

std::pair<std::uint64_t, std::uint64_t> unordered(std::uint64_t a, std::uint64_t b) {
    return a <= b ? std::pair{a, b} : std::pair{b, a};
}

// GetO2iDistance2dInMax of the condition models (channel-condition-model.cc:959-963 RMa 10 m,
// :1022-1026 UMa 25 m, :1112-1116 UMi 25 m; the base class's 0 at :826-830 for the indoor office,
// which therefore never sets an indoor distance).
double o2i_distance_2d_in_max(ThreeGppScenario s) {
    switch (s) {
        case ThreeGppScenario::RMa: return 10;
        case ThreeGppScenario::UMa:
        case ThreeGppScenario::UMiStreetCanyon: return 25;
        case ThreeGppScenario::InHOfficeOpen:
        case ThreeGppScenario::InHOfficeMixed:
        // The V2V condition models keep the base class's 0, and the V2V loss models'
        // GetO2iDistance2dIn is 0 (three-gpp-v2v-propagation-loss-model.cc:69-74).
        case ThreeGppScenario::V2vUrban:
        case ThreeGppScenario::V2vHighway: return 0;
    }
    return 0;
}

bool is_v2v(ThreeGppScenario s) { return s == ThreeGppScenario::V2vUrban || s == ThreeGppScenario::V2vHighway; }

// ThreeGppPropagationLossModel::UseO2iSub6GhzPenetrationLoss (three-gpp-propagation-loss-model.cc
// :470-473): below 6 GHz, unless the model overrides HasO2iSub6GhzPenetrationLoss to false, which
// only RMa does (:1180-1184).
bool use_o2i_sub6ghz(ThreeGppScenario s, double f) { return f < 6e9 && s != ThreeGppScenario::RMa; }

// The indoor part of an O2I link's 2D distance, from the link's own stream: one uniform on
// [0, max] below 6 GHz, else the smaller of two. It is the condition model's
// ComputeO2iDistance2dIn (channel-condition-model.cc:832-846) and also the loss model's fallback
// for a condition that carries none, GetO2iDistance2dIn / GetO2iDistance2dInSub6Ghz of RMa
// (three-gpp-propagation-loss-model.cc:1165-1171), UMa (:1549-1563) and UMi (:1742-1756), which
// draw the same distributions. Empty when the scenario has none (the indoor office).
std::optional<double> o2i_distance_2d_in(std::uint64_t seed, ThreeGppScenario s, std::uint64_t lo, std::uint64_t hi,
                                         double f) {
    const double max = o2i_distance_2d_in_max(s);
    if (!(max > 0)) return std::nullopt;
    rng::Rng rd = keyed_stream(seed, Salt::O2iDistance, lo, hi, 0);
    const double distance = 0 + rd.uniform01() * (max - 0);
    return use_o2i_sub6ghz(s, f) ? distance : std::min(distance, 0 + rd.uniform01() * (max - 0));
}

}  // namespace

// ---- validation ------------------------------------------------------------------------------------

std::expected<void, std::string> validate(const Config& c) {
    struct V {
        std::expected<void, std::string> operator()(const ReferenceFriis&) const { return {}; }
        std::expected<void, std::string> operator()(const Friis& f) const {
            if (!(f.params.system_loss >= 1.0))
                return std::unexpected("Friis: system loss must be >= 1 (a smaller one is a gain)");
            if (!f.frequency_from_channel && !(f.params.frequency_hz > 0.0))
                return std::unexpected("Friis: the frequency must be positive");
            return {};
        }
        std::expected<void, std::string> operator()(const TwoRayGround& f) const {
            if (!(f.params.system_loss >= 1.0))
                return std::unexpected("two-ray ground: system loss must be >= 1 (a smaller one is a gain)");
            if (!f.frequency_from_channel && !(f.params.frequency_hz > 0.0))
                return std::unexpected("two-ray ground: the frequency must be positive");
            return {};
        }
        std::expected<void, std::string> operator()(const LogDistance& l) const {
            if (!(l.params.reference_distance_m > 0.0))
                return std::unexpected("log-distance: the reference distance must be positive");
            return {};
        }
        std::expected<void, std::string> operator()(const ThreeGpp& t) const {
            if (t.frequency_hz != 0.0 && !(t.frequency_hz >= 500.0e6 && t.frequency_hz <= 100.0e9))
                return std::unexpected("3GPP: the frequency must be between 0.5 and 100 GHz");
            if (t.scenario == ThreeGppScenario::RMa && t.frequency_hz > 30.0e9)
                return std::unexpected("3GPP RMa: valid for frequencies between 0.5 and 30 GHz");
            if (!(t.shadowing_update_period > SimTime{}))
                return std::unexpected("3GPP: the shadowing update period must be positive");
            if (t.condition == ConditionMode::Custom && !t.custom_condition)
                return std::unexpected("3GPP: a custom condition mode needs a custom_condition function");
            if (t.condition_update_period < SimTime{})
                return std::unexpected("3GPP: the condition update period must not be negative");
            if (!(t.o2i_threshold >= 0.0 && t.o2i_threshold <= 1.0))
                return std::unexpected("3GPP: the O2I threshold must be between 0 and 1");
            if (!(t.o2i_low_loss_threshold >= 0.0 && t.o2i_low_loss_threshold <= 1.0))
                return std::unexpected("3GPP: the O2I low-loss threshold must be between 0 and 1");
            // ThreeGppPropagationLossModel::GetLossNlosv is NS_FATAL_ERROR except in the V2V models
            // (three-gpp-propagation-loss-model.cc:853-857).
            if (t.condition == ConditionMode::NeverLosVehicle && !is_v2v(t.scenario))
                return std::unexpected("3GPP: NLOSv (never-LOS-vehicle) needs a V2V scenario");
            // "PercType3Vehicles"'s checker (three-gpp-v2v-propagation-loss-model.cc:30-35).
            if (!(t.perc_type3_vehicles >= 0.0 && t.perc_type3_vehicles <= 100.0))
                return std::unexpected("3GPP V2V: the percentage of type-3 vehicles must be between 0 and 100");
            if (t.condition == ConditionMode::Buildings) {
                if (t.o2i_threshold > 0.0 || t.o2i_from_antenna_height)
                    return std::unexpected("3GPP: the buildings condition decides O2I itself; leave the O2I threshold "
                                           "at 0 and o2i_from_antenna_height off");
                for (const ns3::Building& b : t.buildings)
                    if (!(b.bounds.x_min <= b.bounds.x_max && b.bounds.y_min <= b.bounds.y_max &&
                          b.bounds.z_min <= b.bounds.z_max))
                        return std::unexpected("3GPP: a building's bounds must have min <= max on every axis");
            }
            return {};
        }
        std::expected<void, std::string> operator()(const ThreeLogDistance& t) const {
            const auto& p = t.params;
            if (!(p.distance0_m > 0.0 && p.distance0_m <= p.distance1_m && p.distance1_m <= p.distance2_m))
                return std::unexpected("three-log-distance: the distances must be positive and increasing");
            return {};
        }
        std::expected<void, std::string> operator()(const FixedRss&) const { return {}; }
        std::expected<void, std::string> operator()(const Range&) const { return {}; }
        std::expected<void, std::string> operator()(const RandomLoss& r) const {
            if (r.kind == RandomLoss::Kind::Uniform && !(r.a <= r.b))
                return std::unexpected("random loss: a uniform variable needs min <= max");
            if (r.kind == RandomLoss::Kind::Normal && !(r.b >= 0.0))
                return std::unexpected("random loss: a normal variable needs a non-negative variance");
            return {};
        }
        std::expected<void, std::string> operator()(const Matrix&) const { return {}; }
        std::expected<void, std::string> operator()(const ItuR1411Los& m) const {
            // SetFrequency's NS_ASSERT(freq > 0.0) (itu-r-1411-los-propagation-loss-model.cc:84).
            if (!m.frequency_from_channel && !(m.frequency_hz > 0.0))
                return std::unexpected("ITU-R P.1411 LOS: the frequency must be positive");
            return {};
        }
        std::expected<void, std::string> operator()(const ItuR1411NlosOverRooftop& m) const {
            // The attribute checkers (itu-r-1411-nlos-over-rooftop-propagation-loss-model.cc:51-89).
            const auto& p = m.params;
            if (!m.frequency_from_channel && !(m.frequency_hz > 0.0))
                return std::unexpected("ITU-R P.1411 NLOS: the frequency must be positive");
            if (!(p.rooftop_height_m >= 0.0 && p.rooftop_height_m <= 90.0))
                return std::unexpected("ITU-R P.1411 NLOS: the rooftop level must be between 0 and 90 m");
            if (!(p.streets_orientation_deg >= 0.0 && p.streets_orientation_deg <= 90.0))
                return std::unexpected("ITU-R P.1411 NLOS: the streets orientation must be between 0 and 90 degrees");
            if (!(p.streets_width_m >= 0.0 && p.streets_width_m <= 1000.0))
                return std::unexpected("ITU-R P.1411 NLOS: the streets width must be between 0 and 1000 m");
            return {};
        }
        std::expected<void, std::string> operator()(const ItuR1238& m) const {
            if (!m.frequency_from_channel && !(m.frequency_hz > 0.0))
                return std::unexpected("ITU-R P.1238: the frequency must be positive");
            if (m.building.floors < 1 || !(m.building.bounds.z_max > m.building.bounds.z_min))
                return std::unexpected("ITU-R P.1238: the building needs a floor and a positive height");
            return {};
        }
        std::expected<void, std::string> operator()(const Kun2600&) const { return {}; }
        std::expected<void, std::string> operator()(const OkumuraHata& m) const {
            if (!m.frequency_from_channel && !(m.frequency_hz > 0.0))
                return std::unexpected("Okumura-Hata: the frequency must be positive");
            return {};
        }
        std::expected<void, std::string> operator()(const Cost231& m) const {
            if (!m.frequency_from_channel && !(m.params.frequency_hz > 0.0))
                return std::unexpected("COST 231: the frequency must be positive");
            return {};
        }
    };
    if (auto r = std::visit(V{}, c.loss); !r) return r;
    if (c.fading) {
        const auto& n = c.fading->nakagami;
        if (!(n.m0 > 0.0 && n.m1 > 0.0 && n.m2 > 0.0))
            return std::unexpected("Nakagami: every m must be positive");
        if (c.fading->coherence_time < SimTime{})
            return std::unexpected("Nakagami: the coherence time must not be negative");
    }
    if (c.jakes) {
        // JakesProcess's attribute checkers (jakes-process.cc:49-58), and its NS_ASSERT that the
        // Doppler frequency is not 0 (:71).
        if (c.jakes->oscillators < 4 || c.jakes->oscillators > 1000)
            return std::unexpected("Jakes: the number of oscillators must be between 4 and 1000");
        if (!(c.jakes->doppler_hz > 0.0 && c.jakes->doppler_hz <= 1e4))
            return std::unexpected("Jakes: the Doppler frequency must be above 0 and at most 1e4 Hz");
    }
    return {};
}

// ---- keyed draws -----------------------------------------------------------------------------------

rng::Rng keyed_stream(std::uint64_t seed, Salt salt, std::uint64_t a, std::uint64_t b, std::uint64_t epoch) {
    std::uint64_t h = rng::mix64(static_cast<std::uint64_t>(salt));
    h = rng::mix64(h ^ rng::mix64(a + 0x9E3779B97F4A7C15ULL));
    h = rng::mix64(h ^ rng::mix64(b + 0x3C6EF372FE94F82AULL));
    return rng::Rng(seed, h, epoch);
}

std::uint64_t epoch_of(SimTime t, SimTime period) {
    if (period <= SimTime{} || t <= SimTime{}) return 0;
    return static_cast<std::uint64_t>(t.ps() / period.ps());
}

std::uint64_t channel_key(const netmodel::ChannelRef& c) {
    std::uint64_t h = rng::mix64(static_cast<std::uint64_t>(c.node) + 0x9E3779B97F4A7C15ULL);
    h = rng::mix64(h ^ (static_cast<std::uint64_t>(c.module) + 0x3C6EF372FE94F82AULL));
    return rng::mix64(h ^ (static_cast<std::uint64_t>(c.channel) + 0xDAA66D2C7DDF743FULL));
}

// ---- the 3GPP model ----------------------------------------------------------------------------

double ThreeGppModel::plos(const Position& a, const Position& b, double d_in) const {
    switch (cfg_.scenario) {
        case ThreeGppScenario::RMa: return ns3::rma_plos(a, b, d_in);
        case ThreeGppScenario::UMa: return ns3::uma_plos(a, b, d_in);
        case ThreeGppScenario::UMiStreetCanyon: return ns3::umi_plos(a, b, d_in);
        case ThreeGppScenario::InHOfficeOpen: return ns3::inh_open_office_plos(a, b);
        case ThreeGppScenario::InHOfficeMixed: return ns3::inh_mixed_office_plos(a, b);
        case ThreeGppScenario::V2vUrban: return ns3::v2v_urban_plos(a, b, cfg_.vehicle_density);
        case ThreeGppScenario::V2vHighway: return ns3::v2v_highway_plos(a, b, cfg_.vehicle_density);
    }
    return 1.0;
}

namespace {
// ThreeGppPropagationLossModel::DoCalcRxPower's test for the building penetration loss
// (three-gpp-propagation-loss-model.cc:535-538): O2I, or I2I and NLOS.
bool pays_penetration(const LinkCondition& c) { return c.o2i || (c.i2i && c.los == LosCondition::Nlos); }
}  // namespace

LinkCondition ThreeGppModel::link_condition(RunContext& ctx, std::uint64_t na, std::uint64_t nb, SimTime t,
                                            const Position& pa, const Position& pb, double f) const {
    LinkCondition lc;
    if (cfg_.condition == ConditionMode::AlwaysLos) return lc;
    if (cfg_.condition == ConditionMode::NeverLos) {
        lc.los = LosCondition::Nlos;
        return lc;
    }
    if (cfg_.condition == ConditionMode::NeverLosVehicle) {
        lc.los = LosCondition::Nlosv;
        return lc;
    }
    if (cfg_.condition == ConditionMode::Custom) {
        const auto [lo, hi] = unordered(na, nb);
        lc.los = cfg_.custom_condition ? cfg_.custom_condition(lo, hi, t) : LosCondition::Los;
        return lc;
    }
    if (cfg_.condition == ConditionMode::Buildings && !is_v2v(cfg_.scenario)) {
        // BuildingsChannelConditionModel is not a ThreeGppChannelConditionModel: it keeps nothing and
        // has no update period, so the condition is the geometry's at the query's time.
        const Position a = ctx.position ? ctx.position(na, t) : pa;
        const Position b = ctx.position ? ctx.position(nb, t) : pb;
        const ns3::BuildingsCondition bc = ns3::buildings_condition(cfg_.buildings, a, b);
        lc.los = bc.los;
        lc.o2i = bc.o2i == ns3::O2iCondition::O2I;
        lc.i2i = bc.o2i == ns3::O2iCondition::I2I;
        lc.low_loss = bc.low_loss.value_or(true);
        return lc;
    }
    const std::uint64_t e = epoch_of(t, cfg_.condition_update_period);
    // The condition of an epoch is decided at the epoch's start, whoever asks and whenever: ns-3
    // decides it at the first query after the previous one expired, which is query-order dependent.
    const SimTime start = SimTime::from_ps(static_cast<std::int64_t>(e) * cfg_.condition_update_period.ps());
    const Position a = ctx.position ? ctx.position(na, start) : pa;
    const Position b = ctx.position ? ctx.position(nb, start) : pb;
    const auto [lo, hi] = unordered(na, nb);
    // ADAPTED FROM ns-3 ThreeGppChannelConditionModel::ComputeO2i and ComputeChannelCondition
    // (channel-condition-model.cc:664-756), the branch without spatial consistency. The O2I draws
    // come from their own streams, so with O2I off (the default) nothing is drawn and the LOS draw
    // below is the one it was before O2I was imported.
    if (cfg_.o2i_from_antenna_height || cfg_.o2i_threshold > 0.0) {
        rng::Rng r = keyed_stream(ctx.seed, Salt::O2iState, lo, hi, e);
        const double o2i_prob = r.uniform01();
        const double low_high_prob = r.uniform01();
        // :683-705: by the lower end's height when linked to it, otherwise O2I when below the threshold.
        lc.o2i = cfg_.o2i_from_antenna_height ? std::min(a.altitude, b.altitude) != 1.5 : o2i_prob < cfg_.o2i_threshold;
        if (lc.o2i) {
            // :726-741: the building type.
            lc.low_loss = low_high_prob < cfg_.o2i_low_loss_threshold;
            // :744-751: the indoor distance (SetO2iSub6GhzDistance2dIn picks its form). ns-3 keeps
            // it across the updates of an O2I condition and draws again after an O2O one; here it
            // is one per link.
            lc.d_in = o2i_distance_2d_in(ctx.seed, cfg_.scenario, lo, hi, f);
        }
    }
    rng::Rng r = keyed_stream(ctx.seed, Salt::Condition, lo, hi, e);
    const double p_ref = r.uniform01();
    // ThreeGppChannelConditionModel::ComputeChannelCondition (channel-condition-model.cc:756-795):
    // pLos with the indoor part taken off when there is one; LOS when pRef <= pLos, NLOS when
    // pRef <= pLos + pNlos, and pNlos = 1 - pLos.
    if (is_v2v(cfg_.scenario) && !lc.d_in) {
        // The vehicular models' ComputePnlos (probabilistic-v2v-channel-condition-model.cc:81-119,
        // :195-229) and the third branch, NLOSv, for what is left.
        double p_los = 0.0;
        double p_nlos = 0.0;
        if (cfg_.condition == ConditionMode::Buildings) {
            // ThreeGppV2v{Urban,Highway}ChannelConditionModel::ComputePlos/ComputePnlos
            // (three-gpp-v2v-channel-condition-model.cc:44-83, :114-160): NLOS with certainty when a
            // building blocks the link. ns-3 asserts both ends are outdoor; an indoor end is taken
            // as blocked here. ns-3's highway model with an empty building list is always LOS
            // before the draw, which an empty list here gives too.
            const ns3::BuildingsCondition bc = ns3::buildings_condition(cfg_.buildings, a, b);
            const bool clear = bc.o2i == ns3::O2iCondition::O2O && bc.los == LosCondition::Los;
            const double d2 = std::hypot(a.x - b.x, a.y - b.y);
            p_los = !clear ? 0.0
                    : cfg_.scenario == ThreeGppScenario::V2vUrban ? ns3::v2v_buildings_urban_plos(d2)
                                                                  : ns3::v2v_buildings_highway_plos(d2);
            p_nlos = clear ? 0.0 : 1.0;
        } else {
            p_los = plos(a, b);
            p_nlos = cfg_.scenario == ThreeGppScenario::V2vUrban ? ns3::v2v_urban_pnlos(a, b, cfg_.vehicle_density)
                                                                 : ns3::v2v_highway_pnlos(a, b, cfg_.vehicle_density);
        }
        lc.los = p_ref <= p_los ? LosCondition::Los : p_ref <= p_los + p_nlos ? LosCondition::Nlos : LosCondition::Nlosv;
        return lc;
    }
    lc.los = p_ref <= (lc.d_in ? plos(a, b, *lc.d_in) : plos(a, b)) ? LosCondition::Los : LosCondition::Nlos;
    return lc;
}

LosCondition ThreeGppModel::condition(RunContext& ctx, std::uint64_t na, std::uint64_t nb, SimTime t,
                                      const Position& pa, const Position& pb) const {
    return link_condition(ctx, na, nb, t, pa, pb, cfg_.frequency_hz > 0.0 ? cfg_.frequency_hz : 6e9).los;
}

double ThreeGppModel::o2i_loss_db(RunContext& ctx, std::uint64_t na, std::uint64_t nb, SimTime t, const Position& pa,
                                  const Position& pb, double f, const LinkCondition& now) const {
    if (!pays_penetration(now)) return 0.0;
    // ThreeGppPropagationLossModel::DoCalcRxPower (three-gpp-propagation-loss-model.cc:534-556).
    const auto key = unordered(na, nb);
    // The condition's indoor distance, or the loss model's own draw when it has none (:641-642,
    // :724, :809), which is 0 for the indoor office (:1047-1051, :1974-1977).
    const double d_in = now.d_in ? *now.d_in
                                 : o2i_distance_2d_in(ctx.seed, cfg_.scenario, key.first, key.second, f).value_or(0.0);
    if (use_o2i_sub6ghz(cfg_.scenario, f)) {
        // GetO2iSub6GhzPenetrationLoss. It has no random term, so its m_o2iLossMap entry only
        // repeats it.
        return ns3::o2i_sub6ghz_loss(d_in);
    }
    // IsO2iLowPenetrationLoss: the building type, except RMa, which is always low (:1187-1193).
    const bool low = cfg_.scenario == ThreeGppScenario::RMa ? true : now.low_loss;
    // GetO2iLow/HighPenetrationLoss keep a value per link in m_o2iLossMap and draw a new deviation
    // when the LOS state or the building type differs from the one the stored value was drawn for
    // (:700-712, :783-795); the entry outlives O2O periods. Here the deviation is keyed by the
    // condition epoch at which that happened and by the state it changed to (so that a state
    // changed by the caller within one epoch also draws anew), the epoch found by walking the
    // epochs 0..e; with a position
    // function the walk is memoised as the shadowing's is, and without one it uses the query's
    // positions and no memo (the reason is the shadowing's, in shadowing_db).
    const std::uint64_t e = epoch_of(t, cfg_.condition_update_period);
    const Position& qa = na <= nb ? pa : pb;
    const Position& qb = na <= nb ? pb : pa;
    const auto period = cfg_.condition_update_period.ps();
    const bool use_memo = static_cast<bool>(ctx.position);
    O2iLossState st;
    std::uint64_t j = 0;
    auto it = use_memo ? ctx.o2i_memo.find(key) : ctx.o2i_memo.end();
    if (it != ctx.o2i_memo.end() && it->second.k <= e) {
        st = it->second;
        j = st.k + 1;
    }
    for (; j <= e; ++j) {
        const LinkCondition c = j == e ? now
                                       : link_condition(ctx, key.first, key.second,
                                                        SimTime::from_ps(static_cast<std::int64_t>(j) * period), qa, qb, f);
        if (pays_penetration(c)) {
            const bool l = cfg_.scenario == ThreeGppScenario::RMa ? true : c.low_loss;
            if (!st.seen || c.los != st.cond || l != st.low_loss) st = O2iLossState{j, true, c.los, l, j};
        }
        st.k = j;
    }
    if (use_memo) ctx.o2i_memo[key] = st;
    // The epoch the deviation is keyed by: 4 x start + state for LOS and NLOS, as before NLOSv was
    // imported, and a disjoint range for NLOSv (top bit set), so no existing value moved.
    const std::uint64_t low_bit = st.low_loss ? 0 : 1;
    const std::uint64_t key_epoch = st.cond == LosCondition::Nlosv
                                        ? (std::uint64_t{1} << 63) | (st.start * 2 + low_bit)
                                        : st.start * 4 + (st.cond == LosCondition::Los ? 0 : 2) + low_bit;
    rng::Rng r = keyed_stream(ctx.seed, Salt::O2iLoss, key.first, key.second, key_epoch);
    return ns3::o2i_low_high_loss(low, f, d_in, rng::normal(r, 0.0, 1.0));
}

double ThreeGppModel::path_loss_db(RunContext& ctx, std::uint64_t na, std::uint64_t nb, const Position& pa,
                                   const Position& pb, LosCondition c, double f) const {
    const bool los = c == LosCondition::Los;
    switch (cfg_.scenario) {
        case ThreeGppScenario::RMa: {
            const ns3::BsUt g = ns3::bs_ut(pa, pb);
            return los ? ns3::rma_loss_los(f, g, cfg_.avg_building_height_m)
                       : ns3::rma_loss_nlos(f, g, cfg_.avg_building_height_m, cfg_.avg_street_width_m);
        }
        case ThreeGppScenario::UMa: {
            const ns3::BsUt g = ns3::bs_ut(pa, pb);
            const auto [lo, hi] = unordered(na, nb);
            rng::Rng r = keyed_stream(ctx.seed, Salt::UmaHeight, lo, hi, 0);
            const double ground = r.uniform01();
            const double height = r.uniform01();
            const double dbp = ns3::uma_bp_distance(f, g, ground, height);
            return los ? ns3::uma_loss_los(f, g, dbp) : ns3::uma_loss_nlos(f, g, dbp);
        }
        case ThreeGppScenario::UMiStreetCanyon: {
            const ns3::BsUt g = ns3::bs_ut(pa, pb);
            return los ? ns3::umi_loss_los(f, g) : ns3::umi_loss_nlos(f, g);
        }
        case ThreeGppScenario::InHOfficeOpen:
        case ThreeGppScenario::InHOfficeMixed: {
            const double d3 = ns3::distance_3d(pa, pb);
            return los ? ns3::inh_loss_los(f, d3) : ns3::inh_loss_nlos(f, d3);
        }
        case ThreeGppScenario::V2vUrban:
        case ThreeGppScenario::V2vHighway: {
            // ThreeGppV2v*PropagationLossModel: GetLossLos, GetLossNlos, and GetLossNlosv = the LOS
            // loss plus the blockage loss of the link's two kept draws (:90-162).
            const double d3 = ns3::distance_3d(pa, pb);
            const double los_loss = cfg_.scenario == ThreeGppScenario::V2vUrban ? ns3::v2v_urban_loss_los(f, d3)
                                                                                : ns3::v2v_highway_loss_los(f, d3);
            if (c == LosCondition::Los) return los_loss;
            if (c == LosCondition::Nlos) return ns3::v2v_loss_nlos(f, d3);
            const auto [lo, hi] = unordered(na, nb);
            rng::Rng r = keyed_stream(ctx.seed, Salt::V2vBlockage, lo, hi, 0);
            const double blocker = r.uniform01() * 100.0;
            const double normal = rng::normal(r, 0.0, 1.0);
            return los_loss + ns3::v2v_additional_nlosv_loss(pa.altitude, pb.altitude, d3, cfg_.perc_type3_vehicles,
                                                             blocker, normal);
        }
    }
    return 0.0;
}

double ThreeGppModel::shadowing_std(LosCondition c, double f, const Position& pa, const Position& pb) const {
    switch (cfg_.scenario) {
        case ThreeGppScenario::RMa: return ns3::rma_shadowing_std(c, f, pa, pb);
        case ThreeGppScenario::UMa: return ns3::uma_shadowing_std(c);
        case ThreeGppScenario::UMiStreetCanyon: return ns3::umi_shadowing_std(c);
        case ThreeGppScenario::InHOfficeOpen:
        case ThreeGppScenario::InHOfficeMixed: return ns3::inh_shadowing_std(c);
        case ThreeGppScenario::V2vUrban:
        case ThreeGppScenario::V2vHighway: return ns3::v2v_shadowing_std(c);
    }
    return 0.0;
}

double ThreeGppModel::o2i_shadowing_std(LosCondition c, double f, const Position& pa, const Position& pb) const {
    switch (cfg_.scenario) {
        case ThreeGppScenario::RMa: return ns3::kRmaO2iShadowingStd;
        case ThreeGppScenario::UMa: return ns3::kUmaO2iShadowingStd;
        case ThreeGppScenario::UMiStreetCanyon: return ns3::kUmiO2iShadowingStd;
        case ThreeGppScenario::InHOfficeOpen:
        case ThreeGppScenario::InHOfficeMixed:
        // The V2V models keep the base class's as well.
        case ThreeGppScenario::V2vUrban:
        case ThreeGppScenario::V2vHighway: return shadowing_std(c, f, pa, pb);
    }
    return 0.0;
}

double ThreeGppModel::o2i_shadowing_correlation_distance() const {
    switch (cfg_.scenario) {
        case ThreeGppScenario::RMa: return ns3::kRmaO2iShadowingCorrelationDistance;
        case ThreeGppScenario::UMa: return ns3::kUmaO2iShadowingCorrelationDistance;
        case ThreeGppScenario::UMiStreetCanyon: return ns3::kUmiO2iShadowingCorrelationDistance;
        case ThreeGppScenario::InHOfficeOpen:
        case ThreeGppScenario::InHOfficeMixed:
        case ThreeGppScenario::V2vUrban:
        case ThreeGppScenario::V2vHighway: return shadowing_correlation_distance(LosCondition::Nlos);
    }
    return 1.0;
}

double ThreeGppModel::shadowing_correlation_distance(LosCondition c) const {
    switch (cfg_.scenario) {
        case ThreeGppScenario::RMa: return ns3::rma_shadowing_correlation_distance(c);
        case ThreeGppScenario::UMa: return ns3::uma_shadowing_correlation_distance(c);
        case ThreeGppScenario::UMiStreetCanyon: return ns3::umi_shadowing_correlation_distance(c);
        case ThreeGppScenario::InHOfficeOpen:
        case ThreeGppScenario::InHOfficeMixed: return ns3::inh_shadowing_correlation_distance(c);
        case ThreeGppScenario::V2vUrban:
        case ThreeGppScenario::V2vHighway: return ns3::v2v_shadowing_correlation_distance(c);
    }
    return 1.0;
}

ThreeGppModel::State ThreeGppModel::grid_state(RunContext& ctx, std::uint64_t na, std::uint64_t nb, SimTime tk,
                                               const Position& pa, const Position& pb, double f) const {
    const Position a = ctx.position ? ctx.position(na, tk) : pa;
    const Position b = ctx.position ? ctx.position(nb, tk) : pb;
    // GetShadowing (three-gpp-propagation-loss-model.cc:867-871): an O2I link has its own std.
    const LinkCondition c = link_condition(ctx, na, nb, tk, a, b, f);
    return State{c.los, c.o2i, c.o2i ? o2i_shadowing_std(c.los, f, a, b) : shadowing_std(c.los, f, a, b),
                 ns3::vector_difference(na, a, nb, b)};
}

double ThreeGppModel::shadowing_db(RunContext& ctx, std::uint64_t na, std::uint64_t nb, SimTime t,
                                   const Position& pa, const Position& pb, double f) const {
    const std::uint64_t k = epoch_of(t, cfg_.shadowing_update_period);
    const auto key = unordered(na, nb);
    const Position& qa = na <= nb ? pa : pb;  // the caller's positions, in key order
    const Position& qb = na <= nb ? pb : pa;
    const auto period = cfg_.shadowing_update_period.ps();
    auto grid_time = [&](std::uint64_t j) { return SimTime::from_ps(static_cast<std::int64_t>(j) * period); };

    // ADAPTED FROM ns-3 ThreeGppPropagationLossModel::GetShadowing
    // (three-gpp-propagation-loss-model.cc:861-948), the per-link branch without spatial
    // consistency: a new condition draws an independent value, otherwise the value is correlated
    // with the previous one through R = exp(-|displacement| / correlation distance). ns-3 steps at
    // every query; this steps on the grid j = 0..k, so the value is a function of (seed, pair, k).
    // Without a position function the grid's history can only be the query's own positions, and a
    // memo would carry one query's positions into another's history: the value would depend on
    // which query came first. So then the memo is neither read nor written, and the value is a
    // function of (seed, pair, k, the query's positions) alone.
    const bool use_memo = static_cast<bool>(ctx.position);
    ShadowState s;
    std::uint64_t j = 0;
    auto it = use_memo ? ctx.shadow_memo.find(key) : ctx.shadow_memo.end();
    if (it != ctx.shadow_memo.end() && it->second.k <= k) {
        s = it->second;
        j = s.k + 1;
    } else {
        const State g0 = grid_state(ctx, key.first, key.second, grid_time(0), qa, qb, f);
        rng::Rng r = keyed_stream(ctx.seed, Salt::Shadowing, key.first, key.second, 0);
        s = ShadowState{0, rng::normal(r, 0.0, 1.0) * g0.std_db, g0.cond, g0.o2i, g0.delta};
        j = 1;
    }
    for (; j <= k; ++j) {
        const State g = grid_state(ctx, key.first, key.second, grid_time(j), qa, qb, f);
        // :912: a new LOS/NLOS or O2I state draws an independent value.
        if (g.cond != s.cond || g.o2i != s.o2i) {
            rng::Rng r = keyed_stream(ctx.seed, Salt::Shadowing, key.first, key.second, j);
            s.value_db = rng::normal(r, 0.0, 1.0) * g.std_db;
        } else {
            const double dx = g.delta.x - s.delta.x;
            const double dy = g.delta.y - s.delta.y;
            const double displacement = std::sqrt(dx * dx + dy * dy);
            const double corr = g.o2i ? o2i_shadowing_correlation_distance() : shadowing_correlation_distance(g.cond);
            const double rr = std::exp(-1 * displacement / corr);
            // R == 1 (no displacement) keeps the value as it is and draws nothing.
            if (rr != 1.0) {
                rng::Rng r = keyed_stream(ctx.seed, Salt::Shadowing, key.first, key.second, j);
                s.value_db = rr * s.value_db + std::sqrt(1 - rr * rr) * rng::normal(r, 0.0, 1.0) * g.std_db;
            }
        }
        s.k = j;
        s.cond = g.cond;
        s.o2i = g.o2i;
        s.delta = g.delta;
    }
    if (use_memo) ctx.shadow_memo[key] = s;
    return s.value_db;
}

double ThreeGppModel::rx_dbm(RunContext& ctx, double tx_dbm, std::uint64_t na, std::uint64_t nb, SimTime t,
                             const Position& pa, const Position& pb, double f) const {
    // three-gpp-propagation-loss-model.cc:513-561, without the vehicular term (GetO2iVehicularLoss).
    // The penetration loss is paid by an O2I link and by an I2I NLOS one (:535-538), which only
    // the buildings condition produces.
    const LinkCondition c = link_condition(ctx, na, nb, t, pa, pb, f);
    double rx = tx_dbm - path_loss_db(ctx, na, nb, pa, pb, c.los, f);
    if (cfg_.shadowing) rx -= shadowing_db(ctx, na, nb, t, pa, pb, f);
    if (cfg_.building_penetration_losses && pays_penetration(c)) rx -= o2i_loss_db(ctx, na, nb, t, pa, pb, f, c);
    return rx;
}

// ---- the power stage ---------------------------------------------------------------------------

netmodel::Stage power_stage(const Config& c, std::function<RunContext*()> run) {
    if (c.is_reference()) return netmodel::stages::radio_power();
    auto fallback = std::make_shared<RunContext>();
    std::shared_ptr<const ThreeGppModel> tgpp;
    if (const auto* t = std::get_if<ThreeGpp>(&c.loss)) tgpp = std::make_shared<const ThreeGppModel>(*t);
    return [c, run = std::move(run), fallback, tgpp](netmodel::TransmissionData& td, const netmodel::StageContext&) {
        const auto* tx = td.tx_attrs;
        const auto* rx = td.rx_attrs;
        if (!tx || !rx) {
            td.rcvd_power_w = 0.0;
            return;
        }
        RunContext* ctx = run ? run() : nullptr;
        if (ctx == nullptr) ctx = fallback.get();
        const double centre = tx->min_frequency_hz + tx->bandwidth_hz / 2.0;
        const double overlap = netmodel::stages::band_overlap(tx->min_frequency_hz, tx->bandwidth_hz,
                                                              rx->min_frequency_hz, rx->bandwidth_hz);
        const double gains = std::pow(10.0, (td.tx_gain_db + td.rx_gain_db) / 10.0);
        const double in_w = tx->power_w * overlap * gains;
        const double tx_w = tx->power_w;
        const double overlap_ratio = overlap;
        const std::uint64_t na = td.tx.node;
        const std::uint64_t nb = td.rx.node;

        double p = 0.0;
        if (in_w > 0.0) {
            struct L {
                const netmodel::TransmissionData& td;
                RunContext& ctx;
                const ThreeGppModel* tgpp;
                double centre, in_w, tx_w, overlap;
                std::uint64_t na, nb;
                double operator()(const ReferenceFriis&) const {
                    // The same expression as netmodel's radio_power, so that the power the fading
                    // is drawn around is the reference's to the bit.
                    return netmodel::stages::friis_power_w(tx_w, td.tx_gain_db, td.rx_gain_db, centre,
                                                           td.distance_m) *
                           overlap;
                }
                double operator()(const Friis& f) const {
                    ns3::FriisParams q = f.params;
                    if (f.frequency_from_channel) q.frequency_hz = centre;
                    return dbm_to_w(ns3::friis_rx_dbm(q, w_to_dbm(in_w), td.distance_m));
                }
                double operator()(const TwoRayGround& f) const {
                    ns3::TwoRayGroundParams q = f.params;
                    if (f.frequency_from_channel) q.frequency_hz = centre;
                    return dbm_to_w(ns3::two_ray_ground_rx_dbm(q, w_to_dbm(in_w), td.tx_pos, td.rx_pos));
                }
                double operator()(const LogDistance& l) const {
                    return dbm_to_w(ns3::log_distance_rx_dbm(l.params, w_to_dbm(in_w), td.distance_m));
                }
                double operator()(const ThreeGpp& t) const {
                    const double f = t.frequency_hz > 0.0 ? t.frequency_hz : centre;
                    return dbm_to_w(tgpp->rx_dbm(ctx, w_to_dbm(in_w), na, nb, td.start_tx, td.tx_pos, td.rx_pos, f));
                }
                // ns-3's GetDistanceFrom is the 3D distance, which TransmissionData::distance_m is.
                double tx_dbm() const { return w_to_dbm(in_w); }
                double operator()(const ThreeLogDistance& m) const {
                    return dbm_to_w(ns3::three_log_distance_rx_dbm(m.params, tx_dbm(), td.distance_m));
                }
                double operator()(const FixedRss& m) const { return dbm_to_w(m.rss_dbm); }
                double operator()(const Range& m) const {
                    return dbm_to_w(ns3::range_rx_dbm(m.max_range_m, tx_dbm(), td.distance_m));
                }
                double operator()(const RandomLoss& m) const {
                    double v = m.a;
                    if (m.kind != RandomLoss::Kind::Constant) {
                        rng::Rng r = keyed_stream(ctx.seed, Salt::RandomLoss, channel_key(td.tx), channel_key(td.rx),
                                                  static_cast<std::uint64_t>(std::max<std::int64_t>(td.start_tx.ps(), 0)));
                        v = m.kind == RandomLoss::Kind::Uniform ? m.a + r.uniform01() * (m.b - m.a)
                                                                : rng::normal(r, m.a, std::sqrt(m.b));
                    }
                    return dbm_to_w(ns3::random_rx_dbm(tx_dbm(), v));
                }
                double operator()(const Matrix& m) const {
                    const auto it = m.loss_db.find({na, nb});
                    return dbm_to_w(ns3::matrix_rx_dbm(tx_dbm(), it != m.loss_db.end() ? it->second : m.default_loss_db));
                }
                double operator()(const ItuR1411Los& m) const {
                    const double f = m.frequency_from_channel ? centre : m.frequency_hz;
                    return dbm_to_w(tx_dbm() - ns3::itu_r1411_los_loss(f, td.tx_pos, td.rx_pos, td.distance_m));
                }
                double operator()(const ItuR1411NlosOverRooftop& m) const {
                    const double f = m.frequency_from_channel ? centre : m.frequency_hz;
                    return dbm_to_w(tx_dbm() - ns3::itu_r1411_nlos_loss(m.params, f, td.tx_pos, td.rx_pos, td.distance_m));
                }
                double operator()(const ItuR1238& m) const {
                    const double f = m.frequency_from_channel ? centre : m.frequency_hz;
                    return dbm_to_w(tx_dbm() - ns3::itu_r1238_loss(m.building, f, td.tx_pos, td.rx_pos, td.distance_m));
                }
                double operator()(const Kun2600&) const { return dbm_to_w(tx_dbm() - ns3::kun_2600_loss(td.distance_m)); }
                double operator()(const OkumuraHata& m) const {
                    const double f = m.frequency_from_channel ? centre : m.frequency_hz;
                    return dbm_to_w(tx_dbm() - ns3::okumura_hata_loss(m.environment, m.city_size, f, td.tx_pos, td.rx_pos,
                                                                      td.distance_m));
                }
                double operator()(const Cost231& m) const {
                    ns3::Cost231Params q = m.params;
                    if (m.frequency_from_channel) q.frequency_hz = centre;
                    return dbm_to_w(tx_dbm() + ns3::cost231_get_loss(q, td.distance_m));
                }
            };
            p = std::visit(L{td, *ctx, tgpp.get(), centre, in_w, tx_w, overlap_ratio, na, nb}, c.loss);
        }
        if (c.fading && p > 0.0) {
            const std::uint64_t epoch = c.fading->coherence_time > SimTime{}
                                            ? epoch_of(td.start_tx, c.fading->coherence_time)
                                            : static_cast<std::uint64_t>(std::max<std::int64_t>(td.start_tx.ps(), 0));
            rng::Rng r = keyed_stream(ctx->seed, Salt::Fading, channel_key(td.tx), channel_key(td.rx), epoch);
            p = ns3::nakagami_rx_w(c.fading->nakagami, p, td.distance_m, r);
        }
        if (c.jakes && p > 0.0) {
            // JakesPropagationLossModel::DoCalcRxPower (jakes-propagation-loss-model.cc:50-69): one
            // JakesProcess per (symmetric) path, built on first use from the model's uniform on
            // [-pi, pi] (:21-26) and evaluated at Now(); txPowerDbm + GetChannelGainDb(). Here the
            // process is rebuilt from its keyed stream at every query, which gives the same values.
            constexpr double kPi = std::numbers::pi;
            const auto [lo, hi] = unordered(na, nb);
            rng::Rng r = keyed_stream(ctx->seed, Salt::Jakes, lo, hi, 0);
            auto uniform = [&r] { return -1.0 * kPi + r.uniform01() * (kPi - -1.0 * kPi); };
            const double phi = uniform();
            const double theta = uniform();
            std::vector<double> psi(c.jakes->oscillators);
            for (double& x : psi) x = uniform();
            const auto osc = ns3::jakes_oscillators(c.jakes->doppler_hz, phi, theta, psi);
            const double t_s = static_cast<double>(std::max<std::int64_t>(td.start_tx.ps(), 0)) / 1e12;
            p = dbm_to_w(w_to_dbm(p) + ns3::jakes_gain_db(osc, t_s));
        }
        td.rcvd_power_w = p;
    };
}

}  // namespace netlab::wireless::propagation
