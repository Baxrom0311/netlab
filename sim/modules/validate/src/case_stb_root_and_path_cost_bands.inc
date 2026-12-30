// Equivalence bands of the three stb-* cases, by the rule of sim/docs/validation.md section 8:
// four standard errors of the difference of the two 20-run means (each side's own per-run
// standard deviation over sqrt(20), in quadrature), relative to the reference's mean, rounded UP
// to one significant figure. A statistic the reference reads as zero in every run has no spread
// to take a band from and is held to 1e-9 absolute. Producer: the 20-seed run of 2026-12-29 on
// branch sim/validate-stb-root-and-path-cost at 640b3c7f (GCC Debug with ASan and UBSan) against
// the capture of 2026-12-25; the numbers below were computed from its three JSON reports and not
// changed after the comparison under them was first read.
inline EquivalenceBand stb_band(int scenario, std::size_t index) {
    static constexpr double kRelative[3][21] = {
        {0.05, 0.05, 0.05, 0.05, 0.0, 0.0, 0.04, 0.04, 0.06, 0.0, 0.2, 0.2, 0.2, 0.2, 0.2, 0.2, 0.2, 0.1, 0.1, 0.09, 0.03},  // stb-initial
        {0.05, 0.05, 0.05, 0.05, 0.0, 0.0, 0.04, 0.04, 0.06, 0.0, 0.2, 0.2, 0.2, 0.2, 0.2, 0.2, 0.2, 0.1, 0.1, 0.09, 0.03},  // stb-new-root
        {0.05, 0.05, 0.0, 0.0, 0.05, 0.05, 0.04, 0.04, 0.0, 0.06, 0.2, 0.2, 0.2, 0.2, 0.2, 0.2, 0.2, 0.2, 0.2, 0.1, 0.04},  // stb-new-port-path-cost
    };
    return EquivalenceBand{.absolute = 1e-9, .relative = kRelative[scenario][index]};
}
