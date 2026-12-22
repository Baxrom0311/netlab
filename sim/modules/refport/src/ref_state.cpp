// The reference library's static state belongs to ONE Network at a time, and every Network that
// begins while no other is alive starts from the image the program was loaded with (finding K50).
// PROVENANCE: ours.
//
// The ported files keep state in C statics: 137 objects in 26 files, of which 29 hold something
// about the simulated network and 26 a value cached from the scenario
// (sim/tools/opnet/ref_state_audit.tsv). The reference runs one simulation per process, so none of
// them is ever reset by the reference. Forty-odd are function statics, which no code outside
// their function can name, so a reset procedure per file cannot be written without editing the
// files. What can be done without naming anything: cmake/cc_ref_state_sections.sh puts every such
// object of every C source of this library into two sections, and this file copies those two
// ranges aside before main and copies them back.
//
// What it costs. The two ranges, once, in heap; a copy of that size when a Network begins; and
// MEMORY THAT IS NEVER GIVEN BACK: for every network that ran reference code, a copy of the
// ranges as it left them (State::left_behind) and every block its reference code allocated and
// did not free. The reference frees none of that either -- its process ends -- so one run costs
// what it always did, but a sweep of N runs in one process holds N runs' worth. Reclaiming it
// would mean the kernel shim tracking every block and handle it gives reference code, which it
// does not do. The sizes are printed by the hidden case [.][measure][k50].
//
// What it does not do. It cannot give two networks that are alive AT THE SAME TIME a copy each:
// there is one set of statics in the address space. The first network to begin while none is
// alive owns them; a reference process in any other network refuses in its model's name
// (RefProcess::run_invocation).
#include "netlab/refport/ref_state.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <vector>

#include "netlab/process/module.hpp"

extern "C" {
// Defined by the linker when a section of that name is in the link, absent otherwise: weak, so a
// program that pulls in no reference object still links.
extern unsigned char __start_netlab_ref_data[] __attribute__((weak));
extern unsigned char __stop_netlab_ref_data[] __attribute__((weak));
extern unsigned char __start_netlab_ref_bss[] __attribute__((weak));
extern unsigned char __stop_netlab_ref_bss[] __attribute__((weak));
}

namespace netlab::refport {
namespace {

struct Range {
    unsigned char* begin = nullptr;
    unsigned char* end = nullptr;
    std::vector<unsigned char> image;
};

// Byte loops, uninstrumented: under ASan the ranges contain the redzones between the reference's
// globals, and memcpy's interceptor would report the copy for crossing them. The redzone BYTES
// are application memory nobody reads; only the shadow says they are poisoned, and the shadow is
// not touched.
__attribute__((no_sanitize("address"), noinline)) void save(Range& r) {
    const std::size_t n = static_cast<std::size_t>(r.end - r.begin);
    r.image.resize(n);
    unsigned char* out = r.image.data();
    for (std::size_t i = 0; i < n; ++i) out[i] = r.begin[i];
}
__attribute__((no_sanitize("address"), noinline)) void restore(const Range& r) {
    const std::size_t n = r.image.size();
    const unsigned char* in = r.image.data();
    for (std::size_t i = 0; i < n; ++i) r.begin[i] = in[i];
}

// Whether the range still is its load-time image, and a copy of it as it stands.
__attribute__((no_sanitize("address"), noinline)) bool pristine(const Range& r) {
    for (std::size_t i = 0; i < r.image.size(); ++i)
        if (r.begin[i] != r.image[i]) return false;
    return true;
}
__attribute__((no_sanitize("address"), noinline)) std::vector<unsigned char> copy_of(const Range& r) {
    std::vector<unsigned char> out(r.image.size());
    for (std::size_t i = 0; i < out.size(); ++i) out[i] = r.begin[i];
    return out;
}

struct State {
    std::mutex mu;
    Range data, bss;
    // The statics as each finished network left them, kept so that what they point at stays
    // reachable. Nothing reads them. Without this the blocks the last network's reference code
    // allocated and never freed -- which the reference never frees either -- lose their only
    // pointer when the image is put back, and are leaks in the strict sense; with it they are what
    // they were when there was one network per process, memory held to the end. One entry per
    // network that actually ran reference code: a range still equal to its image is not kept.
    std::vector<std::vector<unsigned char>> left_behind;
    std::size_t live = 0;          // Networks alive in the process
    const void* owner = nullptr;   // the one the statics belong to
    std::uint64_t resets = 0;
};
// Never destroyed, on purpose: `left_behind` has to outlive every static destructor, because the
// leak check that it exists to satisfy runs after them.
State& state() {
    static State* const s = new State;
    return *s;
}

void created(const void* id) {
    State& s = state();
    std::lock_guard lk(s.mu);
    if (s.live++ == 0) {
        if (!pristine(s.data)) s.left_behind.push_back(copy_of(s.data));
        if (!pristine(s.bss)) s.left_behind.push_back(copy_of(s.bss));
        restore(s.data);
        restore(s.bss);
        s.owner = id;
        ++s.resets;
    }
}
void destroyed(const void* id) {
    State& s = state();
    std::lock_guard lk(s.mu);
    --s.live;
    if (s.owner == id) s.owner = nullptr;
}

// Before main, and before any reference code can have run: nothing calls into a reference file
// from a static initialiser.
struct AtLoad {
    AtLoad() {
        State& s = state();
        if (__start_netlab_ref_data != nullptr) s.data = {__start_netlab_ref_data, __stop_netlab_ref_data, {}};
        if (__start_netlab_ref_bss != nullptr) s.bss = {__start_netlab_ref_bss, __stop_netlab_ref_bss, {}};
        save(s.data);
        save(s.bss);
        process::Network::observe_lifetimes(&created, &destroyed);
    }
};
const AtLoad g_at_load;

}  // namespace

bool owns_reference_state(const process::Network& net) {
    State& s = state();
    std::lock_guard lk(s.mu);
    return s.owner == &net;
}

std::uint64_t reference_state_epoch() {
    State& s = state();
    std::lock_guard lk(s.mu);
    return s.resets + 1;
}

RefStateInfo reference_state_info() {
    State& s = state();
    std::lock_guard lk(s.mu);
    std::size_t kept = 0;
    for (const auto& v : s.left_behind) kept += v.size();
    return {s.data.image.size(), s.bss.image.size(), s.resets, s.live, kept};
}

}  // namespace netlab::refport
