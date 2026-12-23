#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <limits>

#include "netlab/packet/format.hpp"
#include "netlab/packet/record.hpp"

using namespace netlab::packet;

TEST_CASE("format validation") {
    CHECK_FALSE(Format::make({"", {}}));
    // Width 0 is legal: it declares a pseudo field (see the test at the end of this file).
    CHECK(Format::make({"x", {FieldDef::uint_("a", 0)}}).has_value());
    CHECK(Format::make({"x", {FieldDef::uint_("a", 65)}}).error().code == Errc::invalid_format);
    CHECK(Format::make({"x", {FieldDef::uint_("a", 3), FieldDef::int_("a", 3)}}).error().code == Errc::invalid_format);
    CHECK(Format::make({"x", {FieldDef::string("s", 12)}}).error().code == Errc::invalid_format);
    CHECK(Format::make({"x", {FieldDef::uint_("", 3)}}).error().code == Errc::invalid_format);
    auto ok = Format::make({"x", {FieldDef::uint_("a", 3), FieldDef::real("d"), FieldDef::bytes("b", 16)}});
    REQUIRE(ok);
    CHECK((*ok)->serializable());
    CHECK(*(*ok)->fixed_bits() == 3 + 64 + 16);
    CHECK(*(*ok)->index_of("d") == 1);
    CHECK_FALSE((*ok)->index_of("zz"));
}

TEST_CASE("variable and packet fields are not serializable") {
    auto v = Format::make({"v", {FieldDef::string("s")}});
    REQUIRE(v);
    CHECK_FALSE((*v)->serializable());
    CHECK_FALSE((*v)->fixed_bits());
    auto n = Format::make({"n", {FieldDef::packet("p")}});
    REQUIRE(n);
    CHECK_FALSE((*n)->serializable());
}

TEST_CASE("registry is ordered and rejects duplicates") {
    FormatRegistry reg;
    REQUIRE(reg.add({"b", {FieldDef::uint_("a", 1)}}));
    REQUIRE(reg.add({"a", {FieldDef::uint_("a", 1)}}));
    CHECK(reg.add({"a", {}}).error().code == Errc::duplicate_format);
    CHECK_FALSE(reg.add({"bad", {FieldDef::uint_("a", 65)}}));
    REQUIRE(reg.all().size() == 2);
    CHECK(reg.all()[0]->name() == "b");  // registration order, not alphabetical
    CHECK(reg.find("a") == reg.all()[1]);
    CHECK(reg.find("zzz") == nullptr);
}

TEST_CASE("zero-width integer fields are pseudo fields") {
    // Declared width 0: the field holds a value of unrestricted range, contributes nothing to
    // the size, and makes the format unserializable. A format of only such fields has a fixed
    // size of 0, which is what the application-layer formats of the reference library look like.
    auto f = Format::make(
        {"pseudo", {FieldDef::int_("command", 0), FieldDef::uint_("count", 0), FieldDef::uint_("flags", 4)}});
    REQUIRE(f);
    CHECK_FALSE((*f)->serializable());
    REQUIRE((*f)->fixed_bits());
    CHECK(*(*f)->fixed_bits() == 4);

    Record r(*f);
    CHECK(r.size_bits() == 4);  // only `flags` has a width
    REQUIRE(r.set_int("command", -1000000));
    REQUIRE(r.set_uint("count", ~std::uint64_t{0}));
    CHECK(*r.get_int("command") == -1000000);
    CHECK(*r.get_uint("count") == ~std::uint64_t{0});
    CHECK(r.size_bits() == 4);
    // Width-limited fields keep their range check.
    CHECK_FALSE(r.set_uint("flags", 16));
    REQUIRE(r.set_uint("flags", 15));
    CHECK(r.size_bits() == 4);

    auto all_pseudo = Format::make({"gna_like", {FieldDef::int_("command", 0), FieldDef::int_("count", 0)}});
    REQUIRE(all_pseudo);
    CHECK(*(*all_pseudo)->fixed_bits() == 0);
    CHECK_FALSE((*all_pseudo)->serializable());
}

