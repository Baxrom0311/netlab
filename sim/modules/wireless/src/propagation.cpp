// The path-loss / shadowing / fading seam of the power stage. Our own code: the model arithmetic
// is ns-3's and lives in ns3_propagation.cpp with its provenance. sim/docs/wireless.md section 12.
#include "netlab/wireless/propagation.hpp"

#include <algorithm>
#include <cmath>
#include <memory>

#include "netlab/rng/distributions.hpp"

namespace netlab::wireless::propagation {
namespace {

double w_to_dbm(double w) { return 10.0 * std::log10(w) + 30.0; }
double dbm_to_w(double dbm) { return std::pow(10.0, (dbm - 30.0) / 10.0); }

std::pair<std::uint64_t, std::uint64_t> unordered(std::uint64_t a, std::uint64_t b) {
    return a <= b ? std::pair{a, b} : std::pair{b, a};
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

double ThreeGppModel::plos(const Position& a, const Position& b) const {
    switch (cfg_.scenario) {
        case ThreeGppScenario::RMa: return ns3::rma_plos(a, b);
        case ThreeGppScenario::UMa: return ns3::uma_plos(a, b);
        case ThreeGppScenario::UMiStreetCanyon: return ns3::umi_plos(a, b);
        case ThreeGppScenario::InHOfficeOpen: return ns3::inh_open_office_plos(a, b);
        case ThreeGppScenario::InHOfficeMixed: return ns3::inh_mixed_office_plos(a, b);
    }
    return 1.0;
}

LosCondition ThreeGppModel::condition(RunContext& ctx, std::uint64_t na, std::uint64_t nb, SimTime t,
                                      const Position& pa, const Position& pb) const {
    if (cfg_.condition == ConditionMode::AlwaysLos) return LosCondition::Los;
    if (cfg_.condition == ConditionMode::NeverLos) return LosCondition::Nlos;
    if (cfg_.condition == ConditionMode::Custom) {
        const auto [lo, hi] = unordered(na, nb);
        return cfg_.custom_condition ? cfg_.custom_condition(lo, hi, t) : LosCondition::Los;
    }
    const std::uint64_t e = epoch_of(t, cfg_.condition_update_period);
    // The condition of an epoch is decided at the epoch's start, whoever asks and whenever: ns-3
    // decides it at the first query after the previous one expired, which is query-order dependent.
    const SimTime start = SimTime::from_ps(static_cast<std::int64_t>(e) * cfg_.condition_update_period.ps());
    const Position a = ctx.position ? ctx.position(na, start) : pa;
    const Position b = ctx.position ? ctx.position(nb, start) : pb;
    const auto [lo, hi] = unordered(na, nb);
    rng::Rng r = keyed_stream(ctx.seed, Salt::Condition, lo, hi, e);
    const double p_ref = r.uniform01();
    // ThreeGppChannelConditionModel::ComputeChannelCondition (channel-condition-model.cc:791-813):
    // LOS when pRef <= pLos, NLOS when pRef <= pLos + pNlos, and pNlos = 1 - pLos.
    return p_ref <= plos(a, b) ? LosCondition::Los : LosCondition::Nlos;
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
    }
    return 0.0;
}

double ThreeGppModel::shadowing_correlation_distance(LosCondition c) const {
    switch (cfg_.scenario) {
        case ThreeGppScenario::RMa: return ns3::rma_shadowing_correlation_distance(c);
        case ThreeGppScenario::UMa: return ns3::uma_shadowing_correlation_distance(c);
        case ThreeGppScenario::UMiStreetCanyon: return ns3::umi_shadowing_correlation_distance(c);
        case ThreeGppScenario::InHOfficeOpen:
        case ThreeGppScenario::InHOfficeMixed: return ns3::inh_shadowing_correlation_distance(c);
    }
    return 1.0;
}

ThreeGppModel::State ThreeGppModel::grid_state(RunContext& ctx, std::uint64_t na, std::uint64_t nb, SimTime tk,
                                               const Position& pa, const Position& pb, double f) const {
    const Position a = ctx.position ? ctx.position(na, tk) : pa;
    const Position b = ctx.position ? ctx.position(nb, tk) : pb;
    const LosCondition c = condition(ctx, na, nb, tk, a, b);
    return State{c, shadowing_std(c, f, a, b), ns3::vector_difference(na, a, nb, b)};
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
        s = ShadowState{0, rng::normal(r, 0.0, 1.0) * g0.std_db, g0.cond, g0.delta};
        j = 1;
    }
    for (; j <= k; ++j) {
        const State g = grid_state(ctx, key.first, key.second, grid_time(j), qa, qb, f);
        if (g.cond != s.cond) {
            rng::Rng r = keyed_stream(ctx.seed, Salt::Shadowing, key.first, key.second, j);
            s.value_db = rng::normal(r, 0.0, 1.0) * g.std_db;
        } else {
            const double dx = g.delta.x - s.delta.x;
            const double dy = g.delta.y - s.delta.y;
            const double displacement = std::sqrt(dx * dx + dy * dy);
            const double rr = std::exp(-1 * displacement / shadowing_correlation_distance(g.cond));
            // R == 1 (no displacement) keeps the value as it is and draws nothing.
            if (rr != 1.0) {
                rng::Rng r = keyed_stream(ctx.seed, Salt::Shadowing, key.first, key.second, j);
                s.value_db = rr * s.value_db + std::sqrt(1 - rr * rr) * rng::normal(r, 0.0, 1.0) * g.std_db;
            }
        }
        s.k = j;
        s.cond = g.cond;
        s.delta = g.delta;
    }
    if (use_memo) ctx.shadow_memo[key] = s;
    return s.value_db;
}

double ThreeGppModel::rx_dbm(RunContext& ctx, double tx_dbm, std::uint64_t na, std::uint64_t nb, SimTime t,
                             const Position& pa, const Position& pb, double f) const {
    // three-gpp-propagation-loss-model.cc:513-561, without the O2I and vehicular terms.
    const LosCondition c = condition(ctx, na, nb, t, pa, pb);
    double rx = tx_dbm - path_loss_db(ctx, na, nb, pa, pb, c, f);
    if (cfg_.shadowing) rx -= shadowing_db(ctx, na, nb, t, pa, pb, f);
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
        td.rcvd_power_w = p;
    };
}

}  // namespace netlab::wireless::propagation
