// The dimensioned-statistic layer: the declared ceiling, what happens past it, and the order of
// the slot increment against the probe test. Finding U5; the port's provenance is in
// netlab/process/dim_stat.hpp.
#include <catch2/catch_test_macros.hpp>

#include "netlab/process/dim_stat.hpp"
#include "testnet.hpp"

using namespace netlab;
using namespace netlab::process;
using namespace netlab::process::kp;
using namespace netlab::process::testing;

namespace {
// Three flows' worth of ceiling on a local statistic, four areas' on a global one. Small enough
// that a test can stand past the edge, and declared the way a process model declares it.
std::vector<StatDef> declarations() {
    return {
        StatDef{"Flow", "Delay (sec)", StatScope::Local, 3, "per-conversation delay"},
        StatDef{"Flow", "Undimensioned (sec)", StatScope::Local, 0, "declared with no dimension"},
        StatDef{"Area", "Traffic (bits/sec)", StatScope::Global, 4, "per-area traffic"},
    };
}
}  // namespace

TEST_CASE("U5 op_stat_dim_size_get reads the dimension the process model declares") {
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    a->statistics = declarations();
    const ObjId m = add_proc(net, "n1", "a", "a");
    int local_dim = -1, obj_dim = -1, obj_dim_of_global = -1, global_dim = -1, undeclared = -1, undimensioned = -1;
    KpError obj_bad_module = KpError::NoContext, empty_name = KpError::NoContext;
    a->on_init = [&](Process&) {
        local_dim = *op_stat_dim_size_get("Flow.Delay (sec)", OPC_STAT_LOCAL);
        obj_dim = *op_stat_obj_dim_size_get("Flow.Delay (sec)", m);
        // `oms_dim_stat_support.ex.c:139-142`: the object form does not take a scope and answers 0
        // for a global statistic, which is the whole reason the scope-taking form exists beside it.
        obj_dim_of_global = *op_stat_obj_dim_size_get("Area.Traffic (bits/sec)", m);
        global_dim = *op_stat_dim_size_get("Area.Traffic (bits/sec)", OPC_STAT_GLOBAL);
        undeclared = *op_stat_dim_size_get("Nothing.Declares This", OPC_STAT_LOCAL);
        undimensioned = *op_stat_dim_size_get("Flow.Undimensioned (sec)", OPC_STAT_LOCAL);
        obj_bad_module = op_stat_obj_dim_size_get("Flow.Delay (sec)", 99999).error();
        empty_name = op_stat_dim_size_get("", OPC_STAT_LOCAL).error();
    };
    REQUIRE(net.run_until(sec(1)));
    CHECK(local_dim == 3);
    CHECK(obj_dim == 3);
    CHECK(obj_dim_of_global == 0);
    CHECK(global_dim == 4);
    // Nothing declares it, so it is undimensioned -- the safe direction, because 0 is also what the
    // ceiling test compares against and an undeclared name therefore admits no dimensioned
    // registration rather than an unbounded number of them.
    CHECK(undeclared == 0);
    CHECK(undimensioned == 0);
    CHECK(obj_bad_module == KpError::InvalidObject);
    CHECK(empty_name == KpError::InvalidArgument);
}

TEST_CASE("U5 a declaration given to the module overrides the one its process model carries") {
    // The node model's statistic promotion: a module may be handed a ceiling its model does not
    // state, and the module's own list is searched first.
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    a->statistics = declarations();
    const ObjId m = add_proc(net, "n1", "a", "a");
    net.module(m)->declare_statistic(StatDef{"Flow", "Delay (sec)", StatScope::Local, 7, ""});
    int dim = -1;
    a->on_init = [&](Process&) { dim = *op_stat_dim_size_get("Flow.Delay (sec)", OPC_STAT_LOCAL); };
    REQUIRE(net.run_until(sec(1)));
    CHECK(dim == 7);
}

TEST_CASE("U5 a network-wide declaration answers for a global statistic no model declares") {
    Network net({.seed = 1});
    net.declare_statistic(StatDef{"Area", "Traffic (bits/sec)", StatScope::Global, 9, ""});
    auto a = add_scripted(net, "a");
    const ObjId m = add_proc(net, "n1", "a", "a");
    (void)m;
    int dim = -1, as_local = -1;
    a->on_init = [&](Process&) {
        dim = *op_stat_dim_size_get("Area.Traffic (bits/sec)", OPC_STAT_GLOBAL);
        // The scope is part of the match: the same name declared globally says nothing about a
        // local statistic that happens to share it, which is the collision
        // `oms_dim_stat_support.ex.c:356-362` says `op_stat_obj_reg` cannot express.
        as_local = *op_stat_dim_size_get("Area.Traffic (bits/sec)", OPC_STAT_LOCAL);
    };
    REQUIRE(net.run_until(sec(1)));
    CHECK(dim == 9);
    CHECK(as_local == 0);
}

