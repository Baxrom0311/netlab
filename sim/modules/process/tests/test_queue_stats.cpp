// The two statistics the kernel itself writes for a queue module - finding W51.
//
// MEASURED on the reference install (capture cap124-2026-12-25, scenario copy NLVC2, 20 seeds, the
// `mac` queue of two stations: 40 pairs of series, 3,139,939 `queue size` rows). No model code
// writes either statistic - the MAC's process model registers neither name - and yet every queue
// module carries them:
//
//   `queue.queue size (packets)`  opens `0  0` (a queue HAS a size before anything happens), then
//                                 one row at every insertion and every removal carrying the size
//                                 after it. In all 40 series every row differs from the one before
//                                 it by exactly one packet, and a packet inserted and removed in
//                                 one instant writes two rows at that instant, `1` then `0`
//                                 (649,443 such pairs).
//   `queue.queuing delay (sec)`   opens `0  Undefined`, then one row at each removal carrying the
//                                 time the removed packet spent in the queue. In all 40 pairs the
//                                 instants of the delay rows are exactly the instants at which the
//                                 size went down.
//
// The counts tie the two together, and the scenario's export header gives them for every seed:
// rows(size) = 2 + inserts + removals and rows(delay) = 2 + removals, the 2 being the opening row
// and the export's end-of-vector marker (seed 1415, `self_similar_1`: 81601 = 2 + 40809 + 40790 and
// 40792 = 2 + 40790, with 19 packets still queued at the end). That identity holds in 40 of 40.
//
// The schedule replayed below is the opening of seed 1415's `self_similar_1` series, with its
// instants rounded to the microsecond: two packets that pass straight through, then two that wait.
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "netlab/results/reader.hpp"
#include "testnet.hpp"

using namespace netlab;
using namespace netlab::process;
using namespace netlab::process::kp;
using namespace netlab::process::testing;
using Catch::Approx;

namespace {

constexpr const char* kSize = "queue.queue size (packets)";
constexpr const char* kDelay = "queue.queuing delay (sec)";

struct Row {
    SimTime t;
    double v;
};

std::vector<Row> rows_of(const results::RunReader& r, const std::string& owner, const std::string& name) {
    auto v = r.open_vector(owner, name);
    REQUIRE(v.has_value());
    std::vector<Row> out;
    v->for_each([&](std::int64_t t_ps, double value) { out.push_back(Row{SimTime::from_ps(t_ps), value}); });
    return out;
}

struct TempRun {
    std::filesystem::path dir;
    explicit TempRun(const std::string& tag)
        : dir(std::filesystem::temp_directory_path() / (tag + "_" + std::to_string(::getpid()))) {
        std::filesystem::remove_all(dir);
    }
    ~TempRun() { std::filesystem::remove_all(dir); }
    TempRun(const TempRun&) = delete;
    TempRun& operator=(const TempRun&) = delete;
};

void write_run(const Network& net, const std::filesystem::path& dir) {
    auto w = results::RunWriter::create(dir, results::RunMeta{.run_id = 1, .seed = 1});
    REQUIRE(w);
    REQUIRE(net.write_results(*w));
    REQUIRE(w->close());
}

SimTime us(std::int64_t v) { return SimTime::from_ps(v * 1'000'000); }

// What the queue does at one instant: +1 an insertion at the tail, -1 a removal from the head.
struct Step {
    std::int64_t at_us;
    int op;
};

// Seed 1415, `self_similar_1.mac`, rows 2..9 of the size series.
const std::vector<Step> kCapturedOpening = {
    {477, +1}, {477, -1}, {1533, +1}, {1533, -1}, {1882, +1}, {2474, +1}, {3030, -1}, {3934, -1},
};

// Drives one queue module through `steps` from self interrupts, one interrupt per distinct
// instant, and returns the module. The hooks outlive the call, so they hold their own copy of
// the schedule.
ObjId add_driven_queue(Network& net, const std::string& node, const std::string& model,
                       const std::vector<Step>& steps, Tally& tally, kernel::PartitionId part = 0) {
    auto h = add_scripted(net, model);
    h->on_init = [steps](Process&) {
        std::int64_t last = -1;
        for (const Step& s : steps) {
            if (s.at_us == last) continue;
            last = s.at_us;
            (void)op_intrpt_schedule_self(us(s.at_us), 0);
        }
    };
    h->on_intrpt = [steps, &tally](Process&, const Interrupt& in) {
        if (in.type != IntrptType::Self) return;
        for (const Step& s : steps) {
            if (us(s.at_us) != in.time) continue;
            if (s.op > 0) {
                auto pk = op_pk_create(8192);
                tally.expect(pk.has_value());
                if (pk) tally.expect(op_subq_pk_insert(0, std::move(*pk), OPC_QPOS_TAIL) == OPC_QINS_OK);
            } else {
                auto pk = op_subq_pk_remove(0, OPC_QPOS_HEAD);
                tally.expect(pk.has_value());
                if (pk) (void)op_pk_destroy(*pk);
            }
        }
    };
    return add_proc(net, node, "q", model, part, ModuleKind::Queue);
}

}  // namespace

