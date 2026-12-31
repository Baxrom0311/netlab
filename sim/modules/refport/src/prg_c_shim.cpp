// prg_c_shim.cpp -- the implementation behind the reconstructed prg headers.
//
// PROVENANCE: ours. Nothing here is copied from the reference. The names and signatures it
// satisfies come from ../include/prg_*.h, which are our reconstruction of the reference's program
// support library from reference usage (see prg_types.h); the behaviour is this product's own.
//
// It keeps the same three rules as the kernel shim next to it:
//  1. A procedure a compiled reference file actually calls is implemented for real. The list, the
//     two hash tables, the vector, the mapping, the string helpers, the memory pools and the IP
//     address value type all have working semantics here, not placeholders.
//  2. A procedure with no honest implementation is defined as an abort that names itself, never a
//     silent no-op. That is every procedure whose RESULT this product cannot reproduce -- the
//     graph and Dijkstra layers, the log store, the profile store, the preference database, the
//     loader, the file tree -- and also the three where usage does not settle the OUTPUT FORMAT
//     (prg_string_double_format, prg_string_int64_format, prg_string_regexp_match): a guessed
//     format would be a wrong answer dressed as a right one.
//  3. Nothing here introduces an ordering the C++ layer does not already make. Both hash tables
//     and the mapping hand their contents back in an order that does not depend on a hash
//     function or on an address -- insertion order for the tables, the caller's own comparison
//     for the mapping -- because determinism across thread counts and partitionings is a contract
//     and 79 reference sites act on what a key walk returns.

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "netlab/refport/unimplemented.hpp"

extern "C" {
#include "opnet.h"
#include "prg.h"
#include "prg_date.h"
#include "prg_djk.h"
#include "prg_dl.h"
#include "prg_env.h"
#include "prg_file_funcs.h"
#include "prg_fl_ext.h"
#include "prg_geo.h"
#include "prg_graph.h"
#include "prg_graph_alg.h"
#include "prg_ip_address.h"
#include "prg_log.h"
#include "prg_mapping.h"
#include "prg_profile.h"
#include "prg_vector.h"
}

using netlab::refport::unimplemented;

namespace {

// ---- heap ------------------------------------------------------------------------------------
// prg_mem_alloc zeroes. Model code depends on it: ip_cmn_rte_table.ex.c allocates a table and then
// tests members it never wrote, and the kernel's op_prg_mem_alloc zeroes too, so the two
// allocators behaving differently would be a trap.
void* mem_alloc(std::size_t size) {
    void* p = std::calloc(size ? size : 1u, 1u);
    if (p == nullptr) {
        std::fprintf(stderr, "netlab: prg_mem_alloc (%zu) failed\n", size);
        std::abort();
    }
    return p;
}

char* str_dup(const char* s) {
    const std::size_t n = std::strlen(s ? s : "") + 1u;
    char* out = static_cast<char*>(mem_alloc(n));
    std::memcpy(out, s ? s : "", n);
    return out;
}

// ---- memory pools ------------------------------------------------------------------------------
// Pooled and chunked memory are the reference's two allocation shapes: a pool fixes the element
// size when it is defined, a chunk is told the size at each allocation. Both are backed here by
// the plain heap and a registry that remembers each pool's element size. No free list: the
// reference's pooling is a speed optimisation, and reproducing its recycling order is neither
// observable in results nor worth the chance of getting it wrong.
// A handle is the Pool's own address. That is not a convenience: Pmohandle and Cmohandle are
// pointer types (see the note on them in opnet.h), so a null handle has to mean "no pool", and an
// index encoded in a pointer would make OPC_PMO_INVALID collide with pool 0. Pools are never
// destroyed -- no reference site destroys one -- so the address stays valid for the run.
struct Pool {
    std::string name;
    std::size_t element_size = 0;
    bool        clear = true;
};

// The pools are owned here rather than leaked. `new Pool` was what defined one until
// ref/src/isakmp_support.ex.c was ported, and nothing deleted it, so every pooled-memory model
// left its pool descriptors behind and the development build's LeakSanitizer reported them
// against the reference file. A deque is what keeps the handle stable: pushing never moves an
// element, so a Pmohandle handed out stays valid for the run, which is the property the comment
// above requires.
std::deque<Pool>& pools() {
    static std::deque<Pool> t;
    return t;
}

// ---- interned strings --------------------------------------------------------------------------
// prg_string_const hands back a pointer that outlives the caller's buffer and is never freed; 18
// reference sites use one as a hash-table key. std::set's nodes are address-stable, which is what
// makes returning c_str() safe.
std::set<std::string>& interned() {
    static std::set<std::string> t;
    return t;
}

// ---- hash tables ---------------------------------------------------------------------------
// One shape serves both the string-keyed and the binary-keyed table: a vector of entries in
// INSERTION ORDER, plus an ordered index from key to slot. The vector is what every list getter
// walks, so no result depends on a hash function; the index is std::map and not unordered_map so
// that nothing in this file can iterate a hash bucket by accident.
struct HashTable {
    struct Entry {
        std::string key;    // the binary table stores key_size raw bytes in here too
        void*       item = nullptr;
        bool        live = false;
    };
    std::vector<Entry>              entries;
    std::map<std::string, size_t>   index;
    int                             key_size = 0;   // binary table only; 0 means NUL-terminated
    int                             live_count = 0;

    Entry* find(const std::string& k) {
        auto it = index.find(k);
        if (it == index.end()) return nullptr;
        Entry& e = entries[it->second];
        return e.live ? &e : nullptr;
    }
    void insert(const std::string& k, void* item, void** old_item_ptr) {
        auto it = index.find(k);
        if (it != index.end()) {
            Entry& e = entries[it->second];
            if (old_item_ptr != nullptr) *old_item_ptr = e.live ? e.item : nullptr;
            if (!e.live) ++live_count;
            e.item = item;
            e.live = true;
            return;
        }
        if (old_item_ptr != nullptr) *old_item_ptr = nullptr;
        index.emplace(k, entries.size());
        entries.push_back(Entry{k, item, true});
        ++live_count;
    }
    void* remove(const std::string& k) {
        Entry* e = find(k);
        if (e == nullptr) return nullptr;
        void* item = e->item;
        e->live = false;
        e->item = nullptr;
        --live_count;
        return item;
    }
};

std::string bin_key(const HashTable& t, const void* key) {
    const auto n = static_cast<std::size_t>(t.key_size > 0 ? t.key_size : 0);
    return std::string(static_cast<const char*>(key), n);
}

// ---- vector ------------------------------------------------------------------------------------
struct VectorRep {
    std::vector<void*>          items;
    PrgT_Vector_Destroy_Proc    destroy_proc = nullptr;
    PrgT_Vector_Copy_Proc       copy_proc = nullptr;
};

// ---- mapping -------------------------------------------------------------------------------
// Values, ordered by the caller's own key comparison, with the iterator as a cursor inside the
// handle -- which is what the reference's five handle-only iterator procedures say it is. The
// order is the caller's lessthan procedure and nothing else, so a walk is reproducible.
struct MappingRep {
    PrgT_Mapping_Key_Of_Value_Proc  kov = nullptr;
    PrgT_Mapping_Key_Lessthan_Proc  lessthan = nullptr;
    PrgT_Mapping_Value_Destroy_Proc destroy = nullptr;
    std::vector<void*>              values;     // kept sorted by key
    std::size_t                     cursor = 0;

