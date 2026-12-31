#pragma once
#include <cstdint>
#include <initializer_list>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "netlab/packet/error.hpp"

namespace netlab::packet {

// Order matches the alternative order of Value (value.hpp).
// Struct is the reference's `structure` field (finding K6): a block the model owns through a copy
// and a deallocation procedure it hands the setter, carried as packet::StructRef.
enum class FieldKind : unsigned { UInt = 0, Int = 1, Double = 2, String = 3, Bytes = 4, Packet = 5, Struct = 6 };

// How much a field contributes to the enclosing packet's size. The reference's format files state
// a size per field and it is independent of the field's kind and of what the field stores:
// `tcp/tcp_seg_v2.pk.m` and `ethernet/ethernet_v2.pk.m` declare `data` as `packet, inherited`,
// `ip/ip_dgram_v4.pk.m` declares `data` as `packet, 0` and lets `op_pk_bulk_size_set` carry the
// payload's size instead (`ip/ip_encap_v4.pr.c:494-549` says so in as many words), and
// `applications/gna.pk.m` declares all ten of its fields -- integers, a real, and the `app name`
// and `voice attributes` structures -- with size 0, so that each holds a value the packet is
// charged nothing for.
//
// Until 2026-12-20 this was `PacketFieldSize` and meant something only for FieldKind::Packet,
// while every other kind inferred its contribution from `bits` by a rule that differed per kind:
// a zero-width integer was a pseudo field charged nothing, a zero-width string was variable and
// charged what it held. Those are two different answers to one question, picked by the kind, which
// is not how the reference's formats work and left the reference's commonest declaration -- a
// string or pointer field of size 0 -- inexpressible. Findings K4, K7 and K10.
// `Format::make` resolves `Default` to one of the other two from the kind and the width, and the
// stored FieldDef never carries it, so every reader of a validated format sees two states only.
enum class FieldSizing : unsigned {
    Default = 0,    // "as the kind and `bits` imply"; see resolved_sizing
    FromValue = 1,  // charged whatever the stored value occupies
    Declared = 2,   // charged exactly `bits`; 0 means charged nothing (a pseudo field)
};

struct FieldDef;

// What `Default` means for a field, which is the rule this header carried per kind until
// 2026-12-20: an integer or a real is charged its declared width (an integer of width 0 being a
// pseudo field, a real of width 0 being normalised to 64); a string or byte string with a width is
// charged it and bounded by it, and one without a width is variable; a nested packet is the
// reference's `inherited`. Spelling it as one function rather than four switch arms is what lets
// `Format::make` and `definition_disagreement` agree about a definition they are handed in
// different states of resolution.
FieldSizing resolved_sizing(const FieldDef& fd);

// The value a field starts at, as the reference's format files declare it. Deliberately narrower
// than Value: it carries no nested packet and no byte string, because the reference declares only
// integer, real, string and OPC_NIL defaults, and because Value would make this header depend on
// Packet. Alternative order matches the first four of FieldKind.
using FieldDefault = std::variant<std::uint64_t, std::int64_t, double, std::string>;

struct FieldDef {
    std::string name;
    FieldKind kind = FieldKind::UInt;
    // Size in bits, read together with `sizing`. With `sizing == Declared` the field is charged
    // exactly `bits`, and 0 means it is charged nothing -- a pseudo field, which holds a value of
    // unrestricted range or length and adds nothing to the packet's size (such a format is not
    // serializable). With `sizing == FromValue` the field is charged what its value occupies and
    // `bits`, where it is allowed at all, is an upper bound rather than a contribution.
    // UInt: 0..64, always Declared. Int: any width, always Declared; wider than 64 the value is
    // still an int64, the width is what the field is charged, and the format is not serializable
    // (finding K51). Double: 64 (0 is normalised to 64), always Declared.
    // String/Bytes: a multiple of 8; FromValue is the variable-length field and is not
    // serializable. Packet: FromValue is the reference's `inherited` and requires `bits == 0`;
    // not serializable either way.
    unsigned bits = 0;

