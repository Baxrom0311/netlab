// Malformed / truncated / hostile inputs. Under ASan+UBSan none of these may crash or leak.
#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <random>

#include "nlm_generated.h"
#include "test_helpers.hpp"

using namespace netlab::model;
namespace fb = netlab::model::fb;

namespace {

std::vector<std::uint8_t> finish(flatbuffers::FlatBufferBuilder& b, flatbuffers::Offset<fb::Model> root) {
    b.Finish(root, "NLM1");
    return {b.GetBufferPointer(), b.GetBufferPointer() + b.GetSize()};
}

// If a hostile buffer loads at all, the result must be a fully valid, writable model.
void check_consistent(const std::expected<Model, Error>& r) {
    if (r.has_value()) {
        REQUIRE(validate(*r).has_value());
        REQUIRE(write(*r).has_value());
    } else {
        REQUIRE_FALSE(r.error().message.empty());
    }
}

}  // namespace

TEST_CASE("trivially bad inputs are rejected", "[model][hostile]") {
    CHECK(load({}).error().code == ErrorCode::NotNlm);
    const std::vector<std::uint8_t> three{1, 2, 3};
    CHECK(load(three).error().code == ErrorCode::NotNlm);
    std::vector<std::uint8_t> zeros(64, 0);
    CHECK(load(zeros).error().code == ErrorCode::NotNlm);
    auto bytes = *write(nlmtest::make_sample_model());
    bytes[4] = 'X';
    CHECK(load(bytes).error().code == ErrorCode::NotNlm);
}

TEST_CASE("every truncation of a valid file fails cleanly", "[model][hostile]") {
    const auto bytes = *write(nlmtest::make_sample_model());
    for (std::size_t n = 0; n < bytes.size(); ++n) {
        auto r = load(std::span<const std::uint8_t>(bytes.data(), n));
        // The last few bytes may be alignment padding of the innermost object; everything shorter
        // than that must be refused, and anything accepted must be fully consistent.
        if (n + 16 < bytes.size()) REQUIRE_FALSE(r.has_value());
        check_consistent(r);
    }
    REQUIRE(load(bytes).has_value());
}

TEST_CASE("byte-flip fuzz never crashes", "[model][hostile][fuzz]") {
    const auto bytes = *write(nlmtest::make_sample_model());
    std::mt19937 rng(0xC0FFEE);
    std::size_t ok = 0, err = 0;
    for (int it = 0; it < 30000; ++it) {
        auto buf = bytes;
        const int flips = 1 + static_cast<int>(rng() % 8);
        for (int f = 0; f < flips; ++f) buf[rng() % buf.size()] = static_cast<std::uint8_t>(rng());
        if (rng() % 8 == 0) buf.resize(rng() % buf.size());
        auto r = load(buf);
        check_consistent(r);
        (r ? ok : err)++;
    }
    INFO("accepted " << ok << " rejected " << err);
    CHECK(err > 0);
}

TEST_CASE("random bytes never crash", "[model][hostile][fuzz]") {
    std::mt19937 rng(42);
    for (int it = 0; it < 30000; ++it) {
        std::vector<std::uint8_t> buf(rng() % 600);
        for (auto& b : buf) b = static_cast<std::uint8_t>(rng());
        if (buf.size() >= 8 && it % 2 == 0) {
            buf[4] = 'N'; buf[5] = 'L'; buf[6] = 'M'; buf[7] = '1';
            buf[0] = static_cast<std::uint8_t>(8 + rng() % 64);  // plausible root offset
            buf[1] = buf[2] = buf[3] = 0;
        }
        check_consistent(load(buf));
    }
}

TEST_CASE("string sharing amplification is refused", "[model][hostile]") {
    flatbuffers::FlatBufferBuilder b;
    auto big = b.CreateString(std::string(1 << 20, 'a'));
    std::vector<flatbuffers::Offset<fb::Node>> nodes;
    for (int i = 0; i < 20000; ++i) nodes.push_back(fb::CreateNode(b, big, big, big));
    auto nv = b.CreateVector(nodes);
    auto name = b.CreateString("m");
    auto bytes = finish(b, fb::CreateModel(b, 1, 0, name, {}, {}, {}, {}, {}, {}, nv));
    auto t0 = std::chrono::steady_clock::now();
    auto r = load(bytes);
    auto ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    REQUIRE_FALSE(r.has_value());
    CHECK(r.error().code == ErrorCode::LimitExceeded);
    CHECK(ms < 2000);
}

