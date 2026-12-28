#pragma once
// Distribution attributes of the application layer: the `oms_dist` string grammar, the symbolic
// values the configuration objects use in place of a distribution, scaled loading and the
// positive / non-negative outcome loops (spec 6.4, 12).
#include <optional>
#include <string>
#include <string_view>

#include "netlab/process/types.hpp"
#include "netlab/rng/pdf_spec.hpp"

namespace netlab::apps {

// Symbols that stand for "there is no distribution"; what that means is defined per attribute
// (a profile `Duration` of `End of Simulation`, an application `Duration` of `End of Profile`,
// a `Start Time Offset` of `Never`, `Number of Repetitions` of `Unlimited`, a video stream
// interarrival of `None`/`No Stream`, an email receive interarrival of `None`).
enum class DistSymbol : std::uint8_t {
    None,                  // a real distribution is present
    Absent,                // "None" / "Unlimited" / "End of Profile" / "End of Simulation" / "No Stream"
    Never,                 // "Never"
};

// A distribution attribute: its text, the parsed distribution (when there is one) and the traffic
// scaling factor it was loaded with (`oms_dist_scaled_load_from_string (str, 1/factor)`). The
// factor multiplies the distribution's FIRST ARGUMENT, not its outcome -- finding N5; see
// `op_dist_scaled_load_from_string` for the forms where that is not the same thing.
class DistAttr {
public:
    DistAttr() = default;
    // ---- the two roles, split 2026-12-20 (finding N7) ------------------------------------------
    // `load` is for an attribute whose value IS a distribution. Parses `text`, scaling it by
    // `scaling_factor` as `oms_dist_scaled_load_from_string` does. Text that will not load ENDS
    // THE RUN with `op_sim_end`, as `oms_dist_load_from_string:238-246` and
    // `oms_dist_scaled_load_from_string:369-376` do; `error()` is set either way, and the symbolic
    // no-distribution values ("None", "Unlimited", "Never", ... -- `DistSymbol`) are not failures,
    // because the reference's managers test for them before they call it.
    static DistAttr load(std::string_view text, double scaling_factor = 1.0);
    // `probe` is for an attribute whose value is a plain DOUBLE, where a scenario may have written
    // a distribution string instead: the server's `Overhead` (`clsvr.cpp:297-298`) reads the
    // double first and overrides it only `if (d.present())`. Identical to `load` except that
    // failure is silent -- `present()` false, `error()` true, the run continues -- because here a
    // failure means "this was not a distribution string", which is the expected case and not an
    // error at all. It is a separate entry point rather than a flag so that a caller has to say
    // which of the two it means; the sixteen apps cases a single fatal `load` ended were all this
    // role, reached through the one shared function.
    static DistAttr probe(std::string_view text, double scaling_factor = 1.0);
    // A distribution built numerically, with no string round trip: `op_dist_load (name, a, b)`.
    // `normal (mean, variance)` is OPNET's argument order, as the string grammar uses it.
    static DistAttr make(std::string_view name, double a, double b = 0, double scaling_factor = 1.0);
    static DistAttr make_normal(double mean, double variance) { return make("normal", mean, variance); }

    bool present() const { return dist_.has_value(); }
    DistSymbol symbol() const { return symbol_; }
    bool never() const { return symbol_ == DistSymbol::Never; }
    bool error() const { return error_; }
    const std::string& text() const { return text_; }
    double scale() const { return scale_; }
    const std::optional<rng::Distribution>& distribution() const { return dist_; }

    // One outcome. Requires a process context (it draws from the process RNG stream).
    process::KpResult<double> outcome() const;
    // Redraws until the outcome is > 0 resp. >= 0, at most `loop_limit()` times (the simulation
    // attribute `Distribution Outcome Loop Limit`, default 1024). On exhaustion the run is ended
    // with `op_sim_end`, as the reference does; the last outcome is still returned to this one
    // caller. The reference's off-by-one is reproduced: an outcome that is valid but was drawn on
    // the limit-th try also ends the run (finding N4).
    process::KpResult<double> positive() const;
    process::KpResult<double> nonnegative() const;

    // Analytic mean of the loaded (already scaled) distribution, for tests and sanity checks.
    double mean() const;

private:
    // `load` and `probe` differ only in `fatal`; see the definition.
    static DistAttr load_impl(std::string_view text, double scaling_factor, bool fatal);
    // The reference's retry loop: `allow_zero` selects the non-negative form (>= 0) over the
    // positive one (> 0). See the definition for what it reproduces.
    process::KpResult<double> try_outcome(bool allow_zero) const;

    std::optional<rng::Distribution> dist_;
    std::string text_;
    double scale_ = 1.0;
    DistSymbol symbol_ = DistSymbol::Absent;
    bool error_ = false;
};

// The simulation attribute `Distribution Outcome Loop Limit` (default 1024).
int dist_loop_limit();

// Simulation attributes `Traffic Scaling Mode` (0 = All Traffic, 1 = Background only) and
// `Traffic Scaling Factor` (default 1.0). Only mode 0 scales applications (spec 6.4).
double traffic_scaling_factor();

}  // namespace netlab::apps