    // The value the field holds before anything writes it. The reference's format files declare
    // one per attribute or field -- `strings -n 1 ip/ip_encap_req_v4.ic.m` renders them as
    // `@@@<name>@<type>@<default>@<flag>@`, and that file declares `TTL@integer@32` and
    // `out_intf_index@integer@-50`. Until 2026-12-18 this slot did not exist, every attribute
    // started at the kind's zero, and because tcp/src/conn.cpp sets only the five attributes the
    // reference's TCP sets, every TCP datagram was sent with a TTL of zero and forced out of
    // interface 0 with no route lookup (finding K1).
    //
    // Empty means "this format declares no default", which is still the kind's zero -- and that is
    // also what the reference's kernel answers for an ICI attribute whose file declares an EMPTY
    // default: 0 or nil, with SUCCESS (finding K2, measured). Whether a field has been written is
    // a separate flag (`initially_set` below, finding K3).
    std::optional<FieldDefault> initial;
    // Whether the field starts SET. The reference's format files declare this per field, as a
    // `set` or `unset` token after the size: 778 `set` and 475 `unset` across `*/*.pk.m`. It is
    // genuinely independent of the value -- `tcp/tcp_seg_v2.pk.m` declares `Window Scaling Option`
    // as `integer, 32, unset, NONE` while `fc/fc_node_mac_frame.pk.m` declares a field `set` with
    // no default at all. A field that declares a default starts set, because the default IS its
    // value; `h323/h225_ras_pkt.pk.m` shows exactly that pairing (`32, -1, set`). See finding K3
    // and `netlab/packet/record.hpp`.
    bool initially_set = false;
    // How this field's contribution to the packet's size is worked out; see FieldSizing. Declared
    // last so that the positional aggregate initialisations elsewhere keep their meaning, and
    // defaulted to `Default`, whose numeric value is the one `PacketFieldSize::Inherited` had, so
    // that they keep their present meaning unchanged.
    FieldSizing sizing = FieldSizing::Default;
    // The reference's field type `integer (64 bit)`, as opposed to its `integer`: 25 fields in 16
    // of the 204 `*/*.pk.m` say so, and the type is independent of the declared size --
    // `tr/tr_mac_fr.pk.m` declares `dest_addr` and `src_addr` as `integer (64 bit)` of 0 bits.
    // Nothing in this module reads it: an Int holds an int64 either way. It is here because the
    // reference's UNTYPED accessors (`op_pk_nfd_get (pk, name, &v)`) write four bytes or eight
    // according to this type, and a port of reference C has nowhere else to learn which
    // (finding K69). Declared last, for the same reason as `sizing`.
    bool int64_type = false;

