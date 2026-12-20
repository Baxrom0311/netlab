/* prg_djk.h -- the reference's prg Dijkstra layer over prg_graph, RECONSTRUCTED from reference
 * usage. See prg_types.h for the provenance of this whole family. Ours, not copied.
 *
 * NO IMPLEMENTATION STANDS BEHIND THIS HEADER; see the note in prg_graph.h. */

#ifndef NETLAB_PRG_DJK_H_INCL_
#define NETLAB_PRG_DJK_H_INCL_

#include <prg_types.h>
#include <prg_graph.h>
#include <prg_vector.h>

#if defined(__cplusplus)
extern "C" {
#endif

typedef enum PrgT_Djk_Consider_Result {
    PrgC_Djk_Consider_Ignore = 0,
    PrgC_Djk_Consider_Accept = 1
} PrgT_Djk_Consider_Result;

#define PRGC_DJK_PATH_GET_OPT_FIRST_FOUND   0x1

typedef PrgT_Djk_Consider_Result (*PrgT_Djk_Consider_Proc) (PrgT_Graph_Vertex* vertex_from_ptr,
                                                            PrgT_Graph_Vertex* vertex_to_ptr,
                                                            PrgT_Graph_Edge* edge_ptr,
                                                            double old_val, double new_val,
                                                            void* client_state_ptr);

extern PrgT_Compcode    prg_djk_graph_init (PrgT_Graph* graph_ptr);
extern void             prg_djk_graph_cache_enable (PrgT_Graph* graph_ptr);
extern void             prg_djk_graph_cache_disable (PrgT_Graph* graph_ptr);
extern PrgT_Compcode    prg_djk_consider_proc_register (PrgT_Graph* graph_ptr,
                                                        PrgT_Djk_Consider_Proc consider_proc, void* state_ptr);
extern void             prg_djk_edge_weight_set (PrgT_Graph_Edge* edge_ptr, double weight);
extern double           prg_djk_edge_weight_get (const PrgT_Graph_Edge* edge_ptr);
extern PrgT_Compcode    prg_djk_single_source_compute (PrgT_Graph_Vertex* root_ptr);
extern PrgT_Compcode    prg_djk_all_sources_compute (PrgT_Graph* graph_ptr);
extern PrgT_Vector*     prg_djk_path_get (PrgT_Graph_Vertex* root_ptr, PrgT_Graph_Vertex* dest_ptr);
extern PrgT_Vector*     prg_djk_path_get_options (PrgT_Graph_Vertex* root_ptr, PrgT_Graph_Vertex* dest_ptr,
                                                  int options);
extern double           prg_djk_path_cost_get (PrgT_Graph_Vertex* root_ptr, PrgT_Graph_Vertex* dest_ptr);
extern PrgT_Vector*     prg_djk_next_hops_get (PrgT_Graph_Vertex* root_ptr, PrgT_Graph_Vertex* dest_ptr);

#if defined(__cplusplus)
}
#endif

#endif /* NETLAB_PRG_DJK_H_INCL_ */
