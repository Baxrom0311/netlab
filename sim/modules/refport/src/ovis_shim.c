/* ovis_shim.c -- what this product does for the OVIS procedures, the kernel's 3D network
 * visualization (3DNV) client API, and the three prg colour procedures that come with it, that the
 * reference's models reach: ospf/ospf_v2.pr.c, ospf/ospf_interface_v2.pr.c with its
 * 3dnv_examples/ovis_anim_ospfv3_manet_support.ex.c, and the eight 3dnv_examples/ovis_anim_*.pr.c.
 *
 * PROVENANCE: ours. The signatures are the reference's own, from ref/include/ovis_*.h and
 * ref/include/prg_color.h, which are copied verbatim and included here rather than restated, so
 * the compiler checks every definition below against the kernel's declaration. No reference code
 * is in this file.
 *
 * C and not C++ for the reason src/oma_ot_shim.c gives: the ovis headers need vos.h's VosT_Boolean,
 * VosT_Int32 and VosT_uInt32, and vos.h cannot be compiled as C++.
 *
 * WHAT THIS PRODUCT DOES. It has no 3D network visualization: nothing here draws, and no OVIS
 * entity, layer or decoration ever exists. Two procedures say exactly that, and are implemented:
 *
 *   Ovis_Network_Visualization_Is_Enabled answers OvisC_False. That is the state of every run of
 *   this product, as it is of a reference run with no 3DNV attached. Five of the examples ask it
 *   first and do nothing else when it says no (ovis_anim_comm_graph.pr.c:283,
 *   ovis_anim_comm_lines.pr.c:387, ovis_anim_ospfv3_manet.pr.c:849,
 *   ovis_anim_radio_signal.pr.c:359, ovis_anim_rxgroup.pr.c:281).
 *
 *   Ovis_Entity_From_Objid_Get answers OPC_NIL, "no 3D entity stands for this object", for any
 *   object and either option: there are no entities. ospf/ospf_v2.pr.c:2748-2753 reads that answer
 *   as the switch for its own animation and sets module_data.ovis_anim_enabled to OPC_FALSE, which
 *   ospf_interface_v2.pr.c:459 and :1349 then test before drawing anything.
 *
 * Both are READINGS, not measurements: what the reference's kernel answers with the visualization
 * detached has not been run on the reference. The reading rests on the callers: every one of them
 * treats OvisC_False and OPC_NIL as "no visualization, draw nothing", which is the state of a run
 * here.
 *
 * Every other procedure below needs an entity, a layer, a decoration, or a transmitter the kernel
 * is animating, and none exists, so each aborts in its own name rather than return a plausible
 * zero (sim/AGENTS.md section 7). A model reaches one only by drawing without asking first:
 * ovis_anim_dump.pr.c:306, ovis_anim_pkstat.pr.c:511 and ovis_anim_sim_time_display.pr.c:276
 * register their transmission callbacks on every transmitter channel unconditionally. Measured
 * alone by the bulk census (sim/docs/bulk-import.md), pkstat and sim_time_display stop first at
 * op_ima_obj_attr_get_color, refused, and dump passes because a module alone has no transmitter
 * to register; in a network with one it stops here.
 *
 * Bodies exist for exactly the procedures those models name, and the bodies of the refusals follow
 * one pattern. Any other OVIS procedure a later model names is undefined, so that model stops at
 * link, by name, until it is decided here.
 */

#include <opnet.h>
#include <ovis.h>
#include <ovis_transmission_anim.h>
#include <prg_color.h>

/* Defined once, in src/opnet_c_shim.cpp, over netlab::refport::unimplemented. */
extern void netlab_refport_unimplemented (const char* name);

#define NETLAB_OVIS_NO_VISUALIZATION \
	"this product has no 3D network visualization: no OVIS entity, layer or decoration exists " \
	"(Ovis_Network_Visualization_Is_Enabled answers OvisC_False)"
#define NETLAB_OVIS_NO_ANIMATION_HOOKS \
	"this product's bus, radio and point-to-point pipelines have no transmission-animation hooks " \
	"to call the callbacks from"
#define NETLAB_OVIS_NO_CALLBACKS \
	"reached only from a transmission-animation callback, and no transmitter is ever animated here"