TEST_CASE("a queue module's size and queuing delay are written by the kernel, as the reference writes them",
          "[stats][queue_stats]") {
    Network net({.seed = 1});
    Tally tally;
    const ObjId q = add_driven_queue(net, "n1", "drv", kCapturedOpening, tally);
    REQUIRE(net.run_until(sec(1.0)));
    REQUIRE(tally.fails() == 0);

    TempRun run("netlab_proc_queue_stats");
    write_run(net, run.dir);
    auto rr = results::RunReader::open(run.dir);
    REQUIRE(rr.has_value());

    // The size: the opening row is the NUMBER 0, then one row per insertion and per removal.
    const auto size = rows_of(*rr, "n1.q", kSize);
    const std::vector<std::pair<std::int64_t, double>> want_size = {
        {0, 0}, {477, 1}, {477, 0}, {1533, 1}, {1533, 0}, {1882, 1}, {2474, 2}, {3030, 1}, {3934, 0},
    };
    REQUIRE(size.size() == want_size.size());
    for (std::size_t i = 0; i < size.size(); ++i) {
        INFO("size row " << i);
        CHECK(size[i].t == us(want_size[i].first));
        CHECK(size[i].v == want_size[i].second);
    }

    // The delay: the opening row has no value, then one row per removal at the removal's instant.
    const auto delay = rows_of(*rr, "n1.q", kDelay);
    const std::vector<std::pair<std::int64_t, double>> want_delay = {
        {477, 0.0}, {1533, 0.0}, {3030, 1148e-6}, {3934, 1460e-6},
    };
    REQUIRE(delay.size() == 1 + want_delay.size());
    CHECK(delay[0].t == SimTime{});
    CHECK(std::isnan(delay[0].v));
    for (std::size_t i = 0; i < want_delay.size(); ++i) {
        INFO("delay row " << i + 1);
        CHECK(delay[i + 1].t == us(want_delay[i].first));
        CHECK(delay[i + 1].v == Approx(want_delay[i].second).margin(1e-12));
    }

    // The identity the export header gives for every seed, less the end-of-vector marker that is
    // the export's and not the series': rows(size) = 1 + inserts + removals, rows(delay) = 1 +
    // removals.
    std::size_t inserts = 0, removals = 0;
    for (const Step& s : kCapturedOpening) (s.op > 0 ? inserts : removals) += 1;
    CHECK(size.size() == 1 + inserts + removals);
    CHECK(delay.size() == 1 + removals);

    // The opening rows are not samples, and what the model can read back is what was written.
    const auto* s = net.local_stat(q, kSize);
    REQUIRE(s != nullptr);
    CHECK(s->size() == inserts + removals);
    const auto* d = net.local_stat(q, kDelay);
    REQUIRE(d != nullptr);
    CHECK(d->size() == removals);
}

TEST_CASE("a queue nothing ever enters still carries both series, and a processor carries neither",
          "[stats][queue_stats]") {
    // The reference's `queue.overflows` on these same queues is a series of the opening row alone
    // (2 elements with the marker): a kernel statistic exists because the module is a queue, not
    // because something happened to it.
    Network net({.seed = 1});
    Tally tally;
    (void)add_driven_queue(net, "n1", "idle", {}, tally);
    (void)add_scripted(net, "p");
    (void)add_proc(net, "n1", "proc", "p");
    REQUIRE(net.run_until(sec(1.0)));

    TempRun run("netlab_proc_queue_stats_idle");
    write_run(net, run.dir);
    auto rr = results::RunReader::open(run.dir);
    REQUIRE(rr.has_value());

    const auto size = rows_of(*rr, "n1.q", kSize);
    REQUIRE(size.size() == 1);
    CHECK(size[0].t == SimTime{});
    CHECK(size[0].v == 0.0);
    const auto delay = rows_of(*rr, "n1.q", kDelay);
    REQUIRE(delay.size() == 1);
    CHECK(std::isnan(delay[0].v));

    CHECK_FALSE(rr->open_vector("n1.proc", kSize).has_value());
    CHECK_FALSE(rr->open_vector("n1.proc", kDelay).has_value());
}

