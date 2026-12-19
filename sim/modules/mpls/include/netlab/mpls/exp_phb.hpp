#pragma once
// The EXP <-> PHB and EXP <-> drop-precedence mappings (spec-mpls.md section 21.2).
//
// On a push or a swap the EXP bits of the new or changed top entry are computed from the
// packet's traffic class; on a labelled arrival the traffic class is computed back from the
// arriving top entry's EXP. Which map is used is decided per hop: the NHLFE's own map if it has
// one, otherwise the node-wide map. This is where E-LSP (class in the EXP bits) and L-LSP (class
// in the label) part company.
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace netlab::mpls {

// A PHB is a six-bit DSCP: the per-hop scheduling class in the top three bits and the drop
// precedence below it. Adapted from the reference model's three helpers
// (`mpls/mpls_support.ex.c:466-487` create, `:489-517` to-PSC, `:519-540` to-drop); finding M31.
//
// The two projections are what make its own `AF11 = 40`
// consistent (`:367`): 40 is 0b101000, so the PSC reads 1 and the drop precedence reads 1 --
// the AF1 class at drop precedence 1.
//
// **The reference's constructor disagrees with its own two projections, and we keep the
// disagreement.** `create` shifts the drop class by FOUR (`:482`) while the to-drop projection
// reads bits 3-4 (`:532`, `:536`), so `create(1, 1)` is 48 and projects back as drop precedence
// 2, and the value that WOULD project back as 1 -- 40, its own AF11 -- is unreachable from
// `create`. Its own comment at `:472` places the drop precedence in "the 4 and 5th bits", which
// agrees with neither. Fidelity is to the value each function returns, not to the comment and
// not to round-tripping, so `create` shifts by four here too.
inline constexpr std::int32_t kPhbPscMask = 0xE0;
inline constexpr std::int32_t kPhbPscShift = 5;
inline constexpr std::int32_t kPhbDropMask = 0x18;
inline constexpr std::int32_t kPhbDropShift = 3;
// What `create` shifts by, which is deliberately not `kPhbDropShift`; see above.
inline constexpr std::int32_t kPhbCreateDropShift = 4;

constexpr std::int32_t phb_from_psc_and_drop_class(std::int32_t psc, std::int32_t drop_class) {
    return (psc << kPhbPscShift) | (drop_class << kPhbCreateDropShift);
}
constexpr std::int32_t phb_to_psc_convert(std::int32_t phb) { return (phb & kPhbPscMask) >> kPhbPscShift; }
constexpr std::int32_t phb_to_drop_precedence_convert(std::int32_t phb) {
    return (phb & kPhbDropMask) >> kPhbDropShift;
}

// The standard mappings, which is what both `MPLS_Config` attributes default to. EXP is three
// bits, so the standard table is the identity on the scheduling class with drop precedence 0 --
// the DiffServ convention that EXP carries the PSC of a class selector.
// The PHB a value outside the three-bit EXP range maps onto, which the reference model answers
// before it looks at any map at all (spec 21.2).
inline constexpr std::int32_t kPhbAf11 = 40;

// The eight slots of the standard EXP-to-PHB table, which is what both lookups below read. The
// reference reads the same eight-entry array out of the `"EXP to PHB"` data definition
// (`mpls_support.ex.c:382-404`, indexed by EXP at `:359-381`); that file is not in the extracted
// library, so the eight values are ours -- the DiffServ class-selector convention, PSC = EXP at
// drop precedence 0 -- but the *shape*, eight slots indexed by EXP and scanned forwards for the
// reverse lookup, is the reference's.
inline constexpr std::int32_t kStdExpToPhbSlots = 8;

std::int32_t std_phb_from_exp_table_get(std::int32_t exp);
std::int32_t std_drop_class_from_exp_table_get(std::int32_t exp);
// `mpls_support_exp_from_phb_get` (`mpls_support.ex.c:328-355`): not an arithmetic projection but
// a linear scan of the eight-slot table for the first index holding this PHB, answering 0 when
// none does. Finding M31: ours was `phb & 0x7`, which answered 0 for every PHB whose scheduling
// class did not happen to sit in the low three bits.
std::int32_t std_exp_from_phb_get(std::int32_t phb);

// One row of a configured map (`MplsT_Phb_To_Exp_Info`).
struct PhbToExp {
    std::int32_t phb = 0;
    std::int32_t exp = 0;
};

// A configured map is a list of (phb, exp) pairs. An empty map means "Standard Mappings", so the
// two lookups fall back on the standard tables. A *configured* map that has no row for the value
// asked about answers 0 and never derives one: the reference model scans the eight EXP slots for
// the PHB and returns 0 when none of them holds it (spec 21.2).
class ExpPhbMap {
public:
    ExpPhbMap() = default;
    explicit ExpPhbMap(std::vector<PhbToExp> rows);

    bool standard() const { return rows_.empty(); }
    const std::vector<PhbToExp>& rows() const { return rows_; }

    std::int32_t exp_from_phb(std::int32_t phb) const;
    std::int32_t phb_from_exp(std::int32_t exp) const;

private:
    std::vector<PhbToExp> rows_;
    std::map<std::int32_t, std::int32_t> by_phb_;  // ordered: iteration never reaches a result
    std::map<std::int32_t, std::int32_t> by_exp_;
};

}  // namespace netlab::mpls
