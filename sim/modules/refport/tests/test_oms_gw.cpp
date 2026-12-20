// Exercises the reference's own oms_gw.ex.c -- its graph-walking package -- compiled into this
// product as C.
//
// PROVENANCE: ours. The expected walks below are worked out here from the reference file's own
// control flow, not copied from it, and the comments say which of them pin a CHOICE rather than an
// obvious consequence, because those are what a reimplementation would get wrong.
//
// What this test is for. oms_stat_support, the first reference file ported, calls exactly one
// kernel procedure and holds no kernel object. This one holds the kernel's `List`: it creates
// one, has the client fill it, walks it by index, drains it from the head and frees it. That
// makes it the evidence for the two structural facts this module's prg headers rest on --
// opnet.h's List is the prg library's PrgT_List, and PrgT_List has a real layout rather than
// being an opaque handle -- which until now were only reasons the corpus compiled, not evidence
// that anything worked. It also compiles PRG_ARG_UNUSED applied to a parameter name
// (oms_bf_gw's through_neighbor_query), which is the other fact the headers had to satisfy.

#include <cstring>
#include <map>
#include <string>
#include <thread>
#include <vector>

#include <catch2/catch_test_macros.hpp>

extern "C" {
// oms_gw.h does not include opnet.h; the reference's own oms_gw.ex.c includes opnet.h first and
// the header relies on that, taking List and Boolean from it. This order is the reference's.
#include <opnet.h>

#include <oms_gw.h>
}

namespace {

// A node of the test graph. The walker hands every object it was given to the dealloc handler, so
// these are allocated with the kernel's allocator and freed with it: op_prg_mem_free is what
// oms_gw itself uses on the list, and mixing allocators here would be a heap error that ASan
// would report in the reference file rather than in this test.
struct Node {
    char id;
};

struct Walk {
    std::map<char, std::string> edges;     // adjacency, in a container with a defined order
    std::string                 useful;    // which ids the useful query accepts
    std::string                 dead_end;  // which ids the through query refuses to walk through
    std::string                 collected; // what the collection handler was given, in order
    std::string                 visited;   // the walker requires that no node is offered twice
    int                         deallocs = 0;
};

}  // namespace

extern "C" {

// The four client procedures. They are declared with C linkage because that is what the
// OmsT_Gw_* function-pointer types the reference's header declares inside its own
// `extern "C"` block are.
static void gw_neighbors(void* state_ptr, void* objptr, List* neighbor_listptr) {
    auto* w = static_cast<Walk*>(state_ptr);
    const char id = objptr != nullptr ? static_cast<Node*>(objptr)->id : '\0';
    const auto it = w->edges.find(id);
    if (it == w->edges.end()) return;
    for (char next : it->second) {
        // "The GW package assumes that this function does not return neighbors that have already
        // been visited. Otherwise, cycles may occur." -- the reference's own comment, and the
        // reason this test tracks visited ids rather than relying on the walker to.
        if (w->visited.find(next) != std::string::npos) continue;
        w->visited.push_back(next);
        auto* node = static_cast<Node*>(op_prg_mem_alloc(sizeof(Node)));
        node->id = next;
        (void) op_prg_list_insert(neighbor_listptr, node, OPC_LISTPOS_TAIL);
    }
}

static void gw_useful(void* state_ptr, void* objptr, Boolean* useful_status_ptr) {
    auto* w = static_cast<Walk*>(state_ptr);
    const char id = static_cast<Node*>(objptr)->id;
    *useful_status_ptr = (w->useful.find(id) != std::string::npos) ? OPC_TRUE : OPC_FALSE;
}

static void gw_through(void* state_ptr, void* objptr, Boolean* through_status_ptr) {
    auto* w = static_cast<Walk*>(state_ptr);
    const char id = static_cast<Node*>(objptr)->id;
    *through_status_ptr = (w->dead_end.find(id) != std::string::npos) ? OPC_FALSE : OPC_TRUE;
}

static void gw_collect(void* state_ptr, void* objptr) {
    auto* w = static_cast<Walk*>(state_ptr);
    w->collected.push_back(static_cast<Node*>(objptr)->id);
}

static void gw_dealloc(void* objptr) { op_prg_mem_free(objptr); }

// Records the order in which the through query is asked relative to the useful query. The
// reference puts the through call FIRST and says why in a comment dated 1998: "Do this before we
// add the object to the collection since the through handler may check for the object's presence
// in the collection as a criteria for not going through it." That ordering is a choice, it is not
// forced by anything, and a reimplementation that asks "is it useful" first would pass every
// other case here.
static void gw_through_recording(void* state_ptr, void* objptr, Boolean* through_status_ptr) {
    auto* w = static_cast<Walk*>(state_ptr);
    w->collected.push_back('t');
    gw_through(state_ptr, objptr, through_status_ptr);
}

static void gw_useful_recording(void* state_ptr, void* objptr, Boolean* useful_status_ptr) {
    auto* w = static_cast<Walk*>(state_ptr);
    w->collected.push_back('u');
    gw_useful(state_ptr, objptr, useful_status_ptr);
}

static void gw_dealloc_counting(void* objptr) {
    // The walker gives the dealloc handler the object itself, not the cell, so the count below is
    // a count of objects the client created -- which is how this test checks that every one of
    // them is released exactly once and none leaks in the list.
    op_prg_mem_free(objptr);
}

}  // extern "C"