#define NETLAB_PRG_NO_COLOUR_MODEL \
	"this product keeps no colour model; the procedure's only callers are the 3D animation examples"

/* ---- the two that are implemented ---- */

OvisT_Boolean
Ovis_Network_Visualization_Is_Enabled (EtsT_Model_Handle network_model)
	{
	(void) network_model;
	return OvisC_False;
	}

OvisT_Entity *
Ovis_Entity_From_Objid_Get (Objid des_objid, int options)
	{
	(void) des_objid;
	(void) options;
	return (OvisT_Entity *) OPC_NIL;
	}

/* ---- refused: they operate on an entity, layer or decoration ---- */

PrgT_Compcode
Ovis_3D_Decoration_Offset_Set (OvisT_Decoration * dec_ptr, double x_meters, double y_meters, double z_meters)
	{
	(void) dec_ptr;
	(void) x_meters;
	(void) y_meters;
	(void) z_meters;
	netlab_refport_unimplemented ("Ovis_3D_Decoration_Offset_Set -- " NETLAB_OVIS_NO_VISUALIZATION);
	return (PrgT_Compcode) 0;
	}

PrgT_Compcode
Ovis_3D_Line_Draw_Mode_Set (OvisT_Decoration * line_dec_ptr, OvisT_3D_Line_Draw_Mode draw_mode)
	{
	(void) line_dec_ptr;
	(void) draw_mode;
	netlab_refport_unimplemented ("Ovis_3D_Line_Draw_Mode_Set -- " NETLAB_OVIS_NO_VISUALIZATION);
	return (PrgT_Compcode) 0;
	}

PrgT_Compcode
Ovis_3D_Line_Endpoints_Get (OvisT_Decoration * line_dec_ptr, OvisT_3D_Position * from_ptr, OvisT_3D_Position * to_ptr)
	{
	(void) line_dec_ptr;
	(void) from_ptr;
	(void) to_ptr;
	netlab_refport_unimplemented ("Ovis_3D_Line_Endpoints_Get -- " NETLAB_OVIS_NO_VISUALIZATION);
	return (PrgT_Compcode) 0;
	}

PrgT_Compcode
Ovis_3D_Position_Decoration_Set (OvisT_3D_Position * pos_ptr, OvisT_Decoration * deco_ptr, unsigned char ratio)
	{
	(void) pos_ptr;
	(void) deco_ptr;
	(void) ratio;
	netlab_refport_unimplemented ("Ovis_3D_Position_Decoration_Set -- " NETLAB_OVIS_NO_VISUALIZATION);
	return (PrgT_Compcode) 0;
	}

PrgT_Compcode
Ovis_3D_Position_Entity_Set (OvisT_3D_Position * pos_ptr, OvisT_Entity * entity_ptr)
	{
	(void) pos_ptr;
	(void) entity_ptr;
	netlab_refport_unimplemented ("Ovis_3D_Position_Entity_Set -- " NETLAB_OVIS_NO_VISUALIZATION);
	return (PrgT_Compcode) 0;
	}

OvisT_Decoration *
Ovis_Decoration_2D_Text_Create (const char * text, OvisT_2D_Position position, PrgT_Color color, OvisT_Layer * layer_ptr, OvisT_Decoration_State_Destroy_Proc destroy_proc, void * user_state_ptr)
	{
	(void) text;
	(void) position;
	(void) color;
	(void) layer_ptr;
	(void) destroy_proc;
	(void) user_state_ptr;
	netlab_refport_unimplemented ("Ovis_Decoration_2D_Text_Create -- " NETLAB_OVIS_NO_VISUALIZATION);
	return (OvisT_Decoration *) 0;
	}

OvisT_Decoration *
Ovis_Decoration_3D_Line_Create (OvisT_3D_Position from, OvisT_3D_Position to, PrgT_Color color, unsigned char thickness, OvisT_Layer * layer_ptr, OvisT_Decoration_State_Destroy_Proc destroy_proc, void * user_state_ptr)
	{
	(void) from;
	(void) to;
	(void) color;
	(void) thickness;
	(void) layer_ptr;
	(void) destroy_proc;
	(void) user_state_ptr;
	netlab_refport_unimplemented ("Ovis_Decoration_3D_Line_Create -- " NETLAB_OVIS_NO_VISUALIZATION);
	return (OvisT_Decoration *) 0;
	}