TEST_CASE("a real field may be narrower than 64 bits, and then the format is not serializable") {
    // The reference library's BGP OPEN carries its hold time as a 16-bit floating-point field:
    // it occupies 16 bits of the packet and holds a real number (sim/docs/spec-bgp.md 7.3).
    auto f = Format::make({"narrow_real", {FieldDef::uint_("a", 8), FieldDef{"hold", FieldKind::Double, 16, {}}}});
    REQUIRE(f);
    CHECK_FALSE((*f)->serializable());
    REQUIRE((*f)->fixed_bits());
    CHECK(*(*f)->fixed_bits() == 24);

    Record r(*f);
    CHECK(r.size_bits() == 24);
    REQUIRE(r.set_double("hold", 90.5));
    CHECK(*r.get_double("hold") == 90.5);
    CHECK(r.size_bits() == 24);

    // 64 bits stays the serializable default, and a declared width of 0 still means 64.
    auto wide = Format::make({"wide_real", {FieldDef::real("d")}});
    REQUIRE(wide);
    CHECK((*wide)->serializable());
    CHECK(*(*wide)->fixed_bits() == 64);
    auto zero = Format::make({"zero_real", {FieldDef{"d", FieldKind::Double, 0, {}}}});
    REQUIRE(zero);
    CHECK(*(*zero)->fixed_bits() == 64);
    CHECK((*zero)->serializable());
    // Above 64 is still refused.
    CHECK(Format::make({"x", {FieldDef{"d", FieldKind::Double, 65, {}}}}).error().code == Errc::invalid_format);
}

// add_shared: the registration a module uses for a format that a peer module of the same stack
// also declares. Yielding to the registered definition is right only when the two agree.
TEST_CASE("add_shared accepts an identical declaration and refuses a different one", "[format]") {
    const auto def = [] {
        FormatDef d;
        d.name = "inet_encap_req";
        d.fields = {FieldDef::int_("connection_class", 0), FieldDef::string("dest_addr"),
                    FieldDef::int_("TTL", 0)};
        return d;
    };

    FormatRegistry reg;

    SECTION("a free name is registered") {
        auto first = reg.add_shared(def());
        REQUIRE(first);
        CHECK((*first)->fields().size() == 3);
    }

    SECTION("an identical declaration yields the registered format, not a second one") {
        auto first = reg.add_shared(def());
        REQUIRE(first);
        auto second = reg.add_shared(def());
        REQUIRE(second);
        CHECK(*second == *first);  // the same Format object
        CHECK(reg.all().size() == 1);
    }

    SECTION("a differing field kind is refused and the message names the field") {
        REQUIRE(reg.add_shared(def()));
        auto d = def();
        d.fields[1] = FieldDef::uint_("dest_addr", 32);
        auto r = reg.add_shared(std::move(d));
        REQUIRE_FALSE(r);
        CHECK(r.error().code == Errc::conflicting_format);
        CHECK(r.error().message.find("dest_addr") != std::string::npos);
        CHECK(r.error().message.find("string") != std::string::npos);
    }

    SECTION("a differing width is refused") {
        REQUIRE(reg.add_shared(def()));
        auto d = def();
        d.fields[2] = FieldDef::int_("TTL", 32);
        auto r = reg.add_shared(std::move(d));
        REQUIRE_FALSE(r);
        CHECK(r.error().code == Errc::conflicting_format);
        CHECK(r.error().message.find("TTL") != std::string::npos);
    }

    SECTION("a renamed field is refused, and its position is named") {
        REQUIRE(reg.add_shared(def()));
        auto d = def();
        d.fields[1] = FieldDef::string("destination_addr");
        auto r = reg.add_shared(std::move(d));
        REQUIRE_FALSE(r);
        CHECK(r.error().code == Errc::conflicting_format);
        CHECK(r.error().message.find("field 2") != std::string::npos);
    }

    SECTION("a missing field is refused, and the extra one is named") {
        REQUIRE(reg.add_shared(def()));
        auto d = def();
        d.fields.pop_back();
        auto r = reg.add_shared(std::move(d));
        REQUIRE_FALSE(r);
        CHECK(r.error().code == Errc::conflicting_format);
        CHECK(r.error().message.find("TTL") != std::string::npos);
    }

    SECTION("the same fields in a different order are a different format") {
        // Two formats listing the same fields in a different order pack to different bytes, so
        // the agreement has to be on order too.
        REQUIRE(reg.add_shared(def()));
        auto d = def();
        std::swap(d.fields[0], d.fields[2]);
        auto r = reg.add_shared(std::move(d));
        REQUIRE_FALSE(r);
        CHECK(r.error().code == Errc::conflicting_format);
    }

    SECTION("add() itself still refuses any duplicate, agreeing or not") {
        REQUIRE(reg.add(def()));
        auto r = reg.add(def());
        REQUIRE_FALSE(r);
        CHECK(r.error().code == Errc::duplicate_format);
    }
}

