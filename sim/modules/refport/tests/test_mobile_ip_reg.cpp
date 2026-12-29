// What the reference's mobile_ip_reg_mgr does, past its wait: the bulk import landed it with a
// smoke test only (sim/docs/bulk-import.md), and in every device it completes it never leaves
// that wait, because nothing in this product creates the process that wakes it (finding K162).
// This runs it between two stubs that stand in for what the reference puts around it.
//
// PROVENANCE: ours. What is asserted is the reference's ref/src/mobile_ip_reg_mgr.pr.c (installed
// line numbers of this tree's copy):
//   * "Wait" (:369-397 enter, :399-466 exit): registers itself as "mobile_ip_reg_mgr", and on the
//     first interrupt -- "the remote intrpt from mobile IP manager" -- discovers the node's
//     "mobile_ip_mgr" process and its "udp" module, finds the streams to it
//     (oms_tan_neighbor_streams_find) and opens port 434 with a forced CREATE_PORT
//     (udp_command_v3, `local_port`), ending the run unless `status` is UDPC_IND_SUCCESS;
//   * "To UDP" (:276-359): on a process interrupt, the mobile_ip_reg_ici's fields into a
//     mobile_ip_reg_req or _reply, sent forced to UDP with the command ICI's local and remote
//     port 434 and `rem_addr` = `dest_address`;
//   * "To mobile IP" (:188-266): a packet from UDP back into a mobile_ip_reg_ici, sent to the
//     manager as a process interrupt;
//   * the four "Mobile IP.Registration Traffic" statistics (:459-462 registered; :257-258,
//     :329-330 written).
// The stubs do what the reference's own callers do: mobile_ip/mobile_ip_mgr.pr.c:150-165 (the
// activating interrupt, no ICI), mobile_ip/mobile_ip_mn.pr.c:202-233 (a request's ICI) and
// mobile_ip/mobile_ip_agent.pr.c:181-190 (a reply's ICI, installed for a process interrupt).
//
// Written, it found a gap of the C shim's at once: oms_pr_attr_get refused OMSC_PR_PROHANDLE by
// name, so "process handle" -- which reg_mgr reads at :414 to address the manager, and the stub
// reads as mobile_ip_mgr.pr.c:162 does -- ended the run. src/ref_ip_support.cpp answers it now
// (the record's own handle, which is what utilities/oms/oms_pr.ex.c:131-136 stores).
//
// The three formats are declared HERE, from the reference's mobile_ip/mobile_ip_reg_req.pk.m,
// mobile_ip_reg_reply.pk.m and mobile_ip_reg_ici.ic.m, because the product registers none of
// them -- part of what K162 records. Field names, types, sizes, set flags and defaults are the
// reference files'; every integer is the plain `integer` type (finding K69), 64-bit ones included.
#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "netlab/packet/format.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"
#include "netlab/udp/formats.hpp"

extern "C" {
#include "opnet.h"
#include "oms_pr.h"
}

using namespace netlab;           // NOLINT(google-build-using-namespace)
using namespace netlab::process;  // NOLINT(google-build-using-namespace)