OvisT_Decoration *
Ovis_Decoration_3D_Sphere_Create (OvisT_3D_Position center, double x_scale, double y_scale, double z_scale, PrgT_Color color, VosT_Boolean filled, OvisT_Layer * layer_ptr, OvisT_Decoration_State_Destroy_Proc destroy_proc, void * user_state_ptr)
	{
	(void) center;
	(void) x_scale;
	(void) y_scale;
	(void) z_scale;
	(void) color;
	(void) filled;
	(void) layer_ptr;
	(void) destroy_proc;
	(void) user_state_ptr;
	netlab_refport_unimplemented ("Ovis_Decoration_3D_Sphere_Create -- " NETLAB_OVIS_NO_VISUALIZATION);
	return (OvisT_Decoration *) 0;
	}

OvisT_Decoration *
Ovis_Decoration_3D_Text_Create (const char * text, OvisT_3D_Position position, PrgT_Color color, OvisT_Layer * layer_ptr, OvisT_Decoration_State_Destroy_Proc destroy_proc, void * user_state_ptr)
	{
	(void) text;
	(void) position;
	(void) color;
	(void) layer_ptr;
	(void) destroy_proc;
	(void) user_state_ptr;
	netlab_refport_unimplemented ("Ovis_Decoration_3D_Text_Create -- " NETLAB_OVIS_NO_VISUALIZATION);
	return (OvisT_Decoration *) 0;
	}

PrgT_Compcode
Ovis_Decoration_Color_Get (OvisT_Decoration * dec_ptr, PrgT_Color * color_ptr)
	{
	(void) dec_ptr;
	(void) color_ptr;
	netlab_refport_unimplemented ("Ovis_Decoration_Color_Get -- " NETLAB_OVIS_NO_VISUALIZATION);
	return (PrgT_Compcode) 0;
	}

PrgT_Compcode
Ovis_Decoration_Color_Set (OvisT_Decoration * dec_ptr, PrgT_Color color)
	{
	(void) dec_ptr;
	(void) color;
	netlab_refport_unimplemented ("Ovis_Decoration_Color_Set -- " NETLAB_OVIS_NO_VISUALIZATION);
	return (PrgT_Compcode) 0;
	}

void
Ovis_Decoration_Destroy (OvisT_Decoration * dec_ptr)
	{
	(void) dec_ptr;
	netlab_refport_unimplemented ("Ovis_Decoration_Destroy -- " NETLAB_OVIS_NO_VISUALIZATION);
	}

OvisT_Decoration *
Ovis_Decoration_Info_Group_Create (OvisT_Info_Template * tmpl_ptr, OvisT_3D_Position position, PrgT_Color color, OvisT_Layer * layer_ptr, OvisT_Decoration_State_Destroy_Proc destroy_proc, void * user_state_ptr)
	{
	(void) tmpl_ptr;
	(void) position;
	(void) color;
	(void) layer_ptr;
	(void) destroy_proc;
	(void) user_state_ptr;
	netlab_refport_unimplemented ("Ovis_Decoration_Info_Group_Create -- " NETLAB_OVIS_NO_VISUALIZATION);
	return (OvisT_Decoration *) 0;
	}

PrgT_Compcode
Ovis_Decoration_Info_Group_Scalar_Element_Value_Set (OvisT_Decoration * group_ptr, const char * element_name, double value)
	{
	(void) group_ptr;
	(void) element_name;
	(void) value;
	netlab_refport_unimplemented ("Ovis_Decoration_Info_Group_Scalar_Element_Value_Set -- " NETLAB_OVIS_NO_VISUALIZATION);
	return (PrgT_Compcode) 0;
	}

OvisT_Info_Template *
Ovis_Decoration_Info_Template_Create (const char * name)
	{
	(void) name;
	netlab_refport_unimplemented ("Ovis_Decoration_Info_Template_Create -- " NETLAB_OVIS_NO_VISUALIZATION);
	return (OvisT_Info_Template *) 0;
	}

PrgT_Compcode
Ovis_Decoration_Info_Template_Scalar_Element_Add (OvisT_Info_Template * tmpl_ptr, const char * element_name)
	{
	(void) tmpl_ptr;
	(void) element_name;
	netlab_refport_unimplemented ("Ovis_Decoration_Info_Template_Scalar_Element_Add -- " NETLAB_OVIS_NO_VISUALIZATION);
	return (PrgT_Compcode) 0;
	}