    bool key_less(void* a_key, void* b_key) const { return lessthan(a_key, b_key) != 0; }
    // Lower bound by key over the sorted values.
    std::size_t lower_bound(void* key) const {
        std::size_t lo = 0;
        std::size_t hi = values.size();
        while (lo < hi) {
            const std::size_t mid = lo + (hi - lo) / 2u;
            void* mid_key = kov(values[mid]);
            if (key_less(mid_key, key)) {
                lo = mid + 1u;
            } else {
                hi = mid;
            }
        }
        return lo;
    }
    bool key_equal_at(std::size_t i, void* key) const {
        if (i >= values.size()) return false;
        void* k = kov(values[i]);
        return !key_less(k, key) && !key_less(key, k);
    }
};

// ---- list --------------------------------------------------------------------------------
// PrgT_List and PrgT_List_Cell are C structs with a real layout (see prg_types.h); the cells are
// plain heap blocks. Index access walks from whichever end is nearer.
PrgT_List_Cell* cell_at(const PrgT_List* l, int position) {
    if (l == nullptr) return nullptr;
    int idx = position;
    if (position == PRGC_LISTPOS_HEAD) idx = 0;
    else if (position == PRGC_LISTPOS_TAIL) idx = l->_op_size - 1;
    if (idx < 0 || idx >= l->_op_size) return nullptr;
    if (idx <= l->_op_size / 2) {
        PrgT_List_Cell* c = l->_op_head_ptr;
        for (int i = 0; i < idx && c != nullptr; ++i) c = c->_op_next;
        return c;
    }
    PrgT_List_Cell* c = l->_op_tail_ptr;
    for (int i = l->_op_size - 1; i > idx && c != nullptr; --i) c = c->_op_prev;
    return c;
}

void cell_unlink(PrgT_List* l, PrgT_List_Cell* c) {
    if (c->_op_prev != nullptr) c->_op_prev->_op_next = c->_op_next; else l->_op_head_ptr = c->_op_next;
    if (c->_op_next != nullptr) c->_op_next->_op_prev = c->_op_prev; else l->_op_tail_ptr = c->_op_prev;
    c->_op_next = nullptr;
    c->_op_prev = nullptr;
    --l->_op_size;
}

std::vector<void*> list_elements(const PrgT_List* l) {
    std::vector<void*> out;
    if (l == nullptr) return out;
    for (const PrgT_List_Cell* c = l->_op_head_ptr; c != nullptr; c = c->_op_next) out.push_back(c->_op_elem_ptr);
    return out;
}

void list_refill(PrgT_List* l, const std::vector<void*>& elems) {
    while (l->_op_head_ptr != nullptr) {
        PrgT_List_Cell* c = l->_op_head_ptr;
        cell_unlink(l, c);
        std::free(c);
    }
    for (void* e : elems) {
        auto* c = static_cast<PrgT_List_Cell*>(mem_alloc(sizeof(PrgT_List_Cell)));
        c->_op_elem_ptr = e;
        c->_op_prev = l->_op_tail_ptr;
        c->_op_next = nullptr;
        if (l->_op_tail_ptr != nullptr) l->_op_tail_ptr->_op_next = c; else l->_op_head_ptr = c;
        l->_op_tail_ptr = c;
        ++l->_op_size;
    }
}

PrgT_List* new_list() {
    auto* l = static_cast<PrgT_List*>(mem_alloc(sizeof(PrgT_List)));
    l->_op_head_ptr = nullptr;
    l->_op_tail_ptr = nullptr;
    l->_op_size = 0;
    return l;
}

// ---- IP address text ---------------------------------------------------------------------
// The three special strings are the reference's own, spelled as include/ip_addr_v4.h spells them
// in IPC_AUTO_ADDRESS, IPC_UNNUMBERED_ADDRESS and IPC_NO_IP_ADDRESS. prg_ip_address_parse
// recognises them rather than leaving them to the caller: ip_addr_v4.ex.c:4232 passes
// "Auto Assigned" purely to initialise a value it then overwrites.
bool parse_dotted(const char* s, PrgT_IP_Address_Value* out) {
    if (s == nullptr) return false;
    unsigned long octet[4] = {0, 0, 0, 0};
    int count = 0;
    const char* p = s;
    while (*p == ' ' || *p == '\t') ++p;
    for (; count < 4; ++count) {
        if (*p < '0' || *p > '9') return false;
        unsigned long v = 0;
        int digits = 0;
        while (*p >= '0' && *p <= '9') {
            v = v * 10u + static_cast<unsigned long>(*p - '0');
            ++p;
            if (++digits > 3) return false;
        }
        if (v > 255u) return false;
        octet[count] = v;
        if (count < 3) {
            if (*p != '.') return false;
            ++p;
        }
    }
    while (*p == ' ' || *p == '\t') ++p;
    if (*p != '\0') return false;
    *out = static_cast<PrgT_IP_Address_Value>((octet[0] << 24) | (octet[1] << 16) |
                                             (octet[2] << 8) | octet[3]);
    return true;
}

int mask_prefix_length(PrgT_IP_Address_Value mask) {
    int n = 0;
    for (int bit = 31; bit >= 0; --bit) {
        if ((mask & (1u << static_cast<unsigned>(bit))) == 0u) break;
        ++n;
    }
    return n;
}

}  // namespace

