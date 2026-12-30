// The IP support layer's view of this product's IP (src/ref_ip_rte_view.c) as the reference's
// loopback readers read it, and the nil process handle they can reach (src/ref_ip_support.cpp,
// oms_pr_attr_get).
//
// PROVENANCE: ours. What is asserted is the reference's:
//  - ip_dispatch's first_loopback_intf_index (ip/ip_dispatch.pr.c:8427-8742): the first loopback
//    with an address and no input stream; failing one, the first interface not shut down with an
//    address; failing that, interface 0 (inet_first_ipv4_intf_index_get, ip_rte_support.h:622);
//    IPC_INTF_INDEX_INVALID for a node with no IPv4 interface. first_ipv6_loopback_intf_index
//    stays IPC_INTF_INDEX_INVALID on a node with no IPv6 interface (:8428, :8744-8745).
//  - addr_range_ptr, which ip_rte_intf_ipv4_active tests and ip_rte_intf_no_ip_address and
//    ip_loopback_address_from_node_id read through (ip_rte_support.h:638, :720;
//    ip_rte_support.ex.c:9130); an interface with no address holds 0.0.0.0/255.255.255.255
//    (ip_dispatch.pr.c:3343, :10722).
//  - ip_loopback_address_from_node_id (ip_rte_support.ex.c:9102-9143), which umts_gtp calls for its
//    GGSN's virtual-template address (umts_gtp.pr.c:2569) and ends the run when it is invalid.
//  - oms_pr_attr_get takes its handle as the record's address and locks through it first
//    (utilities/oms/oms_pr.ex.c:728-731), so a nil handle faults there (finding K179).
// Until 2026-12-30 the view left first_loopback_intf_index and first_ipv6_loopback_intf_index zero
// and addr_range_ptr nil, so every node's first loopback was its interface 0, every interface read
// as not IPv4-active, every node as IPv6-active, and a read through addr_range_ptr faulted.

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"

#include "../../ip/tests/ipnet.hpp"

extern "C" {
#include "opnet.h"
#include "oms_pr.h"
}
#include "ip_view_loopback_c_probe.h"

using namespace netlab;
using namespace netlab::process;
namespace it = netlab::ip::testing;

namespace {

constexpr int kActive = 0;    // IpC_Intf_Status_Active (ip_rte_v4.h:138)
constexpr int kShutdown = 1;  // IpC_Intf_Status_Shutdown
constexpr int kLoopback = 2;  // IpC_Intf_Status_Loopback

constexpr unsigned int v4(unsigned a, unsigned b, unsigned c, unsigned d) { return (a << 24) | (b << 16) | (c << 8) | d; }

// A row of our table: an address (or none), a status, and an input stream (-1 for none, as a
// loopback has).
NetlabRefIpRteRow row(int index, bool has_address, unsigned int address, int prefix, int status, int in_strm) {
    NetlabRefIpRteRow r{};
    r.address = address;
    r.prefix_length = prefix;
    r.has_address = has_address ? 1 : 0;
    r.addr_index = index;
    r.out_strm = in_strm;
    r.in_strm = in_strm;
    r.link_objid = OPC_OBJID_INVALID;
    r.link_bandwidth = 0.0;
    r.status = status;
    r.link_up = 1;
    return r;
}
NetlabRefIpRteRow phys(int index, unsigned int address, int prefix, int status = kActive) {
    return row(index, true, address, prefix, status, index);
}
NetlabRefIpRteRow phys_none(int index) { return row(index, false, 0, 0, kActive, index); }
NetlabRefIpRteRow loopback(int index, unsigned int address) { return row(index, true, address, 32, kLoopback, -1); }
NetlabRefIpRteRow loopback_none(int index) { return row(index, false, 0, 0, kLoopback, -1); }

struct View {
    void* p;
    explicit View(const std::vector<NetlabRefIpRteRow>& rows)
        : p(ipv_probe_view_create(static_cast<int>(rows.size()), rows.data())) {}
    ~View() { ipv_probe_view_destroy(p); }
    View(const View&) = delete;
    View& operator=(const View&) = delete;
};

}  // namespace