TEST_CASE("U5 the dimension ceiling is enforced and every write past it is discarded in silence") {
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    a->statistics = declarations();
    const ObjId m = add_proc(net, "n1", "a", "a");
    std::vector<bool> admitted;
    std::vector<int> indices;
    a->on_init = [&](Process& p) {
        auto& table = p.module().dim_stats();
        // Five flows against a declared dimension of three.
        for (int i = 0; i < 5; ++i) {
            const std::string key = "flow " + std::to_string(i);
            const Stathandle h = table.reg(p.module(), m, "Flow", "Delay (sec)", key, OPC_STAT_LOCAL);
            admitted.push_back(oms::dim_stat_handle_is_valid(h));
            // Every flow writes the same number of samples. The refused ones write through the nil
            // handle, which `oms_dim_stat_support.ex.c:196-200` says does nothing at all.
            oms::dim_stat_write(h, 1.0 + i);
            oms::dim_stat_write(h, 2.0 + i);
        }
        const oms::DimStatDesc* d = table.desc(m, "Flow", "Delay (sec)", OPC_STAT_LOCAL);
        REQUIRE(d != nullptr);
        indices = {d->max_dim_size, d->next_dim_index, static_cast<int>(d->handles.size())};
    };
    REQUIRE(net.run_until(sec(1)));

    REQUIRE(admitted.size() == 5);
    CHECK(admitted[0]);
    CHECK(admitted[1]);
    CHECK(admitted[2]);
    CHECK_FALSE(admitted[3]);
    CHECK_FALSE(admitted[4]);
    // `:350` stops the index at the ceiling: it never reaches 4, and the two refusals allocate
    // nothing, so the handle table holds exactly the three series that exist.
    CHECK(indices == std::vector<int>{3, 3, 3});

    // Three series, indices 0..2, two samples each, and NOTHING at index 3 or 4. The reference's
    // local arm registers against the object (`:364`), so these are object statistics owned by the
    // module -- which is the same owner `write_results` prints for a plain local registration.
    for (int i = 0; i < 3; ++i) {
        const auto* s = net.object_stat(m, m, "Flow.Delay (sec)", i);
        INFO("index " << i);
        REQUIRE(s != nullptr);
        CHECK(s->size() == 2);
        CHECK((*s)[0].value == 1.0 + i);
    }
    CHECK(net.object_stat(m, m, "Flow.Delay (sec)", 3) == nullptr);
    CHECK(net.object_stat(m, m, "Flow.Delay (sec)", 4) == nullptr);
    // The refusal is said out loud, because `op_sim_debug()` is false unless a test turns debug
    // mode on, and the ODB trace the reference prints it under (`:405-410`) is off with it. Since
    // #256 it CAN be switched on (`Network::set_debug_mode`); this test leaves it off.
    const auto lines = net.logs();
    int refusals = 0;
    for (const auto& l : lines)
        if (l.find("dimensioned statistic refused") != std::string::npos) ++refusals;
    CHECK(refusals == 2);
}

TEST_CASE("U5 an undimensioned statistic admits no dimensioned registration at all") {
    // 0 is what `oms_dim_stat_register` compares `next_dim_index` against, so a statistic declared
    // without a dimension -- or not declared -- is refused on its FIRST registration. That is why
    // this layer is additional to `op_stat_reg` rather than a replacement for it: a model with one
    // series per name still registers directly.
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    a->statistics = declarations();
    const ObjId m = add_proc(net, "n1", "a", "a");
    bool admitted = true, undeclared_admitted = true;
    a->on_init = [&](Process& p) {
        admitted = oms::dim_stat_handle_is_valid(
            p.module().dim_stats().reg(p.module(), m, "Flow", "Undimensioned (sec)", "k", OPC_STAT_LOCAL));
        undeclared_admitted = oms::dim_stat_handle_is_valid(
            p.module().dim_stats().reg(p.module(), m, "Nothing", "Declares This", "k", OPC_STAT_LOCAL));
    };
    REQUIRE(net.run_until(sec(1)));
    CHECK_FALSE(admitted);
    CHECK_FALSE(undeclared_admitted);
    CHECK(net.object_stat(m, m, "Flow.Undimensioned (sec)", 0) == nullptr);
}