extern "C" {

// ---- prg_mem_* -------------------------------------------------------------------------------
void* prg_mem_alloc(size_t size) { return mem_alloc(size); }

void* prg_mem_realloc(void* ptr, size_t size) {
    void* p = std::realloc(ptr, size ? size : 1u);
    if (p == nullptr) {
        std::fprintf(stderr, "netlab: prg_mem_realloc (%zu) failed\n", size);
        std::abort();
    }
    return p;
}

void prg_mem_free(void* ptr) { std::free(ptr); }

// The reference's order, source first (kernel prg_mem_funcs.h:71). Finding K65: this had the
// destination first until 2026-12-22, and the callers that were already in the build --
// ip_addr_v4.ex.c:1119, :1944, :4836, :4848 and oms_dt.ex.c:187-188 -- each copied backwards. None
// of their tests reached those lines; oms_ptree.ex.c, whose every insertion past the second goes
// through one, did.
void prg_mem_copy(void* from_ptr, void* to_ptr, size_t size) {
    if (to_ptr != nullptr && from_ptr != nullptr && size != 0u) std::memcpy(to_ptr, from_ptr, size);
}

void* prg_mem_copy_create(const void* src, size_t size) {
    void* out = mem_alloc(size);
    if (src != nullptr && size != 0u) std::memcpy(out, src, size);
    return out;
}

::Pmohandle prg_pmo_define(const char* name, unsigned size, int capacity) {
    (void) capacity;
    pools().push_back(Pool{name != nullptr ? name : "", static_cast<std::size_t>(size), true});
    return &pools().back();
}

::Pmohandle prg_pmo_define_with_props(const char* name, unsigned size, int capacity, int props) {
    auto* pool = static_cast<Pool*>(prg_pmo_define(name, size, capacity));
    pool->clear = (props & PRGC_MEM_DONT_CLEAR) == 0;
    return pool;
}

void* prg_pmo_alloc(::Pmohandle handle) {
    if (handle == nullptr) unimplemented("prg_pmo_alloc (with OPC_PMO_INVALID)");
    const Pool* pool = static_cast<const Pool*>(handle);
    void* p = pool->clear ? mem_alloc(pool->element_size)
                          : std::malloc(pool->element_size != 0u ? pool->element_size : 1u);
    if (p == nullptr) std::abort();
    return p;
}

void prg_pmo_dealloc(void* ptr) { std::free(ptr); }

::Cmohandle prg_cmo_define(const char* name) {
    pools().push_back(Pool{name != nullptr ? name : "", 0, true});
    return &pools().back();
}

void* prg_cmo_alloc(::Cmohandle handle, size_t size) {
    if (handle == nullptr) unimplemented("prg_cmo_alloc (with OPC_CMO_INVALID)");
    return mem_alloc(size);
}

void prg_cmo_dealloc(void* ptr) { std::free(ptr); }

// The kernel's memory-usage table (prg_mem_funcs.h:76-77). It tabulates the kernel's own pooled
// and categorised allocations; the pools above keep a name and an element size and count nothing,
// so there is no table to print. Refused, naming the listing it was asked for, rather than printing
// nothing and returning as if it had.
void prg_mem_stats_print(size_t thresh, int options) {
    (void) thresh;
    if (options == PRGC_MEMSTATS_SHORT)
        unimplemented("prg_mem_stats_print (PRGC_MEMSTATS_SHORT) -- this product keeps no per-category "
                      "memory accounting to tabulate");
    if (options == PRGC_MEMSTATS_LONG)
        unimplemented("prg_mem_stats_print (PRGC_MEMSTATS_LONG) -- this product keeps no per-category "
                      "memory accounting to tabulate");
    unimplemented("prg_mem_stats_print (an option other than PRGC_MEMSTATS_SHORT or PRGC_MEMSTATS_LONG)");
}

// kernel_include/prg_mem_funcs.h:79-81: the same accounting, summed. Refused for the same reason;
// its one caller, utilities/oms/oms_sim_stat_collect.pr.c:165, writes the sum into its report.
int prg_mem_stats_total_usage_get(size_t threshold, PrgT_Memstats_Usage_Category mem_cat,
                                  const char* sub_cat_name) {
    (void) threshold;
    (void) mem_cat;
    (void) sub_cat_name;
    unimplemented("prg_mem_stats_total_usage_get -- this product keeps no per-category memory accounting "
                  "to sum");
}

// The kernel spellings of the same two families. They are defined here rather than in
// opnet_c_shim.cpp because they are the same pools; opnet.h's own declarations of them were
// abort stubs until this file existed.
::Pmohandle op_prg_pmo_define(const char* name, unsigned size, int capacity) {
    return prg_pmo_define(name, size, capacity);
}
void* op_prg_pmo_alloc(::Pmohandle handle) { return prg_pmo_alloc(handle); }
::Cmohandle op_prg_cmo_define(const char* name) { return prg_cmo_define(name); }
void* op_prg_cmo_alloc(::Cmohandle handle, size_t size) { return prg_cmo_alloc(handle, size); }

// ---- prg_list_* ---------------------------------------------------------------------------
PrgT_List* prg_list_create(void) { return new_list(); }

void prg_list_init(PrgT_List* list_ptr) {
    if (list_ptr == nullptr) return;
    list_ptr->_op_head_ptr = nullptr;
    list_ptr->_op_tail_ptr = nullptr;
    list_ptr->_op_size = 0;
}

int prg_list_size(const PrgT_List* list_ptr) { return list_ptr != nullptr ? list_ptr->_op_size : 0; }

::PrgT_Compcode prg_list_insert(PrgT_List* list_ptr, void* elem, int position) {
    if (list_ptr == nullptr) return PrgC_Compcode_Failure;
    auto* c = static_cast<PrgT_List_Cell*>(mem_alloc(sizeof(PrgT_List_Cell)));
    c->_op_elem_ptr = elem;
    c->_op_next = nullptr;
    c->_op_prev = nullptr;
    if (position == PRGC_LISTPOS_TAIL || position >= list_ptr->_op_size) {
        c->_op_prev = list_ptr->_op_tail_ptr;
        if (list_ptr->_op_tail_ptr != nullptr) list_ptr->_op_tail_ptr->_op_next = c; else list_ptr->_op_head_ptr = c;
        list_ptr->_op_tail_ptr = c;
    } else {
        const int idx = (position == PRGC_LISTPOS_HEAD) ? 0 : position;
        if (idx <= 0) {
            c->_op_next = list_ptr->_op_head_ptr;
            if (list_ptr->_op_head_ptr != nullptr) list_ptr->_op_head_ptr->_op_prev = c; else list_ptr->_op_tail_ptr = c;
            list_ptr->_op_head_ptr = c;
        } else {
            PrgT_List_Cell* at = cell_at(list_ptr, idx);
            if (at == nullptr) {  // cannot happen: idx < size, kept as a loud failure not a leak
                std::free(c);
                return PrgC_Compcode_Failure;
            }
            c->_op_prev = at->_op_prev;
            c->_op_next = at;
            at->_op_prev->_op_next = c;
            at->_op_prev = c;
        }
    }
    ++list_ptr->_op_size;
    return PrgC_Compcode_Success;
}

void* prg_list_access(const PrgT_List* list_ptr, int position) {
    PrgT_List_Cell* c = cell_at(list_ptr, position);
    return c != nullptr ? c->_op_elem_ptr : PRGC_NIL;
}

void* prg_list_remove(PrgT_List* list_ptr, int position) {
    PrgT_List_Cell* c = cell_at(list_ptr, position);
    if (c == nullptr) return PRGC_NIL;
    void* data = c->_op_elem_ptr;
    cell_unlink(list_ptr, c);
    std::free(c);
    return data;
}


void prg_list_clear(PrgT_List* list_ptr, PrgT_List_Dealloc_Proc* dealloc_proc) {
    if (list_ptr == nullptr) return;
    while (list_ptr->_op_head_ptr != nullptr) {
        PrgT_List_Cell* c = list_ptr->_op_head_ptr;
        void* data = c->_op_elem_ptr;
        cell_unlink(list_ptr, c);
        std::free(c);
        if (dealloc_proc != nullptr) dealloc_proc(data);
    }
}

// It frees the ELEMENTS as well as the cells. The reference's own prg_list_funcs.h:31-32 settles
// it in as many words -- "empty the list, without deallocating the list itself" and "note:
// prg_list_clear (X, prg_mem_free) is equivalent to prg_list_free" -- and until 2026-12-21 this
// freed only the cells, so every element every caller had put in the list was leaked. 105 of the
// reference's 555 sources call it; the first one compiled into this product, oms_dt.ex.c, is what
// exposed it, through LeakSanitizer on the keys oms_dt_item_insert allocates. Finding K20.
void prg_list_free(PrgT_List* list_ptr) { prg_list_clear(list_ptr, prg_mem_free); }

void prg_list_destroy(PrgT_List* list_ptr, PrgT_Boolean destroy_contents) {
    if (list_ptr == nullptr) return;
    prg_list_clear(list_ptr, destroy_contents != PRGC_FALSE ? prg_mem_free : nullptr);
    std::free(list_ptr);
}

PrgT_List_Cell* prg_list_head_cell_get(const PrgT_List* list_ptr) {
    return list_ptr != nullptr ? list_ptr->_op_head_ptr : nullptr;
}

PrgT_List_Cell* prg_list_cell_next_get(const PrgT_List_Cell* cell_ptr) {
    return cell_ptr != nullptr ? cell_ptr->_op_next : nullptr;
}

void* prg_list_cell_data_get(const PrgT_List_Cell* cell_ptr) {
    return cell_ptr != nullptr ? cell_ptr->_op_elem_ptr : PRGC_NIL;
}

void* prg_list_cell_remove(PrgT_List* list_ptr, PrgT_List_Cell* cell_ptr) {
    if (list_ptr == nullptr || cell_ptr == nullptr) return PRGC_NIL;
    void* data = cell_ptr->_op_elem_ptr;
    cell_unlink(list_ptr, cell_ptr);
    std::free(cell_ptr);
    return data;
}

// Stable, because the reference sorts lists of equal keys and then walks them: an unstable sort
// would make the walk depend on the implementation and so on nothing reproducible.
// THE COMPARATOR'S SIGN IS THE OPPOSITE OF qsort's -- finding K37. A PrgT_List_Compare_Proc
// returns a POSITIVE value when its first argument belongs nearer the head of the list, which is
// what the reference's own comparators all do: oms_ot_support.ex.c's oms_sim_time_compare_proc,
// oms_sv.ex.c's oms_sv_reverse_mapping_compare, ams_support_v2.ex.c's ams_neighbor_list_order,
// h323/h323_reporting.ex.c's h323_reporting_call_info_compare and servers/server_cpu.pr.c's
// server_cpu_int_compare are five independent instances, every one of them `(a < b) ? 1 : -1`.
// These three procedures tested `< 0`, so every sorted insert and every sort a reference file
// asked for came out reversed.
::PrgT_Compcode prg_list_sort(PrgT_List* list_ptr, PrgT_List_Compare_Proc compare_proc) {
    if (list_ptr == nullptr || compare_proc == nullptr) return PrgC_Compcode_Failure;
    std::vector<void*> elems = list_elements(list_ptr);
    std::stable_sort(elems.begin(), elems.end(),
                     [compare_proc](void* a, void* b) { return compare_proc(a, b) > 0; });
    list_refill(list_ptr, elems);
    return PrgC_Compcode_Success;
}

::PrgT_Compcode prg_list_insert_sorted(PrgT_List* list_ptr, void* elem,
                                       PrgT_List_Compare_Proc compare_proc) {
    if (list_ptr == nullptr || compare_proc == nullptr) return PrgC_Compcode_Failure;
    int pos = 0;
    for (const PrgT_List_Cell* c = list_ptr->_op_head_ptr; c != nullptr; c = c->_op_next, ++pos) {
        if (compare_proc(elem, c->_op_elem_ptr) > 0) break;  // positive: elem goes first (K37)
    }
    return prg_list_insert(list_ptr, elem, pos == list_ptr->_op_size ? PRGC_LISTPOS_TAIL : pos);
}

void* prg_list_elem_find(const PrgT_List* list_ptr, PrgT_List_Compare_Proc compare_proc,
                         const void* key, int* low_pos_ptr, int* high_pos_ptr) {
    if (low_pos_ptr != nullptr) *low_pos_ptr = -1;
    if (high_pos_ptr != nullptr) *high_pos_ptr = -1;
    if (list_ptr == nullptr || compare_proc == nullptr) return PRGC_NIL;
    void* first = nullptr;
    int pos = 0;
    for (const PrgT_List_Cell* c = list_ptr->_op_head_ptr; c != nullptr; c = c->_op_next, ++pos) {
        if (compare_proc(key, c->_op_elem_ptr) == 0) {
            if (first == nullptr) {
                first = c->_op_elem_ptr;
                if (low_pos_ptr != nullptr) *low_pos_ptr = pos;
            }
            if (high_pos_ptr != nullptr) *high_pos_ptr = pos;
        }
    }
    return first != nullptr ? first : PRGC_NIL;
}

::PrgT_Compcode prg_list_elems_copy(const PrgT_List* from_list_ptr, PrgT_List* to_list_ptr) {
    if (from_list_ptr == nullptr || to_list_ptr == nullptr) return PrgC_Compcode_Failure;
    for (const PrgT_List_Cell* c = from_list_ptr->_op_head_ptr; c != nullptr; c = c->_op_next) {
        if (prg_list_insert(to_list_ptr, c->_op_elem_ptr, PRGC_LISTPOS_TAIL) != PrgC_Compcode_Success) {
            return PrgC_Compcode_Failure;
        }
    }
    return PrgC_Compcode_Success;
}

::PrgT_Boolean prg_list_insert_tail_unique(PrgT_List* list_ptr, void* elem,
                                           PrgT_List_Equal_Proc equal_proc) {
    if (list_ptr == nullptr || equal_proc == nullptr) return PRGC_FALSE;
    for (const PrgT_List_Cell* c = list_ptr->_op_head_ptr; c != nullptr; c = c->_op_next) {
        if (equal_proc(elem, c->_op_elem_ptr) == 0) return PRGC_FALSE;
    }
    return prg_list_insert(list_ptr, elem, PRGC_LISTPOS_TAIL) == PrgC_Compcode_Success ? PRGC_TRUE
                                                                                      : PRGC_FALSE;
}

::PrgT_Boolean prg_list_insert_unique(PrgT_List* list_ptr, void* elem,
                                      PrgT_List_Equal_Proc equal_proc) {
    return prg_list_insert_tail_unique(list_ptr, elem, equal_proc);
}

// ---- prg_mt_spinlock_* ---------------------------------------------------------------------
// Real mutual exclusion over the int the header declares, not a no-op: PrgT_Mt_Spinlock is a
// scalar (see prg_types.h) so std::atomic_ref is what gives it atomic access without changing its
// layout. Mutual exclusion cannot make a result depend on the thread count -- it only serialises
// an update that was already deterministic -- so this does not touch the determinism contract.
//
// RE-ENTRANT for the thread that holds it (finding K108). The reference's own code acquires a lock
// it already holds: nato_table_build_complete holds the table's lock (ref/src/nato.ex.c:180) and
// registers the classful network of every subnetted one through nato_table_inet_address_register,
// which acquires and releases the same lock (:470, :501) -- on every networks table with a subnet
// in it. So the reference's lock lets its holder in again. The int holds the holder's token, a
// per-thread number that is never 0, and each thread counts how deep it holds each lock.
extern "C++" {  // helpers returning C++ types: C++ language linkage inside the extern "C" block
namespace {
int spinlock_token() {
    static std::atomic<int> next{1};
    static thread_local const int token = next.fetch_add(1, std::memory_order_relaxed);
    return token;
}
std::vector<std::pair<PrgT_Mt_Spinlock*, int>>& spinlock_depths() {
    static thread_local std::vector<std::pair<PrgT_Mt_Spinlock*, int>> d;
    return d;
}
}  // namespace
}  // extern "C++"

void prg_mt_spinlock_acquire(PrgT_Mt_Spinlock* lock_ptr) {
    if (lock_ptr == nullptr) return;
    std::atomic_ref<int> lock(*lock_ptr);
    const int token = spinlock_token();
    auto& depths = spinlock_depths();
    if (lock.load(std::memory_order_relaxed) == token) {
        for (auto& [p, n] : depths)
            if (p == lock_ptr) {
                ++n;
                return;
            }
    }
    int expected = 0;
    while (!lock.compare_exchange_weak(expected, token, std::memory_order_acquire,
                                       std::memory_order_relaxed)) {
        expected = 0;
    }
    depths.emplace_back(lock_ptr, 1);
}

void prg_mt_spinlock_release(PrgT_Mt_Spinlock* lock_ptr) {
    if (lock_ptr == nullptr) return;
    std::atomic_ref<int> lock(*lock_ptr);
    auto& depths = spinlock_depths();
    for (std::size_t k = 0; k < depths.size(); ++k) {
        if (depths[k].first != lock_ptr) continue;
        if (--depths[k].second > 0) return;
        depths.erase(depths.begin() + static_cast<std::ptrdiff_t>(k));
        break;
    }
    // A release by a thread that does not hold it frees it, as before.
    lock.store(0, std::memory_order_release);
}

// ---- prg_string_* -------------------------------------------------------------------------
char* prg_string_copy(const char* string) { return str_dup(string); }

void prg_string_free(char* string) { std::free(string); }

const char* prg_string_const(const char* string) {
    return interned().insert(std::string(string != nullptr ? string : "")).first->c_str();
}

int prg_string_order(const char* a, const char* b) {
    return std::strcmp(a != nullptr ? a : "", b != nullptr ? b : "");
}

int prg_string_order_case_insensitive(const char* a, const char* b) {
    const unsigned char* p = reinterpret_cast<const unsigned char*>(a != nullptr ? a : "");
    const unsigned char* q = reinterpret_cast<const unsigned char*>(b != nullptr ? b : "");
    for (;; ++p, ++q) {
        // Explicit ASCII folding rather than tolower: tolower is locale-dependent and this
        // product's results must not be.
        int cp = *p;
        int cq = *q;
        if (cp >= 'A' && cp <= 'Z') cp += 'a' - 'A';
        if (cq >= 'A' && cq <= 'Z') cq += 'a' - 'A';
        if (cp != cq) return cp < cq ? -1 : 1;
        if (cp == 0) return 0;
    }
}

::PrgT_Compcode prg_string_to_integer(const char* string, int* value_ptr) {
    if (string == nullptr || value_ptr == nullptr) return PrgC_Compcode_Failure;
    errno = 0;
    char* end = nullptr;
    const long v = std::strtol(string, &end, 10);
    if (end == string || errno == ERANGE || v < -2147483647L - 1L || v > 2147483647L) {
        return PrgC_Compcode_Failure;
    }
    while (*end == ' ' || *end == '\t' || *end == '\n' || *end == '\r') ++end;
    if (*end != '\0') return PrgC_Compcode_Failure;
    *value_ptr = static_cast<int>(v);
    return PrgC_Compcode_Success;
}

::PrgT_Compcode prg_string_to_double(const char* string, double* value_ptr) {
    if (string == nullptr || value_ptr == nullptr) return PrgC_Compcode_Failure;
    errno = 0;
    char* end = nullptr;
    const double v = std::strtod(string, &end);
    if (end == string || errno == ERANGE) return PrgC_Compcode_Failure;
    while (*end == ' ' || *end == '\t' || *end == '\n' || *end == '\r') ++end;
    if (*end != '\0') return PrgC_Compcode_Failure;
    *value_ptr = v;
    return PrgC_Compcode_Success;
}

PrgT_List* prg_str_decomp(const char* string, const char* delimiters) {
    PrgT_List* out = new_list();
    if (string == nullptr) return out;
    const char* delims = (delimiters != nullptr && *delimiters != '\0') ? delimiters : " \t\n\r";
    const char* p = string;
    while (*p != '\0') {
        while (*p != '\0' && std::strchr(delims, *p) != nullptr) ++p;
        if (*p == '\0') break;
        const char* start = p;
        while (*p != '\0' && std::strchr(delims, *p) == nullptr) ++p;
        const auto n = static_cast<std::size_t>(p - start);
        char* token = static_cast<char*>(mem_alloc(n + 1u));
        std::memcpy(token, start, n);
        token[n] = '\0';
        (void) prg_list_insert(out, token, PRGC_LISTPOS_TAIL);
    }
    return out;
}

// The locale pair is honest rather than a no-op: this product never leaves the C locale, because
// a locale-dependent strtod would make a parsed attribute depend on the machine, so the POSIX
// locale the caller is asking to switch into is the one already in force. The saved name is
// returned so that the matching _end call has something real to restore.
char* prg_string_posix_locale_begin(void) { return str_dup("C"); }

void prg_string_posix_locale_end(char* saved_locale) { std::free(saved_locale); }

// ---- prg_string_hash_table_* -----------------------------------------------------------------
PrgT_String_Hash_Table* prg_string_hash_table_create(int size_log2, int max_key_length) {
    (void) size_log2;
    (void) max_key_length;
    auto* t = new HashTable();
    return reinterpret_cast<PrgT_String_Hash_Table*>(t);
}

void prg_string_hash_table_free(PrgT_String_Hash_Table* htable_ptr) {
    delete reinterpret_cast<HashTable*>(htable_ptr);
}

void prg_string_hash_table_free_proc(PrgT_String_Hash_Table* htable_ptr,
                                     PrgT_Hash_Cell_Dealloc_Proc dealloc_proc) {
    auto* t = reinterpret_cast<HashTable*>(htable_ptr);
    if (t == nullptr) return;
    if (dealloc_proc != nullptr) {
        for (auto& e : t->entries) {
            if (e.live) dealloc_proc(e.item);
        }
    }
    delete t;
}

::PrgT_Compcode prg_string_hash_table_item_insert(PrgT_String_Hash_Table* htable_ptr, const char* key,
                                                  void* item, void** old_item_ptr) {
    auto* t = reinterpret_cast<HashTable*>(htable_ptr);
    if (t == nullptr || key == nullptr) return PrgC_Compcode_Failure;
    t->insert(std::string(key), item, old_item_ptr);
    return PrgC_Compcode_Success;
}

void* prg_string_hash_table_item_get(const PrgT_String_Hash_Table* htable_ptr, const char* key) {
    auto* t = const_cast<HashTable*>(reinterpret_cast<const HashTable*>(htable_ptr));
    if (t == nullptr || key == nullptr) return PRGC_NIL;
    HashTable::Entry* e = t->find(std::string(key));
    return e != nullptr ? e->item : PRGC_NIL;
}

void* prg_string_hash_table_item_remove(PrgT_String_Hash_Table* htable_ptr, const char* key) {
    auto* t = reinterpret_cast<HashTable*>(htable_ptr);
    if (t == nullptr || key == nullptr) return PRGC_NIL;
    void* item = t->remove(std::string(key));
    return item != nullptr ? item : PRGC_NIL;
}

int prg_string_hash_table_num_items_get(const PrgT_String_Hash_Table* htable_ptr) {
    auto* t = reinterpret_cast<const HashTable*>(htable_ptr);
    return t != nullptr ? t->live_count : 0;
}

// The keys are COPIES, each a block of its own that the caller frees. The kernel's header says so
// in as many words (prg_string_hash_funcs.h:46-50: "The elements in the list are copies of the
// original strings. Therefore, when freeing the returned list, the client should also free the
// strings themselves"), and the reference does: oms_rr.ex.c:249 and :325 free one key at a time,
// oms_rr.ex.c:256 and oms_sv.ex.c:759 destroy the list with its contents. Until 2026-12-22 this
// handed out the table's own key storage, on a comment that said no reference site frees one;
// the first site to run, oms_rr_info_update, freed the inside of a std::string (finding K66).
PrgT_List* prg_string_hash_table_keys_get(const PrgT_String_Hash_Table* htable_ptr) {
    auto* t = const_cast<HashTable*>(reinterpret_cast<const HashTable*>(htable_ptr));
    PrgT_List* out = new_list();
    if (t == nullptr) return out;
    for (auto& e : t->entries) {
        if (!e.live) continue;
        char* copy = static_cast<char*>(mem_alloc(e.key.size() + 1));
        std::memcpy(copy, e.key.c_str(), e.key.size() + 1);
        (void) prg_list_insert(out, copy, PRGC_LISTPOS_TAIL);
    }
    return out;
}

PrgT_List* prg_string_hash_table_values_get(const PrgT_String_Hash_Table* htable_ptr) {
    auto* t = const_cast<HashTable*>(reinterpret_cast<const HashTable*>(htable_ptr));
    PrgT_List* out = new_list();
    if (t == nullptr) return out;
    for (auto& e : t->entries) {
        if (e.live) (void) prg_list_insert(out, e.item, PRGC_LISTPOS_TAIL);
    }
    return out;
}

// ---- prg_bin_hash_table_* --------------------------------------------------------------------
PrgT_Bin_Hash_Table* prg_bin_hash_table_create(int size_log2, int key_size) {
    (void) size_log2;
    auto* t = new HashTable();
    t->key_size = key_size;
    return reinterpret_cast<PrgT_Bin_Hash_Table*>(t);
}

void prg_bin_hash_table_destroy(PrgT_Bin_Hash_Table* htable_ptr,
                                PrgT_Hash_Cell_Dealloc_Proc dealloc_proc) {
    auto* t = reinterpret_cast<HashTable*>(htable_ptr);
    if (t == nullptr) return;
    if (dealloc_proc != nullptr) {
        for (auto& e : t->entries) {
            if (e.live) dealloc_proc(e.item);
        }
    }
    delete t;
}

::PrgT_Compcode prg_bin_hash_table_item_insert(PrgT_Bin_Hash_Table* htable_ptr, const void* key,
                                               void* item, void** old_item_ptr) {
    auto* t = reinterpret_cast<HashTable*>(htable_ptr);
    if (t == nullptr || key == nullptr) return PrgC_Compcode_Failure;
    t->insert(bin_key(*t, key), item, old_item_ptr);
    return PrgC_Compcode_Success;
}

void* prg_bin_hash_table_item_get(const PrgT_Bin_Hash_Table* htable_ptr, const void* key) {
    auto* t = const_cast<HashTable*>(reinterpret_cast<const HashTable*>(htable_ptr));
    if (t == nullptr || key == nullptr) return PRGC_NIL;
    HashTable::Entry* e = t->find(bin_key(*t, key));
    return e != nullptr ? e->item : PRGC_NIL;
}

void* prg_bin_hash_table_item_remove(PrgT_Bin_Hash_Table* htable_ptr, const void* key) {
    auto* t = reinterpret_cast<HashTable*>(htable_ptr);
    if (t == nullptr || key == nullptr) return PRGC_NIL;
    void* item = t->remove(bin_key(*t, key));
    return item != nullptr ? item : PRGC_NIL;
}

int prg_bin_hash_table_num_items_get(const PrgT_Bin_Hash_Table* htable_ptr) {
    auto* t = reinterpret_cast<const HashTable*>(htable_ptr);
    return t != nullptr ? t->live_count : 0;
}

PrgT_List* prg_bin_hash_table_item_list_get(const PrgT_Bin_Hash_Table* htable_ptr) {
    auto* t = const_cast<HashTable*>(reinterpret_cast<const HashTable*>(htable_ptr));
    PrgT_List* out = new_list();
    if (t == nullptr) return out;
    for (auto& e : t->entries) {
        if (e.live) (void) prg_list_insert(out, e.item, PRGC_LISTPOS_TAIL);
    }
    return out;
}

// ---- prg_vector_* ----------------------------------------------------------------------------
PrgT_Vector* prg_vector_create(int initial_capacity, PrgT_Vector_Destroy_Proc destroy_proc,
                               PrgT_Vector_Copy_Proc copy_proc) {
    auto* v = new VectorRep();
    if (initial_capacity > 0) v->items.reserve(static_cast<std::size_t>(initial_capacity));
    v->destroy_proc = destroy_proc;
    v->copy_proc = copy_proc;
    return reinterpret_cast<PrgT_Vector*>(v);
}

PrgT_Vector* prg_vector_copy(const PrgT_Vector* vector_ptr) {
    auto* src = reinterpret_cast<const VectorRep*>(vector_ptr);
    if (src == nullptr) return nullptr;
    auto* out = new VectorRep();
    out->destroy_proc = src->destroy_proc;
    out->copy_proc = src->copy_proc;
    out->items.reserve(src->items.size());
    for (void* e : src->items) out->items.push_back(src->copy_proc != nullptr ? src->copy_proc(e) : e);
    return reinterpret_cast<PrgT_Vector*>(out);
}

void prg_vector_destroy(PrgT_Vector* vector_ptr, ::PrgT_Boolean destroy_elements) {
    auto* v = reinterpret_cast<VectorRep*>(vector_ptr);
    if (v == nullptr) return;
    if (destroy_elements != PRGC_FALSE && v->destroy_proc != nullptr) {
        for (void* e : v->items) (void) v->destroy_proc(e);
    }
    delete v;
}

int prg_vector_size(const PrgT_Vector* vector_ptr) {
    auto* v = reinterpret_cast<const VectorRep*>(vector_ptr);
    return v != nullptr ? static_cast<int>(v->items.size()) : 0;
}

void* prg_vector_access(const PrgT_Vector* vector_ptr, int index) {
    auto* v = reinterpret_cast<const VectorRep*>(vector_ptr);
    if (v == nullptr || index < 0 || static_cast<std::size_t>(index) >= v->items.size()) {
        return PRGC_NIL;
    }
    return v->items[static_cast<std::size_t>(index)];
}

::PrgT_Compcode prg_vector_append(PrgT_Vector* vector_ptr, void* elem) {
    auto* v = reinterpret_cast<VectorRep*>(vector_ptr);
    if (v == nullptr) return PrgC_Compcode_Failure;
    v->items.push_back(elem);
    return PrgC_Compcode_Success;
}

::PrgT_Compcode prg_vector_insert(PrgT_Vector* vector_ptr, void* elem, int index) {
    auto* v = reinterpret_cast<VectorRep*>(vector_ptr);
    if (v == nullptr) return PrgC_Compcode_Failure;
    if (index == PRGC_VECTOR_INSERT_POS_TAIL || static_cast<std::size_t>(index) >= v->items.size()) {
        v->items.push_back(elem);
        return PrgC_Compcode_Success;
    }
    if (index < 0) return PrgC_Compcode_Failure;
    v->items.insert(v->items.begin() + index, elem);
    return PrgC_Compcode_Success;
}

::PrgT_Compcode prg_vector_set(PrgT_Vector* vector_ptr, void* elem, int index) {
    auto* v = reinterpret_cast<VectorRep*>(vector_ptr);
    if (v == nullptr || index < 0) return PrgC_Compcode_Failure;
    const auto i = static_cast<std::size_t>(index);
    if (i >= v->items.size()) v->items.resize(i + 1u, nullptr);
    v->items[i] = elem;
    return PrgC_Compcode_Success;
}

void* prg_vector_remove(PrgT_Vector* vector_ptr, int index) {
    auto* v = reinterpret_cast<VectorRep*>(vector_ptr);
    if (v == nullptr || index < 0 || static_cast<std::size_t>(index) >= v->items.size()) {
        return PRGC_NIL;
    }
    void* out = v->items[static_cast<std::size_t>(index)];
    v->items.erase(v->items.begin() + index);
    return out;
}

// kernel_include/prg_vector.h:94-95. Removes the first element that IS the pointer -- identity, not
// equivalence: the kernel has prg_vector_find_equivalent for that -- and closes the gap, keeping
// the order, as prg_vector_remove does ("Moves elements after pos_index up by 1", :87). Its one
// caller in the census, tdma/tdma_mac.pr.c:2594, takes a node's vertex out of a network's graph
// and ignores the result; an absent element fails and changes nothing.
::PrgT_Compcode prg_vector_find_and_remove(PrgT_Vector* vector_ptr, void* elem) {
    auto* v = reinterpret_cast<VectorRep*>(vector_ptr);
    if (v == nullptr) return PrgC_Compcode_Failure;
    const auto it = std::find(v->items.begin(), v->items.end(), elem);
    if (it == v->items.end()) return PrgC_Compcode_Failure;
    v->items.erase(it);
    return PrgC_Compcode_Success;
}

// The same comparator convention as prg_list_sort above; see finding K37 there.
::PrgT_Compcode prg_vector_sort(PrgT_Vector* vector_ptr, PrgT_List_Compare_Proc compare_proc) {
    auto* v = reinterpret_cast<VectorRep*>(vector_ptr);
    if (v == nullptr || compare_proc == nullptr) return PrgC_Compcode_Failure;
    std::stable_sort(v->items.begin(), v->items.end(),
                     [compare_proc](void* a, void* b) { return compare_proc(a, b) > 0; });
    return PrgC_Compcode_Success;
}

// ---- prg_mapping_* ---------------------------------------------------------------------------
PrgT_Mapping_Handle prg_mapping_create(PrgT_Mapping_Key_Of_Value_Proc kov_proc,
                                       PrgT_Mapping_Key_Lessthan_Proc lessthan_proc,
                                       PrgT_Mapping_Value_Destroy_Proc destroy_proc) {
    if (kov_proc == nullptr || lessthan_proc == nullptr) {
        unimplemented("prg_mapping_create (without a key-of-value or less-than procedure)");
    }
    auto* m = new MappingRep();
    m->kov = kov_proc;
    m->lessthan = lessthan_proc;
    m->destroy = destroy_proc;
    return reinterpret_cast<PrgT_Mapping_Handle>(m);
}

void prg_mapping_destroy(PrgT_Mapping_Handle mapping) {
    auto* m = reinterpret_cast<MappingRep*>(mapping);
    if (m == nullptr) return;
    if (m->destroy != nullptr) {
        for (void* v : m->values) m->destroy(v);
    }
    delete m;
}

int prg_mapping_size(PrgT_Mapping_Handle mapping) {
    auto* m = reinterpret_cast<MappingRep*>(mapping);
    return m != nullptr ? static_cast<int>(m->values.size()) : 0;
}

::PrgT_Compcode prg_mapping_value_add(PrgT_Mapping_Handle mapping, void* value_ptr) {
    auto* m = reinterpret_cast<MappingRep*>(mapping);
    if (m == nullptr || value_ptr == nullptr) return PrgC_Compcode_Failure;
    void* key = m->kov(value_ptr);
    const std::size_t at = m->lower_bound(key);
    if (m->key_equal_at(at, key)) {
        if (m->destroy != nullptr) m->destroy(m->values[at]);
        m->values[at] = value_ptr;
        return PrgC_Compcode_Success;
    }
    m->values.insert(m->values.begin() + static_cast<std::ptrdiff_t>(at), value_ptr);
    return PrgC_Compcode_Success;
}

void* prg_mapping_value_get(PrgT_Mapping_Handle mapping, void* key_ptr) {
    auto* m = reinterpret_cast<MappingRep*>(mapping);
    if (m == nullptr || key_ptr == nullptr) return PRGC_NIL;
    const std::size_t at = m->lower_bound(key_ptr);
    return m->key_equal_at(at, key_ptr) ? m->values[at] : PRGC_NIL;
}

void* prg_mapping_value_remove(PrgT_Mapping_Handle mapping, void* value_ptr) {
    auto* m = reinterpret_cast<MappingRep*>(mapping);
    if (m == nullptr || value_ptr == nullptr) return PRGC_NIL;
    void* key = m->kov(value_ptr);
    const std::size_t at = m->lower_bound(key);
    if (!m->key_equal_at(at, key)) return PRGC_NIL;
    void* out = m->values[at];
    m->values.erase(m->values.begin() + static_cast<std::ptrdiff_t>(at));
    if (m->cursor > at) --m->cursor;
    return out;
}

::PrgT_Compcode prg_mapping_key_remove(PrgT_Mapping_Handle mapping, void* key_ptr) {
    auto* m = reinterpret_cast<MappingRep*>(mapping);
    if (m == nullptr || key_ptr == nullptr) return PrgC_Compcode_Failure;
    const std::size_t at = m->lower_bound(key_ptr);
    if (!m->key_equal_at(at, key_ptr)) return PrgC_Compcode_Failure;
    m->values.erase(m->values.begin() + static_cast<std::ptrdiff_t>(at));
    if (m->cursor > at) --m->cursor;
    return PrgC_Compcode_Success;
}

void prg_mapping_iterator_init(PrgT_Mapping_Handle mapping) {
    auto* m = reinterpret_cast<MappingRep*>(mapping);
    if (m != nullptr) m->cursor = 0;
}

void prg_mapping_iterator_advance(PrgT_Mapping_Handle mapping) {
    auto* m = reinterpret_cast<MappingRep*>(mapping);
    if (m != nullptr && m->cursor < m->values.size()) ++m->cursor;
}

::PrgT_Boolean prg_mapping_iterator_at_end(PrgT_Mapping_Handle mapping) {
    auto* m = reinterpret_cast<MappingRep*>(mapping);
    return (m == nullptr || m->cursor >= m->values.size()) ? PRGC_TRUE : PRGC_FALSE;
}

void* prg_mapping_iterator_value_get(PrgT_Mapping_Handle mapping) {
    auto* m = reinterpret_cast<MappingRep*>(mapping);
    if (m == nullptr || m->cursor >= m->values.size()) return PRGC_NIL;
    return m->values[m->cursor];
}

void* prg_mapping_iterator_value_remove(PrgT_Mapping_Handle mapping) {
    auto* m = reinterpret_cast<MappingRep*>(mapping);
    if (m == nullptr || m->cursor >= m->values.size()) return PRGC_NIL;
    void* out = m->values[m->cursor];
    m->values.erase(m->values.begin() + static_cast<std::ptrdiff_t>(m->cursor));
    return out;
}

// ---- prg_ip_address_* -------------------------------------------------------------------------
::PrgT_Compcode prg_ip_address_parse(const char* addr_str, const char* mask_str,
                                     PrgT_IP_Address* addr_ptr) {
    if (addr_ptr == nullptr) return PrgC_Compcode_Failure;
    addr_ptr->value = PRGC_IP_ADDRESS_INVALID_VALUE;
    addr_ptr->mask = 0u;
    addr_ptr->type = PrgC_IP_Address_Type_Invalid;
    if (addr_str == nullptr) return PrgC_Compcode_Failure;

    // The three value-less spellings, exactly as include/ip_addr_v4.h declares them.
    if (std::strcmp(addr_str, "Auto Assigned") == 0) {
        addr_ptr->type = PrgC_IP_Address_Type_Auto;
        return PrgC_Compcode_Success;
    }
    if (std::strcmp(addr_str, "Unnumbered") == 0) {
        addr_ptr->type = PrgC_IP_Address_Type_Unnumbered;
        return PrgC_Compcode_Success;
    }
    if (std::strcmp(addr_str, "No IP Address") == 0) {
        addr_ptr->type = PrgC_IP_Address_Type_No_IP_Address;
        return PrgC_Compcode_Success;
    }

    PrgT_IP_Address_Value value = 0u;
    if (!parse_dotted(addr_str, &value)) return PrgC_Compcode_Failure;
    addr_ptr->value = value;

    if (mask_str == nullptr) {
        addr_ptr->mask = 0xFFFFFFFFu;
        addr_ptr->type = PrgC_IP_Address_Type_Host;
        return PrgC_Compcode_Success;
    }
    PrgT_IP_Address_Value mask = 0u;
    if (parse_dotted(mask_str, &mask)) {
        addr_ptr->mask = mask;
    } else {
        // A prefix length is the other spelling the reference's attributes use.
        int prefix = 0;
        if (prg_string_to_integer(mask_str, &prefix) != PrgC_Compcode_Success || prefix < 0 ||
            prefix > 32) {
            return PrgC_Compcode_Failure;
        }
        addr_ptr->mask = (prefix == 0) ? 0u : static_cast<PrgT_IP_Address_Value>(
                                                  0xFFFFFFFFu << (32 - prefix));
    }
    // Host or subnet is decided by whether the value has bits outside the mask -- and the
    // reference says so itself: ip_addr_v4.ex.c:4236-4241 comments that "the prg_ip_address
    // package tries to adjust the type based on the value and mask", which is why that function
    // sets the type AFTER the value and the mask.
    addr_ptr->type = ((value & ~addr_ptr->mask) == 0u && addr_ptr->mask != 0xFFFFFFFFu)
                         ? PrgC_IP_Address_Type_Subnet
                         : PrgC_IP_Address_Type_Host;
    return PrgC_Compcode_Success;
}

::PrgT_IP_Address_Value prg_ip_address_value_get(PrgT_IP_Address addr) { return addr.value; }

PrgT_IP_Address prg_ip_address_value_set(PrgT_IP_Address addr, PrgT_IP_Address_Value value) {
    addr.value = value;
    if (addr.type == PrgC_IP_Address_Type_Host || addr.type == PrgC_IP_Address_Type_Subnet) {
        addr.type = ((value & ~addr.mask) == 0u && addr.mask != 0xFFFFFFFFu)
                        ? PrgC_IP_Address_Type_Subnet
                        : PrgC_IP_Address_Type_Host;
    }
    return addr;
}

::PrgT_IP_Address_Value prg_ip_address_mask_get(PrgT_IP_Address addr) { return addr.mask; }

PrgT_IP_Address prg_ip_address_mask_set(PrgT_IP_Address addr, PrgT_IP_Address_Value mask) {
    addr.mask = mask;
    return addr;
}

PrgT_IP_Address_Type prg_ip_address_type_get(PrgT_IP_Address addr) { return addr.type; }

PrgT_IP_Address prg_ip_address_type_set(PrgT_IP_Address addr, PrgT_IP_Address_Type type) {
    addr.type = type;
    return addr;
}

::PrgT_Compcode prg_ip_address_value_to_string(PrgT_IP_Address_Value value, char* out_str) {
    if (out_str == nullptr) return PrgC_Compcode_Failure;
    if (value == PRGC_IP_ADDRESS_INVALID_VALUE) {
        std::strcpy(out_str, "");
        return PrgC_Compcode_Failure;
    }
    (void) std::sprintf(out_str, "%u.%u.%u.%u", (value >> 24) & 0xFFu, (value >> 16) & 0xFFu,
                        (value >> 8) & 0xFFu, value & 0xFFu);
    return PrgC_Compcode_Success;
}

::PrgT_Compcode prg_ip_address_format(const PrgT_IP_Address* addr_ptr, char* out_str, int out_size) {
    if (addr_ptr == nullptr || out_str == nullptr || out_size < 32) return PrgC_Compcode_Failure;
    switch (addr_ptr->type) {
        case PrgC_IP_Address_Type_Auto: std::strcpy(out_str, "Auto Assigned"); return PrgC_Compcode_Success;
        case PrgC_IP_Address_Type_Unnumbered: std::strcpy(out_str, "Unnumbered"); return PrgC_Compcode_Success;
        case PrgC_IP_Address_Type_No_IP_Address: std::strcpy(out_str, "No IP Address"); return PrgC_Compcode_Success;
        case PrgC_IP_Address_Type_Invalid: std::strcpy(out_str, ""); return PrgC_Compcode_Failure;
        case PrgC_IP_Address_Type_Host:
        case PrgC_IP_Address_Type_Subnet:
        default: break;
    }
    return prg_ip_address_value_to_string(addr_ptr->value, out_str);
}

::PrgT_Boolean prg_ip_address_is_ip_address(const char* addr_str) {
    PrgT_IP_Address_Value v = 0u;
    return parse_dotted(addr_str, &v) ? PRGC_TRUE : PRGC_FALSE;
}

int prg_ip_address_mask_prefix_length_compute(PrgT_IP_Address_Value mask) {
    return mask_prefix_length(mask);
}

::PrgT_Boolean prg_ip_address_subnets_equal(PrgT_IP_Address a, PrgT_IP_Address b) {
    if (a.mask != b.mask) return PRGC_FALSE;
    return ((a.value & a.mask) == (b.value & b.mask)) ? PRGC_TRUE : PRGC_FALSE;
}

// Step to the next subnet of the same prefix length, which is what ip_addr_v4.ex.c:4300 uses it
// for: it hands in a subnet and expects the following one back, failing when the increment would
// leave the 32-bit space.
::PrgT_Compcode prg_ip_address_subnet_next(PrgT_IP_Address* addr_ptr) {
    if (addr_ptr == nullptr) return PrgC_Compcode_Failure;
    const int prefix = mask_prefix_length(addr_ptr->mask);
    if (prefix <= 0 || prefix > 32) return PrgC_Compcode_Failure;
    const PrgT_IP_Address_Value step =
        (prefix == 32) ? 1u : static_cast<PrgT_IP_Address_Value>(1u) << (32 - prefix);
    const PrgT_IP_Address_Value base = addr_ptr->value & addr_ptr->mask;
    if (base > 0xFFFFFFFFu - step) return PrgC_Compcode_Failure;
    addr_ptr->value = base + step;
    return PrgC_Compcode_Success;
}

// ---- procedures with no honest implementation -------------------------------------------------
// Each aborts naming itself; see rule 2 at the top of this file. Three groups:
//   (a) results this product computes elsewhere and differently -- the graph and its Dijkstra
//       layer, which our ospf/isis modules replace;
//   (b) subsystems this product does not have at all -- the log store, the profile store, the
//       preference database, the shared-object loader, the typed-file tree, geodesy;
//   (c) three where the SHAPE is known from usage but the OUTPUT FORMAT is not, so an
//       implementation would be a guess that silently differs from the reference's:
//       prg_string_double_format, prg_string_int64_format, prg_string_regexp_match.
#define NETLAB_NO_ANALOGUE(_ret, _name, _params) \
    _ret _name _params { unimplemented(#_name); }

NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_list_elems_merge,
                   (const PrgT_List*, PrgT_List*, PrgT_List_Compare_Proc))
NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_list_join, (PrgT_List*, PrgT_List*))
NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_string_double_format, (double, int, int, char*, int))
NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_string_int64_format, (OpT_Int64, int, int, char*, int))
NETLAB_NO_ANALOGUE(PrgT_Format_State*, prg_string_format_state_create, (void))
NETLAB_NO_ANALOGUE(void, prg_string_format_state_destroy, (PrgT_Format_State*))
NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_string_format_state_update, (PrgT_Format_State*, int))
NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_string_format_state_format,
                   (PrgT_Format_State*, double, int, int, char*))
