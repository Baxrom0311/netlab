// utilities/oms/oms_dist_support.ex.c and utilities/oms/oms_sim_attr_cache.ex.c -- components 6
// and 3 of the 56-source closure in sim/tools/opnet/README.md. They share a test file because they
// share what it takes to drive them: a running simulation, which one needs for its random streams
// and the other for its simulation attributes.
//
// PROVENANCE: ours. Nothing here is copied from the reference. Every expected value was worked out
// from the reference's own control flow in ref/src/ and is cited by line.
//
// oms_dist_load and oms_dist_load_from_string are driven since 2026-12-23, when
// prg_tfile_name_list_get (PrgC_Tfile_Type_Pdf_Sim), which oms_dist_load asks on its first call
// (:525), came to answer the kernel's 22 distribution names (src/prg_c_shim.cpp). The loader
// cases below assert the three ways :572-616 can go: a kernel name is loaded by op_dist_load, one
// of the file's own two (`oms_pareto`, `smoothed pareto`) gets its own outcome procedure, and any
// other name is loaded as constant (arg0) with a message.

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "netlab/process/models.hpp"
#include "netlab/process/module.hpp"

extern "C" {
#include "opnet.h"

#include "oms_dist_support.h"
#include "oms_sim_attr_cache.h"
}

extern "C" {
void   oms_dist_lognormal_parameters_get(double lognormal_mean, double lognormal_variance,
                                         double* normal_mean_ptr, double* normal_sdev_ptr);
double oms_dist_lognormal_from_normal_outcome(double normal_outcome);
double oms_dist_normal_box_mueller_outcome(double normal_mean, double normal_stddev);
double oms_dist_exponential_outcome(double expon_mean);
double oms_dist_pareto_outcome(double location_parameter, double shape_parameter);
double oms_dist_smoothed_pareto_outcome(double location_parameter, double shape_parameter);
double oms_dist_smoothed_pareto_first_outcome(double location_parameter, double shape_parameter);
}

using namespace netlab;           // NOLINT(google-build-using-namespace)
using namespace netlab::process;  // NOLINT(google-build-using-namespace)