// ---- declared field defaults (finding K1) ------------------------------------------------------
//
// The reference's format files declare a default per field -- `strings -n 1
// ip/ip_encap_req_v4.ic.m` renders each attribute as `@@@<name>@<type>@<default>@<flag>@`, and that
// file says `TTL@integer@32` and `out_intf_index@integer@-50`. Until 2026-12-18 FieldDef could not
// express one and every field started at the kind's zero.

TEST_CASE("a field starts at its declared default", "[format][default]") {
    auto f = Format::make({"defaults",
                           {FieldDef::int_("ttl", 0, 32), FieldDef::int_("out_intf", 0, -50),
                            FieldDef::uint_("u", 16, 7u), FieldDef::real("r", 2.5),
                            FieldDef::string("s", 0, std::string("x")), FieldDef::int_("plain", 0)}});
    REQUIRE(f);
    Record r{*f};
    CHECK(r.get_int("ttl").value() == 32);
    CHECK(r.get_int("out_intf").value() == -50);
    CHECK(r.get_uint("u").value() == 7u);
    CHECK(r.get_double("r").value() == 2.5);
    CHECK(r.get_string("s").value() == "x");
    // A field with no declared default still reads as the kind's zero, which is what an
    // undefaulted reference field reads as.
    CHECK(r.get_int("plain").value() == 0);
}

TEST_CASE("a declared default is still overwritten by a write", "[format][default]") {
    auto f = Format::make({"d2", {FieldDef::int_("ttl", 0, 32)}});
    REQUIRE(f);
    Record r{*f};
    REQUIRE(r.set_int("ttl", 1));
    CHECK(r.get_int("ttl").value() == 1);
    // and a fresh record is back at the default, i.e. the default lives in the format
    Record fresh{*f};
    CHECK(fresh.get_int("ttl").value() == 32);
}

TEST_CASE("a default of the wrong kind is refused", "[format][default]") {
    FieldDef d{"x", FieldKind::Int, 0, {}};
    d.initial = FieldDefault{std::in_place_index<0>, std::uint64_t{5}};  // UInt default on an Int field
    auto f = Format::make({"bad", {d}});
    REQUIRE_FALSE(f);
    CHECK(f.error().code == Errc::invalid_format);
}

// ---- the per-field set flag (finding K3) --------------------------------------------------------
//
// The reference keeps a boolean PER FIELD, declared by the format's `set`/`unset` token, raised by
// any setter and lowered by a strip. Ours used to recompute it as "the value differs from zero", so
// a legal 0, 0.0, "" or empty byte string read back as unset. Three reference models depend on the
// difference, and all three are quoted in the cases below.

TEST_CASE("a field declared unset starts unset and a written zero still reads set", "[format][k3]") {
    // `tcp/tcp_seg_v2.pk.m` declares `Window Scaling Option` as `integer, 32, unset, NONE`, and
    // tcp_conn_v3.pr.c:3440-3447 writes it with `requested_rcv_scale`, which starts at 0 and is
    // only incremented while `TCPC_MAX_WND_SIZE << scale < rcv_buff`. At the default receive
    // buffer that loop never runs, so the value written is EXACTLY ZERO -- and :6227 enables
    // scaling on the peer purely on `op_pk_nfd_is_set`. Under the old definition a shift of 0 read
    // as unset, so window scaling could never be negotiated at the default configuration.
    auto f = Format::make({"k3_seg", {FieldDef::uint_("Window Scaling Option", 32),
                                      FieldDef::uint_("MSS Option", 32)}});
    REQUIRE(f);
    Record r{*f};
    CHECK_FALSE(r.is_set(0));
    CHECK_FALSE(r.is_set(1));

    REQUIRE(r.set_uint("Window Scaling Option", 0));  // the default configuration's shift
    CHECK(r.is_set(0));                              // set, though the value is zero
    CHECK(r.get_uint("Window Scaling Option").value() == 0);
    CHECK_FALSE(r.is_set(1));                        // and its neighbour is untouched
}

