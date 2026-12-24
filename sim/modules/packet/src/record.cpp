#include "netlab/packet/record.hpp"

#include <algorithm>

#include "netlab/packet/packet.hpp"

namespace netlab::packet {

Record::Record(std::shared_ptr<const Format> fmt, std::pmr::memory_resource* res)
    : fmt_(std::move(fmt)), values_(res), set_(res), sparse_(res), resized_(res) {
    if (!fmt_) return;
    values_.reserve(fmt_->fields().size());
    set_.reserve(fmt_->fields().size());
    for (const auto& f : fmt_->fields()) {
        values_.push_back(initial_value(f));
        // The format's own `set`/`unset` token, not a guess from the value (finding K3).
        set_.push_back(f.initially_set ? 1 : 0);
    }
}

Result<std::size_t> Record::locate(std::string_view f, FieldKind want) const {
    if (!fmt_) return fail(Errc::unknown_field, "no format: field '" + std::string(f) + "'");
    auto idx = fmt_->index_of(f);
    if (!idx) return fail(Errc::unknown_field, "unknown field '" + std::string(f) + "' in " + fmt_->name());
    if (fmt_->fields()[*idx].kind != want)
        return fail(Errc::type_mismatch, "field '" + std::string(f) + "' has a different kind");
    return *idx;
}

Status Record::set_at(std::size_t i, Value v) {
    if (!fmt_ || i >= values_.size()) return fail(Errc::unknown_field, "field index out of range");
    const FieldDef& fd = fmt_->fields()[i];
    if (v.index() != static_cast<std::size_t>(fd.kind))
        return fail(Errc::type_mismatch, "value kind does not match field '" + fd.name + "'");
    // A value is held to the width this packet gives the field (resize_at), or else its declaration.
    const unsigned bits = resized_.empty() ? fd.bits : resized(i).value_or(fd.bits);
    auto range = [&] { return fail(Errc::out_of_range, "value does not fit field '" + fd.name + "'"); };
    switch (fd.kind) {
        // A zero-width integer is a pseudo field: it holds modelling data, not wire bits, so no
        // range applies to it.
        case FieldKind::UInt:
            if (bits != 0 && bits < 64 && (std::get<0>(v) >> bits) != 0) return range();
            break;
        case FieldKind::Int: {
            auto x = std::get<1>(v);
            // The reference stores the value whole (finding K81, FormatDef::integers_hold_any_value).
            if (fmt_->integers_hold_any_value()) break;
            if (bits != 0 && bits < 64) {
                auto lim = std::int64_t{1} << (bits - 1);
                if (x < -lim || x >= lim) return range();
            }
            break;
        }
        case FieldKind::String:
            if (bits && std::get<3>(v).size() * 8 > bits) return range();
            break;
        case FieldKind::Bytes:
            if (bits && std::get<4>(v).size() * 8 > bits) return range();
            break;
        case FieldKind::Packet:
            // A null nested packet is the field's unset state (its default); storing it clears
            // the field, which get_packet then reports as unset.
            break;
        default: break;
    }
    values_[i] = std::move(v);
    // Any successful set raises the flag, whatever the value was -- a legal zero included.
    if (i < set_.size()) set_[i] = 1;
    return {};
}

#define NETLAB_SET(NAME, KIND, IDX, T)                                    \
    Status Record::NAME(std::string_view f, T v) {                        \
        auto i = locate(f, FieldKind::KIND);                              \
        if (!i) return std::unexpected(i.error());                        \
        return set_at(*i, Value{std::in_place_index<IDX>, std::move(v)}); \
    }
NETLAB_SET(set_uint, UInt, 0, std::uint64_t)
NETLAB_SET(set_int, Int, 1, std::int64_t)
NETLAB_SET(set_double, Double, 2, double)
NETLAB_SET(set_string, String, 3, std::string)
NETLAB_SET(set_bytes, Bytes, 4, Bytes)
#undef NETLAB_SET

Status Record::set_packet(std::string_view f, const Packet& v) {
    auto i = locate(f, FieldKind::Packet);
    if (!i) return std::unexpected(i.error());
    return set_at(*i, Value{std::in_place_index<5>, nested(v)});
}

#define NETLAB_GET(NAME, KIND, IDX, T)             \
    Result<T> Record::NAME(std::string_view f) const { \
        auto i = locate(f, FieldKind::KIND);       \
        if (!i) return std::unexpected(i.error()); \
        return std::get<IDX>(values_[*i]);         \
    }
NETLAB_GET(get_uint, UInt, 0, std::uint64_t)
NETLAB_GET(get_int, Int, 1, std::int64_t)
NETLAB_GET(get_double, Double, 2, double)
NETLAB_GET(get_string, String, 3, std::string)
NETLAB_GET(get_bytes, Bytes, 4, Bytes)
#undef NETLAB_GET

Result<std::size_t> Record::bytes_size(std::string_view f) const {
    auto i = locate(f, FieldKind::Bytes);
    if (!i) return std::unexpected(i.error());
    return std::get<4>(values_[*i]).size();
}

Result<Packet> Record::get_packet(std::string_view f) const {
    auto i = locate(f, FieldKind::Packet);
    if (!i) return std::unexpected(i.error());
    const auto& p = std::get<5>(values_[*i]);
    if (!p) return fail(Errc::invalid_argument, "nested packet field is unset");
    return *p;
}

std::uint64_t field_bits(const FieldDef& fd, const Value& v) {
    // A field declaring its own size is charged that size whatever it holds -- the reference's
    // zero-sized `data` and its zero-sized `app name` alike charge nothing (findings K4, K10) --
    // so this is asked first and the value is not consulted at all.
    if (fd.sizing == FieldSizing::Declared) return fd.bits;
    switch (v.index()) {
        case 3: return std::get<3>(v).size() * 8;
        case 4: return std::get<4>(v).size() * 8;
        case 5: return std::get<5>(v) ? std::get<5>(v)->size_bits() : 0;
        // Only String, Bytes and Packet have a value-derived width; Format::make refuses
        // `FromValue` for every other kind, so this is unreachable through a validated format.
        default: return fd.bits;
    }
}

// ---- numbered fields outside the format (finding K7) -------------------------------------------

std::size_t Record::sparse_pos(std::size_t index) const {
    auto it = std::lower_bound(sparse_.begin(), sparse_.end(), index,
                               [](const SparseField& f, std::size_t i) { return f.index < i; });
    if (it == sparse_.end() || it->index != index) return sparse_.size();
    return static_cast<std::size_t>(it - sparse_.begin());
}

const SparseField* Record::find_sparse(std::size_t index) const {
    auto p = sparse_pos(index);
    return p == sparse_.size() ? nullptr : &sparse_[p];
}

Status Record::set_sparse(std::size_t index, Value v, unsigned bits) {
    // One home per index: anything the format declares goes through set_at, which validates it
    // against the declaration. Letting a numbered field shadow a declared one would make
    // `op_pk_fd_get` depend on which of the two was written last.
    if (fmt_ && index < fmt_->fields().size())
        return fail(Errc::invalid_argument, "field index " + std::to_string(index) + " is declared by format '" +
                                                fmt_->name() + "'");
    if (bits > 64 && (v.index() == 0 || v.index() == 1 || v.index() == 2))
        return fail(Errc::out_of_range, "a numbered integer or real field is at most 64 bits wide");
    FieldDef def;
    def.name = "#" + std::to_string(index);  // diagnostic only; numbered fields are not name-addressed
    def.kind = static_cast<FieldKind>(v.index());
    def.bits = bits;
    // The caller's bit size is the field's contribution, zero included -- the reference's
    // "pseudo-field, no size". Nothing is inferred from the value.
    def.sizing = FieldSizing::Declared;
    def.initially_set = true;
    auto p = sparse_pos(index);
    if (p != sparse_.size()) {
        sparse_[p].def = std::move(def);
        sparse_[p].value = std::move(v);
        return {};
    }
    auto it = std::lower_bound(sparse_.begin(), sparse_.end(), index,
                               [](const SparseField& f, std::size_t i) { return f.index < i; });
    sparse_.insert(it, SparseField{index, std::move(def), std::move(v)});
    return {};
}

Status Record::resize_at(std::size_t index, unsigned bits) {
    if (!fmt_ || index >= values_.size())
        return fail(Errc::unknown_field, "field index " + std::to_string(index) + " is not declared by the format");
    auto it = std::lower_bound(resized_.begin(), resized_.end(), index,
                               [](const auto& r, std::size_t i) { return r.first < i; });
    if (it != resized_.end() && it->first == index)
        it->second = bits;
    else
        resized_.insert(it, {index, bits});
    return {};
}

std::optional<unsigned> Record::resized(std::size_t index) const {
    if (resized_.empty()) return std::nullopt;
    auto it = std::lower_bound(resized_.begin(), resized_.end(), index,
                               [](const auto& r, std::size_t i) { return r.first < i; });
    if (it == resized_.end() || it->first != index) return std::nullopt;
    return it->second;
}

std::uint64_t Record::declared_field_bits(std::size_t index) const {
    if (const auto r = resized(index)) return *r;
    return field_bits(fmt_->fields()[index], values_[index]);
}

bool Record::strip_sparse(std::size_t index) {
    auto p = sparse_pos(index);
    if (p == sparse_.size()) return false;
    sparse_.erase(sparse_.begin() + static_cast<std::ptrdiff_t>(p));
    return true;
}

std::uint64_t Record::size_bits() const {
    std::uint64_t total = 0;
    // A format that carries the reference's set/unset tokens charges only the fields that are SET
    // (finding K73, FormatDef::unset_fields_are_free has the measurement); every other format
    // charges each declared field, as all of them did until K73.
    if (fmt_) {
        const bool set_only = fmt_->unset_fields_are_free();
        for (std::size_t i = 0; i < values_.size(); ++i)
            if (!set_only || set_[i] != 0) total += declared_field_bits(i);
    }
    // A numbered field is charged what its setter declared, which for every reference call site
    // this project has read is nothing. Finding K7.
    for (const auto& s : sparse_) total += field_bits(s.def, s.value);
    return total;
}

}  // namespace netlab::packet
