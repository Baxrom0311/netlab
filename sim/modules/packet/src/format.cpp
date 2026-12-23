#include "netlab/packet/format.hpp"

#include <format>

namespace netlab::packet {

FieldSizing resolved_sizing(const FieldDef& fd) {
    if (fd.sizing != FieldSizing::Default) return fd.sizing;
    switch (fd.kind) {
        // An integer or a real has no value-derived width: it is charged what it declares, and a
        // real declaring nothing is normalised to 64 below rather than charged nothing.
        case FieldKind::UInt:
        case FieldKind::Int:
        case FieldKind::Double: return FieldSizing::Declared;
        // A width is a contribution and a bound; no width is the variable-length field.
        case FieldKind::String:
        case FieldKind::Bytes: return fd.bits ? FieldSizing::Declared : FieldSizing::FromValue;
        // The reference's `inherited`.
        case FieldKind::Packet: return FieldSizing::FromValue;
        // A structure is charged its declared size (finding K6).
        case FieldKind::Struct: return FieldSizing::Declared;
    }
    return FieldSizing::Declared;
}

Result<std::shared_ptr<const Format>> Format::make(FormatDef def) {
    if (def.name.empty()) return fail(Errc::invalid_format, "format name is empty");
    auto f = std::shared_ptr<Format>(new Format());
    bool ser = true;
    bool variable = false;
    std::uint64_t total = 0;
    for (std::size_t i = 0; i < def.fields.size(); ++i) {
        auto& fd = def.fields[i];
        auto bad = [&](const char* why) {
            return fail(Errc::invalid_format, "format '" + def.name + "' field '" + fd.name + "': " + why);
        };
        if (fd.name.empty()) return bad("empty field name");
        if (!f->index_.emplace(fd.name, i).second) return bad("duplicate field name");
        // A declared default has to be of the field's own kind. FieldDefault's alternative order
        // matches the first four of FieldKind, so the test is an index comparison; Bytes and
        // Packet cannot carry one, which is why the alternatives stop at String.
        if (fd.initial && fd.initial->index() != static_cast<std::size_t>(fd.kind))
            return bad("the declared default is not of the field's kind");
        // A real field that states no width at all has always meant a full 64-bit real, not a real
        // charged nothing; `real_pseudo` is how the latter is asked for. Normalised before
        // `sizing` is resolved, because afterwards the two are indistinguishable.
        if (fd.kind == FieldKind::Double && fd.sizing == FieldSizing::Default && fd.bits == 0) fd.bits = 64;
        // Resolved once, here, so that `Format::fields()` never hands a reader `Default` and the
        // field's contribution can be read off `sizing` alone. Findings K4, K7, K10.
        fd.sizing = resolved_sizing(fd);
        switch (fd.kind) {
            case FieldKind::UInt:
            case FieldKind::Int:
                if (fd.sizing != FieldSizing::Declared) return bad("an integer field has no value-derived width");
                // A SIGNED integer may be declared wider than 64 bits (finding K51): the reference
                // separates what a field holds from what it adds to the packet, and its own
                // tr/tr_mac_fr.pk.m declares `type` an integer of 168 bits. The value is still an
                // int64 with no range narrower than that; the width is charged in full; and such
                // a format is not serializable, there being no rule for the bits above the 64th.
                // UInt is this product's own kind and no reference format reaches it, so it keeps
                // its bound.
                if (fd.bits > 64 && fd.kind == FieldKind::UInt) return bad("unsigned integer width must be 0..64");
                if (fd.bits > 64) ser = false;
                // Width 0 is a pseudo field: it carries a value of unrestricted range but adds
                // nothing to the packet's size, the way the application-layer packet formats of
                // the reference library declare every field. Such a format is not serializable.
                if (fd.bits == 0) ser = false;
                break;
            case FieldKind::Double:
                if (fd.sizing != FieldSizing::Declared) return bad("a real field has no value-derived width");
                if (fd.bits > 64) return bad("double width must be 1..64");
                // A real field charged nothing -- `applications/gna.pk.m` declares `response size`
                // as `floating point, 0` -- still holds a full double; it is only the *size* that
                // is zero, so no precision is lost and the field is simply not serializable. A
                // width of zero reached through `Default` is the older reading, "no width stated",
                // and was normalised to a full 64-bit real above.
                //
                // A narrower real field occupies its declared width in the packet but cannot
                // hold an IEEE-754 double, so the format is not serializable. The reference
                // library's BGP OPEN carries its hold time in such a field, 16 bits wide.
                if (fd.bits != 64) ser = false;
                break;
            case FieldKind::String:
            case FieldKind::Bytes:
                if (fd.bits % 8 != 0) return bad("string/bytes width must be a multiple of 8");
                // `FromValue` with a width would be two answers to one question.
                if (fd.sizing == FieldSizing::FromValue && fd.bits != 0)
                    return bad("a variable-length string/bytes field has no declared width");
                if (fd.sizing == FieldSizing::FromValue) variable = true;
                // Charged nothing but holding a value of unrestricted length -- the reference's
                // `app name` -- is a fixed contribution of zero, so the format keeps a fixed width
                // even though it cannot be packed into bits.
                if (fd.bits == 0) ser = false;
                if (fd.carried_bytes) {
                    if (fd.sizing != FieldSizing::Declared)
                        return bad("a structure field is bytes of a declared width");
                    ser = false;
                }
                break;
            case FieldKind::Packet:
                // `inherited` (`FromValue`): the field is charged whatever packet it holds, so the
                // enclosing packet has no fixed width. `Declared`: the field is charged its
                // declared width whatever it holds, which may be zero -- `ip/ip_dgram_v4.pk.m`
                // declares `data` that way. Neither is serializable, because a nested packet is
                // not a bit field.
                if (fd.sizing == FieldSizing::FromValue && fd.bits != 0)
                    return bad("inherited packet field has no declared width");
                if (fd.sizing == FieldSizing::FromValue) variable = true;
                ser = false;
                break;
            case FieldKind::Struct:
                // Finding K6: charged its declared size; never serializable, a model's block is
                // not a bit field.
                if (fd.sizing != FieldSizing::Declared) return bad("a structure field is charged its declared size");
                ser = false;
                break;
            default: return bad("unknown kind");
        }
        total += fd.bits;
    }
    f->def_ = std::move(def);
    f->serializable_ = ser;
    if (!variable) f->fixed_bits_ = total;
    return std::shared_ptr<const Format>(std::move(f));
}

std::optional<std::size_t> Format::index_of(std::string_view field) const {
    auto it = index_.find(field);
    if (it == index_.end()) return std::nullopt;
    return it->second;
}

namespace {
const char* kind_name(FieldKind k) {
    switch (k) {
        case FieldKind::UInt: return "unsigned";
        case FieldKind::Int: return "signed";
        case FieldKind::Double: return "double";
        case FieldKind::String: return "string";
        case FieldKind::Bytes: return "bytes";
        case FieldKind::Packet: return "packet";
        case FieldKind::Struct: return "structure";
    }
    return "unknown";
}
}  // namespace

std::optional<std::string> definition_disagreement(const FormatDef& a, const Format& b) {
    if (a.name != b.name()) return std::format("one is named '{}' and the other '{}'", a.name, b.name());
    const auto& bf = b.fields();
    for (std::size_t i = 0; i < a.fields.size() && i < bf.size(); ++i) {
        if (a.fields[i].name != bf[i].name)
            return std::format("field {} is '{}' in one and '{}' in the other", i + 1, a.fields[i].name, bf[i].name);
        if (a.fields[i].kind != bf[i].kind)
            return std::format("field '{}' is {} in one and {} in the other", a.fields[i].name,
                               kind_name(a.fields[i].kind), kind_name(bf[i].kind));
        if (a.fields[i].bits != bf[i].bits)
            return std::format("field '{}' is {} bits wide in one and {} in the other", a.fields[i].name,
                               a.fields[i].bits, bf[i].bits);
        // Resolved on both sides: `a` is an unvalidated definition and may still say `Default`,
        // while `b` went through Format::make and cannot. Two declarations that agree on kind and
        // width but not on sizing charge the packet differently -- a zero-width string charged
        // nothing against one charged what it holds -- so they are not the same format.
        if (resolved_sizing(a.fields[i]) != resolved_sizing(bf[i]))
            return std::format("field '{}' is charged its declared {} bits in one and what its value occupies"
                               " in the other",
                               a.fields[i].name, a.fields[i].bits);
        if (a.fields[i].carried_bytes != bf[i].carried_bytes)
            return std::format("field '{}' is a structure in one and not in the other", a.fields[i].name);
    }
    if (a.fields.size() != bf.size()) {
        const bool a_longer = a.fields.size() > bf.size();
        const auto& extra = a_longer ? a.fields[bf.size()] : bf[a.fields.size()];
        return std::format("one has {} fields and the other {}; '{}' is only in the {} one", a.fields.size(),
                           bf.size(), extra.name, a_longer ? "first" : "second");
    }
    return std::nullopt;
}

Result<std::shared_ptr<const Format>> FormatRegistry::add_shared(FormatDef def) {
    if (auto existing = find(def.name)) {
        if (auto why = definition_disagreement(def, *existing))
            return fail(Errc::conflicting_format,
                        "format '" + def.name + "' is already registered with a different definition: " + *why);
        return existing;
    }
    return add(std::move(def));
}

Result<std::shared_ptr<const Format>> FormatRegistry::add(FormatDef def) {
    if (by_name_.contains(def.name)) return fail(Errc::duplicate_format, "format already registered: " + def.name);
    auto f = Format::make(std::move(def));
    if (!f) return f;
    by_name_.emplace((*f)->name(), formats_.size());
    formats_.push_back(*f);
    return f;
}

std::shared_ptr<const Format> FormatRegistry::find(std::string_view name) const {
    auto it = by_name_.find(name);
    return it == by_name_.end() ? nullptr : formats_[it->second];
}

}  // namespace netlab::packet