TEST_CASE("exponential table sharing (DAG bomb) is refused quickly", "[model][hostile]") {
    flatbuffers::FlatBufferBuilder b;
    auto cur = fb::CreateValue(b);
    for (int level = 0; level < 10; ++level) {
        std::vector<flatbuffers::Offset<fb::Value>> kids(50, cur);
        auto items = b.CreateVector(kids);
        cur = fb::CreateValue(b, fb::ValueKind::List, false, 0, 0.0, {}, items);
    }
    auto nm = b.CreateString("bomb");
    std::vector<flatbuffers::Offset<fb::NamedValue>> ext{fb::CreateNamedValue(b, nm, cur)};
    auto name = b.CreateString("m");
    auto bytes = finish(b, fb::CreateModel(b, 1, 0, name, {}, {}, {}, {}, {}, {}, {}, {}, {}, b.CreateVector(ext)));
    auto t0 = std::chrono::steady_clock::now();
    auto r = load(bytes);
    auto ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    REQUIRE_FALSE(r.has_value());
    CHECK(r.error().code == ErrorCode::Malformed);
    CHECK(ms < 2000);
}

TEST_CASE("deeply nested values hit the depth limit", "[model][hostile]") {
    flatbuffers::FlatBufferBuilder b;
    auto cur = fb::CreateValue(b);
    for (int level = 0; level < 60; ++level) {
        std::vector<flatbuffers::Offset<fb::Value>> kids{cur};
        cur = fb::CreateValue(b, fb::ValueKind::List, false, 0, 0.0, {}, b.CreateVector(kids));
    }
    auto nm = b.CreateString("deep");
    std::vector<flatbuffers::Offset<fb::NamedValue>> ext{fb::CreateNamedValue(b, nm, cur)};
    auto name = b.CreateString("m");
    auto bytes = finish(b, fb::CreateModel(b, 1, 0, name, {}, {}, {}, {}, {}, {}, {}, {}, {}, b.CreateVector(ext)));
    auto r = load(bytes);
    REQUIRE_FALSE(r.has_value());
    CHECK(r.error().code == ErrorCode::LimitExceeded);
    CHECK(r.error().path.rfind("extensions[0].value.items[0]", 0) == 0);
}

TEST_CASE("unknown enum values are reported with a path", "[model][hostile]") {
    flatbuffers::FlatBufferBuilder b;
    auto ln = b.CreateString("l");
    std::vector<flatbuffers::Offset<fb::LinkModel>> lms{
        fb::CreateLinkModel(b, ln, static_cast<fb::LinkKind>(200), 1e6, 0, fb::ErrorKind::None, 0.0, {})};
    auto name = b.CreateString("m");
    auto bytes = finish(b, fb::CreateModel(b, 1, 0, name, {}, {}, {}, b.CreateVector(lms)));
    auto r = load(bytes);
    REQUIRE_FALSE(r.has_value());
    CHECK(r.error().path == "link_models[0].kind");
}

TEST_CASE("a newer minor version still loads; unknown fields are ignored", "[model][version]") {
    flatbuffers::FlatBufferBuilder b;
    auto name = b.CreateString("future");
    auto bytes = finish(b, fb::CreateModel(b, 1, 7, name));
    auto r = load(bytes);
    REQUIRE(r.has_value());
    CHECK(r->format_minor == 7);
    CHECK(r->name == "future");
    // Re-writing emits the current minor.
    auto again = load(*write(*r));
    REQUIRE(again.has_value());
    CHECK(again->format_minor == kFormatMinor);
}