unsigned int
Ovis_Decoration_Parent_Layer_Count (OvisT_Decoration * dec_ptr)
	{
	(void) dec_ptr;
	netlab_refport_unimplemented ("Ovis_Decoration_Parent_Layer_Count -- " NETLAB_OVIS_NO_VISUALIZATION);
	return (unsigned int) 0;
	}

OvisT_Layer *
Ovis_Decoration_Parent_Layer_Nth (OvisT_Decoration * dec_ptr, unsigned int parent_index)
	{
	(void) dec_ptr;
	(void) parent_index;
	netlab_refport_unimplemented ("Ovis_Decoration_Parent_Layer_Nth -- " NETLAB_OVIS_NO_VISUALIZATION);
	return (OvisT_Layer *) 0;
	}

void *
Ovis_Decoration_State_Get (OvisT_Decoration * dec_ptr)
	{
	(void) dec_ptr;
	netlab_refport_unimplemented ("Ovis_Decoration_State_Get -- " NETLAB_OVIS_NO_VISUALIZATION);
	return (void *) 0;
	}

void *
Ovis_Decoration_State_Set (OvisT_Decoration * dec_ptr, void * user_state_ptr)
	{
	(void) dec_ptr;
	(void) user_state_ptr;
	netlab_refport_unimplemented ("Ovis_Decoration_State_Set -- " NETLAB_OVIS_NO_VISUALIZATION);
	return (void *) 0;
	}

PrgT_Compcode
Ovis_Decoration_Transparency_Set (OvisT_Decoration * dec_ptr, unsigned char transparency)
	{
	(void) dec_ptr;
	(void) transparency;
	netlab_refport_unimplemented ("Ovis_Decoration_Transparency_Set -- " NETLAB_OVIS_NO_VISUALIZATION);
	return (PrgT_Compcode) 0;
	}

OvisT_Decoration_Type
Ovis_Decoration_Type_Get (OvisT_Decoration * dec_ptr)
	{
	(void) dec_ptr;
	netlab_refport_unimplemented ("Ovis_Decoration_Type_Get -- " NETLAB_OVIS_NO_VISUALIZATION);
	return (OvisT_Decoration_Type) 0;
	}

unsigned int
Ovis_Entity_Attached_Decoration_Count (OvisT_Entity * ent_ptr)
	{
	(void) ent_ptr;
	netlab_refport_unimplemented ("Ovis_Entity_Attached_Decoration_Count -- " NETLAB_OVIS_NO_VISUALIZATION);
	return (unsigned int) 0;
	}

OvisT_Decoration *
Ovis_Entity_Attached_Decoration_Nth (OvisT_Entity * ent_ptr, unsigned int index)
	{
	(void) ent_ptr;
	(void) index;
	netlab_refport_unimplemented ("Ovis_Entity_Attached_Decoration_Nth -- " NETLAB_OVIS_NO_VISUALIZATION);
	return (OvisT_Decoration *) 0;
	}

PrgT_Compcode
Ovis_Entity_Hname_Get (OvisT_Entity * ent_ptr, size_t * buf_len_ptr, char * hname_buffer)
	{
	(void) ent_ptr;
	(void) buf_len_ptr;
	(void) hname_buffer;
	netlab_refport_unimplemented ("Ovis_Entity_Hname_Get -- " NETLAB_OVIS_NO_VISUALIZATION);
	return (PrgT_Compcode) 0;
	}

Objid
Ovis_Entity_Objid_Get (OvisT_Entity * ent_ptr)
	{
	(void) ent_ptr;
	netlab_refport_unimplemented ("Ovis_Entity_Objid_Get -- " NETLAB_OVIS_NO_VISUALIZATION);
	return (Objid) 0;
	}

OvisT_Layer *
Ovis_Layer_Create (const char * layer_name, const char * comment, OvisT_Layer * parent_layer, VosT_Boolean show_initially, OvisT_Layer_State_Destroy_Proc destroy_callback, void * user_state)
	{
	(void) layer_name;
	(void) comment;
	(void) parent_layer;
	(void) show_initially;
	(void) destroy_callback;
	(void) user_state;
	netlab_refport_unimplemented ("Ovis_Layer_Create -- " NETLAB_OVIS_NO_VISUALIZATION);
	return (OvisT_Layer *) 0;
	}