    static FieldDef uint_(std::string n, unsigned bits, std::optional<std::uint64_t> init = {}) {
        FieldDef d{std::move(n), FieldKind::UInt, bits, {}};
        if (init) {
            d.initial = FieldDefault{std::in_place_index<0>, *init};
            d.initially_set = true;
        }
        return d;
    }
    static FieldDef int_(std::string n, unsigned bits, std::optional<std::int64_t> init = {}) {
        FieldDef d{std::move(n), FieldKind::Int, bits, {}};
        if (init) {
            d.initial = FieldDefault{std::in_place_index<1>, *init};
            d.initially_set = true;
        }
        return d;
    }
    // The reference's `integer (64 bit)`; see `int64_type`.
    static FieldDef int64_(std::string n, unsigned bits, std::optional<std::int64_t> init = {}) {
        FieldDef d = int_(std::move(n), bits, init);
        d.int64_type = true;
        return d;
    }
    static FieldDef real(std::string n, std::optional<double> init = {}) {
        FieldDef d{std::move(n), FieldKind::Double, 64, {}};
        if (init) {
            d.initial = FieldDefault{std::in_place_index<2>, *init};
            d.initially_set = true;
        }
        return d;
    }
    // A string field. With a width it is charged that width and the value may not exceed it; with
    // no width it is variable -- charged what it holds, which is what every existing caller of
    // this overload means. For the reference's commoner declaration, a string field of size 0 that
    // holds a value and is charged nothing, use `string_pseudo`.
    static FieldDef string(std::string n, unsigned bits = 0, std::optional<std::string> init = {}) {
        FieldDef d{std::move(n), FieldKind::String, bits, {}};
        if (init) {
            d.initial = FieldDefault{std::in_place_index<3>, std::move(*init)};
            d.initially_set = true;
        }
        return d;
    }
    static FieldDef bytes(std::string n, unsigned bits = 0) {
        FieldDef d{std::move(n), FieldKind::Bytes, bits, {}};
        return d;
    }
    // A real field the packet is charged NOTHING for, holding a full IEEE-754 double:
    // `applications/gna.pk.m` declares `response size` and `response delay` as
    // `floating point, 0`. The integer form of the same thing is `int_(n, 0)` / `uint_(n, 0)`,
    // which a width of zero has always meant. Findings K7 and K10.
    static FieldDef real_pseudo(std::string n, std::optional<double> init = {}) {
        FieldDef d{std::move(n), FieldKind::Double, 0, {}};
        d.sizing = FieldSizing::Declared;
        if (init) {
            d.initial = FieldDefault{std::in_place_index<2>, *init};
            d.initially_set = true;
        }
        return d;
    }
    // A string field of unrestricted length that the packet is charged NOTHING for: the
    // reference's `applications/gna.pk.m` declares `app name` and `voice attributes` exactly so
    // (size 0, holding a pointer to the value), which is what lets `op_pk_total_size_set` solve
    // for the unstructured bulk there and leaves a later field write unable to move the total.
    // Findings K7 and K10.
    static FieldDef string_pseudo(std::string n, std::optional<std::string> init = {}) {
        FieldDef d{std::move(n), FieldKind::String, 0, {}};
        d.sizing = FieldSizing::Declared;
        if (init) {
            d.initial = FieldDefault{std::in_place_index<3>, std::move(*init)};
            d.initially_set = true;
        }
        return d;
    }
    // The same for a byte string. See `string_pseudo`.
    static FieldDef bytes_pseudo(std::string n) {
        FieldDef d{std::move(n), FieldKind::Bytes, 0, {}};
        d.sizing = FieldSizing::Declared;
        return d;
    }
    // A nested-packet field whose size follows the packet it holds (the reference's `inherited`).
    static FieldDef packet(std::string n) { return {std::move(n), FieldKind::Packet, 0, {}}; }
    // A nested-packet field of a declared size, which the enclosing packet is charged whatever it
    // holds -- including the reference's zero-sized `data`, which charges nothing and leaves the
    // payload's size to `op_pk_bulk_size_set`. Finding K4.
    static FieldDef packet_sized(std::string n, unsigned bits) {
        FieldDef d{std::move(n), FieldKind::Packet, bits, {}};
        d.sizing = FieldSizing::Declared;
        return d;
    }
    // A `structure` field of a declared size (finding K6): charged `bits` whatever it holds, as
    // the reference charges a structure field its declared size.
    static FieldDef structure(std::string n, unsigned bits) {
        FieldDef d{std::move(n), FieldKind::Struct, bits, {}};
        d.sizing = FieldSizing::Declared;
        return d;
    }
};

// Plain value type: a format definition before validation. Usable by other modules as data.
struct FormatDef {
    std::string name;
    std::vector<FieldDef> fields;
    // THE REFERENCE'S RULE FOR WHAT A PACKET WEIGHS (finding K73, measured 2026-12-22): only a
    // field that is SET is charged its size. A fresh `tr_mac_fr` weighs 168 bits -- its `type`
    // field, which the format file declares set -- and not the 248 the unset 80-bit `tag` would
    // add; strip `type` and it weighs 0. A format says so here when its fields' `initially_set`
    // ARE the reference file's set/unset tokens. Left false, every declared field is charged
    // whether set or not, which is what every format in this tree did until K73 and what the
    // formats written before `initially_set` existed still depend on: they declare no defaults,
    // so under the reference's rule a packet of theirs would weigh nothing until each field was
    // written. Moving a format over means transcribing its tokens first.
    bool unset_fields_are_free = false;
    // THE REFERENCE'S RULE FOR WHAT AN INTEGER FIELD HOLDS (finding K81, measured 2026-12-23 with
    // sim/tools/opnet/probes/k81-field-width/NLFDmk.em.c, output beside it): an integer field
    // holds any value of its type whatever its declared size, and the size is only what the
    // packet is charged. `fddi_mac_fr`'s 16-bit int64 `src_addr` took 0x8000ffff00000003, 65536
    // and -40000 and gave each back unchanged, its 8-bit integer `fc` took 70000 and -200, every
    // set returned success, and the packet's total size moved by 16 and 8 bits and no more. A
    // format says so here when its integer fields are the reference's. Left false, an integer
    // field of 1-63 bits refuses a value outside its range (Errc::out_of_range), which the wire
    // codecs of this tree rely on: a value that does not fit cannot be serialised.
    bool integers_hold_any_value = false;
    // THE REFERENCE'S INTEGER TYPES ARE STATED (finding K69). The reference's untyped accessors
    // pass an `integer` field's value as an int and an `integer (64 bit)` one's as a long long,
    // whatever the declared size: `atm/ams_atm_setup_v2.pk.m` declares `called party address` as
    // a plain integer of 40 bits, and ams_atm_signaling.pr.c reads it into an int. A format says
    // so here when every FieldDef::int64_type of it is the reference file's type. Left false, an
    // integer field of 33 to 64 bits is taken as the 64-bit type, which the formats written
    // before int64_type existed depend on (refport/src/opnet_c_shim.cpp, wide_value).
    bool integer_types_stated = false;
};

// `def` with the named fields starting SET: the reference's `set` token on a field whose file
// declares no default, or whose default the declaration here does not carry. A field given a
// default by its factory starts set already. The names are the reference file's; which fields of
// which file carry the token is sim/tools/opnet/pk_reference_fields.tsv, and
// netlab_format_agreement_tests holds every registered format that has a reference file's name
// to it (finding K146). A name the format does not declare is a mistake in the caller and is
// left for that test to report: it lists the field as still unset.
inline FormatDef with_set_at_creation(FormatDef def, std::initializer_list<std::string_view> names) {
    for (FieldDef& f : def.fields)
        for (const std::string_view n : names)
            if (f.name == n) f.initially_set = true;
    return def;
}

// Validated, immutable format. Shared via shared_ptr<const Format>.
class Format {
public:
    static Result<std::shared_ptr<const Format>> make(FormatDef def);

