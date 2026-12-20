/* opnet.h -- the reference kernel's own header, RECONSTRUCTED.
 *
 * PROVENANCE. This file is NOT copied from OPNET Modeler. The extracted installation at
 * ~/opnet_std/std/ ships all 485 model headers but not the kernel's include tree, so every
 * .ex.c and .pr.c in it begins `#include <opnet.h>` against a file that is absent. The
 * declarations below were DERIVED FROM REFERENCE USAGE: the names, arities, argument order and
 * return-value conventions come from the 555 reference sources and 485 reference headers in that
 * installation (356 distinct op_* names, 222 distinct OPC_* constants). The names and the shapes
 * are therefore the reference's; the text is ours. Semantics live one layer down, in
 * netlab::process::kp, and are reached through the extern "C" shim in src/opnet_c_shim.cpp.
 *
 * This header is a C surface. It must stay compilable by a C compiler: no C++ in it.
 */

#ifndef NETLAB_OPNET_H_INCL_
#define NETLAB_OPNET_H_INCL_

/* The reference's opnet.h pulls the C library in for its callers: 7 of the files that otherwise
 * compile here use sprintf, and 2 declare a FILE*, without including <stdio.h> themselves. That
 * is evidence about the real header, so these are not a convenience. */
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__cplusplus)
extern "C" {
#endif

/* ------------------------------------------------------------------------------------------
 * Storage-class and calling-convention markers. On the reference's Windows build DLLEXPORT is
 * __declspec(dllexport); here the whole product is one ELF image, so they are empty. Model code
 * writes `#define OMSC_EXPORT DLLEXPORT` and similar before including its own header.
 * ---------------------------------------------------------------------------------------- */
#define DLLEXPORT
#define DLLIMPORT
#define EXPORT
#define OPNET_API

/* ------------------------------------------------------------------------------------------
 * Base types.
 *
 * Objid is unsigned here because netlab::process::ObjId is std::uint32_t and
 * OPC_OBJID_INVALID has to be the same bit pattern as netlab::process::kInvalidObjId
 * (0xFFFFFFFF). Reference code only ever compares object ids and prints them; it does no
 * arithmetic on them, so the signedness is not observable. ADAPTED.
 * ---------------------------------------------------------------------------------------- */
typedef unsigned int    Objid;
typedef int             Boolean;
typedef int             Compcode;
typedef int             Objtype;
typedef int             Icitype;
typedef int             Intrpt_Type;
typedef int             Topo_Assoc;
typedef int             Stat_Mode;

typedef int8_t          OpT_Int8;
typedef uint8_t         OpT_uInt8;
typedef int16_t         OpT_Int16;
typedef uint16_t        OpT_uInt16;
typedef int32_t         OpT_Int32;
typedef uint32_t        OpT_uInt32;
typedef int64_t         OpT_Int64;
typedef uint64_t        OpT_uInt64;
typedef double          OpT_Packet_Size;
typedef uint64_t        OpT_Packet_Id;
typedef int64_t         OpT_Pro_Id;
typedef int             OpT_Sar_Size;

/* The reference's own printf conversions for the widened types. */
#define OPC_INT64_FMT           "%lld"
#define OPC_UINT64_FMT          "%llu"
#define OPC_PACKET_ID_FMT       "%llu"
#define OPC_PACKET_SIZE_FMT     "%g"
#define OPC_SAR_SIZE_FMT        "%d"

/* Virtual-OS layer: only the two spellings the model sources use appear here. */
typedef void*           VosT_Address;
typedef void*           VosT_Obtype;
typedef void*           VosT_Fun;

/* Segmentation-and-reassembly buffer handle: what op_sar_buf_create returns, held by value in
 * state variables (79 occurrences, e.g. ethernet/ethernet_mac_v2.pr.c:231). */
typedef void*           Sbhandle;

/* Log categories. The four enumerators below are every one that occurs in the reference
 * (Configuration 115, Protocol 68, Results 42, Lowlevel 34). */
typedef enum {
    OpC_Log_Category_Configuration = 0,
    OpC_Log_Category_Protocol = 1,
    OpC_Log_Category_Results = 2,
    OpC_Log_Category_Lowlevel = 3
} Log_Category;

/* The reference brackets its C declarations with these in 215 places. */
#if defined(__cplusplus)
#define EXTERN_C_BEGIN  extern "C" {
#define EXTERN_C_END    }
#else
#define EXTERN_C_BEGIN
#define EXTERN_C_END
#endif

/* Kernel objects the model code only ever holds by pointer. Opaque on purpose: each one is a
 * C++ object in netlab::packet / netlab::rng / netlab::process, created and destroyed through
 * the op_* calls below and never dereferenced by reference C. */
typedef struct Packet           Packet;
typedef struct Ici              Ici;
typedef struct List             List;
typedef struct Distribution     Distribution;
typedef struct Subqueue         Subqueue;

/* Kernel handles the model code holds BY VALUE, as state variables and struct members. Their
 * layouts mirror the C++ ones one-for-one and the shim static_asserts that; see
 * src/opnet_c_shim.cpp. */
typedef struct {
    unsigned int    module;
    unsigned int    index;
    unsigned int    gen;
} Stathandle;

typedef struct {
    unsigned int    module;
    unsigned int    slot;
    unsigned int    gen;
} Prohandle;

/* Evhandle is netlab::process::Evhandle, which holds a SimTime and a kernel event handle and so
 * has no honest C spelling. It travels as an opaque blob of the right size and alignment; the
 * shim static_asserts both. ADAPTED. */
typedef struct {
    union {
        unsigned char   bytes[64];
        void*           _align_p;
        double          _align_d;
        long long       _align_l;
    } _opaque;
} Evhandle;

/* Log_Handle and Pmohandle are value types in reference code too, but ours own std::strings, so
 * the C side carries an id into a registry the shim keeps. ADAPTED. */
typedef struct { unsigned int id; } Log_Handle;
typedef struct { unsigned int id; } Pmohandle;

/* Callback shapes used by the field setters that take copy/destroy procedures. */
typedef void*   (*OpT_Field_Copy_Proc)    (void* field_ptr, unsigned size);
typedef void    (*OpT_Field_Destroy_Proc) (void* field_ptr);
typedef void    (*OpT_Field_Print_Proc)   (void* field_ptr);
typedef void    (*OpT_Sched_Call_Proc)    (void* state_ptr);
typedef int     (*OpT_Compare_Proc)       (const void* a, const void* b);

/* ------------------------------------------------------------------------------------------
 * Constants. Every name below occurs in the reference sources; the counts in the comments are
 * occurrences across the 1040 reference files studied.
 * ---------------------------------------------------------------------------------------- */
#define OPC_NIL                 ((void*) 0)
#define OPC_TRUE                1
#define OPC_FALSE               0
#define OPC_EOL                 ((void*) 0)

/* Doubles. The reference's sentinels are the exact values +-1e100, not the IEEE infinities;
 * netlab::process::kInfiniteDouble / kDisabledDouble are the same two values. */
#define OPC_DBL_INFINITY        1e100
#define OPC_DBL_NEG_INFINITY    (-1e100)
#define OPC_DBL_INVALID         (-1e100)
#define OPC_DBL_UNDEF           (-1e100)
#define OPC_INFINITY            OPC_DBL_INFINITY

#define OPC_INT_INFINITY        2147483647
#define OPC_INT_INVALID         (-2147483647 - 1)
#define OPC_INT_UNDEF           (-2147483647 - 1)
#define OPC_INT64_MIN           (-9223372036854775807LL - 1)
#define OPC_UINT64_INVALID      0xFFFFFFFFFFFFFFFFULL

#define OPC_OBJID_INVALID       ((Objid) 0xFFFFFFFFu)
#define OPC_OBJID_NULL          ((Objid) 0xFFFFFFFFu)

#define OPC_COMPCODE_SUCCESS    0
#define OPC_COMPCODE_FAILURE    1

#define OPC_BOOLINT_DISABLED    0
#define OPC_BOOLINT_ENABLED     1
#define OPC_COND_DISABLED       0
#define OPC_COND_ENABLED        1

/* List positions. */
#define OPC_LISTPOS_HEAD        (-1)
#define OPC_LISTPOS_TAIL        (-2)

/* Queue positions / insertion results / queue statistics. */
#define OPC_QPOS_HEAD           (-1)
#define OPC_QPOS_TAIL           (-2)
#define OPC_QPOS_PRIO           (-3)
#define OPC_QINS_OK             0
#define OPC_QINS_FAIL           1
#define OPC_QSTAT_PKSIZE        0
#define OPC_QSTAT_BITSIZE       1
#define OPC_QSTAT_PKSIZE_MAX    2
#define OPC_QSTAT_BITSIZE_MAX   3
#define OPC_QSTAT_PKSIZE_AVG    4
#define OPC_QSTAT_BITSIZE_AVG   5
#define OPC_QSTAT_OVERFLOWS     6
#define OPC_QSTAT_UNDERFLOWS    7
#define OPC_QSTAT_DELAY         8
#define OPC_QSTAT_DELAY_MAX     9
#define OPC_QSTAT_FREE_PKSIZE   10
#define OPC_QSTAT_FREE_BITSIZE  11
#define OPC_QSTAT_UTIL          12

/* Interrupt types. */
#define OPC_INTRPT_INVALID      0
#define OPC_INTRPT_BEGSIM       1
#define OPC_INTRPT_ENDSIM       2
#define OPC_INTRPT_STRM         3
#define OPC_INTRPT_SELF         4
#define OPC_INTRPT_REMOTE       5
#define OPC_INTRPT_PROCESS      6
#define OPC_INTRPT_STAT         7
#define OPC_INTRPT_ACCESS       8
#define OPC_INTRPT_FAIL         9
#define OPC_INTRPT_RECOVER      10
#define OPC_INTRPT_REGULAR      11
#define OPC_INTRPT_PROCEDURE    12
#define OPC_INTRPT_MCAST        13
/* `failure intrpts` / `recovery intrpts` scope, and the end-of-simulation time marker that
 * op_intrpt_schedule_call takes in place of a time (52 call sites). */
#define OPC_INTRPT_LOCAL_ONLY       0
#define OPC_INTRPT_NETWORK_WIDE     1
#define OPC_INTRPT_SCHED_CALL_ENDSIM    OPC_DBL_INFINITY

#define OPC_PROINV_INDIRECT     0
#define OPC_PROINV_DIRECT       1
#define OPC_PROINV_ERROR        2
#define OPC_PRO_DESTROY_OPT_NONE    0
#define OPC_PRO_ID_INVALID      (-1)

/* Topology associations and object types. The model library writes NDFIX where the kernel's own
 * name list has NODE_FIX; both are the same fixed node. */
#define OPC_TOPO_ASSOC_IN       0
#define OPC_TOPO_ASSOC_OUT      1
#define OPC_TOPO_ASSOC_THROUGH  2

#define OPC_OBJTYPE_INVALID     0
#define OPC_OBJTYPE_NETWORK     1
#define OPC_OBJTYPE_NDFIX       2
#define OPC_OBJTYPE_NODE_FIX    2
#define OPC_OBJTYPE_PROC        3
#define OPC_OBJTYPE_QUEUE       4
#define OPC_OBJTYPE_STRM        5
#define OPC_OBJTYPE_STATWIRE    6
#define OPC_OBJTYPE_SUBQ        7
#define OPC_OBJTYPE_GENERIC     8
#define OPC_OBJTYPE_NDMOB       9
#define OPC_OBJTYPE_NODE_MOB    9
#define OPC_OBJTYPE_NDSAT       10
#define OPC_OBJTYPE_NODE_SAT    10
#define OPC_OBJTYPE_SUBNET_FIX  11
#define OPC_OBJTYPE_SUBNET_MOB  12
#define OPC_OBJTYPE_SUBNET_SAT  13
#define OPC_OBJTYPE_LKSIMP      14
#define OPC_OBJTYPE_LKDUP       15
#define OPC_OBJTYPE_LKBUS       16
#define OPC_OBJTYPE_LKTAP       17
#define OPC_OBJTYPE_PTTX        18
#define OPC_OBJTYPE_PTRX        19
#define OPC_OBJTYPE_PTTXCH      20
#define OPC_OBJTYPE_PTRXCH      21
#define OPC_OBJTYPE_RATX        22
#define OPC_OBJTYPE_RARX        23
#define OPC_OBJTYPE_RATXCH      24
#define OPC_OBJTYPE_RARXCH      25
#define OPC_OBJTYPE_BUTX        26
#define OPC_OBJTYPE_BURX        27
#define OPC_OBJTYPE_BUTXCH      28
#define OPC_OBJTYPE_BURXCH      29
#define OPC_OBJTYPE_ANT         30
#define OPC_OBJTYPE_COMP        31
#define OPC_OBJTYPE_PATH        32
#define OPC_OBJTYPE_DEMAND_FLOW 33
#define OPC_OBJTYPE_DEMAND_CONN 34
#define OPC_OBJTYPE_WDOMAIN     35
/* Traffic generators: the reference has them, this product does not model them as objects. */
#define OPC_OBJTYPE_CGEN        36
#define OPC_OBJTYPE_IGEN        37

/* Object-class masks, used by the failure/recovery and topology walks. */
#define OPC_OBJMTYPE_NODE       0x0001
#define OPC_OBJMTYPE_LINK       0x0002
#define OPC_OBJMTYPE_MODULE     0x0004
#define OPC_OBJMTYPE_SUBNET     0x0008
#define OPC_OBJMTYPE_XMIT       0x0010
#define OPC_OBJMTYPE_RECV       0x0020
#define OPC_OBJMTYPE_QPS        0x0040
#define OPC_OBJMTYPE_CONN       0x0080
#define OPC_OBJMTYPE_SITE       0x0100
#define OPC_OBJMTYPE_ALL        0xFFFF

/* Attribute (model-interface) value types. */
#define OPC_IMA_INTEGER         0
#define OPC_IMA_DOUBLE          1
#define OPC_IMA_STRING          2
#define OPC_IMA_TOGGLE          3
#define OPC_IMA_OBJID           4
#define OPC_IMA_COMPOUND        5
#define OPC_IMA_INTEGER64       6
#define OPC_IMA_NOTIFY_ONLY_WHEN_CHANGED    1
#define OPC_IMA_PTTXCH_EVENT_PK_DEQUEUE     0
#define OPC_SELFDESC_CHARACTERISTIC_CONTAINS 0
#define OPC_STRING              OPC_IMA_STRING

/* Statistic registration. */
#define OPC_STAT_LOCAL          0
#define OPC_STAT_GLOBAL         1
#define OPC_STAT_INDEX_NONE     (-1)

/* Packet fields. */
#define OPC_FIELD_TYPE_UNSPEC   0
#define OPC_FIELD_TYPE_INTEGER  1
#define OPC_FIELD_TYPE_INTEGER64 2
#define OPC_FIELD_TYPE_DOUBLE   3
#define OPC_FIELD_TYPE_STRUCT   4
#define OPC_FIELD_TYPE_PACKET   5
#define OPC_FIELD_TYPE_OBJID    6
#define OPC_FIELD_TYPE_PACKET_ID 7
#define OPC_FIELD_INDEX_INVALID (-1)
#define OPC_FIELD_SIZE_INVALID  (-1)
#define OPC_FIELD_SIZE_UNCHANGED (-2)

/* Streams. */
#define OPC_STRM_INVALID        (-1)
#define OPC_STRM_ALL            (-2)
#define OPC_PORT_TYPE_STRM      0

/* Simulation errors and messages. */
#define OPC_SIM_ERROR_ABORT         0
#define OPC_SIM_ERROR_WARNING       1
#define OPC_SIM_ERROR_RECOVER       2
#define OPC_SIM_ERROR_DIAGNOSTIC    3
#define OPC_SIM_INFO_OUTPUT_FILE_NAME   0

/* Logging. */
#define OPC_LOG_ENTRY_OPTION_NO_EVENT   0x1
#define OPC_LOG_ENTRY_OPTION_NO_NODE    0x2
#define OPC_LOG_ENTRY_OPTION_NO_TIME    0x4

/* Segmentation-and-reassembly buffers. */
#define OPC_SAR_BUF_TYPE_SEGMENT        0
#define OPC_SAR_BUF_TYPE_REASSEMBLY     1
#define OPC_SAR_BUF_TYPE_RESEGMENT      2
#define OPC_SAR_BUF_OPT_DEFAULT         0x0
#define OPC_SAR_BUF_OPT_PK_BNDRY        0x1
#define OPC_SAR_BUF_OPT_SEG_PAD         0x2
#define OPC_SAR_BUF_OPT_FLUSH_AUTO      0x4
#define OPC_SAR_BUF_OPT_FLUSH_TIMED     0x8

/* Transceiver-pipeline transmission-data-attribute indices. */
#define OPC_TDA_PT_LINK_OBJID           0
#define OPC_TDA_PT_TX_CH_OBJID          1
#define OPC_TDA_PT_PK_INSERT_TIME       2
#define OPC_TDA_RA_TX_CH_OBJID          3
#define OPC_TDA_RA_RX_OBJID             4
#define OPC_TDA_RA_MATCH_STATUS         5
#define OPC_TDA_RA_MATCH_NOISE          6
#define OPC_TDA_RA_MATCH_VALID          7
#define OPC_TDA_BU_MAX_INDEX            8

/* Application-track handles. */
#define OPC_APPTRACK_APP_INSTANCE_INVALID   (-1)
#define OPC_APPTRACK_APP_TYPE_INVALID       (-1)
#define OPC_PMO_INVALID                     (-1)
#define OPC_PRO_HANDLE_INVALID              (-1)

/* ------------------------------------------------------------------------------------------
 * Animation. This product has no animation subsystem; the constants exist so that a model which
 * only mentions them still compiles, and every op_anim_* below aborts if actually called.
 * ---------------------------------------------------------------------------------------- */
#define OPC_ANIM_ANVID_NONE     (-1)
#define OPC_ANIM_ID_NIL         (-1)
#define OPC_ANIM_DEFPROPS       0
#define OPC_ANIM_RETAIN         0x10000
#define OPC_ANIM_ERASE_MODE_XOR 0
#define OPC_ANIM_PIXOP_XOR      0
#define OPC_ANIM_STYLE_SOLID    0
#define OPC_ANIM_STYLE_DOTS     1
#define OPC_ANIM_FONT_OPEN_18   0
#define OPC_ANIM_ALIGNH_CENTER  0
#define OPC_ANIM_ALIGNV_BOTTOM  0
#define OPC_ANIM_COLOR_BLACK    0
#define OPC_ANIM_COLOR_RED      1
#define OPC_ANIM_COLOR_GREEN    2
#define OPC_ANIM_COLOR_BLUE     3
#define OPC_ANIM_COLOR_CYAN     4
#define OPC_ANIM_COLOR_YELLOW   5
#define OPC_ANIM_COLOR_VIOLET   6
#define OPC_ANIM_COLOR_RGB123   7
#define OPC_ANIM_COLOR_RGB131   8
#define OPC_ANIM_COLOR_RGB221   9
#define OPC_ANIM_COLOR_RGB323   10
#define OPC_ANIM_MODTYPE_NETWORK    0
#define OPC_ANIM_MOD_OPTION_NONE    0
#define OPC_ANIM_OBJTYPE_NODE       0
#define OPC_ANIM_OBJTYPE_SUBNET     1
#define OPC_ANIM_OBJTYPE_SIMPLINK   2
#define OPC_ANIM_OBJTYPE_DUPLINK    3
#define OPC_ANIM_OBJTYPE_TAPLINK    4
#define OPC_ANIM_OBJ_ATTR_COLOR     0
#define OPC_ANIM_OBJ_ATTR_ICON      1
#define OPC_ANIM_OBJ_ATTR_XPOS      2
#define OPC_ANIM_OBJ_ATTR_YPOS      3
#define OPC_ANIM_REG_A_INT      0
#define OPC_ANIM_REG_B_INT      1
#define OPC_ANIM_REG_C_INT      2
#define OPC_ANIM_REG_D_INT      3
#define OPC_ANIM_REG_E_INT      4
#define OPC_ANIM_REG_F_INT      5
#define OPC_ANIM_REG_G_INT      6
#define OPC_ANIM_REG_H_INT      7
#define OPC_ANIM_REG_W_STR      8
#define OPC_ANIM_REG_X_STR      9
#define OPC_ANIM_REG_Y_STR      10
#define OPC_ANIM_REG_Z_STR      11
/* The 24 OPC_GFX_COLOR_* names occur once each, in one colour table. */
#define OPC_GFX_COLOR_BLACK     0
#define OPC_GFX_COLOR_WHITE     1
#define OPC_GFX_COLOR_RED       2
#define OPC_GFX_COLOR_GREEN     3
#define OPC_GFX_COLOR_BLUE      4
#define OPC_GFX_COLOR_CYAN      5
#define OPC_GFX_COLOR_MAGENTA   6
#define OPC_GFX_COLOR_YELLOW    7
#define OPC_GFX_COLOR_ORANGE    8
#define OPC_GFX_COLOR_BROWN     9
#define OPC_GFX_COLOR_PINK      10
#define OPC_GFX_COLOR_PURPLE    11
#define OPC_GFX_COLOR_VIOLET    12
#define OPC_GFX_COLOR_MAROON    13
#define OPC_GFX_COLOR_OLIVE     14
#define OPC_GFX_COLOR_BEIGE     15
#define OPC_GFX_COLOR_BRICK     16
#define OPC_GFX_COLOR_CORN      17
#define OPC_GFX_COLOR_FUCHSIA   18
#define OPC_GFX_COLOR_ORCHID    19
#define OPC_GFX_COLOR_PEACH     20
#define OPC_GFX_COLOR_PLUM      21
#define OPC_GFX_COLOR_SIENNA    22
#define OPC_GFX_COLOR_SLATE     23
#define OPC_GFX_COLOR_STEEL     24
#define OPC_GFX_COLOR_TAN       25

/* Two misspellings that are in the reference's own sources and would otherwise fail to compile:
 * OPC_FASE for OPC_FALSE (manet), OPC_NILL for OPC_NIL. Kept so that those files build
 * unmodified; they are the reference's typos, not ours. */
#define OPC_FASE                OPC_FALSE
#define OPC_NILL                OPC_NIL

/* ------------------------------------------------------------------------------------------
 * Simulation context.
 *
 * The reference compiles model code twice: single-threaded, where the kernel context is a
 * global, and multi-threaded, where it is threaded through every model entry point as a hidden
 * first argument. The OP_SIM_CONTEXT_* macros are what let one source serve both. This product's
 * kernel keeps the current context in thread-local storage inside netlab::process, so the
 * single-threaded spelling is the right one here: the ARG/PTR macros are empty and
 * OP_SIM_CONTEXT_PTR resolves to the per-thread context.
 * ---------------------------------------------------------------------------------------- */
typedef struct OpT_Sim_Context {
    void*   _op_mod_state_ptr;      /* the current process's state-variable block */
    void*   _op_reserved;
} OpT_Sim_Context;

extern OpT_Sim_Context* op_sim_context_ptr (void);

#define OP_SIM_CONTEXT_ARG_OPT              void
#define OP_SIM_CONTEXT_ARG_OPT_COMMA
#define OP_SIM_CONTEXT_ARG_UNUSED_OPT       void
#define OP_SIM_CONTEXT_ARG_UNUSED_OPT_COMMA
#define OP_SIM_CONTEXT_PTR_OPT
#define OP_SIM_CONTEXT_PTR_OPT_COMMA
#define OP_SIM_CONTEXT_PTR                  (op_sim_context_ptr ())
#define OP_SIM_CONTEXT_DECLARE
#define OP_SIM_CONTEXT_OBTAIN

/* ------------------------------------------------------------------------------------------
 * FIN / FOUT / FRET: the reference's function-entry/exit bracket.
 *
 * Shape constraints taken from the sources, not guessed. (1) FIN's argument is a call
 * expression that is NOT evaluable -- `FIN (oms_stat_info_create (void))` -- so it must be
 * discarded or stringified, never expanded into code. (2) FRET and FOUT appear both with and
 * without a trailing semicolon, and `if (c) FRET (1) else FRET (-1);` occurs verbatim
 * (wimax/access_service_net_support.ex.c:101, applications/gna_sup_app_support.ex.c:144), so the
 * expansion has to carry its own semicolon and still accept an `else` after it. (3) A .pr.c
 * redefines FIN_PREAMBLE_DEC / FIN_PREAMBLE_CODE to declare and fill `op_sv_ptr`, so FIN has to
 * expand to those two in that order, declaration first.
 *
 * Tracing is off unless NETLAB_OPNET_FIN_TRACE is defined. With it on, FIN pushes the
 * stringified signature and FOUT/FRET pop it; the push is the only place the argument is used.
 * ---------------------------------------------------------------------------------------- */
#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE
#define FIN_TRACING
#define FOUTRET_TRACING
#define FIN_LOCAL_FIELD(_name)      _name
#define VOSD_NO_FIN_UNUSED

#if defined(NETLAB_OPNET_FIN_TRACE)
extern void op_prg_fin_enter (const char* signature, const char* file, int line);
extern void op_prg_fin_leave (void);
#define FIN(_sig)           FIN_PREAMBLE_DEC FIN_PREAMBLE_CODE \
                            op_prg_fin_enter (#_sig, __FILE__, __LINE__);
#define FOUT                { op_prg_fin_leave (); return; }
#define FRET(_v)            { op_prg_fin_leave (); return (_v); }
#else
#define FIN(_sig)           FIN_PREAMBLE_DEC FIN_PREAMBLE_CODE
#define FOUT                return;
#define FRET(_v)            return (_v);
#endif

#define FIN_MT(_sig)        FIN(_sig)
#define FOUT_MT             FOUT
#define FRET_MT(_v)         FRET(_v)
/* Block-entry markers a .pr.c defines over these; empty by default. */
#define BIN
#define BOUT
#define BINIT

/* ------------------------------------------------------------------------------------------
 * Kernel procedures. Arity and argument order below are read off the reference's own call
 * sites; the occurrence counts in the comments say how much evidence each one rests on. A
 * procedure this product has no analogue for is still declared, and its definition in the shim
 * aborts with its own name, so that "it compiles" never silently means "it works".
 * ---------------------------------------------------------------------------------------- */

/* ---- op_intrpt_* ---- */
extern int          op_intrpt_type (void);
extern int          op_intrpt_code (void);
extern int          op_intrpt_strm (void);
extern int          op_intrpt_stat (void);
extern double       op_intrpt_stat_value (void);
extern Objid        op_intrpt_source (void);
extern Ici*         op_intrpt_ici (void);
extern void*        op_intrpt_state_ptr_get (void);
extern Evhandle     op_intrpt_schedule_self (double time, int code);
extern Evhandle     op_intrpt_schedule_remote (double time, int code, Objid module_objid);
extern Evhandle     op_intrpt_schedule_process (Prohandle prohandle, double time, int code);
extern Evhandle     op_intrpt_schedule_call (double time, int code, OpT_Sched_Call_Proc proc, void* state_ptr);
extern Compcode     op_intrpt_force_remote (int code, Objid module_objid);
extern Compcode     op_intrpt_disable (int intrpt_type, int index, Boolean discard_pending);
extern Compcode     op_intrpt_enable (int intrpt_type, int index);
extern Compcode     op_intrpt_enable_all (void);
extern int          op_intrpt_clear_self (void);
extern Compcode     op_intrpt_port_register (int port_type, int port_index, Prohandle prohandle);
extern Compcode     op_intrpt_port_deregister (int port_type, int port_index);
extern Compcode     op_intrpt_type_register (int intrpt_type, Prohandle prohandle);

/* ---- op_ev_* ---- */
extern Boolean      op_ev_valid (Evhandle evhandle);
extern Boolean      op_ev_pending (Evhandle evhandle);
extern Compcode     op_ev_cancel (Evhandle evhandle);
extern Compcode     op_ev_cancel_if_pending (Evhandle evhandle);
extern Compcode     op_ev_cancel_if_valid (Evhandle evhandle);
extern double       op_ev_time (Evhandle evhandle);
extern int          op_ev_code (Evhandle evhandle);
extern int          op_ev_type (Evhandle evhandle);
extern OpT_uInt64   op_ev_id (Evhandle evhandle);
extern Boolean      op_ev_equal (Evhandle a, Evhandle b);
extern Evhandle     op_ev_current (void);
extern Compcode     op_ev_state_install (void* state_ptr, void* print_proc);
extern void*        op_ev_state (Evhandle evhandle);
extern Objid        op_ev_src_id (Evhandle evhandle);
extern Ici*         op_ev_ici (Evhandle evhandle);
extern void         op_ev_id_str_get (Evhandle evhandle, char* id_str);
extern OpT_uInt64   op_ev_count (void);

/* ---- op_pk_* ---- */
extern Packet*      op_pk_create (int size_bits);
extern Packet*      op_pk_create_fmt (const char* format_name);
extern void         op_pk_destroy (Packet* pkptr);
extern Packet*      op_pk_copy (const Packet* pkptr);
extern OpT_Packet_Id op_pk_id (const Packet* pkptr);
extern OpT_Packet_Id op_pk_tree_id (const Packet* pkptr);
extern void         op_pk_id_str_get (OpT_Packet_Id pk_id, char* id_str);
extern double       op_pk_creation_time_get (const Packet* pkptr);
extern Objid        op_pk_creation_mod_get (const Packet* pkptr);
extern OpT_Packet_Size op_pk_total_size_get (const Packet* pkptr);
extern Compcode     op_pk_total_size_set (Packet* pkptr, OpT_Packet_Size size_bits);
extern OpT_Packet_Size op_pk_bulk_size_get (const Packet* pkptr);
extern Compcode     op_pk_bulk_size_set (Packet* pkptr, OpT_Packet_Size size_bits);
extern Compcode     op_pk_format (const Packet* pkptr, char* format_name);
extern Compcode     op_pk_format_print_proc_set (const char* format_name, const char* field_name,
                                                 void* print_proc);
extern void         op_pk_print (const Packet* pkptr);
/* Named fields.
 *
 * op_pk_nfd_set / _get / _access are VARIADIC in the reference and are its most used procedures
 * of all (465 + 437 + 320 call sites in the three-argument form). They can be variadic because
 * the packet FORMAT declares each field's type and width, so the kernel knows what to read off
 * the argument list; the same is true of op_ici_attr_set/_get against the ICI format and of
 * op_ima_obj_attr_set against the attribute's declared type. The shim reads the declared type
 * and then takes the argument accordingly: an integer field of 32 bits or fewer as int, a wider
 * one as long long, a double field as double, a packet field as Packet*. The 6-argument form of
 * op_pk_nfd_set is the struct form -- value, copy proc, destroy proc, size in bytes (131 of 605
 * call sites) -- and is exactly op_pk_nfd_set_ptr. */
extern Compcode     op_pk_nfd_set (Packet* pkptr, const char* field_name, ...);
extern Compcode     op_pk_nfd_get (const Packet* pkptr, const char* field_name, ...);
extern Compcode     op_pk_nfd_access (const Packet* pkptr, const char* field_name, ...);
extern Compcode     op_pk_fd_set (Packet* pkptr, int index, ...);
extern Compcode     op_pk_fd_get (const Packet* pkptr, int index, ...);
extern Compcode     op_pk_nfd_set_int32 (Packet* pkptr, const char* field_name, OpT_Int32 value);
extern Compcode     op_pk_nfd_set_int64 (Packet* pkptr, const char* field_name, OpT_Int64 value);
extern Compcode     op_pk_nfd_set_dbl (Packet* pkptr, const char* field_name, double value);
extern Compcode     op_pk_nfd_set_objid (Packet* pkptr, const char* field_name, Objid value);
extern Compcode     op_pk_nfd_set_pkid (Packet* pkptr, const char* field_name, OpT_Packet_Id value);
extern Compcode     op_pk_nfd_set_pkt (Packet* pkptr, const char* field_name, Packet* value);
extern Compcode     op_pk_nfd_set_ptr (Packet* pkptr, const char* field_name, void* value,
                                       void* copy_proc, void* destroy_proc, unsigned size_bytes);
extern Compcode     op_pk_nfd_get_int32 (const Packet* pkptr, const char* field_name, OpT_Int32* value_ptr);
extern Compcode     op_pk_nfd_get_int64 (const Packet* pkptr, const char* field_name, OpT_Int64* value_ptr);
extern Compcode     op_pk_nfd_get_dbl (const Packet* pkptr, const char* field_name, double* value_ptr);
extern Compcode     op_pk_nfd_get_objid (const Packet* pkptr, const char* field_name, Objid* value_ptr);
extern Compcode     op_pk_nfd_get_pkid (const Packet* pkptr, const char* field_name, OpT_Packet_Id* value_ptr);
extern Compcode     op_pk_nfd_get_pkt (Packet* pkptr, const char* field_name, Packet** value_ptr);
extern Compcode     op_pk_nfd_get_ptr (const Packet* pkptr, const char* field_name, void** value_ptr);
extern Compcode     op_pk_nfd_access_pkt (const Packet* pkptr, const char* field_name, Packet** value_ptr);
extern Compcode     op_pk_nfd_access_read_only_ptr (const Packet* pkptr, const char* field_name, void** value_ptr);
extern Boolean      op_pk_nfd_is_set (const Packet* pkptr, const char* field_name);
extern Boolean      op_pk_nfd_exists (const Packet* pkptr, const char* field_name);
extern Compcode     op_pk_nfd_strip (Packet* pkptr, const char* field_name);
extern Compcode     op_pk_nfd_size (const Packet* pkptr, const char* field_name, int* size_ptr);
extern Compcode     op_pk_nfd_size_set (Packet* pkptr, const char* field_name, int size_bits);
extern int          op_pk_nfd_name_to_index (const Packet* pkptr, const char* field_name);
extern int          op_pk_nfd_type (const Packet* pkptr, const char* field_name);
extern int          op_pk_name_to_index (const char* format_name, const char* field_name);
/* Indexed fields. The 8-argument op_pk_fd_set is (pkptr, index, type, value, size_bits,
 * copy_proc, destroy_proc, size_bytes); the 5-argument form drops the three struct arguments. */
extern Compcode     op_pk_fd_set_int32 (Packet* pkptr, int index, OpT_Int32 value, int size_bits);
extern Compcode     op_pk_fd_set_int64 (Packet* pkptr, int index, OpT_Int64 value, int size_bits);
extern Compcode     op_pk_fd_set_dbl (Packet* pkptr, int index, double value, int size_bits);
extern Compcode     op_pk_fd_set_objid (Packet* pkptr, int index, Objid value, int size_bits);
extern Compcode     op_pk_fd_set_pkid (Packet* pkptr, int index, OpT_Packet_Id value, int size_bits);
extern Compcode     op_pk_fd_set_pkt (Packet* pkptr, int index, Packet* value, int size_bits);
extern Compcode     op_pk_fd_set_ptr (Packet* pkptr, int index, void* value, int size_bits,
                                      void* copy_proc, void* destroy_proc, unsigned size_bytes);
extern Compcode     op_pk_fd_set_info (Packet* pkptr, int index, void* value);
extern Compcode     op_pk_fd_get_int32 (const Packet* pkptr, int index, OpT_Int32* value_ptr);
extern Compcode     op_pk_fd_get_int64 (const Packet* pkptr, int index, OpT_Int64* value_ptr);
extern Compcode     op_pk_fd_get_dbl (const Packet* pkptr, int index, double* value_ptr);
extern Compcode     op_pk_fd_get_objid (const Packet* pkptr, int index, Objid* value_ptr);
extern Compcode     op_pk_fd_get_pkid (const Packet* pkptr, int index, OpT_Packet_Id* value_ptr);
extern Compcode     op_pk_fd_get_pkt (Packet* pkptr, int index, Packet** value_ptr);
extern Compcode     op_pk_fd_get_ptr (const Packet* pkptr, int index, void** value_ptr);
extern Compcode     op_pk_fd_access_ptr (const Packet* pkptr, int index, void** value_ptr);
extern Compcode     op_pk_fd_access_read_only_ptr (const Packet* pkptr, int index, void** value_ptr);
extern Boolean      op_pk_fd_is_set (const Packet* pkptr, int index);
extern int          op_pk_fd_max_index (const Packet* pkptr);
extern Compcode     op_pk_fd_size (const Packet* pkptr, int index, int* size_ptr);
extern Compcode     op_pk_fd_strip (Packet* pkptr, int index);
extern Compcode     op_pk_bcast_unique (Packet* pkptr);
/* Encapsulation. */
extern Compcode     op_pk_encap_flag_set (Packet* pkptr, int flag_index);
extern Boolean      op_pk_encap_flag_is_set (const Packet* pkptr, int flag_index);
extern Compcode     op_pk_encap_pk_access (const Packet* pkptr, const char* field_name, Packet** inner_ptr);
extern Compcode     op_pk_encap_pk_get (Packet* pkptr, const char* field_name, Packet** inner_ptr);
/* ICI, priority, stamp. */
extern Compcode     op_pk_ici_set (Packet* pkptr, Ici* iciptr);
extern Ici*         op_pk_ici_get (const Packet* pkptr);
extern Compcode     op_pk_priority_set (Packet* pkptr, double priority);
extern double       op_pk_priority_get (const Packet* pkptr);
extern Compcode     op_pk_stamp (Packet* pkptr);
extern double       op_pk_stamp_time_get (const Packet* pkptr);
extern Objid        op_pk_stamp_mod_get (const Packet* pkptr);
/* Streams. */
extern Compcode     op_pk_send (Packet* pkptr, int outstrm_index);
extern Compcode     op_pk_send_delayed (Packet* pkptr, int outstrm_index, double delay);
extern Compcode     op_pk_send_forced (Packet* pkptr, int outstrm_index);
extern Compcode     op_pk_send_quiet (Packet* pkptr, int outstrm_index);
extern Compcode     op_pk_deliver (Packet* pkptr, Objid module_objid, int instrm_index);
extern Compcode     op_pk_deliver_delayed (Packet* pkptr, Objid module_objid, int instrm_index, double delay);
extern Compcode     op_pk_deliver_forced (Packet* pkptr, Objid module_objid, int instrm_index);
extern Compcode     op_pk_deliver_quiet (Packet* pkptr, Objid module_objid, int instrm_index);
extern Packet*      op_pk_get (int instrm_index);

/* ---- op_strm_* ---- */
extern Boolean      op_strm_empty (int instrm_index);
extern Compcode     op_strm_flush (int instrm_index);
extern Compcode     op_strm_access (int instrm_index);
extern int          op_strm_max_index_in (void);
extern int          op_strm_max_index_out (void);
extern int          op_strm_pksize (int instrm_index);

/* ---- op_ici_* ---- */
extern Ici*         op_ici_create (const char* format_name);
extern void         op_ici_destroy (Ici* iciptr);
extern Compcode     op_ici_install (Ici* iciptr);
extern Compcode     op_ici_attr_set (Ici* iciptr, const char* attr_name, ...);
extern Compcode     op_ici_attr_get (const Ici* iciptr, const char* attr_name, ...);
extern Compcode     op_ici_attr_set_int32 (Ici* iciptr, const char* attr_name, OpT_Int32 value);
extern Compcode     op_ici_attr_set_int64 (Ici* iciptr, const char* attr_name, OpT_Int64 value);
extern Compcode     op_ici_attr_set_dbl (Ici* iciptr, const char* attr_name, double value);
extern Compcode     op_ici_attr_set_ptr (Ici* iciptr, const char* attr_name, void* value);
extern Compcode     op_ici_attr_set_str (Ici* iciptr, const char* attr_name, const char* value);
extern Compcode     op_ici_attr_get_int32 (const Ici* iciptr, const char* attr_name, OpT_Int32* value_ptr);
extern Compcode     op_ici_attr_get_int64 (const Ici* iciptr, const char* attr_name, OpT_Int64* value_ptr);
extern Compcode     op_ici_attr_get_dbl (const Ici* iciptr, const char* attr_name, double* value_ptr);
extern Compcode     op_ici_attr_get_ptr (const Ici* iciptr, const char* attr_name, void** value_ptr);
extern Compcode     op_ici_attr_get_str (const Ici* iciptr, const char* attr_name, char* value);
extern Boolean      op_ici_attr_exists (const Ici* iciptr, const char* attr_name);
extern Compcode     op_ici_format (const Ici* iciptr, char* format_name);
extern void         op_ici_print (const Ici* iciptr);
extern OpT_uInt64   op_ici_id (const Ici* iciptr);
extern Compcode     op_ici_format_print_proc_set (const char* format_name, const char* attr_name,
                                                  void* print_proc);

/* ---- op_stat_* ---- */
extern Stathandle   op_stat_reg (const char* stat_name, int index, int stat_mode);
extern Stathandle   op_stat_obj_reg (const char* stat_name, Objid objid, int index);
extern void         op_stat_write (Stathandle stathandle, double value);
extern void         op_stat_write_t (Stathandle stathandle, double value, double time);
extern void         op_stat_scalar_write (const char* stat_name, double value);
extern void         op_stat_annotate (Stathandle stathandle, const char* text);
extern Boolean      op_stat_valid (Stathandle stathandle);
extern double       op_stat_local_read (int instat_index);
extern Compcode     op_stat_rename (Stathandle stathandle, const char* display_name);
extern Compcode     op_stat_dim_size_get (const char* stat_name, int stat_mode, int* size_ptr);
extern Compcode     op_stat_obj_dim_size_get (const char* stat_name, Objid objid, int* size_ptr);

/* ---- op_sim_* ---- */
extern double       op_sim_time (void);
/* Counted over the whole reference with string literals and comments skipped: op_sim_end is
 * always called with exactly 4 arguments (741 sites), op_sim_message with 2 (37) and
 * op_sim_error with 3 (83). They are not variadic; op_prg_odb_print_* and
 * op_prg_log_entry_write are, and differently from each other -- see below. */
extern void         op_sim_end (const char* line1, const char* line2, const char* line3, const char* line4);
extern void         op_sim_message (const char* line1, const char* line2);
extern void         op_sim_error (int severity, const char* line1, const char* line2);
extern Boolean      op_sim_debug (void);
extern Boolean      op_sim_anim (void);
extern Boolean      op_sim_at_end (void);
extern double       op_sim_base_time_get (void);
extern Compcode     op_sim_info_get (int value_type, int info_type, void* value_ptr);

/* ---- op_prg_* ---- */
extern List*        op_prg_list_create (void);
extern void         op_prg_list_init (List* list_ptr);
extern int          op_prg_list_size (const List* list_ptr);
extern Compcode     op_prg_list_insert (List* list_ptr, void* element, int position);
extern void*        op_prg_list_access (const List* list_ptr, int position);
extern void*        op_prg_list_remove (List* list_ptr, int position);
extern void         op_prg_list_free (List* list_ptr);
extern Compcode     op_prg_list_insert_sorted (List* list_ptr, void* element, OpT_Compare_Proc cmp);
extern Compcode     op_prg_list_sort (List* list_ptr, OpT_Compare_Proc cmp);
extern int          op_prg_list_elem_find (const List* list_ptr, const void* element);
extern Compcode     op_prg_list_elems_copy (const List* from, List* to);
extern Compcode     op_prg_list_map (List* list_ptr, void* proc, void* arg);
extern void*        op_prg_mem_alloc (size_t size);
extern void*        op_prg_mem_realloc (void* ptr, size_t size);
extern void         op_prg_mem_free (void* ptr);
extern void         op_prg_mem_copy (void* dest, const void* src, size_t size);
extern void*        op_prg_mem_copy_create (const void* src, unsigned size);
extern List*        op_prg_str_decomp (const char* string, const char* delimiters);
extern Log_Handle   op_prg_log_handle_create (Log_Category category, const char* class_name,
                                              const char* subclass, int max_entries);
/* printf-style, NOT a line list: the 2-to-15 argument spread is a format string carrying %s and
 * %d followed by its arguments (isis/isis_notif_log_support.ex.c:149 is a 27-line format with two
 * %s). The two log procedures and the two odb procedures above therefore differ in kind, which
 * only the call sites say. */
extern void         op_prg_log_entry_write (Log_Handle handle, const char* format, ...);
extern void         op_prg_log_entry_write_t (Log_Handle handle, double time, const char* text);
extern void         op_prg_log_entry_write_options (Log_Handle handle, int options, const char* text, ...);
extern void         op_prg_log_handle_severity_set (Log_Handle handle, int severity);
extern void         op_prg_log_handle_destroy (Log_Handle handle);
/* A NIL-terminated list of lines: 2427 of the 2455 op_prg_odb_print_major calls end in OPC_NIL,
 * and the arity runs from 1 to 8. */
extern void         op_prg_odb_print_major (const char* line1, ...);
extern void         op_prg_odb_print_minor (const char* line1, ...);
extern Boolean      op_prg_odb_ltrace_active (const char* label);
extern Boolean      op_prg_odb_trace_active (void);
extern Boolean      op_prg_odb_pktrace_active (const Packet* pkptr);
extern void         op_prg_odb_bkpt (const char* label);
extern Compcode     op_prg_odb_command_register (const char* name, const char* help, void* proc);
extern Pmohandle    op_prg_pmo_define (const char* name, unsigned size, int capacity);
extern void*        op_prg_pmo_alloc (Pmohandle handle);
extern void         op_prg_pmo_dealloc (Pmohandle handle, void* ptr);
extern Pmohandle    op_prg_cmo_define (const char* name, unsigned size, int capacity);
extern void*        op_prg_cmo_alloc (Pmohandle handle);
extern void         op_prg_cmo_dealloc (Pmohandle handle, void* ptr);
extern List*        op_prg_gdf_read (const char* file_name);
extern Compcode     op_prg_insert_sorted (List* list_ptr, void* element, OpT_Compare_Proc cmp);
extern void         op_prg_mt_global_lock (void);
extern void         op_prg_mt_global_unlock (void);
extern void*        op_prg_mt_mutex_create (void);
extern void         op_prg_mt_mutex_lock (void* mutex);
extern void         op_prg_mt_mutex_unlock (void* mutex);
extern void*        op_prg_random_gen_create (OpT_Int32 seed);
extern OpT_Int32    op_prg_random_integer_gen (void* gen, OpT_Int32 limit);
extern double       op_prg_random_double_gen (void* gen);
extern char*        op_prg_string_copy (const char* string);
extern Boolean      op_prg_tfile_name_list_get (int type, const char* pattern, List* list_ptr);

/* ---- op_ima_* ---- */
extern Compcode     op_ima_obj_attr_get (Objid objid, const char* attr_name, void* value_ptr);
extern Compcode     op_ima_obj_attr_get_dbl (Objid objid, const char* attr_name, double* value_ptr);
extern Compcode     op_ima_obj_attr_get_int32 (Objid objid, const char* attr_name, OpT_Int32* value_ptr);
extern Compcode     op_ima_obj_attr_get_int64 (Objid objid, const char* attr_name, OpT_Int64* value_ptr);
extern Compcode     op_ima_obj_attr_get_str (Objid objid, const char* attr_name, int size, char* value);
extern Compcode     op_ima_obj_attr_get_objid (Objid objid, const char* attr_name, Objid* value_ptr);
extern Compcode     op_ima_obj_attr_get_toggle (Objid objid, const char* attr_name, Boolean* value_ptr);
extern Compcode     op_ima_obj_attr_set (Objid objid, const char* attr_name, ...);
extern Compcode     op_ima_obj_attr_set_dbl (Objid objid, const char* attr_name, double value);
extern Compcode     op_ima_obj_attr_set_int32 (Objid objid, const char* attr_name, OpT_Int32 value);
extern Compcode     op_ima_obj_attr_set_str (Objid objid, const char* attr_name, const char* value);
extern Boolean      op_ima_obj_attr_exists (Objid objid, const char* attr_name);
extern Compcode     op_ima_sim_attr_get (int value_type, const char* attr_name, void* value_ptr);
extern Compcode     op_ima_sim_attr_get_dbl (const char* attr_name, double* value_ptr);
extern Compcode     op_ima_sim_attr_get_int32 (const char* attr_name, OpT_Int32* value_ptr);
extern Compcode     op_ima_sim_attr_get_str (const char* attr_name, char* value);
extern Boolean      op_ima_sim_attr_exists (const char* attr_name);
extern Compcode     op_ima_obj_hname_get (Objid objid, char* name, int size);
extern Compcode     op_ima_obj_attr_get_color (Objid objid, int* color_ptr);
extern Compcode     op_ima_obj_pos_get (Objid objid, double* x_ptr, double* y_ptr, double* z_ptr);
extern Compcode     op_ima_obj_pos_notification_register (Objid objid, int options, void* proc, void* state);
extern Compcode     op_ima_obj_command (Objid objid, const char* command, void* arg);
extern Compcode     op_ima_obj_event_notify (Objid objid, int event_type, void* proc, void* state);
extern Compcode     op_ima_obj_state_get (Objid objid, int* state_ptr);
extern Compcode     op_ima_obj_state_set (Objid objid, int state);
extern Compcode     op_ima_obj_svar_get (Objid objid, const char* name, void** value_ptr);
extern Compcode     op_ima_obj_selfdesc_characteristic_get (Objid objid, int characteristic, void* value_ptr);

/* ---- op_id_* / op_topo_* ---- */
extern Objid        op_id_self (void);
extern Objid        op_id_parent (Objid objid);
extern int          op_id_to_type (Objid objid);
extern Objid        op_id_from_name (Objid parent_objid, int objtype, const char* name);
extern Boolean      op_id_check (Objid objid);
extern Objid        op_topo_parent (Objid objid);
extern Objid        op_topo_child (Objid parent_objid, int objtype, int index);
extern int          op_topo_child_count (Objid parent_objid, int objtype);
extern Objid        op_topo_assoc (Objid objid, int assoc, int objtype, int index);
extern int          op_topo_assoc_count (Objid objid, int assoc, int objtype);
extern Objid        op_topo_connect (Objid objid, Objid module_objid);
extern int          op_topo_connect_count (Objid objid);
extern Objid        op_topo_object (int objtype, int index);
extern int          op_topo_object_count (int objtype);

/* ---- op_pro_* ---- */
extern Prohandle    op_pro_create (const char* model_name, void* parmem);
extern Compcode     op_pro_invoke (Prohandle prohandle, void* argmem);
extern Compcode     op_pro_destroy (Prohandle prohandle);
extern Compcode     op_pro_destroy_options (Prohandle prohandle, int options);
extern Prohandle    op_pro_self (void);
extern OpT_Pro_Id   op_pro_id (Prohandle prohandle);
extern Prohandle    op_pro_parent (Prohandle prohandle);
extern Prohandle    op_pro_root (Prohandle prohandle);
extern Boolean      op_pro_valid (Prohandle prohandle);
extern Boolean      op_pro_equal (Prohandle a, Prohandle b);
extern Prohandle    op_pro_invoker (int* mode_ptr);
extern void*        op_pro_argmem_access (void);
extern void*        op_pro_parmem_access (void);
extern Compcode     op_pro_modmem_install (void* mem);
extern void*        op_pro_modmem_access (void);
extern Objid        op_pro_mod_objid (Prohandle prohandle);
extern Compcode     op_pro_tag_set (Prohandle prohandle, const char* tag);
extern Compcode     op_pro_svar_get (Prohandle prohandle, const char* name, void** value_ptr);

/* ---- op_dist_* ---- */
extern Distribution* op_dist_load (const char* name, double arg0, double arg1);
extern double       op_dist_outcome (Distribution* dist_ptr);
extern double       op_dist_uniform (double limit);
extern double       op_dist_exponential (double mean);
extern void         op_dist_unload (Distribution* dist_ptr);
extern double       op_dist_qwait_est (double arrival_rate, double service_rate);
extern double       op_dist_qwait_estimate (double arrival_rate, double service_rate);
extern void*        op_dist_qwait_gg1_handle_create (void);

/* ---- op_subq_* / op_q_* ---- */
extern int          op_subq_pk_insert (int subq_index, Packet* pkptr, int position);
extern Packet*      op_subq_pk_remove (int subq_index, int position);
extern Packet*      op_subq_pk_access (int subq_index, int position);
extern Boolean      op_subq_empty (int subq_index);
extern Compcode     op_subq_flush (int subq_index);
extern double       op_subq_stat (int subq_index, int stat);
extern Compcode     op_subq_priority_set (int subq_index, double priority);
extern Compcode     op_subq_sort (int subq_index, OpT_Compare_Proc cmp);
extern Boolean      op_q_empty (void);
extern Compcode     op_q_flush (void);
extern double       op_q_stat (int stat);
extern double       op_q_insert_time (const Packet* pkptr);
extern double       op_q_wait_time (const Packet* pkptr);

/* ---- families with no analogue in this product ----
 * Declared so that reference code mentioning them compiles; each definition in the shim aborts
 * with its own name when called, so a passing build is never mistaken for working behaviour.
 * Signatures are the observed arities; argument types are the best reading of the call sites. */
extern Sbhandle     op_sar_buf_create (int buf_type, int options);
extern void         op_sar_buf_destroy (Sbhandle buf);
extern Compcode     op_sar_buf_options_set (Sbhandle buf, int options);
extern OpT_Sar_Size op_sar_buf_size (Sbhandle buf);
extern Boolean      op_sar_pk_is_segment (const Packet* pkptr);
extern Compcode     op_sar_segbuf_pk_insert (Sbhandle buf, Packet* pkptr, int size);
extern Packet*      op_sar_srcbuf_seg_remove (Sbhandle buf, int size);
extern Packet*      op_sar_srcbuf_seg_access (Sbhandle buf, int size);
extern Compcode     op_sar_srcbuf_bits_flush (Sbhandle buf, int bits);
extern Compcode     op_sar_rsmbuf_seg_insert (Sbhandle buf, Packet* pkptr);
extern Packet*      op_sar_rsmbuf_pk_remove (Sbhandle buf);
extern int          op_sar_rsmbuf_pk_count (Sbhandle buf);
extern Compcode     op_sar_rsmbuf_pk_flush (Sbhandle buf);
extern int          op_anim_macro_create (const char* name);
extern void         op_anim_macro_close (int macro_id);
extern void*        op_apptrack_create (const char* dir, const char* base_name);
extern void         op_apptrack_destroy (void* handle);
extern Objid        op_radio_txch_rxgroup_get (Objid txch_objid, int index);
extern Compcode     op_radio_txch_rxgroup_set (Objid txch_objid, List* rxgroup);
extern void         op_rte_topo_print (void);
extern Compcode     op_tbl_modulation_get (const char* name, void* table);
extern double       op_tbl_pat_gain (void* pattern, double phi, double theta);
extern double       op_td_get_dbl (const Packet* pkptr, int index);
extern int          op_td_get_int (const Packet* pkptr, int index);
extern void         op_td_set_dbl (Packet* pkptr, int index, double value);
extern void         op_td_set_int (Packet* pkptr, int index, int value);

#if defined(__cplusplus)
}   /* extern "C" */
#endif

#endif /* NETLAB_OPNET_H_INCL_ */
