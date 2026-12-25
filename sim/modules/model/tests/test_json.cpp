#include <catch2/catch_test_macros.hpp>
#include <fstream>
#include <iterator>

#include "json_codec.hpp"
#include "netlab/testing/bytes.hpp"
#include "test_helpers.hpp"

using namespace netlab::model;

namespace {
std::string read_file(const std::string& p) {
    std::ifstream f(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}
}  // namespace

TEST_CASE("model -> json -> model is lossless and byte-identical", "[model][json]") {
    const Model m = nlmtest::make_sample_model();
    const auto text = json::to_json(m);
    auto back = json::from_json(text);
    REQUIRE(back.has_value());
    CHECK(*back == m);
    CHECK(netlab::testing::bytes_cmp(*write(*back), *write(m)) == "equal");
    CHECK(json::to_json(*back) == text);
}

TEST_CASE("json parser is strict with paths", "[model][json]") {
    auto r = json::from_json(R"({"name":"x","nodes":[{"name":"a","bogus":1}]})");
    REQUIRE_FALSE(r.has_value());
    CHECK(r.error().path == "nodes[0].bogus");
    auto r2 = json::from_json(R"({"name":"x","nodes":[{"name":5}]})");
    REQUIRE_FALSE(r2.has_value());
    CHECK(r2.error().path == "nodes[0].name");
    auto r3 = json::from_json("{not json");
    REQUIRE_FALSE(r3.has_value());
    CHECK(r3.error().code == ErrorCode::Malformed);
    auto r4 = json::from_json(R"({"name":"x","extensions":[{"name":"e","value":{"t":"wat"}}]})");
    REQUIRE_FALSE(r4.has_value());
    CHECK(r4.error().path == "extensions[0].value.t");
}

// Issue #249: the External System Interface is refused by name, and a model document is one of
// the doors it could come in by. An esys module is not "an unknown kind"; the error says what it
// is and that it is refused, and names the field.
TEST_CASE("json refuses an External System module in its own name", "[model][json][esys]") {
    auto r = json::from_json(
        R"({"name":"x","node_models":[{"name":"n","modules":[{"name":"cosim","kind":"esys"}]}]})");
    REQUIRE_FALSE(r.has_value());
    CHECK(r.error().path == "node_models[0].modules[0].kind");
    CHECK(r.error().message.find("External System (esys) module") != std::string::npos);
    CHECK(r.error().message.find("refuses by name") != std::string::npos);
    // and it is a refusal of that kind, not of the document: the same module as a processor loads
    auto ok = json::from_json(
        R"({"name":"x","node_models":[{"name":"n","modules":[{"name":"cosim","kind":"processor"}]}]})");
    CHECK(ok.has_value());
    // any other unknown kind keeps the generic answer
    auto other = json::from_json(
        R"({"name":"x","node_models":[{"name":"n","modules":[{"name":"m","kind":"wat"}]}]})");
    REQUIRE_FALSE(other.has_value());
    CHECK(other.error().message.find("unknown value 'wat'") != std::string::npos);
}

TEST_CASE("checked-in sample.json matches the in-code sample model", "[model][json]") {
    const auto text = read_file(std::string(NLM_TEST_DATA_DIR) + "/sample.json");
    REQUIRE_FALSE(text.empty());
    auto m = json::from_json(text);
    REQUIRE(m.has_value());
    CHECK(*m == nlmtest::make_sample_model());
}

// Regenerates tests/data/sample.json: netlab_model_tests "[regen]"
TEST_CASE("regenerate sample.json", "[.][regen]") {
    std::ofstream f(std::string(NLM_TEST_DATA_DIR) + "/sample.json", std::ios::binary | std::ios::trunc);
    f << json::to_json(nlmtest::make_sample_model()) << "\n";
    REQUIRE(f.good());
}

TEST_CASE("json carries a statistic wire's triggers, and refuses them where the version cannot hold them",
          "[model][json]") {
    Model m = nlmtest::make_sample_model();
    Connection& w = m.node_models[0].connections[2];
    REQUIRE(w.kind == ConnKind::StatWire);
    w.triggers = WireTriggers{.rising = false, .falling = false, .repeated = true, .zero_crossing = true,
                              .low = 0.0, .high = 3.16e-13};
    const auto back = json::from_json(json::to_json(m));
    REQUIRE(back.has_value());
    CHECK(*back == m);

    // A wire that says nothing about its triggers is a minor-2 wire: both edges, nothing else.
    const auto old = json::from_json(R"({"format_major": 1, "format_minor": 2, "name": "old",
        "node_models": [{"name": "n",
            "modules": [{"name": "a", "kind": "processor", "process_model": "p"},
                        {"name": "z", "kind": "processor", "process_model": "p"}],
            "connections": [{"name": "w", "kind": "statwire", "src_module": "a", "dst_module": "z",
                             "src_stat": "s", "dst_stat": "0"}]}],
        "process_models": [{"name": "p"}]})");
    REQUIRE(old.has_value());
    CHECK(old->node_models[0].connections[0].triggers == WireTriggers{});