PrgT_Compcode
Ovis_Layer_Decoration_Add (OvisT_Layer * layer_ptr, OvisT_Decoration * dec_ptr)
	{
	(void) layer_ptr;
	(void) dec_ptr;
	netlab_refport_unimplemented ("Ovis_Layer_Decoration_Add -- " NETLAB_OVIS_NO_VISUALIZATION);
	return (PrgT_Compcode) 0;
	}

PrgT_Compcode
Ovis_Layer_Decoration_Remove (OvisT_Layer * layer_ptr, OvisT_Decoration * dec_ptr)
	{
	(void) layer_ptr;
	(void) dec_ptr;
	netlab_refport_unimplemented ("Ovis_Layer_Decoration_Remove -- " NETLAB_OVIS_NO_VISUALIZATION);
	return (PrgT_Compcode) 0;
	}

PrgT_Compcode
Ovis_Line_Arrows_Set (OvisT_Decoration * line_dec_ptr, VosT_Boolean head_arrow, VosT_Boolean tail_arrow)
	{
	(void) line_dec_ptr;
	(void) head_arrow;
	(void) tail_arrow;
	netlab_refport_unimplemented ("Ovis_Line_Arrows_Set -- " NETLAB_OVIS_NO_VISUALIZATION);
	return (PrgT_Compcode) 0;
	}

PrgT_Compcode
Ovis_Line_Thickness_Set (OvisT_Decoration * line_dec_ptr, unsigned char thickness)
	{
	(void) line_dec_ptr;
	(void) thickness;
	netlab_refport_unimplemented ("Ovis_Line_Thickness_Set -- " NETLAB_OVIS_NO_VISUALIZATION);
	return (PrgT_Compcode) 0;
	}

OvisT_Layer *
Ovis_Root_Layer_Get (void)
	{
	netlab_refport_unimplemented ("Ovis_Root_Layer_Get -- " NETLAB_OVIS_NO_VISUALIZATION);
	return (OvisT_Layer *) 0;
	}

PrgT_Compcode
Ovis_Text_String_Set (OvisT_Decoration * text_ptr, const char * text)
	{
	(void) text_ptr;
	(void) text;
	netlab_refport_unimplemented ("Ovis_Text_String_Set -- " NETLAB_OVIS_NO_VISUALIZATION);
	return (PrgT_Compcode) 0;
	}

/* ---- refused: registering a transmission animation ---- */

OvisT_Transmitter *
Ovis_Bus_Transmitter_Animation_Enable (Objid butxch_objid, const OvisT_Bus_Animation_Callbacks * callbacks)
	{
	(void) butxch_objid;
	(void) callbacks;
	netlab_refport_unimplemented ("Ovis_Bus_Transmitter_Animation_Enable -- " NETLAB_OVIS_NO_ANIMATION_HOOKS);
	return (OvisT_Transmitter *) 0;
	}

OvisT_Transmitter *
Ovis_Ptpt_Link_Transmitter_Animation_Enable (Objid pttxch_objid, const OvisT_Ptpt_Link_Animation_Callbacks * callbacks)
	{
	(void) pttxch_objid;
	(void) callbacks;
	netlab_refport_unimplemented ("Ovis_Ptpt_Link_Transmitter_Animation_Enable -- " NETLAB_OVIS_NO_ANIMATION_HOOKS);
	return (OvisT_Transmitter *) 0;
	}

OvisT_Transmitter *
Ovis_Wireless_Transmitter_Animation_Enable (Objid ratxch_objid, const OvisT_Wireless_Animation_Callbacks * callbacks)
	{
	(void) ratxch_objid;
	(void) callbacks;
	netlab_refport_unimplemented ("Ovis_Wireless_Transmitter_Animation_Enable -- " NETLAB_OVIS_NO_ANIMATION_HOOKS);
	return (OvisT_Transmitter *) 0;
	}

/* ---- refused: the accessors a transmission-animation callback uses ---- */

