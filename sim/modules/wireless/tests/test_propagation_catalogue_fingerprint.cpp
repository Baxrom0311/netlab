// Our own. A byte check that importing more of ns-3's catalogue moves no value of a model that was
// already imported: it writes the received power of the existing 3GPP scenarios, with every
// option that has a random draw, over a grid of links and times. Run it before and after a change
// and compare the files (sim/docs/wireless.md section 12.12).
#include <cstdio>
#include <fstream>

#include <catch2/catch_test_macros.hpp>

#include "netlab/wireless/propagation.hpp"

using namespace netlab;
using namespace netlab::wireless::propagation;

TEST_CASE("[.][measure][fingerprint] write the 3GPP values of the scenarios imported before the catalogue",
          "[.][measure][fingerprint]") {
    // netlab_wireless_tests "[measure][fingerprint]" writes propagation-fingerprint.txt in the cwd.
    std::ofstream out("propagation-fingerprint.txt");
    const ThreeGppScenario scenarios[] = {ThreeGppScenario::RMa, ThreeGppScenario::UMa,
                                          ThreeGppScenario::UMiStreetCanyon, ThreeGppScenario::InHOfficeOpen,
                                          ThreeGppScenario::InHOfficeMixed};
    const ConditionMode modes[] = {ConditionMode::Probabilistic, ConditionMode::AlwaysLos, ConditionMode::NeverLos};
    char buf[64];
    for (const ThreeGppScenario sc : scenarios)
        for (const ConditionMode mode : modes)
            for (const double o2i : {0.0, 0.6})
                for (const double f : {3.5e9, 28e9}) {
                    if (sc == ThreeGppScenario::RMa && f > 3e10) continue;
                    ThreeGpp cfg;
                    cfg.scenario = sc;
                    cfg.condition = mode;
                    cfg.o2i_threshold = o2i;
                    cfg.o2i_low_loss_threshold = 0.5;
                    cfg.condition_update_period = SimTime::from_ms(40);
                    const ThreeGppModel m(cfg);
                    RunContext ctx;
                    ctx.seed = 7;
                    ctx.position = [](std::uint64_t n, SimTime t) {
                        const double s = static_cast<double>(t.ps()) / 1e12;
                        return Position{static_cast<double>(n % 17) * 37.0 + 3.0 * s, static_cast<double>(n / 17) * 11.0,
                                        n == 0 ? 25.0 : 1.5};
                    };
                    for (std::uint64_t n = 1; n < 40; ++n)
                        for (int k = 0; k < 25; ++k) {
                            const SimTime t = SimTime::from_ms(17 * k);
                            const double v = m.rx_dbm(ctx, 20.0, 0, n, t, ctx.position(0, t), ctx.position(n, t), f);
                            std::snprintf(buf, sizeof buf, "%.17g", v);
                            out << static_cast<int>(sc) << ' ' << static_cast<int>(mode) << ' ' << o2i << ' ' << f << ' '
                                << n << ' ' << k << ' ' << buf << '\n';
                        }
                }
    CHECK(out.good());
}
