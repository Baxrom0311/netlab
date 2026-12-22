// An installed ICI arrives as the SENDER'S OBJECT (finding K58).
//
// PROVENANCE: ours. What is asserted is what the reference's models rely on:
// sim/tools/opnet/census/ici_identity.py counts 149 sites in 63 of the 555 sources where a
// receiver destroys what op_intrpt_ici () answered and 173 in 23 where it writes an attribute of
// it for somebody else to read; ip/ip_encap_v4.pr.c:429-435 and :491 are the pair compiled here.
//
// The handlers run on kernel threads: they record and never assert.

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <tuple>
#include <vector>

#include "netlab/process/models.hpp"
#include "netlab/process/module.hpp"

extern "C" {
#include "opnet.h"
std::size_t netlab_refport_live_ici_blocks(void);
}

using namespace netlab;           // NOLINT(google-build-using-namespace)
using namespace netlab::process;  // NOLINT(google-build-using-namespace)

namespace {

constexpr int kScheduled = 7;
constexpr int kForced = 8;

// What to do that is only legal in one partition, and what is refused across two.
enum class Extra { None, ReceiverDestroys, ReceiverWrites, SenderWritesInFlight };

struct Seen {
    // tx
    const void* scheduled_block = nullptr;
    const void* packet_block = nullptr;
    const void* forced_block = nullptr;
    int forced_rc = -1;
    int forced_answer = -1;      // read by the sender, through its own pointer, after the call
    int scheduled_answer = -1;   // read by the sender at t = 3, after the receiver wrote it at t = 2
    // rx
    const void* scheduled_seen = nullptr;
    const void* packet_seen = nullptr;
    const void* forced_seen = nullptr;
    int scheduled_n = -1;
    int packet_n = -1;
    int forced_n = -1;
    std::size_t live_at_end = 0;
    bool operator==(const Seen&) const = default;
};
Seen g;
Extra g_extra = Extra::None;
bool g_one_partition = true;
Objid g_rx = OPC_OBJID_INVALID;
::Ici* g_kept = OPC_NIL;  // the scheduled ICI, when the receiver does not destroy it

class Tx final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_ici_tx";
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
        (void)op_intrpt_schedule_self(1.0, 1);
        (void)op_intrpt_schedule_self(3.0, 3);
    }
    void run() {
        if (op_intrpt_type() != OPC_INTRPT_SELF) return;
        if (op_intrpt_code() == 3) {
            // The receiver wrote `answer` at t = 2. Only meaningful when it did not destroy it.
            if (g_kept != OPC_NIL) {
                (void)op_ici_attr_get_int32(g_kept, "answer", &g.scheduled_answer);
                op_ici_destroy(g_kept);
                g_kept = OPC_NIL;
            }
            g.live_at_end = netlab_refport_live_ici_blocks();
            return;
        }
        // (1) an ICI on a scheduled interrupt, created per interrupt and left to the receiver:
        //     the shape of ip_encap_v4.pr.c:429-435.
        ::Ici* a = op_ici_create("test_ici_fmt");
        (void)op_ici_attr_set_int32(a, "n", 5);
        (void)op_ici_install(a);
        (void)op_intrpt_schedule_remote(op_sim_time() + 1.0, kScheduled, g_rx);
        (void)op_ici_install(OPC_NIL);
        g.scheduled_block = a;
        if (g_extra != Extra::ReceiverDestroys) g_kept = a;
        // Written AFTER the interrupt was scheduled and before it is delivered: the receiver of
        // the sender's object reads this value. Across partitions it is refused by name.
        if (g_one_partition || g_extra == Extra::SenderWritesInFlight) (void)op_ici_attr_set_int32(a, "n", 6);

        // (2) an ICI a packet carries: "a free-standing object the packet merely points at".
        ::Ici* b = op_ici_create("test_ici_fmt");
        (void)op_ici_attr_set_int32(b, "n", 11);
        Packet* pk = op_pk_create(64);
        (void)op_pk_ici_set(pk, b);
        (void)op_pk_send(pk, 0);
        g.packet_block = b;
        if (!g_one_partition) op_ici_destroy(b);  // the receiver cannot: it has the snapshot

        // (3) a forced interrupt: the receiver answers INTO the sender's ICI and the sender reads
        //     it when the call returns. Not possible across partitions at all.
        if (g_one_partition) {
            ::Ici* c = op_ici_create("test_ici_fmt");
            (void)op_ici_attr_set_int32(c, "n", 21);
            (void)op_ici_install(c);
            g.forced_rc = op_intrpt_force_remote(kForced, g_rx) == OPC_COMPCODE_SUCCESS ? 1 : 0;
            (void)op_ici_install(OPC_NIL);
            (void)op_ici_attr_get_int32(c, "answer", &g.forced_answer);
            g.forced_block = c;
            op_ici_destroy(c);
        }
    }
};

