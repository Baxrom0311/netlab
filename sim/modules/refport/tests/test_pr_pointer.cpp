// OMSC_PR_POINTER in the process registry (finding K49), through the C procedures the reference's
// code calls. PROVENANCE: ours. The shape is the reference's own: a process publishes the address
// of something it owns (ip/ip_dispatch.pr.c:766 publishes `&module_data`), another discovers the
// record and dereferences what it reads (rip/rip_v3.pr.c:3534-3553, scoped to its own node;
// ip/ip_auto_addr_sup_v4.ex.c:786-1142, scoped to nothing).
//
// The rule under test is the one in netlab/process/kp.hpp: the caller and the record's node must
// be in one partition. Same node => always; other node => only when placed together; and the
// refusal is an abort in the procedure's own name, never a different answer.
#include <catch2/catch_test_macros.hpp>

#include <atomic>

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"

extern "C" {
#include "opnet.h"
#include "oms_pr.h"
#include "ip_higher_layer_proto_reg_sup.h"
}

using namespace netlab;
using namespace netlab::process;

namespace {

struct Seen {
    long sum_first = -1, sum_second = -1;  // the cells in scope, read at 1 ms and again at 2 ms
    int records = -1;                      // how many records the discovery returned
    int wrong_type = -1;                   // oms_pr_attr_get of the pointer AS A NUMBER: must fail
    int scalar_as_pointer = -1;            // and of a string attribute AS A POINTER: must fail
    int missing = -1;                      // a name nobody published
    bool same(const Seen& o) const {
        return sum_first == o.sum_first && sum_second == o.sum_second && records == o.records &&
               wrong_type == o.wrong_type && scalar_as_pointer == o.scalar_as_pointer && missing == o.missing;
    }
};

std::vector<Seen>* g_seen = nullptr;
std::vector<ObjId>* g_modules = nullptr;
bool g_whole_network = false;  // discover with no node filter, as ip_auto_addr_sup_v4.ex.c:786 does

// Publishes `&cell_` at begin-simulation; at 1 ms and 2 ms reads every cell in scope through the
// registry and, the first time, adds one to each -- a WRITE through the pointer, which is what
// tcp_api.ex.c:95 sets up for "Local Port" (the application increments TCP's own counter).
class Peer final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_ptr_peer";
            d.initial = "publish";
            d.states = {{"publish", true, "publish", "", "register and publish"}, {"wait", false, "", "read", "read"}};
            d.transitions = {{"publish", "wait", "default", "", "tr_0"}, {"wait", "wait", "", "", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(Binder& b) override {
        b.exec("publish", &Peer::publish);
        b.exec("read", &Peer::read);
    }

private:
    std::size_t index() const {
        const Objid self = ::op_id_self();
        std::size_t i = 0;
        for (; i < g_modules->size(); ++i)
            if (static_cast<Objid>((*g_modules)[i]) == self) break;
        return i;
    }
    void publish() {
        cell_ = 100 + static_cast<long>(index());
        const Objid self = ::op_id_self();
        OmsT_Pr_Handle h = ::oms_pr_process_register(::op_topo_parent(self), self, ::op_pro_self(), "ptr_peer");
        REQUIRE(h != nullptr);
        REQUIRE(::oms_pr_attr_set(h, "protocol", OMSC_PR_STRING, "ptr_peer", "cell", OMSC_PR_POINTER, &cell_,
                                  OPC_NIL) == OPC_COMPCODE_SUCCESS);
        (void)::op_intrpt_schedule_self(0.001, 1);
        (void)::op_intrpt_schedule_self(0.002, 2);
    }
    void read() {
        if (::op_intrpt_type() != OPC_INTRPT_SELF) return;
        Seen& s = (*g_seen)[index()];
        List found;
        ::op_prg_list_init(&found);
        if (g_whole_network) {
            (void)::oms_pr_process_discover(OPC_OBJID_INVALID, &found, "protocol", OMSC_PR_STRING, "ptr_peer", OPC_NIL);
        } else {
            (void)::oms_pr_process_discover(OPC_OBJID_INVALID, &found, "protocol", OMSC_PR_STRING, "ptr_peer",
                                            "node objid", OMSC_PR_OBJID, ::op_topo_parent(::op_id_self()), OPC_NIL);
        }
        const bool first = ::op_intrpt_code() == 1;
        long sum = 0;
        int n = 0;
        while (::op_prg_list_size(&found) > 0) {
            auto h = static_cast<OmsT_Pr_Handle>(::op_prg_list_remove(&found, OPC_LISTPOS_HEAD));
            long* cell = nullptr;
            if (::oms_pr_attr_get(h, "cell", OMSC_PR_POINTER, &cell) == OPC_COMPCODE_SUCCESS && cell != nullptr) {
                sum += *cell;
                if (first) *cell += 1;
            }
            if (first && n == 0) {
                double d = 0;
                void* p = nullptr;
                s.wrong_type = ::oms_pr_attr_get(h, "cell", OMSC_PR_NUMBER, &d) == OPC_COMPCODE_SUCCESS ? 1 : 0;
                s.scalar_as_pointer = ::oms_pr_attr_get(h, "protocol", OMSC_PR_POINTER, &p) == OPC_COMPCODE_SUCCESS ? 1 : 0;
                s.missing = ::oms_pr_attr_get(h, "no such attribute", OMSC_PR_POINTER, &p) == OPC_COMPCODE_SUCCESS ? 1 : 0;
            }
            ++n;
        }
        s.records = n;
        (first ? s.sum_first : s.sum_second) = sum;
    }
    long cell_ = 0;
};

struct Cfg {
    std::uint32_t partitions = 1, threads = 1;
    bool whole_network = false;
    int nodes = 2, per_node = 2;
};

struct Out {
    std::vector<Seen> seen;
    std::vector<std::string> errors;
};

Out run(const Cfg& c) {
    Out o;
    Network net({.seed = 1, .partitions = c.partitions, .threads = c.threads});
    REQUIRE(net.models().add("test_ptr_peer", [] { return std::unique_ptr<Process>(std::make_unique<Peer>()); }).has_value());
    std::vector<ObjId> mods;
    for (int n = 0; n < c.nodes; ++n) {
        const ObjId node = *net.add_node("n" + std::to_string(n),
                                         static_cast<kernel::PartitionId>(static_cast<std::uint32_t>(n) % c.partitions));
        for (int m = 0; m < c.per_node; ++m) {
            ModuleAttrs a;
            a.process_model = "test_ptr_peer";
            mods.push_back(*net.add_module(node, "p" + std::to_string(m), ModuleKind::Processor, a));
        }
    }
    o.seen.assign(mods.size(), Seen{});
    g_seen = &o.seen;
    g_modules = &mods;
    g_whole_network = c.whole_network;
    (void)net.run_until(SimTime::from_seconds(0.01), false);
    for (const auto& e : net.errors()) o.errors.push_back(e.message);
    g_seen = nullptr;
    g_modules = nullptr;
    return o;
}

}  // namespace

TEST_CASE("K49 a pointer published in the registry is read and written through by the same node",
          "[refport][pr][k49]") {
    const Out o = run(Cfg{});
    REQUIRE(o.errors.empty());
    REQUIRE(o.seen.size() == 4);
    // Node 0 holds cells 100 and 101, node 1 holds 102 and 103. The two peers of a node fire at
    // the same instant in module order: the first reads 201 and adds one to each cell, so the
    // second reads 203; a millisecond later both read the cells after both increments, 205.
    CHECK(o.seen[0].sum_first == 201);
    CHECK(o.seen[1].sum_first == 203);
    CHECK(o.seen[0].sum_second == 205);
    CHECK(o.seen[1].sum_second == 205);
    CHECK(o.seen[2].sum_first == 205);
    CHECK(o.seen[3].sum_first == 207);
    CHECK(o.seen[2].sum_second == 209);
    for (const Seen& s : o.seen) {
        CHECK(s.records == 2);            // the node filter: its own two and not the other node's
        CHECK(s.wrong_type == 0);         // a pointer is not a number
        CHECK(s.scalar_as_pointer == 0);  // and a string is not a pointer
        CHECK(s.missing == 0);
    }
}

TEST_CASE("K49 same-node pointer use answers the same in every partitioning and thread count",
          "[refport][pr][k49][determinism]") {
    const Out base = run(Cfg{});
    REQUIRE(base.errors.empty());
    for (auto [parts, threads] : {std::pair{2u, 1u}, std::pair{2u, 2u}, std::pair{2u, 4u}, std::pair{2u, 8u}}) {
        Cfg c;
        c.partitions = parts;
        c.threads = threads;
        const Out r = run(c);
        INFO("partitions " << parts << " threads " << threads);
        CHECK(r.errors.empty());
        REQUIRE(r.seen.size() == base.seen.size());
        for (std::size_t i = 0; i < r.seen.size(); ++i) CHECK(base.seen[i].same(r.seen[i]));
    }
}

TEST_CASE("K49 a pointer is read across nodes when the nodes share a partition", "[refport][pr][k49]") {
    // The whole-network discovery of ip_auto_addr_sup_v4.ex.c:786. One partition: all four peers
    // run one after another in a fixed order, so every sum is determined.
    Cfg c;
    c.whole_network = true;
    const Out o = run(c);
    REQUIRE(o.errors.empty());
    REQUIRE(o.seen.size() == 4);
    for (const Seen& s : o.seen) CHECK(s.records == 4);
    // 100+101+102+103 = 406, and each peer in turn adds one to all four cells.
    CHECK(o.seen[0].sum_first == 406);
    CHECK(o.seen[1].sum_first == 410);
    CHECK(o.seen[2].sum_first == 414);
    CHECK(o.seen[3].sum_first == 418);
    for (const Seen& s : o.seen) CHECK(s.sum_second == 422);
    // More threads than partitions changes nothing: one partition is one thread's work.
    c.threads = 4;
    const Out t = run(c);
    for (std::size_t i = 0; i < o.seen.size(); ++i) CHECK(o.seen[i].same(t.seen[i]));
}

// Hidden: it ends in an abort, on purpose. The same whole-network read with the two nodes in two
// partitions is two threads reading and writing one `long` with nothing ordering them. There is
// no deterministic answer to give, so none is given: the procedure refuses in its own name. Run
// by the ctest entry netlab_refport_pr_pointer_cross_partition.
TEST_CASE("K49 a pointer read from another partition is refused by name", "[.pr_pointer_abort]") {
    Cfg c;
    c.whole_network = true;
    c.partitions = 2;
    (void)run(c);
    FAIL("the cross-partition read returned");
}

// Finding K50's other refusal, reached through the procedure itself: reference code writing an
// attribute of an object that lives in another partition (tr/tr_addr_resolve_sup.ex.c:304 does it
// to every MAC of a ring). Inside one partition the write lands; across two it is refused.
namespace {
ObjId g_target = kInvalidObjId;
int g_write_rc = -1;

class Writer final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_attr_writer";
            d.initial = "write";
            d.states = {{"write", true, "write", "", "write a neighbour's attribute"}, {"idle", false, "", "", ""}};
            d.transitions = {{"write", "idle", "default", "", "tr_0"}, {"idle", "idle", "", "", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(Binder& b) override { b.exec("write", &Writer::write); }

private:
    void write() {
        if (static_cast<Objid>(g_target) == ::op_id_self()) return;
        g_write_rc = ::op_ima_obj_attr_set(static_cast<Objid>(g_target), "Ring ID", 7) == OPC_COMPCODE_SUCCESS ? 1 : 0;
    }
};

std::int64_t run_writer(std::uint32_t partitions) {
    Network net({.seed = 1, .partitions = partitions, .threads = 1});
    REQUIRE(net.models().add("test_attr_writer", [] { return std::unique_ptr<Process>(std::make_unique<Writer>()); }).has_value());
    ModuleAttrs a;
    a.process_model = "test_attr_writer";
    const ObjId n0 = *net.add_node("n0", 0);
    const ObjId n1 = *net.add_node("n1", static_cast<kernel::PartitionId>(partitions - 1));
    const ObjId target = *net.add_module(n0, "target", ModuleKind::Processor, a);
    (void)*net.add_module(n1, "writer", ModuleKind::Processor, a);
    net.set_attr(target, "Ring ID", AttrValue{std::int64_t{-2}});
    g_target = target;
    g_write_rc = -1;
    (void)net.run_until(SimTime::from_seconds(0.01), false);
    g_target = kInvalidObjId;
    auto v = net.attr(target, "Ring ID");
    REQUIRE(v.has_value());
    return std::get<std::int64_t>(*v);
}
}  // namespace

TEST_CASE("K50 reference code may write another node's attribute inside one partition", "[refport][pr][k50]") {
    CHECK(run_writer(1) == 7);
    CHECK(g_write_rc == 1);
}

TEST_CASE("K50 an attribute write into another partition is refused by name", "[.attr_write_abort]") {
    (void)run_writer(2);
    FAIL("the cross-partition write returned");
}

// ---- finding K50: the cross-partition READ -----------------------------------------------------
//
// A read of another partition's object is allowed while nobody has written the object's
// attributes during the run, and the two exclude each other for the whole run whichever comes
// first (Network::note_foreign_read / note_runtime_write). The owner here writes ITS OWN
// attribute, which the write rule above never refused.
namespace {
ObjId g_owner = kInvalidObjId;
double g_write_at = -1.0;
double g_read_at = -1.0;
std::atomic<std::int64_t> g_read_value{-1};

class ReadWrite final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_attr_read_write";
            d.initial = "init";
            d.states = {{"init", true, "init", "", "schedule the one thing this module does"},
                        {"idle", false, "", "act", "do it"}};
            d.transitions = {{"init", "idle", "default", "", "tr_0"}, {"idle", "idle", "default", "", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(Binder& b) override {
        b.exec("init", &ReadWrite::init);
        b.exec("act", &ReadWrite::act);
    }

private:
    void init() {
        const bool owner = static_cast<Objid>(g_owner) == ::op_id_self();
        const double at = owner ? g_write_at : g_read_at;
        if (at >= 0.0) ::op_intrpt_schedule_self(at, owner ? 1 : 2);
    }
    void act() {
        if (::op_intrpt_type() != OPC_INTRPT_SELF) return;
        if (::op_intrpt_code() == 1) {
            (void)::op_ima_obj_attr_set(::op_id_self(), "Ring ID", 9);
        } else {
            int v = -1;
            (void)::op_ima_obj_attr_get(static_cast<Objid>(g_owner), "Ring ID", &v);
            g_read_value = v;
        }
    }
};

std::int64_t run_read_write(double write_at, double read_at, std::uint32_t partitions, unsigned threads) {
    Network net({.seed = 1, .partitions = partitions, .threads = threads});
    REQUIRE(net.models()
                .add("test_attr_read_write", [] { return std::unique_ptr<Process>(std::make_unique<ReadWrite>()); })
                .has_value());
    ModuleAttrs a;
    a.process_model = "test_attr_read_write";
    const ObjId n0 = *net.add_node("n0", 0);
    const ObjId n1 = *net.add_node("n1", static_cast<kernel::PartitionId>(partitions - 1));
    const ObjId owner = *net.add_module(n0, "owner", ModuleKind::Processor, a);
    (void)*net.add_module(n1, "reader", ModuleKind::Processor, a);
    net.set_attr(owner, "Ring ID", AttrValue{std::int64_t{5}});
    g_owner = owner;
    g_write_at = write_at;
    g_read_at = read_at;
    g_read_value = -1;
    (void)net.run_until(SimTime::from_seconds(10.0), false);
    g_owner = kInvalidObjId;
    return g_read_value;
}
}  // namespace

TEST_CASE("K50 an attribute nobody writes during the run is read from any partition, the same everywhere",
          "[refport][pr][k50]") {
    CHECK(run_read_write(-1.0, 2.0, 1, 1) == 5);
    for (unsigned threads : {1u, 2u, 4u, 8u}) {
        INFO("threads " << threads);
        CHECK(run_read_write(-1.0, 2.0, 2, threads) == 5);
    }
    // Inside one partition a write and a later read are ordered by the event list and both allowed.
    CHECK(run_read_write(1.0, 2.0, 1, 1) == 9);
    CHECK(run_read_write(3.0, 2.0, 1, 1) == 5);
}

TEST_CASE("K50 reading another partition's attribute after it was written during the run is refused",
          "[.attr_read_abort]") {
    (void)run_read_write(1.0, 2.0, 2, 1);
    FAIL("the cross-partition read of a written attribute returned");
}

TEST_CASE("K50 writing an attribute another partition has read during the run is refused",
          "[.attr_write_after_read_abort]") {
    (void)run_read_write(2.0, 1.0, 2, 1);
    FAIL("the write after a cross-partition read returned");
}

// ---- finding K50: the reference's higher-layer protocol table, a C static every partition shares --
namespace {
int g_proto_found = -99;
class ProtoTable final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_proto_table";
            d.initial = "init";
            d.states = {{"init", true, "init", "", "schedule the one thing this module does"},
                        {"idle", false, "", "act", "do it"}};
            d.transitions = {{"init", "idle", "default", "", "tr_0"}, {"idle", "idle", "default", "", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(Binder& b) override {
        b.exec("init", &ProtoTable::init);
        b.exec("act", &ProtoTable::act);
    }

private:
    void init() {
        const bool owner = static_cast<Objid>(g_owner) == ::op_id_self();
        const double at = owner ? g_write_at : g_read_at;
        if (at >= 0.0) ::op_intrpt_schedule_self(at, owner ? 1 : 2);
    }
    void act() {
        if (::op_intrpt_type() != OPC_INTRPT_SELF) return;
        if (::op_intrpt_code() == 1) {
            int id = 77;
            Ip_Higher_Layer_Protocol_Register("k50_proto", &id);
        } else {
            Boolean inet = OPC_FALSE;
            g_proto_found = ::ip_higher_layer_proto_id_find("k50_proto", &inet);
        }
    }
};

// A module in partition 0 registers a protocol at `write_at` (never, when negative); one in the
// last partition looks the label up at `read_at`. Returns what the lookup answered.
int run_proto_table(double write_at, double read_at, std::uint32_t partitions, unsigned threads) {
    Network net({.seed = 1, .partitions = partitions, .threads = threads});
    REQUIRE(net.models()
                .add("test_proto_table", [] { return std::unique_ptr<Process>(std::make_unique<ProtoTable>()); })
                .has_value());
    ModuleAttrs a;
    a.process_model = "test_proto_table";
    const ObjId n0 = *net.add_node("n0", 0);
    const ObjId n1 = *net.add_node("n1", static_cast<kernel::PartitionId>(partitions - 1));
    const ObjId owner = *net.add_module(n0, "owner", ModuleKind::Processor, a);
    (void)*net.add_module(n1, "reader", ModuleKind::Processor, a);
    g_owner = owner;
    g_write_at = write_at;
    g_read_at = read_at;
    g_proto_found = -99;
    (void)net.run_until(SimTime::from_seconds(10.0), false);
    g_owner = kInvalidObjId;
    return g_proto_found;
}
}  // namespace

TEST_CASE("K50 the protocol table nobody registers in is asked from any partition; one partition may do both",
          "[refport][pr][k50]") {
    // Nobody registers: the table is empty for the whole run and every partition gets the same
    // answer, which for a label this product does not know either is the reference's "unspecified".
    const int unknown = run_proto_table(-1.0, 2.0, 1, 1);
    for (unsigned threads : {1u, 2u, 4u, 8u}) {
        INFO("threads " << threads);
        CHECK(run_proto_table(-1.0, 2.0, 2, threads) == unknown);
    }
    // One partition: registration and lookup are ordered by the event list, and both are allowed.
    CHECK(run_proto_table(1.0, 2.0, 1, 1) == 77);
    CHECK(run_proto_table(3.0, 2.0, 1, 1) == unknown);
    CHECK(unknown != 77);
}

TEST_CASE("K50 a lookup in the protocol table from another partition after a registration is refused",
          "[.proto_table_read_abort]") {
    (void)run_proto_table(1.0, 2.0, 2, 1);
    FAIL("the cross-partition lookup in a written protocol table returned");
}

TEST_CASE("K50 a registration in the protocol table another partition has asked is refused",
          "[.proto_table_write_abort]") {
    (void)run_proto_table(2.0, 1.0, 2, 1);
    FAIL("the registration after a cross-partition lookup returned");
}