TEST_CASE("a field declaring a default starts set", "[format][k3]") {
    // `h323/h225_ras_pkt.pk.m` declares `integer, 32, -1, set`: a field whose default IS its value
    // starts set. The two states are otherwise independent -- `fc/fc_node_mac_frame.pk.m` declares
    // a field `set` with no default at all.
    auto f = Format::make({"k3_dflt", {FieldDef::int_("with default", 32, -1),
                                       FieldDef::int_("without", 32)}});
    REQUIRE(f);
    CHECK((*f)->fields()[0].initially_set);
    CHECK_FALSE((*f)->fields()[1].initially_set);
    Record r{*f};
    CHECK(r.is_set(0));
    CHECK(r.get_int("with default").value() == -1);
    CHECK_FALSE(r.is_set(1));
}

TEST_CASE("every zero-like value reads set once written", "[format][k3]") {
    // The old definition special-cased all five: 0, 0.0, "", an empty byte string and a nil nested
    // packet. `x25/x25_funcs.ex.c:288-293` uses the flag purely as "did the set succeed", so a
    // clear or reset carrying cause 0 -- X.25's "no additional information" code -- must not look
    // like an absent field; it used to take a fatal error.
    auto f = Format::make({"k3_zeros", {FieldDef::uint_("u", 32), FieldDef::int_("i", 32),
                                        FieldDef::real("d"), FieldDef::string("s"),
                                        FieldDef::bytes("b")}});
    REQUIRE(f);
    Record r{*f};
    for (std::size_t i = 0; i < 5; ++i) CHECK_FALSE(r.is_set(i));
    REQUIRE(r.set_uint("u", 0));
    REQUIRE(r.set_int("i", 0));
    REQUIRE(r.set_double("d", 0.0));
    REQUIRE(r.set_string("s", ""));
    REQUIRE(r.set_bytes("b", Bytes{}));
    for (std::size_t i = 0; i < 5; ++i) CHECK(r.is_set(i));
}

TEST_CASE("a copied record carries the flags with it", "[format][k3]") {
    // The copy constructor lists its members explicitly, so a new parallel vector is easy to forget
    // -- and a packet is copied on every delivery.
    auto f = Format::make({"k3_copy", {FieldDef::uint_("a", 32), FieldDef::uint_("b", 32)}});
    REQUIRE(f);
    Record r{*f};
    REQUIRE(r.set_uint("a", 0));
    Record copy = r;
    CHECK(copy.is_set(0));
    CHECK_FALSE(copy.is_set(1));
    // And the copy's flags are its own.
    REQUIRE(copy.set_uint("b", 7));
    CHECK(copy.is_set(1));
    CHECK_FALSE(r.is_set(1));
}

// ---- FieldSizing: the per-field size contribution, for every kind ------------------------------
// Added 2026-12-20. Until then "charged nothing" was reachable for an integer (width 0) and for a
// nested packet (`packet_sized(n, 0)`) but not for a real, a string or a byte string, because for
// those a width of zero meant something else. `applications/gna.pk.m` declares all ten of its
// fields with size 0, `response size` (floating point) and `app name` (structure) among them, so
// the reference's commonest application-layer declaration was inexpressible here. Findings K7, K10.

TEST_CASE("a pseudo string holds an unrestricted value and is charged nothing", "[format][sizing]") {
    auto f = Format::make({"pseudo_str", {FieldDef::string_pseudo("app name"), FieldDef::uint_("flags", 8)}});
    REQUIRE(f);
    const auto& fd = (*f)->fields()[0];
    CHECK(fd.sizing == FieldSizing::Declared);
    CHECK(fd.bits == 0);
    // Charged nothing, but a fixed nothing: the format still has a fixed width, unlike one with a
    // variable-length field.
    REQUIRE((*f)->fixed_bits());
    CHECK(*(*f)->fixed_bits() == 8);
    CHECK_FALSE((*f)->serializable());

    Record r(*f);
    CHECK(r.size_bits() == 8);
    REQUIRE(r.set_string("app name", std::string(500, 'x')));
    CHECK(r.get_string("app name")->size() == 500);
    CHECK(r.size_bits() == 8);  // the write does not move the packet's size
}

TEST_CASE("a variable string is still charged what it holds", "[format][sizing]") {
    // The other reading of width 0, which every existing caller of FieldDef::string means.
    auto f = Format::make({"var_str", {FieldDef::string("name"), FieldDef::uint_("flags", 8)}});
    REQUIRE(f);
    CHECK((*f)->fields()[0].sizing == FieldSizing::FromValue);
    CHECK_FALSE((*f)->fixed_bits());  // no fixed width: the value decides

    Record r(*f);
    CHECK(r.size_bits() == 8);
    REQUIRE(r.set_string("name", "abcd"));
    CHECK(r.size_bits() == 8 + 32);
}