NETLAB_NO_ANALOGUE(char*, prg_string_locale_get, (int))
NETLAB_NO_ANALOGUE(void, prg_string_locale_begin, (const char*))
NETLAB_NO_ANALOGUE(void, prg_string_locale_end, (const char*))
NETLAB_NO_ANALOGUE(char, prg_string_decimal_point_char_get, (void))
NETLAB_NO_ANALOGUE(char, prg_string_list_separator_char_get, (void))
NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_string_double_unlocalize, (char*))
NETLAB_NO_ANALOGUE(::PrgT_Boolean, prg_string_regexp_match, (const char*, const char*, int, int*, int*))

NETLAB_NO_ANALOGUE(PrgT_Graph*, prg_graph_create, (const char*))
NETLAB_NO_ANALOGUE(PrgT_Graph*, prg_graph_copy, (const PrgT_Graph*))
NETLAB_NO_ANALOGUE(void, prg_graph_destroy, (PrgT_Graph*, ::PrgT_Boolean))
NETLAB_NO_ANALOGUE(PrgT_Graph_State_ID, prg_graph_state_handler_register,
                   (const char*, const char*, PrgT_Graph_Destroy_Proc, PrgT_Graph_Copy_Proc))
NETLAB_NO_ANALOGUE(void*, prg_graph_client_state_get, (const PrgT_Graph*, PrgT_Graph_State_ID))
NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_graph_client_state_set,
                   (PrgT_Graph*, PrgT_Graph_State_ID, void*))
