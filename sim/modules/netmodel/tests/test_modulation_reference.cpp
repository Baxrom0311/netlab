// The reference's shipped modulation curves (ModulationTable::reference) and the kernel's lookup
// rule (ModulationCurve::sampled), checked against what the reference's own kernel returned.

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <fstream>
#include <limits>
#include <map>
#include <string>

#include "netlab/netmodel/network.hpp"
#include "netlab/netmodel/pipeline.hpp"

using namespace netlab::netmodel;

namespace {

// sim/validation/reference/netmodel-modulation/opnet.ref: key "table|snr", value the BER that
// op_tbl_mod_ber returned inside an OPNET 14.5.A simulation (its meta lines say how).
std::map<std::string, double> kernel_lookups() {
    std::map<std::string, double> out;
    std::ifstream in(NETLAB_NETMODEL_OPNET_MODULATION_REF);
    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("value \"", 0) != 0) continue;
        const auto q = line.find('"', 7);
        out[line.substr(7, q - 7)] = std::stod(line.substr(q + 1));
    }
    return out;
}

}  // namespace

TEST_CASE("the reference's modulation tables answer every lookup its kernel answered", "[modulation][oracle]") {
    const auto ref = kernel_lookups();
    REQUIRE(ref.size() == 11147);
    const auto t = ModulationTable::reference();
    std::map<std::string, int> per_table;
    for (const auto& [key, ber] : ref) {
        const auto bar = key.find('|');
        const std::string name = key.substr(0, bar);
        const double snr = std::stod(key.substr(bar + 1));
        const auto* c = t.find(name);
        REQUIRE(c != nullptr);
        INFO(key);
        CHECK(c->ber(snr) == ber);  // bit-identical: no interpolation on either side
        ++per_table[name];
    }
    CHECK(per_table.size() == 7);
    CHECK(per_table["dpsk"] > 1400);
    CHECK(per_table["cck_11"] > 1400);
}

TEST_CASE("the reference table holds the nineteen shipped curves, sampled", "[modulation]") {
    const auto t = ModulationTable::reference();
    for (const char* n : {"bpsk", "bpsk_phc", "cck_11", "cck_55", "dpsk", "fsk2", "fsk2_ncoh", "fsk2_phc", "fsk_ncoh",
                          "gmsk", "jammod", "msk", "msk_phc", "psk8", "psk8_phc", "qam16", "qam64", "qpsk", "qpsk_phc"}) {
        INFO(n);
        const auto* c = t.find(n);
        REQUIRE(c != nullptr);
        CHECK(c->is_sampled());
    }
    CHECK(t.find("fsk") == nullptr);  // a name of ours (theoretical), not the reference's

    // Spot values read straight off the files (sim/tools/opnet/md_tables.py decodes them).
    const auto* cck11 = t.find("cck_11");
    REQUIRE(cck11->points().size() == 21);
    CHECK(cck11->points().front() == std::pair{5.0, 0.0081});
    CHECK(cck11->points().back() == std::pair{10.0, 5.6e-09});
    const auto* dpsk = t.find("dpsk");
    REQUIRE(dpsk->points().size() == 100);
    CHECK(dpsk->points().front().first == -20.0);
    CHECK(dpsk->points().front().second == 0.495024916875);  // 0.5 exp(-10^-2) to 12 digits, as shipped
}

TEST_CASE("a sampled curve steps, clamps and refuses what is not a table", "[modulation]") {
    auto c = ModulationCurve::sampled(0.0, 0.5, {0.4, 0.2, 0.1, 0.0});
    REQUIRE(c.has_value());
    CHECK(c->is_sampled());
    CHECK(c->ber(-1.0) == 0.4);
    CHECK(c->ber(0.0) == 0.4);
    CHECK(c->ber(0.49) == 0.4);  // the sample at or below: no interpolation
    CHECK(c->ber(0.5) == 0.2);
    CHECK(c->ber(1.2) == 0.1);
    CHECK(c->ber(1.5) == 0.0);
    CHECK(c->ber(99.0) == 0.0);
    constexpr double inf = std::numeric_limits<double>::infinity();
    CHECK(c->ber(-inf) == 0.4);
    CHECK(c->ber(inf) == 0.0);
    CHECK(c->ber(std::numeric_limits<double>::quiet_NaN()) == 0.4);
    CHECK(c->points()[3] == std::pair{1.5, 0.0});

    CHECK_FALSE(ModulationCurve::sampled(0.0, 0.5, {}).has_value());
    CHECK_FALSE(ModulationCurve::sampled(0.0, 0.0, {0.1}).has_value());
    CHECK_FALSE(ModulationCurve::sampled(0.0, -1.0, {0.1}).has_value());
    CHECK_FALSE(ModulationCurve::sampled(inf, 1.0, {0.1}).has_value());
    CHECK_FALSE(ModulationCurve::sampled(0.0, 1.0, {1.5}).has_value());
    CHECK_FALSE(ModulationCurve::sampled(0.0, 1.0, {std::nan("")}).has_value());

    // An interpolated curve of ours is unchanged by the addition.
    auto p = ModulationCurve::from_points({{0.0, 0.1}, {10.0, 0.001}});
    REQUIRE(p.has_value());
    CHECK_FALSE(p->is_sampled());
    CHECK(std::abs(p->ber(5.0) - 0.01) < 1e-15);
}

TEST_CASE("W28: a Network starts with the reference's tables, and with our fsk under its own name", "[modulation][w28]") {
    Network net(1);
    const auto ref = ModulationTable::reference();
    for (const char* n : {"bpsk", "qpsk", "msk", "dpsk", "qam16", "qam64", "fsk_ncoh", "cck_11"}) {
        INFO(n);
        const auto* ours = net.modulations().find(n);
        REQUIRE(ours != nullptr);
        CHECK(ours->is_sampled());
        CHECK(ours->points() == ref.find(n)->points());
    }
    // The one name of the textbook set the reference does not ship stays, so a scenario naming it
    // still attaches.
    const auto* fsk = net.modulations().find("fsk");
    REQUIRE(fsk != nullptr);
    CHECK_FALSE(fsk->is_sampled());
}
