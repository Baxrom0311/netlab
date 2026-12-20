// unimplemented.hpp -- the abort that names itself.
//
// PROVENANCE: ours. The rule it serves is stated at the top of src/opnet_c_shim.cpp: a reference
// procedure this product has no analogue for is DEFINED, as an abort carrying its own name, never
// left as a silent no-op and never omitted. A reference file that calls one therefore compiles,
// links, and then stops loudly, so "it builds" can never be read as "it works" -- which is the
// only reason the compiled-file counts in sim/docs/refport.md mean anything.
//
// It lives in a header because two translation units now need it: the kernel shim and the prg
// shim.

#ifndef NETLAB_REFPORT_UNIMPLEMENTED_HPP_
#define NETLAB_REFPORT_UNIMPLEMENTED_HPP_

#include <cstdio>
#include <cstdlib>

namespace netlab::refport {

[[noreturn]] inline void unimplemented(const char* name) {
    std::fprintf(stderr,
                 "netlab: reference code called %s, which this product has no analogue for.\n"
                 "        The declaration exists so that reference sources compile; there is no\n"
                 "        implementation behind it. Aborting rather than pretending.\n",
                 name);
    std::abort();
}

}  // namespace netlab::refport

#endif  // NETLAB_REFPORT_UNIMPLEMENTED_HPP_