NETLAB_NO_ANALOGUE(PrgT_Graph_Vertex*, prg_graph_vertex_insert, (PrgT_Graph*))
NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_graph_vertex_remove,
                   (PrgT_Graph*, PrgT_Graph_Vertex*, ::PrgT_Boolean))
NETLAB_NO_ANALOGUE(PrgT_Vector*, prg_graph_vertex_all_get, (const PrgT_Graph*))
NETLAB_NO_ANALOGUE(int, prg_graph_num_vertex_get, (const PrgT_Graph*))
NETLAB_NO_ANALOGUE(PrgT_Graph_Edge*, prg_graph_edge_insert,
                   (PrgT_Graph*, PrgT_Graph_Vertex*, PrgT_Graph_Vertex*, int))
NETLAB_NO_ANALOGUE(PrgT_Graph_Edge*, prg_graph_edge_exists,
                   (PrgT_Graph*, PrgT_Graph_Vertex*, PrgT_Graph_Vertex*, int))
NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_graph_edge_remove,
                   (PrgT_Graph*, PrgT_Graph_Edge*, ::PrgT_Boolean))
NETLAB_NO_ANALOGUE(PrgT_Vector*, prg_graph_edge_all_get, (const PrgT_Graph*))
NETLAB_NO_ANALOGUE(int, prg_graph_num_edge_get, (const PrgT_Graph*))
NETLAB_NO_ANALOGUE(void*, prg_vertex_client_state_get, (const PrgT_Graph_Vertex*, PrgT_Graph_State_ID))
NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_vertex_client_state_set,
                   (PrgT_Graph_Vertex*, PrgT_Graph_State_ID, void*))