    // Minor 4, the stream attributes' minor, is the one just below: a minor-4 document that carries
    // triggers is refused, and the same document without them -- its stream attribute kept --
    // decodes, attribute and all.
    STATIC_REQUIRE(kStatwireTriggerMinor - 1 == kStreamAttrsMinor);
    m.format_minor = kStatwireTriggerMinor - 1;
    REQUIRE(m.node_models[0].connections[0].attrs.size() == 1);  // s_gen_tx: `ip addr index`
    const auto refused = json::from_json(json::to_json(m));
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().path == "node_models[0].connections[2].triggers");
    CHECK(refused.error().message.find("predates them") != std::string::npos);
    w.triggers = {};
    const auto minor4 = json::from_json(json::to_json(m));
    REQUIRE(minor4.has_value());
    CHECK(minor4->format_minor == kStreamAttrsMinor);
    CHECK(minor4->node_models[0].connections[0].attrs == m.node_models[0].connections[0].attrs);
    CHECK(minor4->node_models[0].connections[2].triggers == WireTriggers{});
}

TEST_CASE("json carries a node model's self description, and refuses one the version cannot hold",
          "[model][json][selfdesc]") {
    Model m = nlmtest::make_sample_model();
    m.node_models[0].selfdesc = {{"machine type", SelfdescComparator::Equals, "router"},
                                 {"Model Attributes", SelfdescComparator::Is, ""}};
    const auto back = json::from_json(json::to_json(m));
    REQUIRE(back.has_value());
    CHECK(*back == m);
    const auto bin = load(*write(m));
    REQUIRE(bin.has_value());
    CHECK(bin->node_models[0].selfdesc == m.node_models[0].selfdesc);

    // The sample also carries a stream attribute (kStreamAttrsMinor) and a wire's triggers
    // (kStatwireTriggerMinor), later minors' fields, which the decoder meets first and refuses for
    // their own reasons. Only the field under test may stay.
    for (auto& nm : m.node_models)
        for (auto& c : nm.connections) {
            c.attrs.clear();
            c.triggers = {};
        }
    for (auto& st : m.streams) st.attrs.clear();
    m.format_minor = kSelfdescMinor - 1;
    const auto refused = json::from_json(json::to_json(m));
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().path == "node_models[0].selfdesc");
    CHECK(refused.error().message.find("predates it") != std::string::npos);
}

TEST_CASE("json carries a module's position, and refuses one the version cannot hold",
          "[model][json]") {
    Model m = nlmtest::make_sample_model();
    m.node_models[0].modules[0].x = 12.5;
    m.node_models[0].modules[0].y = -7.0;
    m.node_models[0].modules[0].has_position = true;
    const auto text = json::to_json(m);
    const auto back = json::from_json(text);
    REQUIRE(back.has_value());
    CHECK(*back == m);

    // The loader's version rule, in the other door. A hand-written JSON is exactly where the
    // declared minor and the fields can disagree.
    m.format_minor = 0;
    const auto refused = json::from_json(json::to_json(m));
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().path == "node_models[0].modules[0].has_position");
    CHECK(refused.error().message.find("predates module positions") != std::string::npos);
}

TEST_CASE("json carries a stream's attributes, and refuses them in a version that predates them",
          "[model][json]") {
    Model m = nlmtest::make_sample_model();
    REQUIRE(m.node_models[0].connections[0].attrs.size() == 1);  // s_gen_tx: `ip addr index`
    Stream st;  // h1.sink -> h2.gen, an inter-node stream (format minor 2) with an attribute
    st.name = "h1_h2";
    st.src_node = "h1";
    st.src_module = "sink";
    st.dst_node = "h2";
    st.dst_module = "gen";
    st.delay = netlab::SimTime::from_us(1);
    st.attrs = {NamedValue{"ip addr index", Value::integer(2)}};
    m.streams.push_back(st);
    REQUIRE(validate(m).has_value());
    const auto back = json::from_json(json::to_json(m));
    REQUIRE(back.has_value());
    CHECK(*back == m);

    // Format minor 4's rule, as minor 1's above: the declared minor and the fields must agree. The
    // sample's wire triggers are minor 5's, and would be refused first.
    m.node_models[0].connections[2].triggers = {};
    m.format_minor = kStreamAttrsMinor - 1;
    const auto refused = json::from_json(json::to_json(m));
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().path == "node_models[0].connections[0].attrs");
    CHECK(refused.error().message.find("predates them") != std::string::npos);
    m.node_models[0].connections[0].attrs.clear();
    const auto refused_stream = json::from_json(json::to_json(m));
    REQUIRE_FALSE(refused_stream.has_value());
    CHECK(refused_stream.error().path == "streams[0].attrs");

    // A statistic wire carries no attributes.
    Model w = nlmtest::make_sample_model();
    w.node_models[0].connections[2].attrs = {NamedValue{"ip addr index", Value::integer(0)}};  // w_busy
    const auto bad = validate(w);
    REQUIRE_FALSE(bad.has_value());
    CHECK(bad.error().path == "node_models[0].connections[2].attrs");
}