TEST_CASE("semantic violations inside a well-formed file are caught by load", "[model][hostile]") {
    flatbuffers::FlatBufferBuilder b;
    auto name = b.CreateString("m");
    auto nn = b.CreateString("n1");
    auto nmodel = b.CreateString("nonexistent");
    std::vector<flatbuffers::Offset<fb::Node>> nodes{fb::CreateNode(b, nn, {}, nmodel)};
    auto bytes = finish(b, fb::CreateModel(b, 1, 0, name, {}, {}, {}, {}, {}, {}, b.CreateVector(nodes)));
    auto r = load(bytes);
    REQUIRE_FALSE(r.has_value());
    CHECK(r.error().code == ErrorCode::Invalid);
    CHECK(r.error().path == "nodes[0].node_model");
}

// The version and the fields have to agree, and a disagreement is REFUSED rather than patched -
// the rule `kFsmEncodingVersion` lives by, transposed onto a format where an absent scalar
// cannot be told from its default. What IS checkable is the other direction: a field that is set
// where the declared version says it cannot be.
TEST_CASE("a placed module in a document that predates positions is refused",
          "[model][hostile][version]") {
    flatbuffers::FlatBufferBuilder b;
    auto pm = fb::CreateProcessModel(b, b.CreateString("p"));
    std::vector<flatbuffers::Offset<fb::ProcessModel>> pms{pm};
    auto mod = fb::CreateModule(b, b.CreateString("m"), fb::ModuleKind::Processor,
                                b.CreateString("p"), 0, 7.0, 9.0, /*has_position=*/true);
    std::vector<flatbuffers::Offset<fb::Module>> mods{mod};
    auto nm = fb::CreateNodeModel(b, b.CreateString("n"), 0, 0, b.CreateVector(mods));
    std::vector<flatbuffers::Offset<fb::NodeModel>> nms{nm};
    auto root = fb::CreateModel(b, kFormatMajor, /*format_minor=*/0, b.CreateString("doc"), 0,
                                b.CreateVector(nms), b.CreateVector(pms));
    const auto bytes = finish(b, root);
    const auto r = load(bytes);
    REQUIRE_FALSE(r.has_value());
    CHECK(r.error().code == ErrorCode::UnsupportedVersion);
    CHECK(r.error().path == "node_models[0].modules[0].has_position");
    CHECK(r.error().message.find("predates module positions") != std::string::npos);
}

TEST_CASE("a self description in a document that predates it is refused", "[model][hostile][version]") {
    for (const std::uint16_t minor : {static_cast<std::uint16_t>(kSelfdescMinor - 1), kSelfdescMinor}) {
        flatbuffers::FlatBufferBuilder b;
        std::vector<flatbuffers::Offset<fb::SelfdescCharacteristic>> sds{
            fb::CreateSelfdescCharacteristic(b, b.CreateString("Vendor"), fb::SelfdescComparator::Equals,
                                             b.CreateString("Cisco Systems"))};
        auto nm = fb::CreateNodeModel(b, b.CreateString("n"), 0, 0, 0, 0, b.CreateVector(sds));
        std::vector<flatbuffers::Offset<fb::NodeModel>> nms{nm};
        auto root = fb::CreateModel(b, kFormatMajor, minor, b.CreateString("doc"), 0, b.CreateVector(nms));
        const auto r = load(finish(b, root));
        if (minor < kSelfdescMinor) {
            REQUIRE_FALSE(r.has_value());
            CHECK(r.error().code == ErrorCode::UnsupportedVersion);
            CHECK(r.error().path == "node_models[0].selfdesc");
        } else {
            REQUIRE(r.has_value());
            CHECK(r->node_models[0].selfdesc ==
                  std::vector<SelfdescCharacteristic>{{"Vendor", SelfdescComparator::Equals, "Cisco Systems"}});
        }
    }
}

