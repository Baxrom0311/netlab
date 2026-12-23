// The gate for the congestion-control hook (issue #294): a matrix of lossy, marked, idle and
// scaled transfers over every reference flavour, dumped in full - every statistic sample at 17
// significant digits, every application event and every segment with its ECN request. The case
// is hidden; it is run before and after a change that must not move the model's output, and the
// two dump directories are compared with `diff -r`:
//
//   NETLAB_TCP_DUMP_DIR=<dir> netlab_tcp_tests "[neutrality]"
//
// Without the variable it only checks that every scenario ran and did what it was built to do.
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <tuple>

#include "test_helpers.hpp"

using namespace netlab;
using namespace netlab::tcp;
using namespace netlab::tcp::testing;
using namespace netlab::process;

namespace {

std::string full_snapshot(const Scenario& s) {
    std::ostringstream out;
    out << std::setprecision(17);
    const Network& net = s.b->net();
    for (const auto& mod : net.modules()) {
        std::vector<std::tuple<std::string, int, int>> names;
        for (const auto& st : mod->stats()) names.emplace_back(st.name, st.dim_index, static_cast<int>(st.scope));
        std::sort(names.begin(), names.end());
        for (const auto& [name, index, scope] : names) {
            const auto* st = mod->find_stat(name, index, static_cast<StatScope>(scope));
            if (!st) continue;
            out << mod->hname() << '|' << name << '[' << index << "]|" << scope << ':';
            for (const Sample& smp : st->samples) out << smp.time.ps() << '=' << smp.value << ',';
            out << '\n';
        }
    }
    for (const std::string& name : net.global_stat_names()) {
        out << "(global)|" << name << ':';
        for (const Sample& smp : net.global_stat(name)) out << smp.time.ps() << '=' << smp.value << ',';
        out << '\n';
    }
    for (const AppEvent& e : s.log)
        out << "app " << e.time.ps() << ' ' << e.module << ' ' << e.what << ' ' << e.status << ' ' << e.conn_id
            << ' ' << e.bytes << '\n';
    for (const SegRecord& r : s.trace)
        out << "seg " << r.time.ps() << ' ' << r.src_port << ' ' << r.dest_port << ' ' << r.seq << ' ' << r.ack
            << ' ' << r.flags << ' ' << r.data_len << ' ' << r.win << ' ' << r.urgent_pointer << ' ' << r.bytes
            << ' ' << (r.dropped ? 1 : 0) << ' ' << r.ecn_request << '\n';
    for (const RunError& e : net.errors()) out << "error " << e.time.ps() << ' ' << e.message << '\n';
    return out.str();
}

enum class Loss { none, periodic, burst, retrans };

struct Variant {
    std::string flavour;  // Basic, Tahoe, Reno, New Reno
    bool sack = false;
    bool byte_boundary = false;
    Loss loss = Loss::none;
    bool ecn = false;
    bool idle = false;
    bool scaled = false;
    std::int64_t initial_count = 2;