TEST_CASE("a pseudo byte string and a pseudo real are charged nothing", "[format][sizing]") {
    auto f = Format::make(
        {"pseudo_mixed", {FieldDef::bytes_pseudo("opaque"), FieldDef::real_pseudo("response size"),
                          FieldDef::real("delay"), FieldDef::uint_("flags", 8)}});
    REQUIRE(f);
    CHECK((*f)->fields()[0].sizing == FieldSizing::Declared);
    CHECK((*f)->fields()[1].sizing == FieldSizing::Declared);
    CHECK((*f)->fields()[1].bits == 0);
    // `real(n)` is unchanged: a real that states no width at all is a full 64-bit real.
    CHECK((*f)->fields()[2].bits == 64);
    REQUIRE((*f)->fixed_bits());
    CHECK(*(*f)->fixed_bits() == 64 + 8);

    Record r(*f);
    REQUIRE(r.set_bytes("opaque", Bytes(100, std::byte{7})));
    // A real charged nothing still holds a full double; only its size is zero.
    REQUIRE(r.set_double("response size", 1234.5));
    CHECK(*r.get_double("response size") == 1234.5);
    CHECK(r.size_bits() == 64 + 8);
}

TEST_CASE("a pseudo real declaring a default starts at it", "[format][sizing]") {
    auto f = Format::make({"pseudo_real_default", {FieldDef::real_pseudo("delay", 0.25)}});
    REQUIRE(f);
    Record r(*f);
    CHECK(*r.get_double("delay") == 0.25);
    CHECK(r.is_set(0));
    CHECK(r.size_bits() == 0);
}

TEST_CASE("sizing that contradicts the kind or the width is refused", "[format][sizing]") {
    auto from_value = [](std::string n, FieldKind k, unsigned bits) {
        FieldDef d{std::move(n), k, bits, {}};
        d.sizing = FieldSizing::FromValue;
        return d;
    };
    // An integer and a real have no value-derived width at all.
    CHECK(Format::make({"x", {from_value("a", FieldKind::UInt, 8)}}).error().code == Errc::invalid_format);
    CHECK(Format::make({"x", {from_value("a", FieldKind::Double, 64)}}).error().code == Errc::invalid_format);
    // A string charged what it holds cannot also declare a width; nor can an inherited packet.
    CHECK(Format::make({"x", {from_value("a", FieldKind::String, 16)}}).error().code == Errc::invalid_format);
    CHECK(Format::make({"x", {from_value("a", FieldKind::Packet, 48)}}).error().code == Errc::invalid_format);
    // Both are legal with no width.
    CHECK(Format::make({"ok", {from_value("a", FieldKind::String, 0)}}).has_value());
    CHECK(Format::make({"ok2", {from_value("a", FieldKind::Packet, 0)}}).has_value());
}

TEST_CASE("a validated format never reports Default sizing", "[format][sizing]") {
    // Every reader of a FieldDef from a Format may read the contribution off `sizing` alone.
    auto f = Format::make({"mixed",
                           {FieldDef::uint_("a", 8), FieldDef::int_("b", 0), FieldDef::real("c"),
                            FieldDef::string("d"), FieldDef::string("e", 16), FieldDef::bytes("g"),
                            FieldDef::packet("h"), FieldDef::packet_sized("i", 0)}});
    REQUIRE(f);
    for (const auto& fd : (*f)->fields()) CHECK(fd.sizing != FieldSizing::Default);
}

TEST_CASE("two declarations that differ only in sizing are not the same format", "[format][sizing]") {
    // They charge the packet differently, which is exactly what add_shared exists to catch.
    FormatRegistry reg;
    REQUIRE(reg.add_shared({"shared", {FieldDef::string("app name")}}));
    auto clash = reg.add_shared({"shared", {FieldDef::string_pseudo("app name")}});
    REQUIRE_FALSE(clash);
    CHECK(clash.error().code == Errc::conflicting_format);
    // And an identical declaration is still accepted.
    FormatRegistry reg2;
    REQUIRE(reg2.add_shared({"shared", {FieldDef::string_pseudo("app name")}}));
    CHECK(reg2.add_shared({"shared", {FieldDef::string_pseudo("app name")}}).has_value());
}

