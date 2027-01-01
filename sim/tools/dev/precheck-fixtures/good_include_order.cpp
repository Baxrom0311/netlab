// Fixture for sim/tools/dev/precheck.sh, never built: it must PASS the check (exit status 0).
// The same two headers as bad_include_order.cpp in the order that compiles: the C++ declarations
// first, then the macros of opnet.h.
#include "netlab/process/kp.hpp"
#include "opnet.h"
