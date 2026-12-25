#pragma once
// In-memory representation of a NetLab model (.nlm). Plain value types; no FlatBuffers here.
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "netlab/core/time.hpp"

namespace netlab::model {

inline constexpr std::uint16_t kFormatMajor = 1;
// Raised to 5 when a statistic wire learnt to carry its triggers (`Connection::triggers`, finding
// K115): which changes of the source statistic interrupt the destination. Before it every wire
// fired on both edges, which is what a document of an older minor still reads as.
//
// Raised to 4 when a stream learnt to carry attributes (`Connection::attrs`, `Stream::attrs`), as a
// stream object in the engine always could (`process::Network::set_attr` on a stream's objid).
// Our IP layer finds its interfaces by them -- the stream that reaches an interface carries
// `ip addr index` (ip/src/dispatch.cpp, `discover_streams`) -- so before this an IP node could
// not be written down in a file at all (sim/docs/ns3dev.md, "A network document").
//
// Raised to 3 when a node model learnt its self-description (`NodeModel::selfdesc`), the
// reference's `selfdesc core` requirements, which the device library carries (node-models.md).
//
// Raised to 2 when the format learnt to say what the engine could always do: a packet stream
// between modules of two DIFFERENT nodes (`Model::streams`). Before it, a file's only inter-node
// connectivity was a `Link` between transceivers, which `process::Network` has none of, so a
// network of FSM process models could not be written down at all.
//
// Raised to 1 when a module learnt to carry the position the node editor draws it at. Fields are
// only ever appended, so a minor is forward-readable in both directions: this build opens a
// minor-0 document (its modules simply carry no position) and an older build opens one of ours
// (it does not see the two coordinates). The writer always stamps the CURRENT minor, which is
// what "read the old, write the new" means here - see sim/docs/model-authoring.md 4a.
inline constexpr std::uint16_t kFormatMinor = 5;
// The first minor in which `Module::has_position` means anything. A document that declares a
// minor below this and carries a placed module is REFUSED by the loader rather than patched: the
// version and the fields have to agree, which is the rule `kFsmEncodingVersion` lives by.
inline constexpr std::uint16_t kModulePositionMinor = 1;
// The first minor in which `Model::streams` means anything, by the same rule: a document that
// declares a lower minor and carries an inter-node stream is refused rather than patched.
inline constexpr std::uint16_t kInterNodeStreamMinor = 2;
// The first minor in which `NodeModel::selfdesc` means anything, by the same rule.
inline constexpr std::uint16_t kSelfdescMinor = 3;
// The first minor in which a connection or a stream carries attributes, by the same rule.
inline constexpr std::uint16_t kStreamAttrsMinor = 4;
// The first minor in which a statistic wire's `triggers` mean anything. A document that declares a
// lower minor and carries a wire whose triggers are not the default (both edges, nothing else) is
// refused rather than patched, by the same rule.
inline constexpr std::uint16_t kStatwireTriggerMinor = 5;

// Hard limits enforced by validator/loader (hostile-input protection).
inline constexpr int kMaxValueDepth = 32;
inline constexpr int kMaxAttrDefDepth = 16;
inline constexpr std::size_t kMaxNameLength = 256;
inline constexpr std::size_t kMaxFileBytes = 256u * 1024u * 1024u;

enum class ValueKind : std::uint8_t { Bool = 0, Int, Double, String, Enum, List, Compound };
enum class ModuleKind : std::uint8_t { Processor = 0, Queue, Transmitter, Receiver, Generator, Sink, Other };
enum class ConnKind : std::uint8_t { Stream = 0, StatWire };
enum class LinkKind : std::uint8_t { PointToPoint = 0, Bus, Radio };
enum class ErrorKind : std::uint8_t { None = 0, BitErrorRate, PacketErrorRate };
enum class FieldType : std::uint8_t { Integer = 0, Float, Bytes, Packet };
enum class TargetKind : std::uint8_t { Node = 0, Link, Global };
// `Disabled` means the statistic keeps its scalar and drops its vector; `NotCollected` means it
// is not collected at all, which is what the reference's probe file expresses by omission and
// what a model reads back through `op_stat_valid`. Findings U1 and K5: the two were one state
// here, so the question a model asks had no answer to give. Decided 2026-12-19 to add the
// third state rather than widen `Disabled`, which would change what a written file means.
enum class StatMode : std::uint8_t { Normal = 0, Sampled, Bucketed, Disabled, NotCollected };
// The comparator a node model's self description stores with a characteristic, in the reference's
// own numbering (ema.h EmaC_Selfdesc_Comparator_*, opnet_constants.h OPC_SELFDESC_CMP_*).
enum class SelfdescComparator : std::uint8_t { Equals = 0, OneOf, Range, Contains, Is };

struct NamedValue;

// A typed attribute value. Only the members relevant for `kind` are meaningful:
//   Bool: b   Int: i   Double: d   String/Enum: s   List: items   Compound: fields (ordered)
struct Value {
    ValueKind kind = ValueKind::Int;
    bool b = false;
    std::int64_t i = 0;
    double d = 0.0;
    std::string s;
    std::vector<Value> items;
    std::vector<NamedValue> fields;