class Rx final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_ici_rx";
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
        const int type = op_intrpt_type();
        if (type == OPC_INTRPT_REMOTE && op_intrpt_code() == kScheduled) {
            ::Ici* i = op_intrpt_ici();
            g.scheduled_seen = i;
            if (i == OPC_NIL) return;
            (void)op_ici_attr_get_int32(i, "n", &g.scheduled_n);
            if (g_extra == Extra::ReceiverWrites || g_one_partition) (void)op_ici_attr_set_int32(i, "answer", 77);
            if (g_extra == Extra::ReceiverDestroys) op_ici_destroy(i);
        } else if (type == OPC_INTRPT_REMOTE && op_intrpt_code() == kForced) {
            ::Ici* i = op_intrpt_ici();
            g.forced_seen = i;
            if (i == OPC_NIL) return;
            (void)op_ici_attr_get_int32(i, "n", &g.forced_n);
            (void)op_ici_attr_set_int32(i, "answer", 42);
        } else if (type == OPC_INTRPT_STRM) {
            Packet* pk = op_pk_get(op_intrpt_strm());
            if (pk == OPC_NIL) return;
            ::Ici* i = op_pk_ici_get(pk);
            g.packet_seen = i;
            if (i != OPC_NIL) {
                (void)op_ici_attr_get_int32(i, "n", &g.packet_n);
                // ip_encap_v4's DECAP does exactly this (:755 then :781).
                if (g_one_partition) op_ici_destroy(i);
            }
            op_pk_destroy(pk);
        }
    }
};

struct Ran {
    Seen seen;
    std::vector<std::string> errors;
};

Ran run(std::uint32_t partitions, std::uint32_t threads, Extra extra) {
    g = Seen{};
    g_extra = extra;
    g_one_partition = partitions == 1;
    g_kept = OPC_NIL;
    const std::size_t before = netlab_refport_live_ici_blocks();
    Network net({.seed = 1, .partitions = partitions, .threads = threads});
    REQUIRE(net.models().add("test_ici_tx", [] { return std::unique_ptr<Process>(std::make_unique<Tx>()); }));
    REQUIRE(net.models().add("test_ici_rx", [] { return std::unique_ptr<Process>(std::make_unique<Rx>()); }));
    REQUIRE(net.formats().add(packet::FormatDef{
        "test_ici_fmt", {packet::FieldDef::int_("n", 32), packet::FieldDef::int_("answer", 32, std::int64_t{0})}}));
    const ObjId n0 = *net.add_node("n0", 0);
    const ObjId n1 = *net.add_node("n1", static_cast<kernel::PartitionId>(partitions - 1));
    ModuleAttrs a;
    a.process_model = "test_ici_tx";
    const ObjId tx = *net.add_module(n0, "tx", ModuleKind::Processor, a);
    a.process_model = "test_ici_rx";
    const ObjId rx = *net.add_module(n1, "rx", ModuleKind::Processor, a);
    g_rx = static_cast<Objid>(rx);
    StreamAttrs s;
    s.delay = SimTime::from_seconds(0.5);
    REQUIRE(net.add_stream(tx, rx, s));
    REQUIRE(net.run_until(SimTime::from_seconds(5.0)));
    Ran r;
    r.seen = g;
    r.seen.live_at_end -= before;
    for (const auto& e : net.errors()) r.errors.push_back(e.message);
    return r;
}

}  // namespace