namespace {

// Everything the driver process collects during the run, read back after it ends.
struct Collected {
    bool                ran = false;
    std::vector<double> expon;
    std::vector<double> pareto;
    std::vector<double> smoothed;
    std::vector<double> smoothed_first;
    std::vector<double> normal;
    double              zero_mean_expon = -1.0;
    // oms_sim_attr_cache's four accessors.
    std::string         net_name;
    bool                net_name_present = false;
    std::string         run_name;
    bool                run_name_present = false;
    double              duration = 0.0;
    double              scaling = 0.0;
    // The second call to each, which must come out of the file's own static cache.
    std::string         net_name_again;
    double              duration_again = 0.0;
};

Collected g_collected;

// A one-state model that does all the calls in its begsim enter executive. The reference's own
// callers reach these from inside a process, and op_dist_uniform needs the current process's
// random stream, so there is nowhere else they can be driven from.
class Driver final : public Process {
public:
    static const FsmDef& table() {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_dist_driver";
            d.initial = "init";
            d.states = {{"init", false, "init", "", "calls the two components and records"}};
            d.transitions = {{"init", "init", "", "", "tr_0"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    const FsmDef& fsm() const override { return table(); }
    void bind(Binder& b) override { b.exec("init", &Driver::init_enter); }

private:
    void init_enter() {
        g_collected.ran = true;

        for (int i = 0; i < 64; ++i) {
            g_collected.expon.push_back(oms_dist_exponential_outcome(3.0));
            g_collected.pareto.push_back(oms_dist_pareto_outcome(2.0, 1.5));
            g_collected.smoothed.push_back(oms_dist_smoothed_pareto_outcome(2.0, 1.5));
            g_collected.smoothed_first.push_back(oms_dist_smoothed_pareto_first_outcome(2.0, 1.5));
            g_collected.normal.push_back(oms_dist_normal_box_mueller_outcome(10.0, 2.0));
        }
        g_collected.zero_mean_expon = oms_dist_exponential_outcome(0.0);

        char* n = Oms_Sim_Attr_Net_Name_Get();
        g_collected.net_name_present = (n != OPC_NIL);
        if (n != OPC_NIL) {
            g_collected.net_name = n;
            // The procedure's own comment says the caller owns the copy.
            op_prg_mem_free(n);
        }
        char* n2 = Oms_Sim_Attr_Net_Name_Get();
        if (n2 != OPC_NIL) {
            g_collected.net_name_again = n2;
            op_prg_mem_free(n2);
        }

        const char* r = Oms_Sim_Attr_Run_Name_Get();
        g_collected.run_name_present = (r != OPC_NIL);
        if (r != OPC_NIL) g_collected.run_name = r;

        g_collected.duration = Oms_Sim_Attr_Duration_Get();
        g_collected.duration_again = Oms_Sim_Attr_Duration_Get();
        g_collected.scaling = Oms_Sim_Attr_Traffic_Scaling_Get();
    }
};

Collected drive(std::uint64_t seed) {
    g_collected = Collected{};
    Network net({.seed = seed});
    (void)net.models().add("test_dist_driver",
                           [] { return std::unique_ptr<Process>(std::make_unique<Driver>()); });
    net.set_sim_attr("net_name", AttrValue{std::string("tier_probe")});
    net.set_sim_attr("duration", AttrValue{250.0});
    net.set_sim_attr("Traffic Scaling Factor", AttrValue{2.5});
    // What Oms_Sim_Attr_Run_Name_Get reads, through op_sim_info_get rather than as an attribute.
    net.set_sim_attr("output file name", AttrValue{std::string("tier_probe-base-DES-1")});
    const ObjId node = *net.add_node("n");
    ModuleAttrs a;
    a.process_model = "test_dist_driver";
    (void)net.add_module(node, "driver", ModuleKind::Processor, a);
    (void)net.run_until(SimTime::from_seconds(1.0));
    return g_collected;
}


// The loader's three paths, from inside a process (op_dist_load needs one). Each name is used by no
// other case in this binary: the file keeps every handle it loads in a mapping that outlives the
// network (known_dist_handle_mapping, :517-544), so a name loaded before is answered from there and
// prints nothing.
struct Loaded {
    std::vector<double> kernel_expon, kernel_powerfn, smoothed, unknown;
    OmsT_Dist_Handle a = nullptr, a_again = nullptr;
    std::vector<double> again;
};
Loaded g_loaded;
class Loader final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_dist_loader";
            d.initial = "init";
            d.states = {{"init", false, "init", "", "loads and draws"}};
            d.transitions = {{"init", "init", "", "", "tr_0"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(Binder& b) override { b.exec("init", &Loader::init_enter); }

private:
    void init_enter() {
        OmsT_Dist_Handle e = oms_dist_load_from_string("exponential (2.75)");
        OmsT_Dist_Handle p = oms_dist_load_from_string("powerfunction (2.0, 3.25)");
        OmsT_Dist_Handle s = oms_dist_load("smoothed pareto", 2.0, 1.25);
        OmsT_Dist_Handle u = oms_dist_load_from_string("no_such_pdf (4.25)");
        for (int i = 0; i < 32; ++i) {
            g_loaded.kernel_expon.push_back(oms_dist_outcome(e));
            g_loaded.kernel_powerfn.push_back(oms_dist_outcome(p));
            g_loaded.smoothed.push_back(oms_dist_outcome(s));
            g_loaded.unknown.push_back(oms_dist_outcome(u));
        }
        g_loaded.a = e;
        g_loaded.a_again = oms_dist_load("exponential", 2.75, 0.0);
        for (int i = 0; i < 8; ++i) g_loaded.again.push_back(oms_dist_outcome(g_loaded.a_again));
    }
};
}  // namespace

TEST_CASE("oms_dist_lognormal_parameters_get inverts the lognormal moments",
          "[refport][ex][omsdist]") {
    // :1090 -- a zero mean is answered with two zeros rather than dividing by it.
    double mean = -1.0;
    double sdev = -1.0;
    oms_dist_lognormal_parameters_get(0.0, 4.0, &mean, &sdev);
    CHECK(mean == 0.0);
    CHECK(sdev == 0.0);

    // :1098 normal_variance = log (1 + var / mean^2); :1102 sdev = sqrt (that);
    // :1103 normal_mean = log (mean) - normal_variance / 2.
    oms_dist_lognormal_parameters_get(4.0, 9.0, &mean, &sdev);
    const double nv = std::log(1.0 + 9.0 / 16.0);
    CHECK(std::abs(sdev - std::sqrt(nv)) < 1e-12);
    CHECK(std::abs(mean - (std::log(4.0) - nv / 2.0)) < 1e-12);

    // A zero VARIANCE is not special-cased and does not need to be: log (1 + 0) is 0.
    oms_dist_lognormal_parameters_get(4.0, 0.0, &mean, &sdev);
    CHECK(sdev == 0.0);
    CHECK(std::abs(mean - std::log(4.0)) < 1e-12);

    // The round trip the pair is for: exp of the normal mean is the lognormal median.
    CHECK(std::abs(oms_dist_lognormal_from_normal_outcome(0.0) - 1.0) < 1e-12);
    CHECK(std::abs(oms_dist_lognormal_from_normal_outcome(std::log(7.0)) - 7.0) < 1e-12);
}

TEST_CASE("the outcome procedures draw from the process's own stream", "[refport][ex][omsdist]") {
    const Collected c = drive(1);
    REQUIRE(c.ran);
    REQUIRE(c.expon.size() == 64);

    // Exponential: -mean * log (u) with u in ]0, 1], so every outcome is >= 0 and a mean of zero
    // gives exactly zero however the stream falls.
    for (double v : c.expon) CHECK(v >= 0.0);
    CHECK(c.zero_mean_expon == 0.0);
    // Not all the same value -- the loop really advanced the stream.
    CHECK(c.expon.front() != c.expon.back());

    // Pareto: location * u^(-1/shape) with u in ]0, 1], so every outcome is >= the location
    // parameter. That lower bound is the property a reimplementation would lose by inverting the
    // exponent's sign, so it is the one worth pinning.
    for (double v : c.pareto) CHECK(v >= 2.0);

    // The smoothed form takes the exponential branch when u >= exp (-shape) and the Pareto branch
    // otherwise (:1193), so over 64 draws both branches are reached and every outcome is finite
    // and positive -- but the lower bound of the plain form does NOT hold, which is the point of
    // the smoothing.
    bool below_location = false;
    for (double v : c.smoothed) {
        CHECK(std::isfinite(v));
        CHECK(v > 0.0);
        if (v < 2.0) below_location = true;
    }
    CHECK(below_location);
    for (double v : c.smoothed_first) CHECK(std::isfinite(v));

    // Box-Mueller around a mean of 10: the sample mean of 64 draws lands near it, and the
    // outcomes are not all on one side, which is what a dropped cosine term would do.
    double sum = 0.0;
    bool   above = false;
    bool   below = false;
    for (double v : c.normal) {
        sum += v;
        if (v > 10.0) above = true;
        if (v < 10.0) below = true;
    }
    CHECK(above);
    CHECK(below);
    CHECK(std::abs(sum / 64.0 - 10.0) < 2.0);
}

TEST_CASE("the outcome procedures are a function of the seed alone", "[refport][ex][omsdist]") {
    // Determinism is a contract here, and these eight procedures are the only ported reference
    // code that consumes randomness, so the same seed must give the same sequence and a different
    // seed must not.
    const Collected a = drive(1);
    const Collected b = drive(1);
    const Collected c = drive(2);
    REQUIRE(a.expon.size() == 64);
    CHECK(a.expon == b.expon);
    CHECK(a.normal == b.normal);
    CHECK(a.pareto == b.pareto);
    CHECK(a.expon != c.expon);
}

TEST_CASE("Oms_Sim_Attr_* read the simulation attributes and cache them",
          "[refport][ex][simattr]") {
    const Collected c = drive(1);
    REQUIRE(c.ran);

    // net_name is read through op_ima_sim_attr_get and copied for the caller, who frees it; the
    // second call must give the same text out of the file's own static cache.
    CHECK(c.net_name_present);
    CHECK(c.net_name == "tier_probe");
    CHECK(c.net_name_again == "tier_probe");

    // duration and the scaling factor are read once and cached in a static double.
    CHECK(c.duration == 250.0);
    CHECK(c.duration_again == 250.0);
    CHECK(c.scaling == 2.5);

    // Oms_Sim_Attr_Run_Name_Get reads OPC_SIM_INFO_OUTPUT_FILE_NAME rather than an attribute, and
    // unlike the other three it returns the cache itself -- the caller must NOT free it, which is
    // why nothing above does. Driving this at all took finding K35: op_sim_info_get was refused by
    // name in our shim while the KP behind it was implemented.
    CHECK(c.run_name_present);
    CHECK(c.run_name == "tier_probe-base-DES-1");
}

TEST_CASE("oms_dist_load finds the kernel's names, its own two, and falls back to constant", "[refport][ex][omsdist][dist]") {
    g_loaded = Loaded{};
    Network net({.seed = 3});
    (void)net.models().add("test_dist_loader", [] { return std::unique_ptr<Process>(std::make_unique<Loader>()); });
    const ObjId node = *net.add_node("n");
    ModuleAttrs a;
    a.process_model = "test_dist_loader";
    (void)net.add_module(node, "loader", ModuleKind::Processor, a);
    REQUIRE(net.run_until(SimTime::from_seconds(1.0)).has_value());
    REQUIRE(g_loaded.kernel_expon.size() == 32);
    // A kernel name: op_dist_load's exponential, so outcomes vary and are >= 0. Had the name not
    // been in the list, :604-615 would have loaded constant (2.75) and every outcome would be 2.75.
    bool varies = false;
    for (double v : g_loaded.kernel_expon) {
        CHECK(v >= 0.0);
        if (v != g_loaded.kernel_expon.front()) varies = true;
    }
    CHECK(varies);
    // `powerfunction` is the installation's file name (sim/tools/opnet/probes/geo-pdf/run.txt,
    // `NLGQ P 16`); op_dist_load loads it -- shape 2.0, scale 3.25 -- and its outcomes lie in
    // [0, 3.25].
    varies = false;
    for (double v : g_loaded.kernel_powerfn) {
        CHECK(v >= 0.0);
        CHECK(v <= 3.25);
        if (v != g_loaded.kernel_powerfn.front()) varies = true;
    }
    CHECK(varies);
    // `smoothed pareto` is not a kernel name; it gets the file's own outcome procedure (:595-599).
    varies = false;
    for (double v : g_loaded.smoothed) {
        CHECK(std::isfinite(v));
        if (v != g_loaded.smoothed.front()) varies = true;
    }
    CHECK(varies);
    // Anything else: constant (arg0), and a message saying so (:604-615).
    for (double v : g_loaded.unknown) CHECK(v == 4.25);
    bool said = false;
    for (const std::string& line : net.logs())
        if (line.find("Unable to load specified distribution \"no_such_pdf (4.25, 0.00)\".") != std::string::npos) said = true;
    CHECK(said);
    // The same name and arguments a second time is NOT pinned to give the same handle. :528-544
    // looks it up in the mapping, but the mapping's order, oms_dist_mapping_lessthan (:95-112),
    // answers "less" when ANY of name, arg0, arg1 is less -- not a strict weak order -- so whether
    // a lookup finds an earlier handle depends on what else the mapping holds. Here, after the
    // other loads of this binary, it did not (a second handle, the same distribution). What is
    // pinned is that the second load is the kernel's exponential too.
    REQUIRE(g_loaded.a_again != nullptr);
    REQUIRE(g_loaded.again.size() == 8);
    for (double v : g_loaded.again) CHECK(v >= 0.0);
    CHECK(g_loaded.again.front() != g_loaded.again.back());
}