namespace {

// mobile_ip_support.h:29 and :63-66; udp_api.h:33 and :39.
constexpr int kRegPort = 434;
constexpr int kRegReq = 0, kRegReply = 1;
constexpr int kCreatePort = 1, kIndSuccess = 1;

// 192.168.10.5 home address, 192.168.10.1 home agent, 10.20.0.1 the foreign agent: two of the
// three above 2^31, as a 32-bit IpT_Address carried in an `integer` field is.
constexpr std::uint32_t kHome = 0xc0a80a05, kHa = 0xc0a80a01, kFa = 0x0a140001;

struct UdpSeen {
    std::string format;
    int rem_addr = -1, rem_port = -1, local_port = -1;
    std::vector<std::pair<std::string, int>> fields;  // as read back with op_pk_nfd_get
    long total_bits = -1;
};
struct MgrSeen {
    int reg_type = -1;
    int home_address = -1, home_agent = -1, care_of_address = -1, lifetime_req = -1, s = -1;
    int lifetime_grant = -1, extension = -1, reply_code = -1, identification = -1;
};
struct Seen {
    int create_port_codes = 0;
    int create_port_local = -1;
    std::vector<UdpSeen> to_udp;
    std::vector<MgrSeen> to_mgr;
    int mgr_found_reg = 0;
};
Seen g;

int get_int(::Ici* ici, const char* name) {
    int v = -7;
    return ::op_ici_attr_get(ici, name, &v) == OPC_COMPCODE_SUCCESS ? v : -9;
}

// Stands in for mobile_ip_mgr: registers under that name at begin-simulation, activates the
// registration manager at 1 s, asks it for a request at 2 s and a reply at 3 s, and records the
// ICIs it is handed back.
class MipMgr final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_mip_mgr";
            d.initial = "wait";
            d.states = {{"wait", false, "seen", "", ""}};
            d.transitions = {{"wait", "wait", "", "", "tr_0"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(Binder& b) override { b.exec("seen", &MipMgr::seen); }

private:
    ::Prohandle reg_{};

    void seen() {
        switch (::op_intrpt_type()) {
            case OPC_INTRPT_BEGSIM: {
                const ::Objid self = ::op_id_self();
                (void)::oms_pr_process_register(::op_topo_parent(self), self, ::op_pro_self(), "mobile_ip_mgr");
                for (double t : {1.0, 2.0, 3.0}) (void)::op_intrpt_schedule_self(t, static_cast<int>(t));
                return;
            }
            case OPC_INTRPT_SELF:
                if (::op_intrpt_code() == 1) activate();
                else request(::op_intrpt_code() == 2 ? kRegReq : kRegReply);
                return;
            case OPC_INTRPT_PROCESS: record(::op_intrpt_ici()); return;
            default: return;
        }
    }
    // mobile_ip_mgr.pr.c:150-165.
    void activate() {
        List l;
        ::op_prg_list_init(&l);
        (void)::oms_pr_process_discover(OPC_OBJID_INVALID, &l, "node objid", OMSC_PR_OBJID,
                                        ::op_topo_parent(::op_id_self()), "process name", OMSC_PR_STRING,
                                        "mobile_ip_reg_mgr", OPC_NIL);
        g.mgr_found_reg = ::op_prg_list_size(&l);
        if (g.mgr_found_reg != 1) return;
        auto h = static_cast<OmsT_Pr_Handle>(::op_prg_list_remove(&l, OPC_LISTPOS_HEAD));
        (void)::oms_pr_attr_get(h, "process handle", OMSC_PR_PROHANDLE, &reg_);
        (void)::op_intrpt_schedule_process(reg_, ::op_sim_time(), 0);
    }
    // mobile_ip_mn.pr.c:202-233 (a request through a foreign agent) and the agent's reply, which
    // reg_mgr reads as lifetime_grant, dest_address and reply_code (mobile_ip_reg_mgr.pr.c:305-307).
    void request(int type) {
        ::Ici* ici = ::op_ici_create("mobile_ip_reg_ici");
        REQUIRE(ici != nullptr);
        (void)::op_ici_attr_set(ici, "reg_type", type);
        (void)::op_ici_attr_set(ici, "home_address", kHome);
        (void)::op_ici_attr_set(ici, "home_agent", kHa);
        (void)::op_ici_attr_set(ici, "dest_address", kFa);
        if (type == kRegReq) {
            (void)::op_ici_attr_set(ici, "identification", 7);
            (void)::op_ici_attr_set(ici, "lifetime_req", 1800);
            (void)::op_ici_attr_set(ici, "s", 1);
            (void)::op_ici_attr_set(ici, "care_of_address", kFa);
        } else {
            (void)::op_ici_attr_set(ici, "identification", 8);
            (void)::op_ici_attr_set(ici, "lifetime_grant", 900);
            (void)::op_ici_attr_set(ici, "reply_code", 0);
        }
        ::op_ici_install(ici);
        (void)::op_intrpt_schedule_process(reg_, ::op_sim_time(), 0);
        ::op_ici_install(OPC_NIL);
    }
    // The ICI of a process interrupt is the receiver's to destroy, as mobile_ip_mn.pr.c:1501 and
    // :1577 do with the one reg_mgr hands on.
    void record(::Ici* ici) {
        MgrSeen m;
        if (ici != OPC_NIL) {
            m.reg_type = get_int(ici, "reg_type");
            m.home_address = get_int(ici, "home_address");
            m.home_agent = get_int(ici, "home_agent");
            m.identification = get_int(ici, "identification");
            if (m.reg_type == kRegReq) {
                m.care_of_address = get_int(ici, "care_of_address");
                m.lifetime_req = get_int(ici, "lifetime_req");
                m.s = get_int(ici, "s");
            } else {
                m.lifetime_grant = get_int(ici, "lifetime_grant");
                m.extension = get_int(ici, "extension");
                m.reply_code = get_int(ici, "reply_code");
            }
        }
        g.to_mgr.push_back(m);
        if (ici != OPC_NIL) ::op_ici_destroy(ici);
    }
};

// Stands in for udp: registers with protocol "udp" and its module, answers CREATE_PORT with
// success, records each packet it is sent with the command ICI's ports and address, and sends
// the packet straight back, as if the peer's UDP had delivered it to port 434.
class Udp final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_mip_udp";
            d.initial = "wait";
            d.states = {{"wait", false, "seen", "", ""}};
            d.transitions = {{"wait", "wait", "", "", "tr_0"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(Binder& b) override { b.exec("seen", &Udp::seen); }

private:
    void seen() {
        switch (::op_intrpt_type()) {
            case OPC_INTRPT_BEGSIM: {
                const ::Objid self = ::op_id_self();
                OmsT_Pr_Handle h = ::oms_pr_process_register(::op_topo_parent(self), self, ::op_pro_self(), "udp");
                REQUIRE(h != nullptr);
                REQUIRE(::oms_pr_attr_set(h, "protocol", OMSC_PR_STRING, "udp", "module objid", OMSC_PR_OBJID, self,
                                          OPC_NIL) == OPC_COMPCODE_SUCCESS);
                return;
            }
            case OPC_INTRPT_REMOTE: {
                if (::op_intrpt_code() != kCreatePort) return;
                ++g.create_port_codes;
                ::Ici* ici = ::op_intrpt_ici();
                if (ici == OPC_NIL) return;
                g.create_port_local = get_int(ici, "local_port");
                (void)::op_ici_attr_set(ici, "status", kIndSuccess);
                return;
            }
            case OPC_INTRPT_STRM: {
                Packet* pk = ::op_pk_get(::op_intrpt_strm());
                if (pk == OPC_NIL) return;
                UdpSeen u;
                char fmt[128] = {0};
                ::op_pk_format(pk, fmt);
                u.format = fmt;
                if (::Ici* ici = ::op_intrpt_ici(); ici != OPC_NIL) {
                    u.rem_addr = get_int(ici, "rem_addr");
                    u.rem_port = get_int(ici, "rem_port");
                    u.local_port = get_int(ici, "local_port");
                }
                const std::vector<const char*> names =
                    u.format == "mobile_ip_reg_req"
                        ? std::vector<const char*>{"Care-of Address", "Lifetime", "S", "Identification", "Home Address",
                                                   "Home Agent", "Extension"}
                        : std::vector<const char*>{"Code", "Lifetime", "Identification", "Home Address", "Home Agent",
                                                   "Extension"};
                for (const char* n : names) {
                    int v = -7;
                    (void)::op_pk_nfd_access(pk, n, &v);
                    u.fields.emplace_back(n, v);
                }
                u.total_bits = static_cast<long>(::op_pk_total_size_get(pk));
                g.to_udp.push_back(u);
                ::op_pk_send(pk, 0);
                return;
            }
            default: return;
        }
    }
};

packet::FormatDef reg_ici() {
    packet::FormatDef d;
    d.name = "mobile_ip_reg_ici";
    for (const char* n : {"home_address", "home_agent", "care_of_address", "s", "b", "d", "reg_type", "lifetime_req",
                          "lifetime_grant", "dest_address", "identification", "reply_code", "extension"})
        d.fields.push_back(packet::FieldDef::int_(n, 0, -1));
    return d;
}

// The packets' fields in the files' order; `Extension` alone is declared set, with 0.
packet::FormatDef reg_pk(bool request) {
    using packet::FieldDef;
    packet::FormatDef d;
    d.name = request ? "mobile_ip_reg_req" : "mobile_ip_reg_reply";
    FieldDef ext = FieldDef::int_("Extension", 64, 0);
    ext.initially_set = true;
    if (request)
        d.fields = {FieldDef::int_("Type", 8),          FieldDef::int_("S", 1),
                    FieldDef::int_("B", 1),             FieldDef::int_("D", 6),
                    FieldDef::int_("Lifetime", 16),     FieldDef::int_("Home Address", 32),
                    FieldDef::int_("Home Agent", 32),   FieldDef::int_("Care-of Address", 32),
                    FieldDef::int_("Identification", 64), ext};
    else
        d.fields = {FieldDef::int_("Type", 8),        FieldDef::int_("Code", 8),
                    FieldDef::int_("Lifetime", 16),   FieldDef::int_("Home Address", 32),
                    FieldDef::int_("Home Agent", 32), FieldDef::int_("Identification", 64),
                    ext};
    d.unset_fields_are_free = true;
    d.integers_hold_any_value = true;
    d.integer_types_stated = true;
    return d;
}

struct Run {
    std::vector<std::string> errors;
    bool ended = false;
    std::string reg_state;
    std::vector<std::pair<std::string, std::vector<double>>> stats;  // reg_mgr's, by name
};

Run run() {
    g = Seen{};
    Run out;
    Network net({.seed = 1});
    REQUIRE(refport::register_ref_models(net.models()).has_value());
    REQUIRE(net.models().add("test_mip_mgr", [] { return std::unique_ptr<Process>(std::make_unique<MipMgr>()); }));
    REQUIRE(net.models().add("test_mip_udp", [] { return std::unique_ptr<Process>(std::make_unique<Udp>()); }));
    REQUIRE(net.formats().add_shared(udp::formats::udp_command_v3()));
    REQUIRE(net.formats().add_shared(reg_ici()));
    REQUIRE(net.formats().add_shared(reg_pk(true)));
    REQUIRE(net.formats().add_shared(reg_pk(false)));
    const ObjId node = *net.add_node("mn", 0);
    const auto add = [&](const char* name, const char* model) {
        ModuleAttrs a;
        a.process_model = model;
        return *net.add_module(node, name, ModuleKind::Processor, a);
    };
    const ObjId reg = add("mip_reg", "mobile_ip_reg_mgr");
    (void)add("mip_mgr", "test_mip_mgr");
    const ObjId u = add("udp", "test_mip_udp");
    REQUIRE(net.add_stream(reg, u, StreamAttrs{.src_index = 0, .dest_index = 0}).has_value());
    REQUIRE(net.add_stream(u, reg, StreamAttrs{.src_index = 0, .dest_index = 0}).has_value());
    (void)net.run_until(SimTime::from_seconds(5.0), false);
    for (const auto& e : net.errors()) out.errors.push_back(e.message);
    out.ended = net.sim_ended();
    if (ProcessorModule* m = net.module(reg)) {
        if (Process* p = m->process(m->root())) out.reg_state = std::string(p->engine().state_name());
        for (const auto& st : m->stats()) {
            std::vector<double> v;
            for (const auto& sm : st.samples) v.push_back(sm.value);
            out.stats.emplace_back(st.name, v);
        }
    }
    return out;
}

std::vector<double> stat(const Run& r, const std::string& name) {
    for (const auto& [n, v] : r.stats)
        if (n == name) return v;
    return {};
}

int as_int(std::uint32_t a) { return static_cast<int>(a); }

}  // namespace

TEST_CASE("mobile_ip_reg_mgr, woken by a mobile IP manager, relays a registration request and reply both ways",
          "[refport][bulk][mobile_ip][K162]") {
    const Run r = run();
    INFO("errors: " << r.errors.size() << (r.errors.empty() ? std::string() : " first: " + r.errors.front()));
    CHECK(r.errors.empty());
    CHECK_FALSE(r.ended);  // neither "Error opening UDP port 434!" nor an unknown format or ICI value
    CHECK(r.reg_state == "Idle");

    // Woken once, it found the manager's record of it, and opened port 434 with one forced command.
    CHECK(g.mgr_found_reg == 1);
    CHECK(g.create_port_codes == 1);
    CHECK(g.create_port_local == kRegPort);

    // Two packets to UDP, each to port 434 of `dest_address`, from port 434.
    REQUIRE(g.to_udp.size() == 2);
    const UdpSeen& req = g.to_udp[0];
    CHECK(req.format == "mobile_ip_reg_req");
    CHECK(req.rem_addr == as_int(kFa));
    CHECK(req.rem_port == kRegPort);
    CHECK(req.local_port == kRegPort);
    CHECK(req.fields == std::vector<std::pair<std::string, int>>{{"Care-of Address", as_int(kFa)},
                                                                  {"Lifetime", 1800},
                                                                  {"S", 1},
                                                                  {"Identification", 7},
                                                                  {"Home Address", as_int(kHome)},
                                                                  {"Home Agent", as_int(kHa)},
                                                                  {"Extension", 0}});
    // Only set fields weigh (finding K73): Care-of 32, Lifetime 16, S 1, Identification 64, the two
    // addresses 64, and Extension's declared-set 64. Type, B and D are never written.
    CHECK(req.total_bits == 241);
    const UdpSeen& rep = g.to_udp[1];
    CHECK(rep.format == "mobile_ip_reg_reply");
    CHECK(rep.rem_addr == as_int(kFa));
    // A reply carries the foreign agent's address in Extension ("Use extension for FA address for
    // now", mobile_ip_reg_mgr.pr.c:224) and leaves Type unwritten.
    CHECK(rep.fields == std::vector<std::pair<std::string, int>>{{"Code", 0},
                                                                  {"Lifetime", 900},
                                                                  {"Identification", 8},
                                                                  {"Home Address", as_int(kHome)},
                                                                  {"Home Agent", as_int(kHa)},
                                                                  {"Extension", as_int(kFa)}});
    CHECK(rep.total_bits == 216);

    // Each, delivered back from UDP, reaches the manager as the ICI it began as.
    REQUIRE(g.to_mgr.size() == 2);
    const MgrSeen& mreq = g.to_mgr[0];
    CHECK(mreq.reg_type == kRegReq);
    CHECK(mreq.home_address == as_int(kHome));
    CHECK(mreq.home_agent == as_int(kHa));
    CHECK(mreq.care_of_address == as_int(kFa));
    CHECK(mreq.lifetime_req == 1800);
    CHECK(mreq.s == 1);
    CHECK(mreq.identification == 7);
    const MgrSeen& mrep = g.to_mgr[1];
    CHECK(mrep.reg_type == kRegReply);
    CHECK(mrep.home_address == as_int(kHome));
    CHECK(mrep.home_agent == as_int(kHa));
    CHECK(mrep.lifetime_grant == 900);
    CHECK(mrep.extension == as_int(kFa));
    CHECK(mrep.reply_code == 0);
    CHECK(mrep.identification == 8);

    // The statistics. Sent bits are written BEFORE the two addresses are set
    // (mobile_ip_reg_mgr.pr.c:329-330, then :338-339), so each send counts 64 bits fewer than the
    // packet that leaves; received bits are the whole packet.
    CHECK(stat(r, "Mobile IP.Registration Traffic Sent (packets)") == std::vector<double>{1.0, 1.0});
    CHECK(stat(r, "Mobile IP.Registration Traffic Sent (bits)") == std::vector<double>{177.0, 152.0});
    CHECK(stat(r, "Mobile IP.Registration Traffic Received (packets)") == std::vector<double>{1.0, 1.0});
    CHECK(stat(r, "Mobile IP.Registration Traffic Received (bits)") == std::vector<double>{241.0, 216.0});
}