TEST_CASE("the same document at format minor 1 loads", "[model][hostile][version]") {
    flatbuffers::FlatBufferBuilder b;
    auto pm = fb::CreateProcessModel(b, b.CreateString("p"));
    std::vector<flatbuffers::Offset<fb::ProcessModel>> pms{pm};
    auto mod = fb::CreateModule(b, b.CreateString("m"), fb::ModuleKind::Processor,
                                b.CreateString("p"), 0, 7.0, 9.0, /*has_position=*/true);
    std::vector<flatbuffers::Offset<fb::Module>> mods{mod};
    auto nm = fb::CreateNodeModel(b, b.CreateString("n"), 0, 0, b.CreateVector(mods));
    std::vector<flatbuffers::Offset<fb::NodeModel>> nms{nm};
    auto root = fb::CreateModel(b, kFormatMajor, kModulePositionMinor, b.CreateString("doc"), 0,
                                b.CreateVector(nms), b.CreateVector(pms));
    const auto bytes = finish(b, root);
    const auto r = load(bytes);
    REQUIRE(r.has_value());
    CHECK(r->node_models[0].modules[0].has_position);
    CHECK(r->node_models[0].modules[0].x == 7.0);
    CHECK(r->node_models[0].modules[0].y == 9.0);
}

// The same rule for a statistic wire's triggers (format minor 5, finding K115): a wire that says it
// fires on its falling edge only is refused in a document that declares minor 4, and the same
// wire with no trigger fields -- what an older writer produced -- reads as both edges.
namespace {
std::vector<std::uint8_t> one_wire_document(std::uint16_t minor, bool falling_only) {
    flatbuffers::FlatBufferBuilder b;
    auto pm = fb::CreateProcessModel(b, b.CreateString("p"));
    std::vector<flatbuffers::Offset<fb::ProcessModel>> pms{pm};
    std::vector<flatbuffers::Offset<fb::Module>> mods{
        fb::CreateModule(b, b.CreateString("a"), fb::ModuleKind::Processor, b.CreateString("p")),
        fb::CreateModule(b, b.CreateString("z"), fb::ModuleKind::Processor, b.CreateString("p"))};
    const auto cn = b.CreateString("w");
    const auto sm = b.CreateString("a");
    const auto dm = b.CreateString("z");
    const auto ss = b.CreateString("s");
    const auto ds = b.CreateString("0");
    std::vector<flatbuffers::Offset<fb::Connection>> cons{
        falling_only ? fb::CreateConnection(b, cn, fb::ConnKind::StatWire, sm, 0, dm, 0, ss, ds, /*attrs=*/0,
                                                 /*trig_rising=*/false)
                     : fb::CreateConnection(b, cn, fb::ConnKind::StatWire, sm, 0, dm, 0, ss, ds)};
    auto nm = fb::CreateNodeModel(b, b.CreateString("n"), 0, 0, b.CreateVector(mods), b.CreateVector(cons));
    std::vector<flatbuffers::Offset<fb::NodeModel>> nms{nm};
    auto root = fb::CreateModel(b, kFormatMajor, minor, b.CreateString("doc"), 0, b.CreateVector(nms),
                                b.CreateVector(pms));
    return finish(b, root);
}
}  // namespace

TEST_CASE("a statistic wire's triggers in a document that predates them are refused", "[model][hostile][version]") {
    const auto r = load(one_wire_document(kStatwireTriggerMinor - 1, true));
    REQUIRE_FALSE(r.has_value());
    CHECK(r.error().code == ErrorCode::UnsupportedVersion);
    CHECK(r.error().path == "node_models[0].connections[0].triggers");
    CHECK(r.error().message.find("predates them") != std::string::npos);
    const auto ok = load(one_wire_document(kStatwireTriggerMinor, true));
    REQUIRE(ok.has_value());
    CHECK_FALSE(ok->node_models[0].connections[0].triggers.rising);
    CHECK(ok->node_models[0].connections[0].triggers.falling);
}

