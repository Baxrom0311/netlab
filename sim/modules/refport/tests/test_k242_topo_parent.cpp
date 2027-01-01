// Finding K242: the top of the object hierarchy has no parent, and the reference's kernel says so
// with OPC_OBJID_NULL. This product answered OPC_OBJID_INVALID, the answer for an id that names no
// object, and a reference loop that climbs to the top never ended:
//   wireless/smac/smart_mac.pr.c:468-503   do { ... } while ((parent_objid = op_topo_parent (child_objid))
//                                                          != OPC_OBJID_NULL);
// which is what the bulk census measured as "hang: no result within 300 s" for smart_mac. The
// contract is read from the reference's own callers, which tell the two answers apart:
// utilities/oms/oms_tan.ex.c:220-224 ("Top subnet is defined as a subnet without parent") stops at
// OPC_OBJID_NULL and guards against OPC_OBJID_INVALID separately. op_id_parent is the same kernel
// primitive (kernel_include/op_kp_cover.h:511, `#define op_id_parent prim_topo_parent`).
//
// RED on main b22e78b5: the climb below reads OPC_OBJID_INVALID at the top and never OPC_OBJID_NULL.
//
// PROVENANCE: ours.

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "script_process.hpp"

// Last, as in every test here that includes it: its macros would rename what C++ headers declare.
#include "opnet.h"

namespace {

using netlab::refport::testing::run_script;
using netlab::refport::testing::Script;

struct Climb {
    int steps = 0;           // parents climbed before the answer that ends the climb
    Objid last = 0;          // that answer
    Objid top = 0;           // the last object that has none
    Objid of_invalid = 0;    // op_topo_parent (OPC_OBJID_INVALID)
    Objid of_null = 0;       // op_topo_parent (OPC_OBJID_NULL)
    Objid id_parent_top = 0; // op_id_parent of the top
};

// smart_mac's climb, bounded so that the defect is a failure and not a hang.
Climb climb(Objid (*parent)(Objid)) {
    Climb c;
    Objid at = op_id_self();
    for (c.steps = 0; c.steps < 16; ++c.steps) {
        const Objid p = parent(at);
        if (p == OPC_OBJID_NULL || p == OPC_OBJID_INVALID) {
            c.last = p;
            c.top = at;
            break;
        }
        at = p;
    }
    c.of_invalid = parent(OPC_OBJID_INVALID);
    c.of_null = parent(OPC_OBJID_NULL);
    return c;
}

Objid topo_parent(Objid o) { return op_topo_parent(o); }
Objid id_parent(Objid o) { return op_id_parent(o); }

}  // namespace

TEST_CASE("the top of the hierarchy has no parent: op_topo_parent and op_id_parent answer OPC_OBJID_NULL",
          "[refport][topo][k242]") {
    Climb topo, id;
    Script script;
    script.begin = [&] {
        topo = climb(&topo_parent);
        id = climb(&id_parent);
    };
    const auto run = run_script(script);
    CHECK(run.errors.empty());

    // The module, then its node, at least; and the climb ends on NULL, as smart_mac.pr.c:503 needs.
    CHECK(topo.steps >= 1);
    CHECK(topo.steps < 16);
    CHECK(topo.last == OPC_OBJID_NULL);
    // An id that names no object is still INVALID: NULL and INVALID are the kernel's two answers.
    CHECK(topo.of_invalid == OPC_OBJID_INVALID);
    CHECK(topo.of_null == OPC_OBJID_INVALID);
    // The same primitive under its other name.
    CHECK(id.steps == topo.steps);
    CHECK(id.last == OPC_OBJID_NULL);
    CHECK(id.top == topo.top);
    CHECK(id.of_invalid == OPC_OBJID_INVALID);
}
