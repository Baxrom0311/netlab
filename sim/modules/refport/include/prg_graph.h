/* prg_graph.h -- the reference's prg graph, RECONSTRUCTED from reference usage.
 * See prg_types.h for the provenance of this whole family. Ours, not copied.
 *
 * NO IMPLEMENTATION STANDS BEHIND THIS HEADER. Every procedure declared here is defined in
 * src/prg_c_shim.cpp as an abort that names itself, the same discipline the kernel shim keeps, so
 * a reference file that merely mentions the graph compiles and one that calls it stops loudly.
 * The reference's graph is the substrate of its SPF implementations and this product computes
 * shortest paths in its own ospf/isis modules instead; porting the two together is a separate
 * job. */

#ifndef NETLAB_PRG_GRAPH_H_INCL_
#define NETLAB_PRG_GRAPH_H_INCL_

#include <prg_types.h>
#include <prg_vector.h>

#if defined(__cplusplus)
extern "C" {
#endif

typedef struct PrgT_Graph           PrgT_Graph;
typedef struct PrgT_Graph_Vertex    PrgT_Graph_Vertex;
typedef struct PrgT_Graph_Edge      PrgT_Graph_Edge;

/* prg_graph_state_handler_register returns this and it is then used as a subscript into per-
 * element client state (frelay/frms_topo_support.ex.c:54 assigns it to a `PrgT_Graph_State_ID`),
 * so it is an integral id rather than a pointer. */
typedef int                         PrgT_Graph_State_ID;

typedef enum PrgT_Graph_Element_Type {
    PrgC_Graph_Element_Graph = 2,
    PrgC_Graph_Element_Vertex = 0,
    PrgC_Graph_Element_Edge = 1,
    PrgC_Graph_Element_Set_All = 0,
    PrgC_Graph_Element_Set_Outgoing = 1
} PrgT_Graph_Element_Type;

/* Simplex is the only edge kind any reference call site asks for. */
#define PrgC_Graph_Edge_Simplex     0
#define PrgC_Graph_Edge_Duplex      1

typedef void*          (*PrgT_Graph_Copy_Proc)    (void* elem_ptr, PrgT_Graph_Element_Type elem_type);
typedef PrgT_Compcode  (*PrgT_Graph_Destroy_Proc) (void* elem_ptr, PrgT_Graph_Element_Type elem_type);

extern PrgT_Graph*          prg_graph_create (const char* name_space);
extern PrgT_Graph*          prg_graph_copy (const PrgT_Graph* graph_ptr);
extern void                 prg_graph_destroy (PrgT_Graph* graph_ptr, PrgT_Boolean destroy_state);
extern PrgT_Graph_State_ID  prg_graph_state_handler_register (const char* name_space, const char* state_name,
                                                              PrgT_Graph_Destroy_Proc destroy_proc,
                                                              PrgT_Graph_Copy_Proc copy_proc);
extern void*                prg_graph_client_state_get (const PrgT_Graph* graph_ptr, PrgT_Graph_State_ID id);
extern PrgT_Compcode        prg_graph_client_state_set (PrgT_Graph* graph_ptr, PrgT_Graph_State_ID id,
                                                        void* state_ptr);
extern PrgT_Graph_Vertex*   prg_graph_vertex_insert (PrgT_Graph* graph_ptr);
extern PrgT_Compcode        prg_graph_vertex_remove (PrgT_Graph* graph_ptr, PrgT_Graph_Vertex* vertex_ptr,
                                                     PrgT_Boolean destroy_state);
extern PrgT_Vector*         prg_graph_vertex_all_get (const PrgT_Graph* graph_ptr);
extern int                  prg_graph_num_vertex_get (const PrgT_Graph* graph_ptr);
extern PrgT_Graph_Edge*     prg_graph_edge_insert (PrgT_Graph* graph_ptr, PrgT_Graph_Vertex* a_ptr,
                                                   PrgT_Graph_Vertex* b_ptr, int edge_kind);
extern PrgT_Graph_Edge*     prg_graph_edge_exists (PrgT_Graph* graph_ptr, PrgT_Graph_Vertex* vertex_a_ptr,
                                                   PrgT_Graph_Vertex* vertex_b_ptr, int edge_type);
extern PrgT_Compcode        prg_graph_edge_remove (PrgT_Graph* graph_ptr, PrgT_Graph_Edge* edge_ptr,
                                                   PrgT_Boolean destroy_state);
extern PrgT_Vector*         prg_graph_edge_all_get (const PrgT_Graph* graph_ptr);
extern int                  prg_graph_num_edge_get (const PrgT_Graph* graph_ptr);

extern void*                prg_vertex_client_state_get (const PrgT_Graph_Vertex* vertex_ptr,
                                                         PrgT_Graph_State_ID id);
extern PrgT_Compcode        prg_vertex_client_state_set (PrgT_Graph_Vertex* vertex_ptr,
                                                         PrgT_Graph_State_ID id, void* state_ptr);
extern PrgT_Vector*         prg_vertex_edges_get (const PrgT_Graph_Vertex* vertex_ptr,
                                                  PrgT_Graph_Element_Type which);
extern PrgT_Graph*          prg_vertex_graph_get (const PrgT_Graph_Vertex* vertex_ptr);
extern const char*          prg_vertex_debug_name_get (const PrgT_Graph_Vertex* vertex_ptr);

extern void*                prg_edge_client_state_get (const PrgT_Graph_Edge* edge_ptr,
                                                       PrgT_Graph_State_ID id);
extern PrgT_Compcode        prg_edge_client_state_set (PrgT_Graph_Edge* edge_ptr, PrgT_Graph_State_ID id,
                                                       void* state_ptr);
extern PrgT_Graph_Vertex*   prg_edge_vertex_a_get (const PrgT_Graph_Edge* edge_ptr);
extern PrgT_Graph_Vertex*   prg_edge_vertex_b_get (const PrgT_Graph_Edge* edge_ptr);
extern PrgT_Graph*          prg_edge_graph_get (const PrgT_Graph_Edge* edge_ptr);
extern const char*          prg_edge_debug_name_get (const PrgT_Graph_Edge* edge_ptr);

#if defined(__cplusplus)
}
#endif

#endif /* NETLAB_PRG_GRAPH_H_INCL_ */