TEST_CASE("field_bits is the one definition of a field's contribution", "[format][sizing]") {
    // Record::size_bits is its sum; `netlab::process::kp`'s op_pk_fd_size / op_pk_nfd_size call it
    // too, so the two can no longer drift.
    auto f = Format::make({"charge",
                           {FieldDef::uint_("a", 8), FieldDef::int_("b", 0), FieldDef::string("c"),
                            FieldDef::string_pseudo("d"), FieldDef::bytes("e", 24)}});
    REQUIRE(f);
    Record r(*f);
    REQUIRE(r.set_string("c", "xy"));
    REQUIRE(r.set_string("d", "a very long application name"));
    const auto& fields = (*f)->fields();
    CHECK(field_bits(fields[0], r.at(0)) == 8);
    CHECK(field_bits(fields[1], r.at(1)) == 0);
    CHECK(field_bits(fields[2], r.at(2)) == 16);
    CHECK(field_bits(fields[3], r.at(3)) == 0);
    CHECK(field_bits(fields[4], r.at(4)) == 24);
    std::uint64_t sum = 0;
    for (std::size_t i = 0; i < fields.size(); ++i) sum += field_bits(fields[i], r.at(i));
    CHECK(sum == r.size_bits());
}

TEST_CASE("K51 a signed integer field may be declared wider than 64 bits", "[format][sizing][k51]") {
    // The reference's tr/tr_mac_fr.pk.m: `type`, an integer of 168 bits with default 1. What the
    // field HOLDS is an integer; what it ADDS to the packet is 168 bits.
    auto f = Format::make({"wide", {FieldDef::int_("priority", 0, 0), FieldDef::int_("type", 168, 1)}});
    REQUIRE(f);
    CHECK_FALSE((*f)->serializable());  // there is no rule for the bits above the 64th
    REQUIRE((*f)->fixed_bits().has_value());
    CHECK(*(*f)->fixed_bits() == 168);
    Record r(*f);
    CHECK(r.size_bits() == 168);
    CHECK(std::get<1>(r.at(1)) == 1);  // the declared default
    // The value's range is int64's, not narrowed and not widened.
    REQUIRE(r.set_int("type", std::numeric_limits<std::int64_t>::min()));
    CHECK(std::get<1>(r.at(1)) == std::numeric_limits<std::int64_t>::min());
    REQUIRE(r.set_int("type", std::numeric_limits<std::int64_t>::max()));
    CHECK(std::get<1>(r.at(1)) == std::numeric_limits<std::int64_t>::max());
    CHECK(field_bits((*f)->fields()[1], r.at(1)) == 168);
    CHECK(r.size_bits() == 168);

    // 65 is wide too, and 64 is still an ordinary serializable field.
    CHECK(Format::make({"x", {FieldDef::int_("a", 65)}}).has_value());
    auto narrow = Format::make({"x", {FieldDef::int_("a", 64)}});
    REQUIRE(narrow);
    CHECK((*narrow)->serializable());
    // The unsigned kind is this product's own and keeps its bound, as do reals.
    CHECK(Format::make({"x", {FieldDef::uint_("a", 65)}}).error().code == Errc::invalid_format);
    CHECK(Format::make({"x", {FieldDef{"d", FieldKind::Double, 65, {}}}}).error().code == Errc::invalid_format);
}

// FINDING K73, measured on the reference 2026-12-22 with ~/netlab-oracles/opnet/ema/src/NLTRmk.em.c
// (the "NLTU SIZE" lines of ~/netlab-oracles/opnet/ema/refroot/tr-k43-k72/tr-mode3.txt): a fresh
// `tr_mac_fr` weighs 168 bits, which is its `type` field alone -- declared set, 168 bits -- and
// not the 248 that its unset 80-bit `tag` would make it; with `type` stripped it weighs 0, and
// with `type` set again 168. The format below is that shape.
TEST_CASE("K73 a format carrying the reference's set tokens charges only the fields that are set", "[format][k73]") {
    FormatDef d{"k73_frame",
                {FieldDef::int_("priority", 0, 0), FieldDef::int_("type", 168, 1), FieldDef::bytes("tag", 80)}};
    d.unset_fields_are_free = true;
    auto f = Format::make(d);
    REQUIRE(f);
    CHECK((*f)->unset_fields_are_free());
    Record r{*f};
    CHECK(r.size_bits() == 168);  // fresh: `type` only
    r.clear_set(1);               // what a strip does to the flag
    CHECK(r.size_bits() == 0);
    REQUIRE(r.set_int("type", 1));
    CHECK(r.size_bits() == 168);
    REQUIRE(r.set_bytes("tag", Bytes(10, std::byte{0})));
    CHECK(r.size_bits() == 248);  // and the tag once it is written

    // A format that does not say so is charged as every format was before K73: each declared
    // field, set or not. The formats written before `initially_set` existed depend on it.
    d.name = "k73_frame_all";
    d.unset_fields_are_free = false;
    auto g = Format::make(d);
    REQUIRE(g);
    Record all{*g};
    CHECK(all.size_bits() == 248);
}

