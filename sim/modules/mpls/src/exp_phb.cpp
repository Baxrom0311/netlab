#include "netlab/mpls/exp_phb.hpp"

namespace netlab::mpls {

std::int32_t std_phb_from_exp_table_get(std::int32_t exp) {
    if (exp < 0) exp = 0;
    return phb_from_psc_and_drop_class(exp & 0x7, 0);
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

std::int32_t std_exp_from_phb_get(std::int32_t phb) { return phb_to_psc_convert(phb) & 0x7; }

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