TEST_CASE("an installed ICI reaches its receiver as the sender's own object", "[refport][ici][k58]") {
    const Ran r = run(1, 1, Extra::ReceiverDestroys);
    CHECK(r.errors.empty());
    // The very pointer op_ici_create returned, on a scheduled interrupt, in a packet and on a
    // forced interrupt.
    REQUIRE(r.seen.scheduled_block != nullptr);
    CHECK(r.seen.scheduled_seen == r.seen.scheduled_block);
    CHECK(r.seen.packet_seen == r.seen.packet_block);
    CHECK(r.seen.forced_seen == r.seen.forced_block);
    // It is the object, not a snapshot: the value written after scheduling is the one read.
    CHECK(r.seen.scheduled_n == 6);
    CHECK(r.seen.packet_n == 11);
    CHECK(r.seen.forced_n == 21);
    // The sender reads what the receiver wrote, through the pointer it kept.
    CHECK(r.seen.forced_rc == 1);
    CHECK(r.seen.forced_answer == 42);
    // And the receiver's destroy destroyed the sender's block: three were created, none is left.
    // Until K58 the two the receiver destroys stayed allocated for the length of the process.
    CHECK(r.seen.live_at_end == 0);
}

TEST_CASE("a receiver's answer on a scheduled interrupt is read by the sender later", "[refport][ici][k58]") {
    const Ran r = run(1, 1, Extra::ReceiverWrites);
    CHECK(r.errors.empty());
    CHECK(r.seen.scheduled_seen == r.seen.scheduled_block);
    CHECK(r.seen.scheduled_answer == 77);
    CHECK(r.seen.live_at_end == 0);
}

TEST_CASE("across partitions an ICI arrives as what was sent, and identically for every thread count",
          "[refport][ici][k58][determinism]") {
    // A copy that leaves its partition is severed from the object: the receiver reads it, and
    // neither writes nor destroys through it (the three cases below). What it reads does not
    // depend on the thread count.
    const Ran one = run(2, 1, Extra::None);
    CHECK(one.errors.empty());
    CHECK(one.seen.scheduled_seen != nullptr);
    CHECK(one.seen.scheduled_seen != one.seen.scheduled_block);
    CHECK(one.seen.scheduled_n == 5);
    CHECK(one.seen.packet_n == 11);
    CHECK(one.seen.scheduled_answer == 0);  // nobody wrote it
    CHECK(one.seen.live_at_end == 0);
    for (std::uint32_t threads : {2u, 4u}) {
        INFO("threads " << threads);
        const Ran more = run(2, threads, Extra::None);
        CHECK(more.errors.empty());
        // Pointers differ from run to run; everything a model can read must not.
        CHECK(std::tuple(more.seen.scheduled_n, more.seen.packet_n, more.seen.scheduled_answer, more.seen.live_at_end) ==
              std::tuple(one.seen.scheduled_n, one.seen.packet_n, one.seen.scheduled_answer, one.seen.live_at_end));
    }
}

// Each of these is run as a child by ctest (tests/expect_abort.cmake): the refusal is an abort
// that names the procedure.
TEST_CASE("K58 destroying an ICI that arrived from another partition is refused by name", "[.ici_destroy_abort]") {
    (void)run(2, 1, Extra::ReceiverDestroys);
    FAIL("the cross-partition destroy returned");
}
TEST_CASE("K58 writing an ICI that arrived from another partition is refused by name", "[.ici_write_abort]") {
    (void)run(2, 1, Extra::ReceiverWrites);
    FAIL("the cross-partition write returned");
}
TEST_CASE("K58 writing an ICI while a copy is on its way to another partition is refused by name",
          "[.ici_in_flight_abort]") {
    (void)run(2, 1, Extra::SenderWritesInFlight);
    FAIL("the write behind a copy in flight returned");
}
