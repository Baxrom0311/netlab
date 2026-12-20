#include "netlab/apps/dist.hpp"

#include <cmath>

#include "netlab/process/kp.hpp"

namespace netlab::apps {
namespace kp = netlab::process::kp;
using netlab::process::KpError;
using netlab::process::KpResult;
using netlab::process::kp_fail;

namespace {
std::string_view trim(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.remove_suffix(1);
    return s;
}
bool absent_symbol(std::string_view s) {
    return s.empty() || s == "None" || s == "Unlimited" || s == "End of Profile" || s == "End of Simulation" ||
           s == "No Stream" || s == "constant (No Stream)" || s == "Not Used" || s == "Not Applicable";
}
}  // namespace

DistAttr DistAttr::load(std::string_view text, double scaling_factor) {
    DistAttr d;
    const std::string_view s = trim(text);
    d.text_ = std::string(s);
    d.scale_ = scaling_factor;
    if (s == "Never") {
        d.symbol_ = DistSymbol::Never;
        return d;
    }
    if (absent_symbol(s)) {
        d.symbol_ = DistSymbol::Absent;
        return d;
    }
    // The symbolic durations are encoded as negative constants (spec 8, 12.2).
    std::string_view spec = s;
    std::string owned;
    if (s == "End of Last Application") {
        owned = "constant (-100)";
        spec = owned;
    } else if (s == "End of Last Task") {
        owned = "constant (-1000)";
        spec = owned;
    } else if (s == "No Offset") {
        owned = "constant (0)";
        spec = owned;
    }
    // Traffic scaling multiplies the distribution's FIRST ARGUMENT and reloads it; it does not
    // multiply the outcome (finding N5, and `op_dist_scaled_load_from_string`'s comment for the
    // forms where the two differ). A factor of 1 is the identity.
    auto loaded = d.scale_ == 1.0 ? kp::op_dist_load_from_string(spec)
                                  : kp::op_dist_scaled_load_from_string(spec, d.scale_);
    if (!loaded) {
        // `oms_dist_load_from_string:239-246` and `oms_dist_scaled_load_from_string:369-376`:
        // a nil handle ends the run, with this message, and the two lines are the reference's own
        // (finding N7, item 2). Every path that gets here is one the reference also fails on --
        // an empty string, one of the ten literal placeholders its attribute text offers
        // (`exponential (mean)`, `normal (mean, variance)`), `unset`, or arguments the
        // distribution itself refuses -- because an unknown NAME falls back to `constant (arg0)`
        // one layer down and a bare name decomposes to that name with both arguments zero.
        //
        // `DistAttr::load` is the strict form, and it is the only form: the probing use this
        // tree once had -- reading the server's `Overhead` as a distribution string in case a
        // scenario wrote one -- was OURS and not the reference's. `gna_clsvr_mgr.pr.c:2986`
        // declares `overhead` a `double`, `:3090` reads it with `op_ima_obj_attr_get` and
        // `:3977-3981` builds `normal (overhead, overhead^2/100)` from the number, so the
        // reference never hands that attribute to the distribution parser at all.
        (void)kp::op_sim_end("Error loading distribution \"" + d.text_ + "\"",
                             "Please check the input string .....");
        d.symbol_ = DistSymbol::Absent;
        d.error_ = true;
        return d;
    }
    d.dist_ = std::move(*loaded);
    d.symbol_ = DistSymbol::None;
    return d;
}

DistAttr DistAttr::make(std::string_view name, double a, double b, double scaling_factor) {
    DistAttr d;
    d.scale_ = scaling_factor;
    // `oms_dist_load` is reached directly here, so the scaling is applied to the arguments the
    // same way `oms_dist_scaled_load_from_string` applies it: arg0 always, arg1 only for the two
    // uniform forms (finding N5).
    const std::string lname = [&] {
        std::string o;
        for (char c : name) o += static_cast<char>((c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c);
        return o;
    }();
    const double sa = a * d.scale_;
    const double sb = (lname == "uniform" || lname == "uniform_int") ? b * d.scale_ : b;
    auto loaded = kp::op_dist_load(name, sa, sb);
    if (!loaded) {
        d.symbol_ = DistSymbol::Absent;
        d.error_ = true;
        return d;
    }
    d.dist_ = std::move(*loaded);
    d.symbol_ = DistSymbol::None;
    d.text_ = std::string(name);
    return d;
}

// The scaling is already in the loaded distribution's arguments (finding N5), so an outcome is
// returned as drawn.
KpResult<double> DistAttr::outcome() const {
    if (!dist_) return kp_fail(KpError::NotFound);
    return kp::op_dist_outcome(*dist_);
}

int dist_loop_limit() {
    if (auto v = kp::op_ima_sim_attr_get_dbl("Distribution Outcome Loop Limit"); v && *v >= 1)
        return static_cast<int>(*v);
    return 1024;
}

double traffic_scaling_factor() {
    double mode = 0;
    if (auto v = kp::op_ima_sim_attr_get_dbl("Traffic Scaling Mode"); v) mode = *v;
    if (mode != 0) return 1.0;  // Background Traffic only: applications are not scaled
    if (auto v = kp::op_ima_sim_attr_get_dbl("Traffic Scaling Factor"); v && *v > 0) return *v;
    return 1.0;
}

// The retry loop of `oms_dist_try_positive_outcome_max_count_times` and
// `oms_dist_try_nonnegative_outcome_max_count_times` (oms_dist_support.ex.c:723-752 and
// :754-783), adapted to our kernel. Behaviour taken from the reference, including its
// off-by-one; the wording of the messages is our own.
//
// Two properties of that loop are deliberate here, and both were finding N4:
//
//  * On exhaustion the reference writes a Results-category simulation-log entry under the
//    category "Distributions" and calls `op_sim_end` (:1281-1333). It does NOT carry on. Until
//    2026-12-20 this emitted `op_sim_error(Warning)` and returned the last, still-invalid
//    outcome, which then flowed on into a packet size or a schedule time -- a negative one.
//  * The `num_tries == max_count` test sits AFTER the do/while, so an outcome that is valid but
//    was drawn on the max_count-th try ends the run all the same. That is a reference defect and
//    it is reproduced, not corrected: it is what the reference does, and a model that depends on
//    the 1024th draw is exactly the case this register exists to pin down.
//
// The loop draws the same number of outcomes as the reference's for every input: both stop at the
// first valid one, both stop at max_count. Only the terminal action differs.
KpResult<double> DistAttr::try_outcome(bool allow_zero) const {
    if (!dist_) return kp_fail(KpError::NotFound);
    const int limit = dist_loop_limit();
    double v = 0;
    int tries = 0;
    do {
        ++tries;
        auto o = outcome();
        if (!o) return kp_fail(o.error());
        v = *o;
    } while ((allow_zero ? v < 0 : v <= 0) && tries < limit);
    if (tries == limit) {
        (void)kp::op_sim_end(
            std::string("distribution outcome loop limit (") + std::to_string(limit) +
                ") reached drawing a " + (allow_zero ? "non-negative" : "positive") + " outcome",
            "distribution: " + text_,
            "either the distribution cannot produce such an outcome, or the simulation attribute "
            "\"Distribution Outcome Loop Limit\" is too low");
    }
    return v;
}

KpResult<double> DistAttr::positive() const { return try_outcome(false); }

KpResult<double> DistAttr::nonnegative() const { return try_outcome(true); }

double DistAttr::mean() const { return dist_ ? dist_->mean() : 0.0; }

}  // namespace netlab::apps
