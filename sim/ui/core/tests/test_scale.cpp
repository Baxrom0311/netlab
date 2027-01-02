// Measurement, not assertion: what this layer costs on a model of ordinary size.
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "netlab/model/io.hpp"
#include "netlab/ui/document.hpp"
#include "netlab/ui/commands.hpp"
#include "netlab/ui/packet_commands.hpp"
#include "netlab/ui/fsm_codec.hpp"
#include "netlab/ui/node_model_commands.hpp"
#include "netlab/ui/fsm_commands.hpp"
#include "netlab/ui/palette.hpp"
#include "netlab/ui/selection.hpp"
#include "scratch.hpp"

namespace netlab::ui::test {
namespace {

using Clock = std::chrono::steady_clock;

const Scratch g_scratch{"scale"};

std::string scratch(const char* leaf) { return g_scratch.file(leaf); }

double ms_since(Clock::time_point t0) {
    return std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
}

long rss_kb() {
    std::FILE* f = std::fopen("/proc/self/statm", "r");
    if (f == nullptr) return 0;
    long total = 0, resident = 0;
    if (std::fscanf(f, "%ld %ld", &total, &resident) != 2) resident = 0;
    std::fclose(f);
    return resident * 4;  // pages of 4 KiB
}

model::Model big_model(std::size_t nodes, std::size_t links) {
    model::Model m;
    m.name = "big";
    model::NodeModel nm;
    nm.name = "station";
    model::Module mod;
    mod.name = "p";
    mod.kind = model::ModuleKind::Queue;
    model::Module tx;
    tx.name = "tx";
    tx.kind = model::ModuleKind::Transmitter;
    nm.modules = {mod, tx};
    m.node_models = {nm};
    model::LinkModel lm;
    lm.name = "ptp";
    lm.rate_bps = 1e7;
    lm.delay = SimTime::from_us(1);
    m.link_models = {lm};
    for (std::size_t i = 0; i < nodes; ++i) {
        model::Node n;
        n.name = "n" + std::to_string(i);
        n.node_model = "station";
        n.x = static_cast<double>(i % 50) * 30.0;
        n.y = static_cast<double>(i / 50) * 30.0;
        m.nodes.push_back(std::move(n));
    }
    for (std::size_t i = 0; i < links; ++i) {
        model::Link l;
        l.name = "l" + std::to_string(i);
        l.link_model = "ptp";
        l.a = "n" + std::to_string(i % nodes);
        l.b = "n" + std::to_string((i * 7 + 1) % nodes);
        if (l.a == l.b) l.b = "n" + std::to_string((i + 3) % nodes);
        // Both ends name the module they attach to, which is what a module rename and a module
        // delete have to follow into - once per link, per node, which is the other place a pair
        // of lists meet.
        l.a_module = "tx";
        l.b_module = "tx";
        m.links.push_back(std::move(l));
    }
    model::Scenario s;
    s.name = "base";
    s.seed = 1;
    s.duration = SimTime::from_ms(10);
    m.scenarios = {s};
    return m;
}

}  // namespace

TEST_CASE("scale: an ordinary project", "[scale]") {
    const std::size_t kNodes = 2000, kLinks = 4000;
    auto t0 = Clock::now();
    model::Model m = big_model(kNodes, kLinks);
    std::printf("build in memory: %.1f ms\n", ms_since(t0));

    const std::string path = scratch("scale.nlm");
    t0 = Clock::now();
    REQUIRE(model::write_file(m, path).has_value());
    std::printf("write: %.1f ms\n", ms_since(t0));

    t0 = Clock::now();
    auto doc = Document::open(path);
    const double open_ms = ms_since(t0);
    REQUIRE(doc.has_value());
    std::printf("Document::open (load+validate): %.1f ms, valid=%d\n", open_ms,
                static_cast<int>(doc->validity().valid));

    t0 = Clock::now();
    (void)model::validate(doc->model()).has_value();
    std::printf("validate alone: %.1f ms\n", ms_since(t0));

    // one hit test at the top scope
    t0 = Clock::now();
    for (int i = 0; i < 10; ++i) {
        (void)hit_test(doc->model(), "", Point{static_cast<double>(i) * 30.0, 30.0});
    }
    std::printf("hit_test x10: %.1f ms (%.2f ms each)\n", ms_since(t0), ms_since(t0) / 10.0);

    t0 = Clock::now();
    const auto objs = objects_of_scope(doc->model(), "");
    std::printf("objects_of_scope: %.1f ms (%zu objects)\n", ms_since(t0), objs.size());

    t0 = Clock::now();
    const auto band = objects_in(doc->model(), "", Rect{-10, -10, 2000, 2000});
    std::printf("objects_in (whole sheet): %.1f ms (%zu objects)\n", ms_since(t0), band.size());

    // select everything, then prune
    Selection sel;
    t0 = Clock::now();
    for (const auto& r : objs) sel.add(r);
    std::printf("select %zu objects: %.1f ms\n", sel.size(), ms_since(t0));
    t0 = Clock::now();
    const std::size_t dropped = sel.prune(doc->model());
    std::printf("prune %zu: %.1f ms (%zu dropped)\n", sel.size(), ms_since(t0), dropped);

    // a thousand edits with the whole sheet selected, which is what a drag does
    doc->selection() = sel;
    const long rss0 = rss_kb();
    t0 = Clock::now();
    for (int i = 0; i < 100; ++i) {
        REQUIRE(doc->run(std::make_unique<MoveNode>("n7", static_cast<double>(i), 1.0)) ==
                EditError::Ok);
    }
    const double edits_ms = ms_since(t0);
    std::printf("100 MoveNode through Document (whole sheet selected): %.1f ms (%.2f ms each)\n",
                edits_ms, edits_ms / 100.0);

    doc->selection().clear();
    t0 = Clock::now();
    const int kEdits = 200;
    for (int i = 0; i < kEdits; ++i) {
        REQUIRE(doc->run(std::make_unique<AddNode>("x" + std::to_string(i), "station",
                                                   1.0 * i, 2.0)) == EditError::Ok);
    }
    std::printf("%d AddNode through Document: %.1f ms (%.2f ms each), rss +%ld KiB\n", kEdits,
                ms_since(t0), ms_since(t0) / kEdits, rss_kb() - rss0);
    CHECK(doc->history_forgotten() == 0);

    t0 = Clock::now();
    for (int i = 0; i < kEdits; ++i) REQUIRE(doc->undo());
    std::printf("%d undo: %.1f ms\n", kEdits, ms_since(t0));

    t0 = Clock::now();
    RenameModule rename("station", "tx", "tx2");
    REQUIRE(rename.apply(const_cast<model::Model&>(doc->model())) == EditError::Ok);
    const double rename_ms = ms_since(t0);
    t0 = Clock::now();
    rename.revert(const_cast<model::Model&>(doc->model()));
    std::printf("RenameModule over %zu links x %zu nodes: %.1f ms to apply, %.1f ms to revert\n",
                doc->model().links.size(), doc->model().nodes.size(), rename_ms, ms_since(t0));

    t0 = Clock::now();
    Palette p = Palette::from_document(doc->model());
    std::printf("Palette::from_document of the whole project: %.1f ms (%zu entries)\n",
                ms_since(t0), p.entries().size());
}

TEST_CASE("the cost of a click does not grow with the square of the project") {
    // A REGRESSION TEST, not a benchmark: doubling the project must roughly double the work.
    // Resolving both ends of every link with a linear search made it quadruple it, and that was
    // 35 ms for one hit test on 2000 nodes and 4000 links; checking each selected object with one
    // was 27 ms for a prune of 6000 (sim/docs/ui-core.md 9.1).
    //
    // The work is COUNTED, not timed: `name_lookup_count()` is every lookup by name the library
    // makes and every name comparison in them, the same for the same model on every run. This test
    // timed the two sizes until 2027-01-02 and asked for a ratio under 3; at load 13-45 a Debug run
    // measured 3.12 (77.08 ms against 24.71 ms) with nothing changed. The times are still printed.
    const model::Model small = big_model(1000, 2000);
    const model::Model large = big_model(2000, 4000);
    Selection small_sel, large_sel;
    for (const auto& r : objects_of_scope(small, "")) small_sel.add(r);
    for (const auto& r : objects_of_scope(large, "")) large_sel.add(r);
    REQUIRE(small_sel.size() == 3000);
    REQUIRE(large_sel.size() == 6000);

    auto counted = [](const auto& work) {
        const NameLookupCount c0 = name_lookup_count();
        work();
        const NameLookupCount c1 = name_lookup_count();
        return NameLookupCount{c1.lookups - c0.lookups, c1.comparisons - c0.comparisons};
    };
    auto hit = [](const model::Model& m) {
        (void)hit_test(m, "", Point{30.0, 30.0});
    };
    // The pruning the document does after every single edit, with the whole sheet selected -
    // which is what a drag of a selection looks like from here.
    auto prune = [](const model::Model& m, const Selection& sel) {
        Selection copy = sel;
        REQUIRE(copy.prune(m) == 0);
    };

    const NameLookupCount small_hit = counted([&] { hit(small); });
    const NameLookupCount large_hit = counted([&] { hit(large); });
    const NameLookupCount small_prune = counted([&] { prune(small, small_sel); });
    const NameLookupCount large_prune = counted([&] { prune(large, large_sel); });
    const auto ratio = [](const NameLookupCount& large_count, const NameLookupCount& small_count) {
        return static_cast<double>(large_count.comparisons) / static_cast<double>(small_count.comparisons);
    };
    const auto show = [&ratio](const char* what, const NameLookupCount& a, const NameLookupCount& b) {
        std::printf("%s %llu lookups, %llu name comparisons at 1000/2000; %llu, %llu at 2000/4000; "
                    "comparisons ratio %.3f\n",
                    what, static_cast<unsigned long long>(a.lookups),
                    static_cast<unsigned long long>(a.comparisons),
                    static_cast<unsigned long long>(b.lookups),
                    static_cast<unsigned long long>(b.comparisons), ratio(b, a));
    };
    show("hit_test:", small_hit, large_hit);
    show("prune:   ", small_prune, large_prune);

    // The count has to SEE the work, or the ratio below says nothing: a hit test resolves both
    // ends of every link by name, and a prune looks every selected object up. A query that stops
    // going through the counted lookups fails here rather than passing on what it left uncounted.
    CHECK(small_hit.lookups >= 2 * small.links.size());
    CHECK(small_prune.lookups >= small_sel.size());
    CHECK(large_hit.lookups >= 2 * large.links.size());
    CHECK(large_prune.lookups >= large_sel.size());
    // One pass plus a binary search is 2 and a little (n log n); a linear search per object is 4.
    CHECK(ratio(large_hit, small_hit) < 3.0);
    CHECK(ratio(large_prune, small_prune) < 3.0);
    // The same model, the same count: nothing in it depends on the run.
    CHECK(counted([&] { hit(large); }).comparisons == large_hit.comparisons);
    CHECK(counted([&] { prune(large, large_sel); }).comparisons == large_prune.comparisons);

    // Printed for whoever reads the log, never asserted on: minimum of three rounds of five calls.
    auto time_ms = [](const auto& work) {
        const auto t0 = Clock::now();
        for (int i = 0; i < 5; ++i) work();
        return ms_since(t0) / 5.0;
    };
    double t[4] = {1e300, 1e300, 1e300, 1e300};
    for (int round = 0; round < 3; ++round) {
        t[0] = std::min(t[0], time_ms([&] { hit(small); }));
        t[1] = std::min(t[1], time_ms([&] { hit(large); }));
        t[2] = std::min(t[2], time_ms([&] { prune(small, small_sel); }));
        t[3] = std::min(t[3], time_ms([&] { prune(large, large_sel); }));
    }
    std::printf("timed, not asserted: hit_test %.3f / %.3f ms, prune %.3f / %.3f ms\n", t[0], t[1],
                t[2], t[3]);
}

TEST_CASE("scale: what a thousand edits cost in memory", "[scale]") {
    // An FSM command keeps the process model's whole previous state table so that a revert
    // cannot lose a field. A session of a thousand small edits to a big machine therefore keeps
    // a thousand copies of it.
    model::Model m;
    m.name = "fsm";
    process::FsmDef def;
    def.model = "p";
    for (int i = 0; i < 200; ++i) {
        def.states.push_back(process::StateDef{"state_number_" + std::to_string(i), false, "", "", ""});
        if (i > 0) {
            def.transitions.push_back(process::TransitionDef{
                "state_number_" + std::to_string(i - 1), "state_number_" + std::to_string(i),
                "a_condition_name", "an_executive_name", "tr" + std::to_string(i)});
        }
    }
    def.initial = "state_number_0";
    model::ProcessModel pm;
    pm.name = "p";
    pm.state_table = encode_fsm(def);
    m.process_models = {pm};
    model::NodeModel nm;
    nm.name = "station";
    model::Module mod;
    mod.name = "proc";
    mod.kind = model::ModuleKind::Processor;
    mod.process_model = "p";
    nm.modules = {mod};
    m.node_models = {nm};
    model::Scenario s;
    s.name = "base";
    s.seed = 1;
    s.duration = SimTime::from_ms(1);
    m.scenarios = {s};

    Document doc(std::move(m));
    const long rss0 = rss_kb();
    auto t0 = Clock::now();
    const int kFsmEdits = 300;
    for (int i = 0; i < kFsmEdits; ++i) {
        REQUIRE(doc.run(std::make_unique<SetStateForced>("p", "state_number_7", i % 2 == 0)) ==
                EditError::Ok);
    }
    std::printf("%d FSM edits on a 200-state machine: %.1f ms (%.2f ms each), rss +%ld KiB, "
                "history %zu bytes (%zu per edit)\n", kFsmEdits, ms_since(t0),
                ms_since(t0) / kFsmEdits, rss_kb() - rss0, doc.history_bytes(),
                doc.history_bytes() / kFsmEdits);
    CHECK(doc.can_undo());
}

TEST_CASE("scale: the palette", "[scale]") {
  for (const std::size_t count : {std::size_t{1000}, std::size_t{4000}}) {
    model::Model lib;
    lib.name = "lib";
    for (std::size_t i = 0; i < count; ++i) {
        model::NodeModel nm;
        nm.name = "nm" + std::to_string(i);
        model::Module mod;
        mod.name = "p";
        mod.kind = model::ModuleKind::Queue;
        nm.modules = {mod};
        lib.node_models.push_back(std::move(nm));
    }
    auto t0 = Clock::now();
    Palette p = Palette::from_document(lib);
    std::printf("Palette::from_document (%zu node models): %.1f ms\n", count, ms_since(t0));
    t0 = Clock::now();
    const std::size_t added = p.add_library(lib, "again");
    std::printf("add_library of the same %zu: %.1f ms (%zu added)\n", count, ms_since(t0), added);
    t0 = Clock::now();
    for (int i = 0; i < 100; ++i) (void)p.visible();
    std::printf("visible() x100 over %zu entries: %.1f ms\n", p.entries().size(), ms_since(t0));
  }
}

TEST_CASE("scale: format_width on a shared (not cyclic) format graph", "[scale]") {
    for (std::size_t depth : {12u, 14u, 16u, 18u, 20u}) {
        model::Model m;
        m.name = "pf";
        // f0 -> f1 -> ... each level carries the next TWICE. No cycle: the loader accepts it.
        for (std::size_t i = 0; i <= depth; ++i) {
            model::PacketFormat pf;
            pf.name = "f" + std::to_string(i);
            if (i < depth) {
                for (int k = 0; k < 2; ++k) {
                    model::PacketField f;
                    f.name = "p" + std::to_string(k);
                    f.type = model::FieldType::Packet;
                    f.bits = 0;
                    f.format_ref = "f" + std::to_string(i + 1);
                    pf.fields.push_back(f);
                }
            } else {
                model::PacketField f;
                f.name = "leaf";
                f.type = model::FieldType::Integer;
                f.bits = 8;
                pf.fields.push_back(f);
            }
            m.packet_formats.push_back(std::move(pf));
        }
        const bool ok = model::validate(m).has_value();
        auto t0 = Clock::now();
        const FormatWidth w = format_width(m, "f0");
        std::printf("depth %2zu: validate ok=%d, format_width %.1f ms -> %llu bits cyclic=%d\n",
                    depth, static_cast<int>(ok), ms_since(t0),
                    static_cast<unsigned long long>(w.bits), static_cast<int>(w.cyclic));
    }
}

}  // namespace netlab::ui::test
