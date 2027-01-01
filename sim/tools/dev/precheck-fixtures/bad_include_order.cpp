// Fixture for sim/tools/dev/precheck.sh, never built: it must FAIL the check (exit status 3).
// The include order that failed a build on 2026-12-31 (sim/shim-run-causes, test_k242_topo_parent.cpp):
// opnet.h defines the reference's kernel constants and op_* names as macros, so a C++ header read
// after it that declares the same names breaks ("expected unqualified-id before numeric constant").
#include "opnet.h"
#include "netlab/process/kp.hpp"
