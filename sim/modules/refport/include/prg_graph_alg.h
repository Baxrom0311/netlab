/* prg_graph_alg.h -- the reference's prg graph algorithms, RECONSTRUCTED from reference usage.
 * One reference call site (fc/fc_switch_supp.ex.c). See prg_types.h for provenance; see
 * prg_graph.h for why nothing is implemented behind it. Ours, not copied. */

#ifndef NETLAB_PRG_GRAPH_ALG_H_INCL_
#define NETLAB_PRG_GRAPH_ALG_H_INCL_

#include <prg_types.h>
#include <prg_graph.h>
#include <prg_vector.h>

#if defined(__cplusplus)
extern "C" {
#endif

extern PrgT_Vector* prg_graph_alg_partitions_get (const PrgT_Graph* graph_ptr);

#if defined(__cplusplus)
}
#endif

#endif /* NETLAB_PRG_GRAPH_ALG_H_INCL_ */