// Minor 4, the stream attributes', is the minor just below the triggers': a binary document that
// declares it, carrying a stream with an attribute and a statistic wire with no trigger fields,
// loads with both; the same document whose wire is falling edge only is refused at the wire.
static std::vector<std::uint8_t> stream_attr_and_wire_document(std::uint16_t minor, bool falling_only) {
    flatbuffers::FlatBufferBuilder b;
    auto pm = fb::CreateProcessModel(b, b.CreateString("p"));
    std::vector<flatbuffers::Offset<fb::ProcessModel>> pms{pm};
    std::vector<flatbuffers::Offset<fb::Module>> mods{
        fb::CreateModule(b, b.CreateString("a"), fb::ModuleKind::Processor, b.CreateString("p")),
        fb::CreateModule(b, b.CreateString("z"), fb::ModuleKind::Processor, b.CreateString("p"))};
    std::vector<flatbuffers::Offset<fb::NamedValue>> at{
        fb::CreateNamedValue(b, b.CreateString("ip addr index"), fb::CreateValue(b, fb::ValueKind::Int, false, 3))};
    const auto attrs = b.CreateVector(at);
    std::vector<flatbuffers::Offset<fb::Connection>> cons{
        fb::CreateConnection(b, b.CreateString("s"), fb::ConnKind::Stream, b.CreateString("a"), 0, b.CreateString("z"), 0,
                             0, 0, attrs),
        fb::CreateConnection(b, b.CreateString("w"), fb::ConnKind::StatWire, b.CreateString("a"), 0, b.CreateString("z"), 0,
                             b.CreateString("x"), b.CreateString("0"), /*attrs=*/0, /*trig_rising=*/!falling_only)};
    auto nm = fb::CreateNodeModel(b, b.CreateString("n"), 0, 0, b.CreateVector(mods), b.CreateVector(cons));
    std::vector<flatbuffers::Offset<fb::NodeModel>> nms{nm};
    auto root = fb::CreateModel(b, kFormatMajor, minor, b.CreateString("doc"), 0, b.CreateVector(nms),
                                b.CreateVector(pms));
    return finish(b, root);
}

TEST_CASE("a minor-4 document loads with its stream attributes, and is refused with triggers",
          "[model][hostile][version]") {
    STATIC_REQUIRE(kStreamAttrsMinor + 1 == kStatwireTriggerMinor);
    const auto ok = load(stream_attr_and_wire_document(kStreamAttrsMinor, false));
    REQUIRE(ok.has_value());
    const auto& c = ok->node_models[0].connections;
    REQUIRE(c.size() == 2);
    REQUIRE(c[0].attrs.size() == 1);
    CHECK(c[0].attrs[0].name == "ip addr index");
    CHECK(c[0].attrs[0].value == Value::integer(3));
    CHECK(c[1].triggers == WireTriggers{});
    const auto refused = load(stream_attr_and_wire_document(kStreamAttrsMinor, true));
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code == ErrorCode::UnsupportedVersion);
    CHECK(refused.error().path == "node_models[0].connections[1].triggers");
    const auto current = load(stream_attr_and_wire_document(kStatwireTriggerMinor, true));
    REQUIRE(current.has_value());
    CHECK_FALSE(current->node_models[0].connections[1].triggers.rising);
}

TEST_CASE("a statistic wire older than its triggers reads as both edges", "[model][hostile][version]") {
    const auto r = load(one_wire_document(kStatwireTriggerMinor - 1, false));
    REQUIRE(r.has_value());
    CHECK(r->node_models[0].connections[0].triggers == WireTriggers{});
    CHECK(r->node_models[0].connections[0].triggers.rising);
    CHECK(r->node_models[0].connections[0].triggers.falling);
}

// A minor-0 document whose modules carry NO position is an ordinary old document and opens.
TEST_CASE("a document that predates positions opens with its modules unplaced",
          "[model][hostile][version]") {
    flatbuffers::FlatBufferBuilder b;
    auto pm = fb::CreateProcessModel(b, b.CreateString("p"));
    std::vector<flatbuffers::Offset<fb::ProcessModel>> pms{pm};
    auto mod = fb::CreateModule(b, b.CreateString("m"), fb::ModuleKind::Processor,
                                b.CreateString("p"));
    std::vector<flatbuffers::Offset<fb::Module>> mods{mod};
    auto nm = fb::CreateNodeModel(b, b.CreateString("n"), 0, 0, b.CreateVector(mods));
    std::vector<flatbuffers::Offset<fb::NodeModel>> nms{nm};
    auto root = fb::CreateModel(b, kFormatMajor, /*format_minor=*/0, b.CreateString("doc"), 0,
                                b.CreateVector(nms), b.CreateVector(pms));
    const auto bytes = finish(b, root);
    const auto r = load(bytes);
    REQUIRE(r.has_value());
    CHECK_FALSE(r->node_models[0].modules[0].has_position);
    CHECK(r->format_minor == 0);
}