TEST_CASE("U5 the same annotation key returns the same handle and consumes no second slot") {
    // `:171-182` and `:31-33`: the key string is what "avoids duplicate registrations". A model
    // that looks a flow up on every packet must not burn a dimension per packet.
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    a->statistics = declarations();
    const ObjId m = add_proc(net, "n1", "a", "a");
    bool same_handle = false, found_by_get = false, unknown_key_is_nil = true;
    int used = -1;
    a->on_init = [&](Process& p) {
        auto& t = p.module().dim_stats();
        const Stathandle h1 = t.reg(p.module(), m, "Flow", "Delay (sec)", "a --> b", OPC_STAT_LOCAL);
        for (int i = 0; i < 20; ++i) {
            const Stathandle again = t.reg(p.module(), m, "Flow", "Delay (sec)", "a --> b", OPC_STAT_LOCAL);
            same_handle = again == h1;
            if (!same_handle) break;
        }
        found_by_get = t.handle_get(m, "Flow", "Delay (sec)", "a --> b", OPC_STAT_LOCAL) == h1;
        unknown_key_is_nil =
            !oms::dim_stat_handle_is_valid(t.handle_get(m, "Flow", "Delay (sec)", "c --> d", OPC_STAT_LOCAL));
        const oms::DimStatDesc* d = t.desc(m, "Flow", "Delay (sec)", OPC_STAT_LOCAL);
        REQUIRE(d != nullptr);
        used = d->next_dim_index;
    };
    REQUIRE(net.run_until(sec(1)));
    CHECK(same_handle);
    CHECK(found_by_get);
    CHECK(unknown_key_is_nil);
    CHECK(used == 1);
}

TEST_CASE("U5 the slot increment stands before the probe test, so an unprobed registration burns one") {
    // `:377` increments `next_dim_index` and `:381` only then asks `op_stat_valid`. The order is
    // what this case pins, and it needs a state a probe file cannot produce: a descriptor that
    // already exists (so it is not freed by `:162-165`) into which a LATER registration finds the
    // statistic uncollected. Suppressing the name between two registrations is a test-time
    // injection, not something the reference's probe file can express -- which is exactly why this
    // half of U5 has no observable in a real run and the case asserts the mechanism instead.
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    a->statistics = declarations();
    const ObjId m = add_proc(net, "n1", "a", "a");
    bool first = false, second = true, third = true;
    int used = -1, series = -1;
    a->on_init = [&](Process& p) {
        auto& t = p.module().dim_stats();
        first = oms::dim_stat_handle_is_valid(t.reg(p.module(), m, "Flow", "Delay (sec)", "k0", OPC_STAT_LOCAL));
        p.module().network().suppress_statistic("n1.a", "Flow.Delay (sec)");
        second = oms::dim_stat_handle_is_valid(t.reg(p.module(), m, "Flow", "Delay (sec)", "k1", OPC_STAT_LOCAL));
        third = oms::dim_stat_handle_is_valid(t.reg(p.module(), m, "Flow", "Delay (sec)", "k2", OPC_STAT_LOCAL));
        const oms::DimStatDesc* d = t.desc(m, "Flow", "Delay (sec)", OPC_STAT_LOCAL);
        REQUIRE(d != nullptr);
        used = d->next_dim_index;
        series = static_cast<int>(d->handles.size());
    };
    REQUIRE(net.run_until(sec(1)));
    CHECK(first);
    CHECK_FALSE(second);
    CHECK_FALSE(third);
    // Three attempts, three slots gone, one series. Index 1 and index 2 are burnt: a fourth flow
    // would be refused by the ceiling even though only one series was ever opened.
    CHECK(used == 3);
    CHECK(series == 1);
    CHECK(net.object_stat(m, m, "Flow.Delay (sec)", 0) != nullptr);
    CHECK(net.object_stat(m, m, "Flow.Delay (sec)", 1) == nullptr);
}

TEST_CASE("U5 a descriptor whose first registration is unprobed is forgotten, slot and all") {
    // The other half of the same two lines: `:156-165` inserts the descriptor only when the first
    // registration produced a handle and frees it otherwise, so the slot `:377` just consumed goes
    // with it. That is what makes the burn above unreachable from a probe file -- a statistic the
    // run does not collect fails its FIRST registration, every time, and never accumulates.
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    a->statistics = declarations();
    net.suppress_statistic("*", "Flow.Delay (sec)");
    const ObjId m = add_proc(net, "n1", "a", "a");
    int attempts_admitted = 0;
    bool desc_kept = true;
    a->on_init = [&](Process& p) {
        auto& t = p.module().dim_stats();
        for (int i = 0; i < 10; ++i)
            if (oms::dim_stat_handle_is_valid(
                    t.reg(p.module(), m, "Flow", "Delay (sec)", "k" + std::to_string(i), OPC_STAT_LOCAL)))
                ++attempts_admitted;
        desc_kept = t.desc(m, "Flow", "Delay (sec)", OPC_STAT_LOCAL) != nullptr;
    };
    REQUIRE(net.run_until(sec(1)));
    CHECK(attempts_admitted == 0);
    CHECK_FALSE(desc_kept);
    // Ten attempts against a ceiling of three, and not one of them was refused for want of an
    // index: the descriptor never survived to remember a slot.
    for (const auto& l : net.logs()) CHECK(l.find("dimensioned statistic refused") == std::string::npos);
}