NETLAB_NO_ANALOGUE(PrgT_Vector*, prg_vertex_edges_get,
                   (const PrgT_Graph_Vertex*, PrgT_Graph_Element_Type))
NETLAB_NO_ANALOGUE(PrgT_Graph*, prg_vertex_graph_get, (const PrgT_Graph_Vertex*))
NETLAB_NO_ANALOGUE(const char*, prg_vertex_debug_name_get, (const PrgT_Graph_Vertex*))
NETLAB_NO_ANALOGUE(void*, prg_edge_client_state_get, (const PrgT_Graph_Edge*, PrgT_Graph_State_ID))
NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_edge_client_state_set,
                   (PrgT_Graph_Edge*, PrgT_Graph_State_ID, void*))
NETLAB_NO_ANALOGUE(PrgT_Graph_Vertex*, prg_edge_vertex_a_get, (const PrgT_Graph_Edge*))
NETLAB_NO_ANALOGUE(PrgT_Graph_Vertex*, prg_edge_vertex_b_get, (const PrgT_Graph_Edge*))
NETLAB_NO_ANALOGUE(PrgT_Graph*, prg_edge_graph_get, (const PrgT_Graph_Edge*))
NETLAB_NO_ANALOGUE(const char*, prg_edge_debug_name_get, (const PrgT_Graph_Edge*))
NETLAB_NO_ANALOGUE(PrgT_Vector*, prg_graph_alg_partitions_get, (const PrgT_Graph*))

NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_djk_graph_init, (PrgT_Graph*))
NETLAB_NO_ANALOGUE(void, prg_djk_graph_cache_enable, (PrgT_Graph*))
NETLAB_NO_ANALOGUE(void, prg_djk_graph_cache_disable, (PrgT_Graph*))
NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_djk_consider_proc_register,
                   (PrgT_Graph*, PrgT_Djk_Consider_Proc, void*))
NETLAB_NO_ANALOGUE(void, prg_djk_edge_weight_set, (PrgT_Graph_Edge*, double))
NETLAB_NO_ANALOGUE(double, prg_djk_edge_weight_get, (const PrgT_Graph_Edge*))
NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_djk_single_source_compute, (PrgT_Graph_Vertex*))
NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_djk_all_sources_compute, (PrgT_Graph*))
NETLAB_NO_ANALOGUE(PrgT_Vector*, prg_djk_path_get, (PrgT_Graph_Vertex*, PrgT_Graph_Vertex*))
NETLAB_NO_ANALOGUE(PrgT_Vector*, prg_djk_path_get_options,
                   (PrgT_Graph_Vertex*, PrgT_Graph_Vertex*, int))
NETLAB_NO_ANALOGUE(double, prg_djk_path_cost_get, (PrgT_Graph_Vertex*, PrgT_Graph_Vertex*))
NETLAB_NO_ANALOGUE(PrgT_Vector*, prg_djk_next_hops_get, (PrgT_Graph_Vertex*, PrgT_Graph_Vertex*))

