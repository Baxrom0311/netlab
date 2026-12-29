// The reference TCP addresses a segment to IP by POINTER: it sets the addresses of two
// InetT_Address structs in an `inet_encap_req` once (tcp/tcp_manager_v3.pr.c:240-243,
// tcp/tcp_conn_v3.pr.c:9179-9180 of the installation) and from then on only assigns the structs
// before it installs the ICI and sends forced (tcp_manager_v3.pr.c:707-727, "No need to call
// op_ici_attr_set"; tcp_conn_v3.pr.c:3695-3710). So what a receiver reads must be what the struct
// holds at the send, not what it held when the pointer was set.
//
// PROVENANCE: ours. Until this test the untyped set of these two attributes was refused by name
// (finding K144: a structure attribute carried as text, with no store registered).

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "encap_req_ptr_probe.h"
#include "netlab/process/models.hpp"
#include "netlab/process/module.hpp"
#include "netlab/udp/formats.hpp"

extern "C" {
#include "opnet.h"
std::size_t netlab_refport_live_ici_blocks(void);
std::size_t netlab_refport_encap_req_bindings(void);
}

using namespace netlab;           // NOLINT(google-build-using-namespace)
using namespace netlab::process;  // NOLINT(google-build-using-namespace)

namespace {

constexpr unsigned kA = 0x0a000001, kASrc = 0x0a000002;  // 10.0.0.1, 10.0.0.2
constexpr unsigned kB = 0xc0a80107, kBSrc = 0xc0a80108;  // 192.168.1.7, 192.168.1.8

struct Arrival {
    int read_ok = -1;                // the reference's read: untyped get of the pointer, then through it
    unsigned dest = 0, src = 0;
    std::string dest_text, src_text;  // our IP's read: the attribute's text
    bool operator==(const Arrival&) const = default;
};
struct Seen {
    int setup = -1;
    int same_pointers = -1;
    int set_ptr_roundtrip = -1;
    int fresh_src_is_nil = -1;
    std::vector<Arrival> arrivals;
    std::size_t live_at_end = 0;
    std::size_t bound_while_live = 0;
    std::size_t bound_at_end = 0;
};
Seen g;
bool g_unforced = false;

class Tx final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_erp_tx";
            d.initial = "init";
            d.states = {{"init", false, "init", "", ""}, {"run", false, "run", "", ""}};
            d.transitions = {{"init", "run", "", "", "tr_0"}, {"run", "run", "", "", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(Binder& b) override {
        b.exec("init", &Tx::init);
        b.exec("run", &Tx::run);
    }

private:
    void init() {
        g.setup = erp_tx_setup();
        (void)op_intrpt_schedule_self(1.0, 1);
        (void)op_intrpt_schedule_self(2.0, 2);
        (void)op_intrpt_schedule_self(3.0, 3);
    }
    void run() {
        if (op_intrpt_type() != OPC_INTRPT_SELF) return;
        switch (op_intrpt_code()) {
            case 1:
                g.same_pointers = erp_tx_same_pointers();
                g.set_ptr_roundtrip = erp_set_ptr_roundtrip();
                g.bound_while_live = netlab_refport_encap_req_bindings();
                if (g_unforced) {
                    // Sent as A, and the structs assigned B before the packet is delivered.
                    erp_tx_send_unforced(kA, kASrc, 0);
                    erp_tx_assign(kB, kBSrc);
                } else {
                    erp_tx_send(kA, kASrc, 0);
                }
                break;
            // The second send sets nothing in the ICI: only the structs change.
            case 2:
                if (!g_unforced) erp_tx_send(kB, kBSrc, 0);
                break;
            default:
                g.fresh_src_is_nil = erp_fresh_src_is_nil();
                g.live_at_end = netlab_refport_live_ici_blocks();
                g.bound_at_end = netlab_refport_encap_req_bindings();
                break;
        }
    }
};

class Rx final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_erp_rx";
            d.initial = "wait";
            d.states = {{"wait", false, "seen", "", ""}};
            d.transitions = {{"wait", "wait", "", "", "tr_0"}};
            return d;
        }();
        return def;
    }
    void bind(Binder& b) override { b.exec("seen", &Rx::seen); }

