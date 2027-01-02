// The builder guard's dump: every attribute each case's builder sets, for
// sim/tools/opnet/probes/ntm_attr_check.py `sweep` to hold against the reference's network and node
// models. PROVENANCE: ours (2027-01-02).
//
// NL_ATTR_CASES names the cases, comma-separated; empty or unset means every built-in case, plus
// wlan-11e-study, which has no runner and is built through build_wlan_11e_study. Each case is run
// through its own runner with the duration cut to a millisecond past its warm-up, since only what
// the builder states before the run is recorded; a runner that refuses the shortened case is run
// again at its own duration. The records go to NL_ATTR_OUT (default: stdout).
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <sstream>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "attr_record.hpp"
#include "case_wlan_11e.hpp"
#include "netlab/validate/case.hpp"
#include "netlab/validate/runner.hpp"
#include "netlab/wireless/medium.hpp"

using namespace netlab;

namespace {

std::vector<std::string> wanted_cases(const validate::CaseCatalogue& cat) {
    std::vector<std::string> out;
    const char* env = std::getenv("NL_ATTR_CASES");
    if (env != nullptr && *env != '\0') {
        std::stringstream ss(env);
        for (std::string id; std::getline(ss, id, ',');)
            if (!id.empty()) out.push_back(id);
        return out;
    }
    for (const auto& c : cat.all()) out.push_back(c.id);
    out.emplace_back("wlan-11e-study");
    return out;
}

}  // namespace

TEST_CASE("every attribute each case builder sets, printed for the guard", "[.attr-sweep]") {
    const validate::CaseCatalogue cat = validate::builtin_cases();
    const validate::RunnerRegistry runners = validate::builtin_runners();
    std::FILE* out = stdout;
    if (const char* f = std::getenv("NL_ATTR_OUT"); f != nullptr && *f != '\0') out = std::fopen(f, "w");
    REQUIRE(out != nullptr);
    const std::filesystem::path scratch = std::filesystem::temp_directory_path() / "nl_attr_sweep";

    validate::testing::AttrRecorder rec;
    validate::set_network_observer([&rec](process::Network& net) { rec.attach(net); });
    for (const std::string& id : wanted_cases(cat)) {
        rec.clear();
        std::string how;
        if (id == "wlan-11e-study") {
            process::Network net(process::NetworkConfig{.seed = 1415, .partitions = 1, .threads = 1});
            rec.attach(net);
            wireless::WirelessShared shared;
            auto built = validate::build_wlan_11e_study(net, shared);
            how = built ? "built" : "build failed: " + built.error().to_string();
        } else {
            const validate::ValidationCase* c = cat.find(id);
            if (c == nullptr) {
                std::fprintf(out, "CASE\t%s\tunknown\n", id.c_str());
                continue;
            }
            const validate::CaseRunner* runner = runners.find(c->model.builder);
            if (runner == nullptr) {
                std::fprintf(out, "CASE\t%s\tno runner %s\n", id.c_str(), c->model.builder.c_str());
                continue;
            }
            validate::ValidationCase k = *c;
            k.duration_s = std::min(c->duration_s, c->warmup_s + 1e-3);
            validate::RunRequest rq{.kase = &k, .seed = c->seeds.empty() ? 1 : c->seeds.front(), .partitions = 1,
                                    .threads = 1, .out_dir = scratch / id};
            auto r = (*runner)(rq);
            how = r ? "run (shortened)" : "shortened run refused: " + r.error().to_string();
            if (!r && rec.records().empty()) {
                k.duration_s = c->duration_s;
                rec.clear();
                r = (*runner)(rq);
                how = r ? "run (full duration)" : "run failed: " + r.error().to_string();
            }
        }
        std::fprintf(out, "CASE\t%s\t%zu\t%s\n", id.c_str(), rec.records().size(), how.c_str());
        rec.print(id, out);
    }
    validate::set_network_observer({});
    std::error_code ec;
    std::filesystem::remove_all(scratch, ec);
    if (out != stdout) std::fclose(out);
}