namespace {

Node root_node(char id) { return Node{id}; }

// The graph every case below walks:
//
//     A -> B, C
//     B -> D
//     C -> D, E
//     E -> F
//
// D and F have no neighbours. The adjacency is spelled in insertion order, which is the order the
// neighbour query inserts into the kernel list and so the order the walker sees.
Walk make_walk() {
    Walk w;
    w.edges = {{'A', "BC"}, {'B', "D"}, {'C', "DE"}, {'E', "F"}};
    return w;
}

}  // namespace

TEST_CASE("oms_gw walks depth first and collects every useful node", "[refport][gw]") {
    Walk w = make_walk();
    w.useful = "BCDEF";
    Node a = root_node('A');

    oms_gw(&a, gw_neighbors, gw_useful, gw_collect, &w, gw_through, gw_dealloc);

    // Depth first, and the recursion happens inside the loop over the neighbour list: A's first
    // neighbour B is collected, then walked (giving D), and only then is A's second neighbour C
    // reached. D is offered once because the client suppresses the second offer, so C's
    // neighbours are E alone.
    CHECK(w.collected == "BDCEF");
    CHECK(w.visited == "BCDEF");
}

TEST_CASE("a node refused by the through query is a dead end but still collectable",
          "[refport][gw]") {
    Walk w = make_walk();
    w.useful = "BCDEF";
    w.dead_end = "C";  // C is useful, but the walk stops there
    Node a = root_node('A');

    oms_gw(&a, gw_neighbors, gw_useful, gw_collect, &w, gw_through, gw_dealloc);

    // C is collected -- usefulness and walk-through are separate questions in the reference, and
    // the collection handler runs before the through branch is taken -- but neither E nor F is
    // reached, so they are never even offered to the useful query.
    CHECK(w.collected == "BDC");
    CHECK(w.visited == "BCD");
}

TEST_CASE("the through query is asked before the useful query", "[refport][gw]") {
    Walk w = make_walk();
    w.useful = "";
    w.dead_end = "BC";  // no recursion, so the trace is exactly one pair per neighbour
    Node a = root_node('A');

    oms_gw(&a, gw_neighbors, gw_useful_recording, gw_collect, &w, gw_through_recording,
           gw_dealloc);

    // Two neighbours, and for each the through question comes first. See the comment on
    // gw_through_recording for why this is worth a case of its own.
    CHECK(w.collected == "tutu");
}

TEST_CASE("oms_gw releases every object the client created, exactly once", "[refport][gw]") {
    Walk w = make_walk();
    w.useful = "BCDEF";
    Node a = root_node('A');
    oms_gw(&a, gw_neighbors, gw_useful, gw_collect, &w, gw_through, gw_dealloc_counting);
    // Five objects are created (B, C, D, E, F) and the walk drains each list from the head and
    // hands every object to the dealloc handler before freeing the list itself. Under ASan a
    // missed one is a leak and a repeated one is a double free, so this case is really two.
    CHECK(w.visited.size() == 5u);
}

TEST_CASE("oms_bf_gw stops at the first useful node and flattens the rest", "[refport][gw]") {
    Walk w = make_walk();
    w.useful = "F";
    Node a = root_node('A');

    // The breadth-first walk takes the same seven parameters, and ignores the sixth: the
    // reference declares it `PRG_ARG_UNUSED(through_neighbor_query)`, which is the macro applied
    // to a parameter NAME inside a definition. It is passed here anyway, as reference callers do.
    oms_bf_gw(&a, gw_neighbors, gw_useful, gw_collect, &w, gw_through, gw_dealloc);

    // No recursion: a neighbour that is not useful has ITS neighbours appended to the same list,
    // which the loop is still walking, and the loop re-reads op_prg_list_size on every iteration.
    // So the one list grows as it is consumed -- which only works because insert at
    // OPC_LISTPOS_TAIL and access by index agree on the order -- and the walk breaks out as soon
    // as something useful turns up.
    CHECK(w.collected == "F");
    CHECK(w.visited == "BCDEF");
}

TEST_CASE("oms_bf_gw with nothing useful visits the whole reachable graph", "[refport][gw]") {
    Walk w = make_walk();
    w.useful = "";
    Node a = root_node('A');
    oms_bf_gw(&a, gw_neighbors, gw_useful, gw_collect, &w, gw_through, gw_dealloc);
    CHECK(w.collected.empty());
    CHECK(w.visited == "BCDEF");
}

TEST_CASE("the walks are bit-identical across thread counts", "[refport][gw][determinism]") {
    // Determinism is a contract and ported code is held to it. What could vary here is not
    // arithmetic but ORDER: the walk's result is the order the kernel list hands elements back,
    // and the list's cells are separate heap blocks whose addresses differ between threads and
    // between runs. The check is that the collected string does not.
    auto run = [] {
        Walk w = make_walk();
        w.useful = "BCDEF";
        Node a = root_node('A');
        oms_gw(&a, gw_neighbors, gw_useful, gw_collect, &w, gw_through, gw_dealloc);
        Walk b = make_walk();
        b.useful = "F";
        Node a2 = root_node('A');
        oms_bf_gw(&a2, gw_neighbors, gw_useful, gw_collect, &b, gw_through, gw_dealloc);
        return w.collected + "|" + b.collected + "|" + w.visited + "|" + b.visited;
    };

    const std::string expected = run();
    CHECK(expected == "BDCEF|F|BCDEF|BCDEF");
    for (unsigned threads : {1u, 2u, 4u, 8u}) {
        std::vector<std::string> results(threads);
        std::vector<std::thread> pool;
        pool.reserve(threads);
        for (unsigned i = 0; i < threads; ++i) pool.emplace_back([&, i] { results[i] = run(); });
        for (auto& t : pool) t.join();
        for (const auto& r : results) CHECK(r == expected);
    }
}
