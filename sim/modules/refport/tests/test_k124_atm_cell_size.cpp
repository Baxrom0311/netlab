// Finding K124: the size of the reference's ATM cell.
//
// PROVENANCE: ours. What it pins is the reference's: atm/ams_atm_cell.pk.m declares `header
// fields` a structure of 40 bits, unset; `payload` a packet field of size 0, unset; and
// `payload_bits` an information field of 384 bits, set. The capture of 2026-12-25
// (sim/validation/cases/atm-uni-svc-call.md) measured 424 bits a cell on the reference's kernel,
// in `ATM VC.Throughput (bits)` and in the switches' `Traffic Sent (bits/sec)`. The calls below
// are the ones the reference's layer makes on each cell it builds
// (ref/src/ams_atm_layer_v3.pr.c:1412-1430), and the cell count is the reference's queue
// manager's (ref/src/ams_qm_support.ex.c:581-591).

#include <catch2/catch_test_macros.hpp>

#include <string>

#include "netlab/refport/ref_process.hpp"
#include "script_process.hpp"

extern "C" {
#include "opnet.h"
}

namespace {

using netlab::refport::testing::run_script;
using netlab::refport::testing::Script;

struct Header {
    int vpi = 0, vci = 0;
};
void* header_copy(void* p, size_t) { return new Header(*static_cast<Header*>(p)); }
void header_free(void* p) { delete static_cast<Header*>(p); }

struct CellSeen {
    int fresh = -1, with_payload = -1, with_header = -1, cell_count = -1;
};

}  // namespace

TEST_CASE("K124 an ATM cell is 424 bits whatever segment it carries, as the reference charges it",
          "[refport][k124][atm][packet][size]") {
    CellSeen seen;
    Script script;
    std::string format_error;
    script.setup = [&format_error](netlab::process::Network& net, netlab::process::ObjId, netlab::process::ObjId) {
        if (auto st = netlab::refport::register_atm_formats(net.formats()); !st) format_error = st.error().message;
    };
    script.begin = [&seen] {
        Packet* cell = op_pk_create_fmt("ams_atm_cell");
        seen.fresh = static_cast<int>(op_pk_total_size_get(cell));
        // The 48-byte segment AAL5 hands the layer (ams_atm_layer_v3.pr.c:1417).
        op_pk_nfd_set(cell, "payload", op_pk_create(384));
        seen.with_payload = static_cast<int>(op_pk_total_size_get(cell));
        op_pk_nfd_set(cell, "header fields", new Header{0, 32}, header_copy, header_free, sizeof(Header));
        seen.with_header = static_cast<int>(op_pk_total_size_get(cell));
        // The queue manager's count (ams_qm_support.ex.c:581-591): one cell, one 424-bit slot.
        const int size = seen.with_header;
        seen.cell_count = size / 424 + ((size != 424 && size % 424 != 0) ? 1 : 0);
        op_pk_destroy(cell);
    };
    const auto run = run_script(script);
    CHECK(format_error.empty());
    CHECK(run.errors.empty());
    CHECK(seen.fresh == 384);         // `payload_bits`, the one field set
    CHECK(seen.with_payload == 384);  // `payload` is sized 0: the segment charges nothing
    CHECK(seen.with_header == 424);   // + the 40-bit header: AMSC_ATM_CELL_SIZE
    CHECK(seen.cell_count == 1);
}