TEST_CASE("the IP view fills addr_range_ptr on every row and sets both loopback indices",
          "[refport][ip_view][loopback]") {
    const View v({phys(0, v4(10, 0, 0, 1), 24), phys_none(1), loopback(2, v4(192, 168, 50, 1))});
    unsigned int a = 0, m = 0;
    REQUIRE(ipv_probe_addr_range(v.p, 0, &a, &m) == 1);
    CHECK(a == v4(10, 0, 0, 1));
    CHECK(m == v4(255, 255, 255, 0));
    // No address: 0.0.0.0/255.255.255.255, as ip_dispatch gives it (ip_dispatch.pr.c:3343).
    REQUIRE(ipv_probe_addr_range(v.p, 1, &a, &m) == 1);
    CHECK(a == 0u);
    CHECK(m == 0xFFFFFFFFu);
    REQUIRE(ipv_probe_addr_range(v.p, 2, &a, &m) == 1);
    CHECK(a == v4(192, 168, 50, 1));
    CHECK(m == 0xFFFFFFFFu);
    for (int k = 0; k < 3; ++k) {
        INFO("row " << k);
        CHECK(ipv_probe_ipv4_active(v.p, k) == 1);
        CHECK(ipv_probe_no_ip_address(v.p, k) == (k == 1 ? 1 : 0));
    }
    CHECK(ipv_probe_first_loopback(v.p) == 2);
    CHECK(ipv_probe_first_loopback_row(v.p) == 2);
    CHECK(ipv_probe_first_ipv6_loopback(v.p) == ipv_probe_intf_index_invalid());
}

TEST_CASE("the IP view's first loopback follows ip_dispatch's rule", "[refport][ip_view][loopback]") {
    SECTION("a loopback with no address is passed over for the first interface with one") {
        const View v({phys(0, v4(10, 0, 0, 1), 24), loopback_none(1)});
        CHECK(ipv_probe_first_loopback(v.p) == 0);
    }
    SECTION("the first loopback with an address, not the first loopback") {
        const View v({phys(0, v4(10, 0, 0, 1), 24), loopback_none(1), loopback(2, v4(192, 168, 50, 2))});
        CHECK(ipv_probe_first_loopback(v.p) == 2);
    }
    SECTION("a shut-down interface is no candidate") {
        const View v({phys(0, v4(10, 0, 0, 1), 24, kShutdown), phys(1, v4(10, 0, 1, 1), 24)});
        CHECK(ipv_probe_first_loopback(v.p) == 1);
    }
    SECTION("a loopback with an input stream is taken only as a candidate (ip_dispatch.pr.c:8519, :8542)") {
        NetlabRefIpRteRow l = loopback(1, v4(192, 168, 50, 3));
        l.in_strm = 3;
        const View v({phys(0, v4(10, 0, 0, 1), 24), l});
        CHECK(ipv_probe_first_loopback(v.p) == 0);
    }
    SECTION("no address anywhere: interface 0 (inet_first_ipv4_intf_index_get)") {
        // A library GGSN under this product's IP, whose rows are all "Auto Assigned" (finding K180).
        const View v({phys_none(0), loopback_none(1)});
        CHECK(ipv_probe_first_loopback(v.p) == 0);
        CHECK(ipv_probe_first_loopback_row(v.p) == 0);
    }
    SECTION("no interface at all: IPC_INTF_INDEX_INVALID, and no first loopback") {
        const View v({});
        CHECK(ipv_probe_first_loopback(v.p) == ipv_probe_intf_index_invalid());
        CHECK(ipv_probe_first_loopback_row(v.p) == -1);
    }
}