private:
    void seen() {
        if (op_intrpt_type() != OPC_INTRPT_STRM) return;
        Packet* pk = op_pk_get(op_intrpt_strm());
        if (pk == OPC_NIL) return;
        Arrival a;
        ::Ici* i = op_intrpt_ici();
        if (i != OPC_NIL) {
            a.read_ok = erp_rx_read(i, &a.dest, &a.src);
            char text[128] = {0};
            if (op_ici_attr_get_str(i, "dest_addr", text) == OPC_COMPCODE_SUCCESS) a.dest_text = text;
            text[0] = 0;
            if (op_ici_attr_get_str(i, "src_addr", text) == OPC_COMPCODE_SUCCESS) a.src_text = text;
        }
        g.arrivals.push_back(a);
        op_pk_destroy(pk);
    }
};

std::vector<std::string> run(bool unforced) {
    g = Seen{};
    g_unforced = unforced;
    const std::size_t before = netlab_refport_live_ici_blocks();
    const std::size_t bound_before = netlab_refport_encap_req_bindings();
    Network net({.seed = 1});
    REQUIRE(net.models().add("test_erp_tx", [] { return std::unique_ptr<Process>(std::make_unique<Tx>()); }));
    REQUIRE(net.models().add("test_erp_rx", [] { return std::unique_ptr<Process>(std::make_unique<Rx>()); }));
    REQUIRE(net.formats().add(udp::formats::inet_encap_req()));
    const ObjId node = *net.add_node("n0", 0);
    ModuleAttrs a;
    a.process_model = "test_erp_tx";
    const ObjId tx = *net.add_module(node, "tx", ModuleKind::Processor, a);
    a.process_model = "test_erp_rx";
    const ObjId rx = *net.add_module(node, "rx", ModuleKind::Processor, a);
    REQUIRE(net.add_stream(tx, rx, StreamAttrs{}));
    REQUIRE(net.run_until(SimTime::from_seconds(5.0)));
    g.live_at_end -= before;
    g.bound_while_live -= bound_before;
    g.bound_at_end -= bound_before;
    std::vector<std::string> errors;
    for (const auto& e : net.errors()) errors.push_back(e.message);
    return errors;
}

}  // namespace

TEST_CASE("an address set by pointer in inet_encap_req reads as the struct holds it at each send",
          "[refport][ici][encap_req_ptr]") {
    const auto errors = run(false);
    CHECK(errors.empty());
    CHECK(g.setup == 1);
    REQUIRE(g.arrivals.size() == 2);
    // The first send: both readers see A.
    CHECK(g.arrivals[0] == Arrival{1, kA, kASrc, "10.0.0.1", "10.0.0.2"});
    // The second: the structs were assigned and nothing was set. A store that had printed the
    // address when the pointer was set would still answer A here, to both readers.
    CHECK(g.arrivals[1] == Arrival{1, kB, kBSrc, "192.168.1.7", "192.168.1.8"});
    // A get on the sender's own ICI answers the model's own pointers, not copies.
    CHECK(g.same_pointers == 1);
    // op_ici_attr_set_ptr and op_ici_attr_get_ptr, the names OSPF writes them with, take the same path.
    CHECK(g.set_ptr_roundtrip == 1);
    // The bindings die with the ICI, and a new ICI reads nil.
    CHECK(g.bound_while_live == 1);
    CHECK(g.bound_at_end == 0);
    CHECK(g.fresh_src_is_nil == 1);
    CHECK(g.live_at_end == 0);
}

TEST_CASE("K147 a pointer-set address on a send that is not forced: the pointer reads the struct at delivery, the text is the install's",
          "[refport][ici][encap_req_ptr][k147]") {
    // What the reference never does with this ICI (both its sends are forced, and
    // tcp_manager_v3.pr.c:720-723 says why): send A unforced and assign B before delivery.
    const auto errors = run(true);
    CHECK(errors.empty());
    REQUIRE(g.arrivals.size() == 1);
    // A reader of the pointer, in the sender's partition, sees B: the struct as it stands when
    // the packet is delivered, which is what the reference's receiver would read.
    CHECK(g.arrivals[0].read_ok == 1);
    CHECK(g.arrivals[0].dest == kB);
    CHECK(g.arrivals[0].src == kBSrc);
    // A reader of the text -- this product's IP -- sees A, the struct as it stood at the install.
    // That is the difference finding K147 records.
    CHECK(g.arrivals[0].dest_text == "10.0.0.1");
    CHECK(g.arrivals[0].src_text == "10.0.0.2");
    CHECK(g.bound_at_end == 0);
    CHECK(g.fresh_src_is_nil == 1);
    CHECK(g.live_at_end == 0);
}