    std::string name() const {
        std::string n = flavour;
        std::replace(n.begin(), n.end(), ' ', '_');
        n += sack ? "-sack" : "-nosack";
        n += byte_boundary ? "-byte" : "-mss";
        static const char* const kLoss[] = {"lossless", "periodic", "burst", "retrans"};
        n += std::string("-") + kLoss[static_cast<int>(loss)];
        if (ecn) n += "-ecn";
        if (idle) n += "-idle";
        if (scaled) n += "-scaled";
        if (initial_count != 2) n += "-iw" + std::to_string(initial_count);
        return n;
    }
};

std::unique_ptr<Scenario> build(const Variant& v) {
    ScenarioOpts o;
    o.delay = ms(20);
    o.client_actions = {{ms(10), AppAction::Kind::open}, {ms(300), AppAction::Kind::send, 1000, 0, v.idle ? 120 : 400}};
    if (v.idle) o.client_actions.push_back({sec(12), AppAction::Kind::send, 1000, 0, 120});
    o.client_actions.push_back({sec(30), AppAction::Kind::close});
    o.server_actions = {{ms(1), AppAction::Kind::listen},
                        {ms(500), AppAction::Kind::send, 700, 0, 60},
                        {sec(31), AppAction::Kind::close}};
    const std::string rcvbuf_attr = "TCP Parameters.Receive Buffer";
    std::vector<std::pair<std::string, AttrValue>> common = {
        {"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1000}}},
        {"TCP Parameters.Slow-Start Initial Count", AttrValue{v.initial_count}},
        {rcvbuf_attr, AttrValue{std::int64_t{v.scaled ? 262144 : 65535}}},
        {"TCP Parameters.Selective ACK (SACK)", AttrValue{std::string(v.sack ? "Enabled" : "Disabled")}},
        {"TCP Parameters.ECN Capability", AttrValue{std::string(v.ecn ? "Enabled" : "Disabled")}},
        {"TCP Parameters.Window Scaling", AttrValue{std::string(v.scaled ? "Enabled" : "Disabled")}},
        {"TCP Parameters.Segment Send Threshold",
         AttrValue{std::string(v.byte_boundary ? "Byte Boundary" : "MSS Boundary")}}};
    if (v.flavour == "Basic") {
        // The "Default" preset carries Fast Recovery = Reno, which on its own derives Reno.
        common.push_back({"TCP Parameters.Fast Retransmit", AttrValue{std::string("Disabled")}});
        common.push_back({"TCP Parameters.Fast Recovery", AttrValue{std::string("Disabled")}});
    } else {
        common.push_back({"TCP Parameters.Fast Retransmit", AttrValue{std::string("Enabled")}});
        common.push_back({"TCP Parameters.Fast Recovery",
                          AttrValue{std::string(v.flavour == "Tahoe" ? "Disabled" : v.flavour)}});
    }
    o.client_attrs = common;
    o.server_attrs = common;
    auto s = make_scenario(o);

    struct Seen {
        std::mutex mu;
        std::map<std::tuple<ObjId, int, Seq>, int> sends;
    };
    auto seen = std::make_shared<Seen>();
    const Loss loss = v.loss;
    s->b->ip()->drop = [seen, loss](ObjId from, const SegFields& f) {
        if (loss == Loss::none) return false;
        std::uint32_t len = f.data_len;
        if ((f.flags & flag::syn) != 0 && len > 0) --len;
        if ((f.flags & flag::fin) != 0 && len > 0) --len;
        if (len == 0) return false;
        int nth = 0;
        {
            std::lock_guard lk(seen->mu);
            nth = seen->sends[{from, f.src_port, f.seq}]++;
        }
        const Seq block = f.seq / 1000;
        switch (loss) {
            case Loss::periodic: return nth == 0 && block % 13 == 7;
            // Three consecutive blocks in one window: several losses per window, so partial
            // acknowledgements, SACK holes and (for Reno and Tahoe) timeouts.
            case Loss::burst: return nth == 0 && block % 40 >= 20 && block % 40 <= 22;
            // One block lost twice: the retransmission is lost too, so the timer has to fire.
            case Loss::retrans: return nth <= 1 && block % 60 == 30;
            case Loss::none: break;
        }
        return false;
    };
    if (v.ecn) {
        s->b->ip()->mark_ce = [](ObjId, const SegFields& f) {
            return f.data_len > 0 && (f.seq / 1000) % 9 == 4;
        };
    }
    return s;
}

std::vector<Variant> variants() {
    std::vector<Variant> out;
    for (const char* fl : {"Basic", "Tahoe", "Reno", "New Reno"})
        for (bool sack : {false, true})
            for (bool byte : {false, true})
                for (Loss loss : {Loss::none, Loss::periodic, Loss::burst, Loss::retrans})
                    out.push_back(Variant{fl, sack, byte, loss});
    for (const char* fl : {"Reno", "New Reno"})
        for (bool sack : {false, true}) {
            out.push_back(Variant{fl, sack, false, Loss::none, true});
            out.push_back(Variant{fl, sack, false, Loss::periodic, true});
            out.push_back(Variant{fl, sack, false, Loss::periodic, false, true});
            out.push_back(Variant{fl, sack, true, Loss::burst, true, false, true});
            out.push_back(Variant{fl, sack, false, Loss::periodic, false, false, false, -1});
        }
    out.push_back(Variant{"Tahoe", false, false, Loss::none, false, true});
    out.push_back(Variant{"Basic", false, false, Loss::periodic, true});
    return out;
}

}  // namespace

TEST_CASE("congestion-control hook neutrality: full trace dump of the reference flavours", "[.][neutrality]") {
    const char* dir = std::getenv("NETLAB_TCP_DUMP_DIR");
    if (dir) std::filesystem::create_directories(dir);
    int lossy_with_retrans = 0;
    for (const Variant& v : variants()) {
        INFO(v.name());
        auto s = build(v);
        REQUIRE(s->b->run(sec(40)));
        CHECK(s->b->net().errors().empty());
        if (v.loss != Loss::none && s->b->stat_sum(s->client, "TCP.Retransmission Count") > 0) ++lossy_with_retrans;
        if (dir) {
            std::ofstream f(std::filesystem::path(dir) / (v.name() + ".txt"));
            f << full_snapshot(*s);
        }
    }
    CHECK(lossy_with_retrans > 40);
}
