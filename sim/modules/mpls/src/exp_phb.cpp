#include "netlab/mpls/exp_phb.hpp"

namespace netlab::mpls {

namespace {

// Slot `i` of the standard eight-entry EXP-to-PHB table: the class selector for EXP `i`, which
// is the PSC alone at drop precedence 0. `create` is not used, because its drop shift is the
// reference's off-by-one (see the header) and a drop class of 0 would hide that; the table has
// to be the one the two projections read back, or `std_exp_from_phb_get`'s scan would never
// match what `std_phb_from_exp_table_get` produced.
constexpr std::int32_t std_exp_to_phb_slot(std::int32_t exp) { return (exp & 0x7) << kPhbPscShift; }

}  // namespace

std::int32_t std_phb_from_exp_table_get(std::int32_t exp) {
    if (exp > 7) return kPhbAf11;  // answered before the table is indexed (`:359-368`)
    if (exp < 0) exp = 0;
    return std_exp_to_phb_slot(exp);
}

std::int32_t std_drop_class_from_exp_table_get(std::int32_t exp) {
    // Three answers, in the reference's own order (mpls_support.ex.c:430-460). An EXP outside the
    // three-bit range is the drop precedence of AF11, 3, decided before any map is consulted.
    // Otherwise the standard `"EXP to Drop Prec"` mapping is looked up -- and when that data
    // definition is absent the answer is 1, not the mapped value and not zero. It IS absent here:
    // the data-definition file is not in the extracted library at all (see finding M31), so the
    // second arm is what this function returns for every valid EXP. Ours answered 0 for
    // everything (finding M38).
    if (exp > 7) return 3;
    return 1;
}

std::int32_t std_exp_from_phb_get(std::int32_t phb) {
    // The reference's linear scan of the eight slots, not a projection: a PHB that no slot holds
    // answers 0, and so does every PHB carrying a non-zero drop precedence, because no standard
    // slot has one. Finding M31.
    for (std::int32_t i = 0; i < kStdExpToPhbSlots; ++i) {
        if (std_exp_to_phb_slot(i) == phb) return i;
    }
    return 0;
}

ExpPhbMap::ExpPhbMap(std::vector<PhbToExp> rows) : rows_(std::move(rows)) {
    for (const PhbToExp& r : rows_) {
        by_phb_.emplace(r.phb, r.exp);
        by_exp_.emplace(r.exp, r.phb);
    }
}

std::int32_t ExpPhbMap::exp_from_phb(std::int32_t phb) const {
    if (rows_.empty()) return std_exp_from_phb_get(phb);
    auto it = by_phb_.find(phb);
    if (it != by_phb_.end()) return it->second;
    // A configured map that does not mention this PHB answers EXP 0; it does not fall back on
    // the standard projection, or the next hop would recover a class the map never promised.
    return 0;
}

std::int32_t ExpPhbMap::phb_from_exp(std::int32_t exp) const {
    // Valid EXP values are 0..7; anything outside the three-bit range is AF11, decided before
    // the map is consulted at all.
    if (exp > 7) return kPhbAf11;
    if (rows_.empty()) return std_phb_from_exp_table_get(exp);
    auto it = by_exp_.find(exp);
    if (it != by_exp_.end()) return it->second;
    return 0;
}

}  // namespace netlab::mpls