NETLAB_NO_ANALOGUE(PrgT_Log_Store_Handle, prg_log_open,
                   (const char*, const char*, int, PrgT_Log_Store_Status*))
NETLAB_NO_ANALOGUE(PrgT_Log_Store_Handle, prg_log_store_tfile_open,
                   (const char*, const char*, int, int, PrgT_Log_Store_Status*))
NETLAB_NO_ANALOGUE(void, prg_log_store_close, (PrgT_Log_Store_Handle))
NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_log_column_add,
                   (PrgT_Log_Store_Handle, const char*, PrgT_Log_Value_Type, int))
NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_log_column_child_dependency_add,
                   (PrgT_Log_Store_Handle, const char*, const char*))
NETLAB_NO_ANALOGUE(void, prg_log_max_log_rows_set, (PrgT_Log_Store_Handle, int))
NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_log_tfile_assoc,
                   (PrgT_Log_Store_Handle, int, const char*))
NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_log_write, (PrgT_Log_Store_Handle, int, ...))

NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_date_current_get, (PrgT_Date*))
NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_date_offset_get, (PrgT_Date, PrgT_Date, double*))
NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_date_offset_add, (PrgT_Date, double, PrgT_Date*))
NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_date_to_string_convert, (PrgT_Date, int, int, char*, int))
NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_date_from_string_convert, (const char*, int, int, PrgT_Date*))
NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_date_from_standard_convert, (const char*, PrgT_Date*))

NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_env_attr_value_get, (PrgT_Env_Attr_Type, const char*, void*))
// Corrected against the reference's kernel_include/prg_env.h:25-48; see include/prg_env.h.
NETLAB_NO_ANALOGUE(void, prg_env_release_get, (char*))
NETLAB_NO_ANALOGUE(void, prg_env_db_write, (void))
NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_preference_value_get,
                   (PrgT_Env_Attr_Type, const char*, const char*, const char*, int, void*))
NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_preference_value_set,
                   (PrgT_Env_Attr_Type, const char*, const char*, const char*, int, void*))

NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_dl_shobj_load, (const char*, PrgT_Dl_Shobj*))
NETLAB_NO_ANALOGUE(void*, prg_dl_sym_get, (PrgT_Dl_Shobj*, const char*))

NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_file_path_create, (const char*, int))
NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_file_delete, (const char*, int))
NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_file_temp_pathname_get, (const char*, char**))
NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_file_typed_file_prepare_write,
                   (const char*, PrgT_Tfile_Type, char**))
NETLAB_NO_ANALOGUE(::PrgT_Boolean, prg_path_name_is_dir, (const char*))
// prg_tfile_path_get: the path of a typed file of the installation's model directories. A run of
// this product has no model directories, so a GDF named by a model is never found, and that is
// answered: PrgC_Compcode_Failure, the buffer untouched. Its first caller is
// ams_atm_call_control.pr.c:2279, which clears the scenario's "atm_vc_routes_dump" at INIT through
// Oms_Ext_File_Clear (oms_ext_file_support.ex.c:390-399): not found, it clears nothing, which is the
// reference's own path for a scenario that has never dumped. Oms_Ext_File_Handle_Get, not found
// (:131), goes on to look up the network model (:140), a kind still refused below. Every kind but
// GDF is refused by name, and so is one GDF: oms_sv.ex.c:1002-1005 ignores the answer and stats
// the path it expected written, so "not found" would read an unset stat buffer there.
::PrgT_Compcode prg_tfile_path_get(const char* name, PrgT_Tfile_Type type, char*, int) {
    if (type != PrgC_Tfile_Type_Gdf) unimplemented("prg_tfile_path_get (a kind other than PrgC_Tfile_Type_Gdf)");
    if (name != nullptr && std::strcmp(name, "oms_sv_app_port_to_symbol_mappings") == 0)
        unimplemented("prg_tfile_path_get (\"oms_sv_app_port_to_symbol_mappings\", whose caller ignores the answer)");
    return PrgC_Compcode_Failure;
}
// prg_tfile_name_list_get answers the names of the typed files of one type in the model
// directories (finding K85, settled by the measurement below). ONE type is answered: PrgC_Tfile_Type_Pdf_Sim, the `.pd.s` files, which is what
// oms_dist_load asks for on its first call (ref/src/oms_dist_support.ex.c:525) to decide whether a
// distribution name is one the kernel can load (op_dist_load, :572-586) or one of its own custom
// ones (`oms_pareto`, `smoothed pareto`) or neither (constant, with a message, :604-615).
//
// What the reference's installation holds, MEASURED 2026-12-23 from the VM's backup image
// (sim/tools/opnet/vm_image_find.py, read-only, regex `\.pd\.[a-z]+$`, 104704 MFT records, 0
// failed fixups): 44 files, the same 22 names twice, under `14.5.A\sys\utilities` and
// `14.5.A\models\std\base`; every one 0 bytes but erlang.pd.s (3); no `.pd.m` and no `.pd.s`
// anywhere else, op_models included. And what the reference's kernel ANSWERS, measured the same
// day by calling it in the VM (sim/tools/opnet/probes/geo-pdf/, run.txt lines `NLGQ P`): a list of
// 22, these 22 names, in this order, each once although each file is there twice.
// A custom PDF made with the PDF editor would add its `.pd.s` here; this product has no model
// directory, so there is none to add. Any other type still aborts, naming itself.
PrgT_List* prg_tfile_name_list_get(PrgT_Tfile_Type type) {
    if (type != PrgC_Tfile_Type_Pdf_Sim) unimplemented("prg_tfile_name_list_get (a type other than PrgC_Tfile_Type_Pdf_Sim)");
    // Built once and kept for the process: the caller keeps the list in a static and never frees
    // it (oms_dist_support.ex.c:496, :525), and it only reads it.
    static PrgT_List* const names = [] {
        static const char* const kPdfSim[] = {
            "bernoulli", "binomial",  "chi_square", "constant",      "erlang",  "exponential",
            "extreme",   "fast_normal", "gamma",    "geometric",     "laplace", "logistic",
            "lognormal", "normal",    "pareto",     "poisson",       "powerfunction", "rayleigh",
            "triangular", "uniform",  "uniform_int", "weibull",
        };
        PrgT_List* l = prg_list_create();
        for (const char* n : kPdfSim) (void) prg_list_insert(l, const_cast<char*>(n), PRGC_LISTPOS_TAIL);
        return l;
    }();
    return names;
}
NETLAB_NO_ANALOGUE(PrgT_List*, prg_dir_contents, (const char*))
NETLAB_NO_ANALOGUE(PrgT_List*, prg_gdf_read, (const char*))
NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_fl_permit_status_get, (const char*, int*))

NETLAB_NO_ANALOGUE(double, prg_geo_lat_long_distance_get,
                   (double, double, double, double, double, double))
NETLAB_NO_ANALOGUE(double, prg_geo_bearing_compute, (double, double, double, double))
NETLAB_NO_ANALOGUE(int, prg_geo_geocentric_reference_get, (void))
NETLAB_NO_ANALOGUE(double, Prg_Geo_Great_Circle_Distance_Get, (double, double, double, double))
NETLAB_NO_ANALOGUE(void, Prg_Geo_Degrees_To_Distances_Convert,
                   (double, double, double, double, PrgT_Distance_Units_Type, double*, double*))
NETLAB_NO_ANALOGUE(void, prg_geo_distances_to_degrees_convert,
                   (double, double, double, double, PrgT_Distance_Units_Type, double*, double*))

NETLAB_NO_ANALOGUE(PrgT_Profile_Handle, prg_profile_load, (const PrgT_Profile_Spec))
NETLAB_NO_ANALOGUE(void, prg_profile_unload, (PrgT_Profile_Handle))
NETLAB_NO_ANALOGUE(PrgT_Date, prg_profile_start_time_get, (PrgT_Profile_Handle))
NETLAB_NO_ANALOGUE(double, prg_profile_volume_get, (PrgT_Profile_Handle, PrgT_Date, PrgT_Date, int))
NETLAB_NO_ANALOGUE(PrgT_Profile_Data_Entry*, prg_profile_all_data_entries_get_bt,
                   (PrgT_Profile_Handle, PrgT_Date, int, unsigned int*))
NETLAB_NO_ANALOGUE(::PrgT_Compcode, prg_profile_avg_and_max_get,
                   (PrgT_Profile_Handle, double*, double*))
NETLAB_NO_ANALOGUE(PrgT_Profile_Handle, prg_profiles_merge_bt,
                   (PrgT_Profile_Merge_Op, PrgT_Profile_Handle, PrgT_Profile_Handle, int))
#undef NETLAB_NO_ANALOGUE

}  // extern "C"
