#include "netlab/apps/dist.hpp"

#include <cmath>
#include <vector>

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
// `prg_str_decomp (dist_string, "(,)")` as `oms_dist_load_from_string:142` uses it: fields that
// are whitespace only are dropped, so "constant ()" decomposes to one field and "  " to none.
// Field 0 is the name, 1 and 2 the arguments. Finding N7.
std::vector<std::string_view> decomp(std::string_view s) {
    std::vector<std::string_view> out;
    std::size_t i = 0;
    while (i <= s.size()) {
        const std::size_t j = s.find_first_of("(,)", i);
        const std::string_view f = trim(s.substr(i, j == std::string_view::npos ? j : j - i));
        if (!f.empty()) out.push_back(f);
        if (j == std::string_view::npos) break;
        i = j + 1;
    }
    return out;
}

// The one way `oms_dist_load` can fail to produce a usable handle, and therefore the whole of what
// `oms_dist_load_from_string` ends the run for. `oms_dist_load` itself NEVER returns OPC_NIL --
// an unknown name falls back to `constant (arg0)` (`:600-612`), and the two custom names get their
// own outcome procedure -- so every nil handle comes from the string layer:
//   * no fields at all, i.e. the string is empty or punctuation only (`:163-166`);
//   * the name `unset` (`:177-182`);
//   * an argument that is one of nine PLACEHOLDER WORDS, the ones the attribute help text itself
//     offers as a template (`:215-222`; the scaled form at `:329-336` adds `success_prob`).
// Note what is NOT in that list and so must not be fatal: a bare name with no parentheses, and a
// non-numeric argument that is not one of the nine. The reference loads those -- the first as
// `name (0, 0)` and the second with `oms_string_to_double_unlocalize` giving 0.0 -- and carries
// on. That is item 3 of N7 and it is NOT closed here; those strings stay silently absent, exactly
// as they were before this split, so the fatal half adds no new disagreement of its own.
bool reference_refuses(std::string_view text, bool scaled) {
    const std::vector<std::string_view> f = decomp(text);
    if (f.empty()) return true;
    if (f[0] == "unset") return true;
    const std::string_view a0 = f.size() > 1 ? f[1] : std::string_view{};
    const std::string_view a1 = f.size() > 2 ? f[2] : std::string_view{};
    const bool bad0 = a0 == "mean" || a0 == "order" || a0 == "min" || a0 == "location" || a0 == "shape" ||
                      (scaled && a0 == "success_prob");
    const bool bad1 = a1 == "variance" || a1 == "shape" || a1 == "max" || a1 == "scale" ||
                      (scaled && a1 == "success_prob");
    return bad0 || bad1;
}

bool absent_symbol(std::string_view s) {
    return s.empty() || s == "None" || s == "Unlimited" || s == "End of Profile" || s == "End of Simulation" ||
           s == "No Stream" || s == "constant (No Stream)" || s == "Not Used" || s == "Not Applicable";
}
}  // namespace

// The two roles of what used to be one `load`, split 2026-12-20 for finding N7. `fatal` selects
// the reference's behaviour on a handle it could not build -- `op_sim_end` with a message naming
// the string (`oms_dist_load_from_string:238-246`, `oms_dist_scaled_load_from_string:369-376`) --
// over the silent absence a probe of a double attribute needs.
DistAttr DistAttr::load_impl(std::string_view text, double scaling_factor, bool fatal) {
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
        d.symbol_ = DistSymbol::Absent;
        d.error_ = true;
        if (fatal && reference_refuses(spec, d.scale_ != 1.0)) {
            // The reference's own two lines, verbatim in shape: `sprintf (msg_string1, "Error
            // loading distribution \"%s\"", dist_string); op_sim_end (msg_string1, "Please check
            // the input string .....", OPC_NIL, OPC_NIL);` (`:243-245`, and `:373-375` for the
            // scaled form). The third line is ours: the reference has none, and a reader of the
            // log needs to know which of the two roles refused the string.
            (void)kp::op_sim_end("error loading distribution \"" + d.text_ + "\"",
                                 "please check the input string",
                                 "this attribute's value is a distribution, not a number");
        }
        return d;
    }
    d.dist_ = std::move(*loaded);
    d.symbol_ = DistSymbol::None;
    return d;
}

DistAttr DistAttr::load(std::string_view text, double scaling_factor) {
    return load_impl(text, scaling_factor, true);
}

DistAttr DistAttr::probe(std::string_view text, double scaling_factor) {
    return load_impl(text, scaling_factor, false);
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