TEST_CASE("an insertion the queue refuses and a removal from an empty queue write nothing",
          "[stats][queue_stats]") {
    Network net({.seed = 1});
    auto h = add_scripted(net, "cap");
    Tally tally;
    h->on_init = [&](Process&) {
        for (int i = 0; i < 3; ++i) {
            auto pk = *op_pk_create(100);
            const auto r = op_subq_pk_insert(0, std::move(pk), OPC_QPOS_TAIL);
            tally.expect(r.has_value() && *r == (i < 2 ? OPC_QINS_OK : OPC_QINS_FAIL));
        }
        for (int i = 0; i < 3; ++i) {
            auto pk = op_subq_pk_remove(0, OPC_QPOS_HEAD);
            tally.expect(pk.has_value() == (i < 2));
            if (pk) (void)op_pk_destroy(*pk);
        }
    };
    const ObjId node = *net.add_node("n1");
    ModuleAttrs ma;
    ma.process_model = "cap";
    ma.pk_capacity = 2;
    const ObjId q = *net.add_module(node, "q", ModuleKind::Queue, ma);
    REQUIRE(net.run_until(sec(1.0)));
    REQUIRE(tally.fails() == 0);

    const auto* s = net.local_stat(q, kSize);
    REQUIRE(s != nullptr);
    std::vector<double> got;
    for (const auto& x : *s) got.push_back(x.value);
    CHECK(got == std::vector<double>{1, 2, 1, 0});
    const auto* d = net.local_stat(q, kDelay);
    REQUIRE(d != nullptr);
    CHECK(d->size() == 2);
}

TEST_CASE("a statistic the scenario suppresses is not written for a queue either", "[stats][queue_stats]") {
    Network net({.seed = 1});
    Tally tally;
    const ObjId q = add_driven_queue(net, "n1", "drv", kCapturedOpening, tally);
    net.suppress_statistic("n1.q", kDelay);
    REQUIRE(net.run_until(sec(1.0)));
    REQUIRE(tally.fails() == 0);
    CHECK(net.local_stat(q, kDelay) == nullptr);
    const auto* s = net.local_stat(q, kSize);
    REQUIRE(s != nullptr);
    CHECK(s->size() == kCapturedOpening.size());
}

TEST_CASE("the kernel's queue statistics do not depend on the thread count or the partitioning",
          "[stats][queue_stats][determinism]") {
    // Two queues on two nodes, each driven through the captured opening (the second one shifted by
    // a microsecond so the two are not the same series), and the whole run directory compared.
    std::vector<Step> shifted = kCapturedOpening;
    for (Step& s : shifted) s.at_us += 1;
    auto digest_of = [&](std::uint32_t partitions, std::uint32_t threads, const std::string& tag) {
        Network net({.seed = 1, .partitions = partitions, .threads = threads});
        Tally tally;
        (void)add_driven_queue(net, "n1", "drv1", kCapturedOpening, tally, 0);
        (void)add_driven_queue(net, "n2", "drv2", shifted, tally, partitions > 1 ? 1 : 0);
        REQUIRE(net.run_until(sec(1.0)));
        REQUIRE(tally.fails() == 0);
        TempRun run(tag);
        write_run(net, run.dir);
        auto rr = results::RunReader::open(run.dir);
        REQUIRE(rr.has_value());
        std::vector<std::pair<std::int64_t, double>> all;
        for (const char* owner : {"n1.q", "n2.q"})
            for (const char* name : {kSize, kDelay})
                for (const Row& r : rows_of(*rr, owner, name)) all.emplace_back(r.t.ps(), std::isnan(r.v) ? -1.0 : r.v);
        return all;
    };
    const auto one = digest_of(1, 1, "netlab_proc_queue_stats_p1");
    CHECK(one.size() == 2 * (9 + 5));
    CHECK(digest_of(2, 1, "netlab_proc_queue_stats_p2t1") == one);
    CHECK(digest_of(2, 2, "netlab_proc_queue_stats_p2t2") == one);
}