// ---- ip_loopback_address_from_node_id, over the view of a router of this product's IP ----------
namespace {

long long g_target = 0;
unsigned int g_answer = 0;
bool g_asked = false;

// At 1 s, after the router's IP has built its table, asks for the router's loopback address as a
// reference model does (umts_gtp.pr.c:2569).
class Asker final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_ipv_asker";
            d.initial = "init";
            d.states = {{"init", true, "init", "", "init"}, {"wait", false, "", "ask", "ask"}};
            d.transitions = {{"init", "wait", "default", "", "tr_0"}, {"wait", "wait", "", "", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(Binder& b) override {
        b.exec("init", &Asker::init);
        b.exec("ask", &Asker::ask);
    }

private:
    void init() { (void)::op_intrpt_schedule_self(1.0, 0); }
    void ask() {
        if (::op_intrpt_type() != OPC_INTRPT_SELF) return;
        g_answer = ipv_probe_loopback_address(g_target);
        g_asked = true;
    }
};

unsigned int ask_loopback(const std::string& iface_address, const std::string& loopback_address) {
    it::Topology t(NetworkConfig{.seed = 1});
    REQUIRE(t.net().models().add("test_ipv_asker", [] { return std::unique_ptr<Process>(std::make_unique<Asker>()); })
                .has_value());
    netlab::ip::NodeIpConfig r = it::router({it::iface(iface_address, "255.255.255.0")});
    r.loopbacks.front().address = loopback_address;
    r.loopbacks.front().subnet_mask = "255.255.255.255";
    const it::Node& n = t.add("R", r);
    const ObjId caller = *t.net().add_node("caller");
    ModuleAttrs a;
    a.process_model = "test_ipv_asker";
    (void)*t.net().add_module(caller, "asker", ModuleKind::Processor, a);
    g_target = static_cast<long long>(n.node);
    g_answer = 0;
    g_asked = false;
    REQUIRE(t.run(SimTime::from_seconds(2.0), false));
    CHECK(t.net().errors().empty());
    REQUIRE(g_asked);
    return g_answer;
}

}  // namespace

TEST_CASE("ip_loopback_address_from_node_id reads a router's loopback through the view",
          "[refport][ip_view][loopback]") {
    // The loopback is our table's row 1, after the one physical interface. Until 2026-12-30 the
    // view's first loopback was row 0, which is not a loopback, and the answer was IPC_ADDR_INVALID.
    CHECK(ask_loopback("10.0.0.1", "192.168.50.1") == v4(192, 168, 50, 1));
}

TEST_CASE("an Auto Assigned loopback has no address under this product's IP (K180)",
          "[refport][ip_view][loopback][K180]") {
    // The reference's auto-addressing would give both rows addresses and the answer would be the
    // loopback's; ours assigns none (sim/modules/ip/src/iface_plan.cpp), so the view's first
    // loopback is row 0 by ip_dispatch's last rule, which is not a loopback, and the reference's
    // procedure answers IPC_ADDR_INVALID, 254.254.254.254 -- what ends a GGSN's umts_gtp
    // (umts_gtp.pr.c:3378-3428).
    CHECK(ask_loopback("Auto Assigned", "Auto Assigned") == ipv_probe_addr_invalid());
    CHECK(ipv_probe_addr_invalid() == v4(254, 254, 254, 254));
}

// Run by ctest through tests/expect_abort.cmake (netlab_refport_refuses_pr_attr_get_nil_handle).
TEST_CASE("K179 oms_pr_attr_get on a nil handle is refused where the reference would fault",
          "[.k179_pr_attr_get_nil_abort]") {
    Objid m = OPC_OBJID_INVALID;
    // umts_gtp.pr.c:446-449: the head of a discovery that found nothing, then its "module objid".
    (void)::oms_pr_attr_get(nullptr, "module objid", OMSC_PR_OBJID, &m);
    FAIL("oms_pr_attr_get returned for a nil handle");
}