    static Value boolean(bool v);
    static Value integer(std::int64_t v);
    static Value real(double v);
    static Value string(std::string v);
    static Value enumerated(std::string v);
    static Value list(std::vector<Value> v);
    static Value compound(std::vector<NamedValue> v);

    bool operator==(const Value&) const;  // defined in model.cpp (NamedValue incomplete here)
};

struct NamedValue {
    std::string name;
    Value value;
    bool operator==(const NamedValue&) const = default;
};

// Attribute definition (type system entry). Used for node/link/process model interfaces and
// recursively for compound attribute schemas.
struct AttrDef {
    std::string name;
    ValueKind kind = ValueKind::Int;
    ValueKind element_kind = ValueKind::Bool;  // List only (Bool = unused for non-lists)
    bool has_default = false;                 // wire: default_value present
    Value default_value;
    std::vector<std::string> enum_values;     // Enum (or List of Enum)
    std::vector<AttrDef> fields;              // Compound (or List of Compound)
    bool promoted = false;                    // instances / scenarios may override
    std::string derived;                      // non-empty: computed from this expression, read-only
    std::string units;
    std::string group;
    std::string description;
    bool has_range = false;                   // numeric range [min,max] (Int/Double)
    double min = 0.0;
    double max = 0.0;

    static AttrDef make(std::string name, ValueKind kind, Value default_value);
    bool operator==(const AttrDef&) const = default;
};

struct Module {
    std::string name;
    ModuleKind kind = ModuleKind::Processor;
    std::string process_model;  // required for Processor, optional for Queue/Generator, else empty
    std::vector<NamedValue> attrs;
    // WHERE THE EDITOR DRAWS IT: the CENTRE of the module's box, in layout units, which are
    // pixels at 1:1 zoom - the same unit and the same convention as `Node::x`/`Node::y`. The
    // validator asks only that they are finite, exactly as it does of a node's.
    //
    // `has_position` is false on a module nobody has placed, and that is a state with a meaning
    // rather than a missing value: `ui::layout_of_node_model` places such a module itself. So a
    // module added to a node model somebody arranged by hand is placed by the layout engine
    // while its neighbours keep the positions they were given - which is the whole reason the
    // flag is per module (sim/docs/model-authoring.md 4a and open item 6).
    //
    // THESE THREE ARE AT THE END, as `process::StateDef`'s code blocks are, because models are
    // built here with positional aggregate initialisation and a field in the middle would
    // silently shift `attrs` into something else.
    double x = 0.0;
    double y = 0.0;
    bool has_position = false;
    bool operator==(const Module&) const = default;
};

// What a statistic wire fires on: the reference's six statistic-wire triggers, as its node editor
// and `op_ima_obj_attr_get` name them ("rising edge trigger" ... "high threshold trigger"). A
// threshold is a value when its trigger is enabled and absent when it is disabled
// (OPC_BOOLDBL_DISABLED at run time). The default is a new wire's: both edges and nothing else.
// The reference stores the six as one bit set, OPC_TRIG_* in opnet_constants.h:141-147;
// sim/tools/opnet/nodelib_import.py decodes it.
struct WireTriggers {
    bool rising = true;
    bool falling = true;
    bool repeated = false;
    bool zero_crossing = false;
    std::optional<double> low{};   // low threshold trigger
    std::optional<double> high{};  // high threshold trigger
    bool is_default() const { return *this == WireTriggers{}; }
    bool operator==(const WireTriggers&) const = default;
};

struct Connection {
    std::string name;
    ConnKind kind = ConnKind::Stream;
    std::string src_module;
    std::int32_t src_index = 0;
    std::string dst_module;
    std::int32_t dst_index = 0;
    std::string src_stat;  // StatWire only
    std::string dst_stat;  // StatWire only
    // The stream object's own attributes (format minor 4), e.g. IP's `ip addr index`. At the end,
    // for the reason Module's position is, and with a default member initializer so that the
    // positional initialisations written before it (which name eight fields) stay complete.
    std::vector<NamedValue> attrs{};
    // StatWire only (format minor 5, finding K115). After `attrs`, which landed first; set by
    // name, never positionally.
    WireTriggers triggers{};
    bool operator==(const Connection&) const = default;
};

// One characteristic of a node model's self description ("machine type", "Vendor"), which
// op_ima_obj_selfdesc_characteristic_get answers from. sim/docs/node-models.md 1b.
struct SelfdescCharacteristic {
    std::string name;
    SelfdescComparator comparator = SelfdescComparator::Equals;
    std::string value;
    bool operator==(const SelfdescCharacteristic&) const = default;
};

struct NodeModel {
    std::string name;
    std::string description;
    std::vector<AttrDef> attributes;
    std::vector<Module> modules;
    std::vector<Connection> connections;
    std::vector<SelfdescCharacteristic> selfdesc;  // in the node model's order; format minor 3
    bool operator==(const NodeModel&) const = default;
};

// Process-model record. The finite-state-machine tables are owned by a later module; here the
// state table is an opaque generic Value tree.
struct ProcessModel {
    std::string name;
    std::string description;
    std::vector<AttrDef> attributes;
    Value state_table = Value::compound({});
    std::vector<std::string> packet_formats;  // references to PacketFormat names
    std::vector<NamedValue> extensions;
    bool operator==(const ProcessModel&) const = default;
};

struct LinkModel {
    std::string name;
    LinkKind kind = LinkKind::PointToPoint;
    double rate_bps = 0.0;
    SimTime delay;
    ErrorKind error_kind = ErrorKind::None;
    double error_rate = 0.0;
    std::vector<AttrDef> attributes;
    bool operator==(const LinkModel&) const = default;
};

struct PacketField {
    std::string name;
    FieldType type = FieldType::Integer;
    std::uint32_t bits = 0;
    Value default_value;
    bool has_default = false;
    std::string format_ref;  // Packet type: referenced PacketFormat name
    bool operator==(const PacketField&) const = default;
};

struct PacketFormat {
    std::string name;
    std::string description;
    std::vector<PacketField> fields;
    bool operator==(const PacketFormat&) const = default;
};

struct Subnet {
    std::string name;
    std::string parent;  // empty = top level
    double x = 0.0;
    double y = 0.0;
    bool operator==(const Subnet&) const = default;
};

struct Node {
    std::string name;
    std::string subnet;  // empty = top level
    std::string node_model;
    double x = 0.0;
    double y = 0.0;
    std::vector<NamedValue> attrs;
    bool operator==(const Node&) const = default;
};

// AN INTER-NODE PACKET STREAM, the one thing `process::Network`'s graph could always do and this
// format could not say. `Connection` joins two modules of ONE node model; `Link` joins two nodes
// through transmitter and receiver modules, which is what `netmodel::Network` terminates a link
// on. `process::Network` has no transceiver -- `process::ModuleKind` is {Processor, Queue} -- but
// `process::Network::add_stream` has always joined modules in different nodes, and parents such a
// stream to the network rather than to a node (process/src/network.cpp:133). So a network of FSM
// process models was expressible in the engine and not in a file, which is the real reason
// `netlab run` could run four of ninety-six models. Measured 2026-12-21; see sim/docs/cli.md.
struct Stream {
    std::string name;
    std::string src_node;
    std::string src_module;
    std::int32_t src_index = 0;
    std::string dst_node;
    std::string dst_module;
    std::int32_t dst_index = 0;
    // The propagation delay. A cross-partition stream needs a positive one, because that delay is
    // what the kernel uses as its lookahead; the instantiator refuses a zero-delay cross-partition
    // stream rather than quietly putting the two nodes in one partition.
    SimTime delay;
    // `IntrptMethod::Forced` rather than `Scheduled`: the destination runs inside the sender's
    // call. Never legal across a partition, for the same reason.
    bool forced = false;
    // The stream object's own attributes (format minor 4), as Connection::attrs.
    std::vector<NamedValue> attrs{};
    bool operator==(const Stream&) const = default;
};

struct Link {
    std::string name;
    std::string link_model;
    std::string a;
    std::string b;
    std::string a_module;  // optional: transmitter/receiver module used at endpoint
    std::string b_module;
    std::vector<NamedValue> attrs;
    bool operator==(const Link&) const = default;
};

struct Override {
    TargetKind target_kind = TargetKind::Node;
    std::string target;  // node or link name; ignored for Global
    std::string attr;
    Value value;
    bool operator==(const Override&) const = default;
};

struct StatSelection {
    std::string scope;  // e.g. node name, or "*"
    std::string name;
    StatMode mode = StatMode::Normal;
    bool enabled = true;
    bool operator==(const StatSelection&) const = default;
};

struct Scenario {
    std::string name;
    std::string description;
    std::uint64_t seed = 0;
    SimTime duration;
    std::vector<Override> overrides;
    std::vector<StatSelection> statistics;
    // Additive by default: a statistic `statistics` does not name is still collected. The
    // reference is exhaustive -- its probe file IS the request list -- so that behaviour lives
    // here rather than in the default, and only with it on can `op_stat_valid` answer false for
    // an unnamed statistic. Findings U1 and K5.
    bool statistics_exhaustive = false;
    bool operator==(const Scenario&) const = default;
};

struct Model {
    std::uint16_t format_major = kFormatMajor;
    std::uint16_t format_minor = kFormatMinor;
    std::string name;
    std::string description;
    std::vector<NodeModel> node_models;
    std::vector<ProcessModel> process_models;
    std::vector<LinkModel> link_models;
    std::vector<PacketFormat> packet_formats;
    std::vector<Subnet> subnets;
    std::vector<Node> nodes;
    std::vector<Link> links;
    std::vector<Scenario> scenarios;
    std::vector<NamedValue> extensions;
    std::vector<Stream> streams;
    bool operator==(const Model&) const = default;
};

}  // namespace netlab::model