OvisT_Entity *
Ovis_Receiver_Entity_Get (OvisT_Receiver * rcvr_ptr)
	{
	(void) rcvr_ptr;
	netlab_refport_unimplemented ("Ovis_Receiver_Entity_Get -- " NETLAB_OVIS_NO_CALLBACKS);
	return (OvisT_Entity *) 0;
	}

void *
Ovis_Receiver_State_Get (OvisT_Receiver * rx_ptr)
	{
	(void) rx_ptr;
	netlab_refport_unimplemented ("Ovis_Receiver_State_Get -- " NETLAB_OVIS_NO_CALLBACKS);
	return (void *) 0;
	}

Packet *
Ovis_Reception_Packet_Get (OvisT_Reception * rcpt_ptr)
	{
	(void) rcpt_ptr;
	netlab_refport_unimplemented ("Ovis_Reception_Packet_Get -- " NETLAB_OVIS_NO_CALLBACKS);
	return (Packet *) 0;
	}

OvisT_Receiver *
Ovis_Reception_Receiver_Get (OvisT_Reception * rcpt_ptr)
	{
	(void) rcpt_ptr;
	netlab_refport_unimplemented ("Ovis_Reception_Receiver_Get -- " NETLAB_OVIS_NO_CALLBACKS);
	return (OvisT_Receiver *) 0;
	}

OvisT_Transmission *
Ovis_Reception_Transmission_Get (OvisT_Reception * rcpt_ptr)
	{
	(void) rcpt_ptr;
	netlab_refport_unimplemented ("Ovis_Reception_Transmission_Get -- " NETLAB_OVIS_NO_CALLBACKS);
	return (OvisT_Transmission *) 0;
	}

void *
Ovis_Transmission_State_Get (OvisT_Transmission * xmit_ptr)
	{
	(void) xmit_ptr;
	netlab_refport_unimplemented ("Ovis_Transmission_State_Get -- " NETLAB_OVIS_NO_CALLBACKS);
	return (void *) 0;
	}

void
Ovis_Transmission_State_Set (OvisT_Transmission * xmit_ptr, void * state_ptr)
	{
	(void) xmit_ptr;
	(void) state_ptr;
	netlab_refport_unimplemented ("Ovis_Transmission_State_Set -- " NETLAB_OVIS_NO_CALLBACKS);
	}

OvisT_Transmitter *
Ovis_Transmission_Transmitter_Get (OvisT_Transmission * xmit_ptr)
	{
	(void) xmit_ptr;
	netlab_refport_unimplemented ("Ovis_Transmission_Transmitter_Get -- " NETLAB_OVIS_NO_CALLBACKS);
	return (OvisT_Transmitter *) 0;
	}

OvisT_Entity *
Ovis_Transmitter_Entity_Get (OvisT_Transmitter * xmtr_ptr)
	{
	(void) xmtr_ptr;
	netlab_refport_unimplemented ("Ovis_Transmitter_Entity_Get -- " NETLAB_OVIS_NO_CALLBACKS);
	return (OvisT_Entity *) 0;
	}

void *
Ovis_Transmitter_State_Get (OvisT_Transmitter * xmtr_ptr)
	{
	(void) xmtr_ptr;
	netlab_refport_unimplemented ("Ovis_Transmitter_State_Get -- " NETLAB_OVIS_NO_CALLBACKS);
	return (void *) 0;
	}

/* ---- refused: prg colour procedures (ref/include/prg_color.h) ---- */

PrgT_Color
prg_color_from_hls (double h, double l, double s)
	{
	(void) h;
	(void) l;
	(void) s;
	netlab_refport_unimplemented ("prg_color_from_hls -- " NETLAB_PRG_NO_COLOUR_MODEL);
	return (PrgT_Color) 0;
	}

PrgT_Color
prg_color_from_string (const char * color_name)
	{
	(void) color_name;
	netlab_refport_unimplemented ("prg_color_from_string -- " NETLAB_PRG_NO_COLOUR_MODEL);
	return (PrgT_Color) 0;
	}

PrgT_Compcode
prg_color_to_hls (PrgT_Color color, double * h_ptr, double * l_ptr, double * s_ptr)
	{
	(void) color;
	(void) h_ptr;
	(void) l_ptr;
	(void) s_ptr;
	netlab_refport_unimplemented ("prg_color_to_hls -- " NETLAB_PRG_NO_COLOUR_MODEL);
	return (PrgT_Compcode) 0;
	}

