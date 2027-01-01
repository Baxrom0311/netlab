// Finding K243: a reference file that includes a prg header before opnet.h compiles in the same
// vos.h mode as every other, and its FIN and FRET link (tests/k243_vos_mode_probe.c says why).
//
// PROVENANCE: ours.

#include <catch2/catch_test_macros.hpp>

#include "k243_vos_mode_probe.h"
#include "script_process.hpp"

TEST_CASE("FIN and FRET in a file that read vos.h before opnet.h are the optimised kernel's",
          "[refport][vos][k243]") {
    int got = 0;
    netlab::refport::testing::Script script;
    script.begin = [&got] { got = nlk243_fin_fret(1); };
    const auto run = netlab::refport::testing::run_script(script);
    CHECK(run.errors.empty());
    CHECK(got == 2);
}