// The reference's `structure` field: charged its declared width, holding a value of any length.
// `atm/ams_atm_cell.pk.m` declares `header fields` as structure, 40 bits, unset, over a 40-byte C
// struct; a port carries the struct's bytes (refport/src/struct_fields.hpp).
TEST_CASE("a structure field is charged its declared width whatever it holds", "[format][structure]") {
    FormatDef d{"cell_like", {FieldDef::carried_structure("header fields", 40), FieldDef::int_("payload_bits", 384, 0)}};
    d.unset_fields_are_free = true;
    auto f = Format::make(d);
    REQUIRE(f);
    CHECK_FALSE((*f)->serializable());
    Record r{*f};
    CHECK(r.size_bits() == 384);
    REQUIRE(r.set_bytes("header fields", Bytes(40, std::byte{7})));
    CHECK(r.size_bits() == 424);
    auto back = r.get_bytes("header fields");
    REQUIRE(back);
    CHECK(back->size() == 40);

    // A plain bytes field of the same width still refuses a value longer than it.
    auto g = Format::make({"bytes_like", {FieldDef::bytes("header fields", 40)}});
    REQUIRE(g);
    Record s{*g};
    CHECK_FALSE(s.set_bytes("header fields", Bytes(40, std::byte{7})));

    // And two declarations that differ only there disagree.
    FormatRegistry reg;
    REQUIRE(reg.add_shared(d));
    FormatDef other{"cell_like", {FieldDef::bytes("header fields", 40), FieldDef::int_("payload_bits", 384, 0)}};
    other.unset_fields_are_free = true;
    CHECK_FALSE(reg.add_shared(other));
}

// FINDING K81, measured on the reference 2026-12-23 with sim/tools/opnet/probes/k81-field-width/
// NLFDmk.em.c (its run.txt): fddi_mac_fr's 16-bit int64 `src_addr` took 0x8000ffff00000003, 65536
// and -40000, and its 8-bit integer `fc` took 70000 and -200; every set succeeded, every value came
// back whole, and the packet was charged 16 and 8 bits. The format below is that shape.
TEST_CASE("K81 a format under the reference's rule holds an integer wider than its field", "[format][k81]") {
    FormatDef d{"k81_frame", {FieldDef::int64_("src_addr", 16), FieldDef::int_("fc", 8)}};
    d.integers_hold_any_value = true;
    auto f = Format::make(d);
    REQUIRE(f);
    CHECK((*f)->integers_hold_any_value());
    Record r{*f};
    const std::int64_t bridge_id = static_cast<std::int64_t>(0x8000ffff00000003ULL);
    REQUIRE(r.set_int("src_addr", bridge_id));
    CHECK(r.get_int("src_addr") == bridge_id);
    REQUIRE(r.set_int("src_addr", -40000));
    CHECK(r.get_int("src_addr") == -40000);
    REQUIRE(r.set_int("fc", 70000));
    CHECK(r.get_int("fc") == 70000);
    CHECK(r.size_bits() == 24);  // the declared sizes, not the values'

    // Without the flag a sized integer still refuses what it cannot carry: this tree's wire
    // codecs depend on it, because such a value has no wire form.
    d.name = "k81_frame_strict";
    d.integers_hold_any_value = false;
    auto g = Format::make(d);
    REQUIRE(g);
    Record strict{*g};
    CHECK(strict.set_int("src_addr", bridge_id).error().code == Errc::out_of_range);
    CHECK(strict.set_int("fc", 128).error().code == Errc::out_of_range);
    CHECK(strict.set_int("fc", 127));
}