TEST_CASE("U5 a global dimensioned registration goes through op_stat_reg and keeps the index") {
    // `:363-366`: the LOCAL arm registers against the object and the GLOBAL arm does not, and both
    // pass `next_dim_index` -- finding U4, which is why each index is its own global series here.
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    a->statistics = declarations();
    const ObjId m = add_proc(net, "n1", "a", "a");
    a->on_init = [&](Process& p) {
        auto& t = p.module().dim_stats();
        for (int i = 0; i < 6; ++i) {
            const Stathandle h =
                t.reg(p.module(), m, "Area", "Traffic (bits/sec)", "area " + std::to_string(i), OPC_STAT_GLOBAL);
            oms::dim_stat_write(h, 100.0 + i);
        }
    };
    REQUIRE(net.run_until(sec(1)));
    const auto keys = net.global_stat_keys();
    std::vector<std::pair<std::string, int>> want;
    for (int i = 0; i < 4; ++i) want.emplace_back("Area.Traffic (bits/sec)", i);
    CHECK(keys == want);  // four, not six
    for (int i = 0; i < 4; ++i) {
        const auto s = net.global_stat("Area.Traffic (bits/sec)", i);
        INFO("index " << i);
        REQUIRE(s.size() == 1);
        CHECK(s[0].value == 100.0 + i);
    }
    // A global statistic belongs to no object, so it is not an object statistic of the module.
    CHECK(net.object_stat(m, m, "Area.Traffic (bits/sec)", 0) == nullptr);
}

TEST_CASE("U5 rename, annotate and write_t on a nil handle do nothing and report nothing") {
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    a->statistics = declarations();
    const ObjId m = add_proc(net, "n1", "a", "a");
    a->on_init = [&](Process& p) {
        const Stathandle nil =
            p.module().dim_stats().reg(p.module(), m, "Flow", "Undimensioned (sec)", "k", OPC_STAT_LOCAL);
        REQUIRE_FALSE(oms::dim_stat_handle_is_valid(nil));
        // `:196-200`, `:213-217`, `:229-232`, `:243-246` -- four nil tests, four silent returns.
        oms::dim_stat_write(nil, 1.0);
        oms::dim_stat_write_t(nil, 2.0, sec(0.5));
        oms::dim_stat_rename(nil, "whatever");
        oms::dim_stat_annotate(nil, "whatever");
        // And the identity the reference's clients call before writing.
        CHECK(oms::dim_stat_core_stathandle_get(nil) == nil);
    };
    REQUIRE(net.run_until(sec(1)));
    CHECK(net.errors().empty());
}

TEST_CASE("U5 the dimension index a module assigns is identical across threads and partitions",
          "[determinism]") {
    // The gate and the increment are both per (module, group, name), so no descriptor is reachable
    // from two partition threads -- but that is a claim about the design and this measures it.
    // Four modules on two nodes, each registering more flows than its ceiling admits, run as one
    // partition and as two, with one, two and four threads.
    auto run = [](std::uint32_t parts, std::uint32_t threads) {
        Network net({.seed = 7, .partitions = parts, .threads = threads});
        auto a = add_scripted(net, "a");
        a->statistics = declarations();
        std::vector<ObjId> mods;
        for (unsigned i = 0; i < 4; ++i)
            mods.push_back(add_proc(net, "n" + std::to_string(i), "a", "a",
                                    static_cast<kernel::PartitionId>(parts == 1 ? 0 : i % 2)));
        a->on_init = [](Process& p) {
            const ObjId self = p.module().objid();
            for (int i = 0; i < 5; ++i) {
                const Stathandle h = p.module().dim_stats().reg(p.module(), self, "Flow", "Delay (sec)",
                                                                "flow " + std::to_string(i), OPC_STAT_LOCAL);
                oms::dim_stat_write(h, static_cast<double>(self * 100 + static_cast<ObjId>(i)));
            }
        };
        REQUIRE(net.run_until(sec(1)));
        std::vector<double> dump;
        for (ObjId mod : mods)
            for (int i = 0; i < 5; ++i) {
                const auto* s = net.object_stat(mod, mod, "Flow.Delay (sec)", i);
                dump.push_back(s == nullptr ? -1.0 : static_cast<double>(s->size()));
                if (s != nullptr)
                    for (const auto& smp : *s) dump.push_back(smp.value);
            }
        return dump;
    };
    const std::vector<double> base = run(1, 1);
    REQUIRE(base.size() > 8);
    for (auto [parts, threads] : {std::pair{1u, 1u}, std::pair{2u, 1u}, std::pair{2u, 2u}, std::pair{2u, 4u}}) {
        INFO("partitions " << parts << " threads " << threads);
        CHECK(run(parts, threads) == base);
    }
}