    const std::string& name() const { return def_.name; }
    const std::vector<FieldDef>& fields() const { return def_.fields; }
    bool unset_fields_are_free() const { return def_.unset_fields_are_free; }
    bool integers_hold_any_value() const { return def_.integers_hold_any_value; }
    bool integer_types_stated() const { return def_.integer_types_stated; }
    std::optional<std::size_t> index_of(std::string_view field) const;
    // True if every field has a fixed width and a bit-packable kind.
    bool serializable() const { return serializable_; }
    // Total declared bits when no field is variable; nullopt otherwise.
    std::optional<std::uint64_t> fixed_bits() const { return fixed_bits_; }

private:
    Format() = default;
    FormatDef def_;
    std::map<std::string, std::size_t, std::less<>> index_;
    bool serializable_ = false;
    std::optional<std::uint64_t> fixed_bits_;
};

// Why two definitions of the same format name differ, as a sentence naming the first field that
// disagrees; nullopt when they describe the same format. Field order is part of the definition:
// two formats that list the same fields in a different order pack differently, so they are not
// the same format.
std::optional<std::string> definition_disagreement(const FormatDef& a, const Format& b);

// Value-type registry (not global). Iteration order = registration order (deterministic).
class FormatRegistry {
public:
    Result<std::shared_ptr<const Format>> add(FormatDef def);
    // For a format that more than one module of a stack declares, such as the ICIs between a
    // transport and the network layer: registers it if the name is free, returns the registered
    // format if the name is taken by an identical definition, and fails with
    // `Errc::conflicting_format` if the name is taken by a different one.
    //
    // This exists because the alternative -- "if someone already registered that name, say
    // nothing and use theirs" -- is silent and wrong whenever the two definitions disagree: the
    // yielding module then writes fields that the registered format does not have, every write
    // fails, and the receiver reads a field that was never set. A destination address lost that
    // way is indistinguishable from one never written.
    Result<std::shared_ptr<const Format>> add_shared(FormatDef def);
    std::shared_ptr<const Format> find(std::string_view name) const;
    const std::vector<std::shared_ptr<const Format>>& all() const { return formats_; }

private:
    std::vector<std::shared_ptr<const Format>> formats_;
    std::map<std::string, std::size_t, std::less<>> by_name_;
};

}  // namespace netlab::packet
