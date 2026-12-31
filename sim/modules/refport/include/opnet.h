/* opnet.h -- the reference kernel's own header, RECONSTRUCTED.
 *
 * PROVENANCE. Most of this file is NOT copied from OPNET Modeler. The extracted installation at
 * ~/opnet_std/std/ ships all 485 model headers but not the kernel's include tree, so every
 * .ex.c and .pr.c in it begins `#include <opnet.h>` against a file that is absent. The
 * declarations below were DERIVED FROM REFERENCE USAGE: the names, arities, argument order and
 * return-value conventions come from the 555 reference sources and 485 reference headers in that
 * installation (356 distinct op_* names, 222 distinct OPC_* constants). The names and the shapes
 * are therefore the reference's; the text is ours. Semantics live one layer down, in
 * netlab::process::kp, and are reached through the extern "C" shim in src/opnet_c_shim.cpp.
 *
 * SOME OF IT NOW IS copied, and those places are marked. The INSTALLED product on the Windows VM
 * does ship the kernel include tree, at C:\Program Files\OPNET\14.5.A\sys\include (199 headers,
 * copied to ~/opnet_std/kernel_include/ on 2026-12-20; see sim/tools/opnet/README.md). Every
 * declaration here that was replaced by the reference's own carries a comment naming the file and
 * line it came from, as sim/CONTRACT.md requires, and those comments are the list: the rest of
 * this header is still a reconstruction and still differs from the real one in places that are
 * recorded as ADAPTED.
 *
 * This header is a C surface. It must stay compilable by a C compiler: no C++ in it.
 */

#ifndef NETLAB_OPNET_H_INCL_
#define NETLAB_OPNET_H_INCL_

/* The reference's opnet.h pulls the C library in for its callers: 7 of the files that otherwise
 * compile here use sprintf, and 2 declare a FILE*, without including <stdio.h> themselves. That
 * is evidence about the real header, so these are not a convenience. <limits.h> is here for the
 * same reason and was found the same way: ip/ip_addr_v4.ex.c:494 compares against UINT_MAX and
 * includes stdlib, ctype, string and math but not limits. */
#include <inttypes.h>
#include <limits.h>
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
 * Objid is `int`, as the reference's own sys/include/p_objid_type.h:30-31 has it.
 * netlab::process::ObjId is std::uint32_t, which is the same 32 bits; the shim's
 * static_asserts pin the size and the two constants that must agree.
 * ---------------------------------------------------------------------------------------- */
typedef int             Objid;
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
typedef OpT_Int64       OpT_Packet_Size;   /* p_pk_base_type.h:32 */
typedef uint64_t        OpT_Packet_Id;
typedef int64_t         OpT_Pro_Id;
typedef OpT_Int64       OpT_Sar_Size;    /* p_sr_type.h:37 */
/* From the reference's own headers: p_an_type.h:24-25, p_sar_type.h:38, p_pk_type.h:79,
 * p_objtype_const.h:121, p_apptrack_type.h:23, p_radio_type.h:21. */
typedef int             Anmid;
typedef int             Andid;
typedef OpT_Sar_Size    SimT_Sar_Size;
/* The kernel's type is `void* (*) (void* org_ptr, size_t size)` (p_pk_type.h:79). The reference's
 * own copy procedures are NOT of that type on this host: oms_rr.ex.c:399 is
 * `(void*, unsigned)`, as are gna_apptrack_id_copy, wlan_pk_dhstruct_copy and tdma_pk_dhstruct_copy,
 * and sip_call_info_fdstruct_copy_proc takes no size at all. On the 32-bit host they were written
 * for `size_t` IS `unsigned`; here it is not, and with the prototype spelled out five reference
 * sources stop compiling (port_gap --mode syntax 475 -> 471, measured 2026-12-22). So in C the
 * parameter list is left open, which is what the reference's sources actually require of it.
 * Nothing calls through this type yet (finding K6); whatever does must know which of the three
 * shapes it was handed. */
#ifdef __cplusplus
typedef void*           (*SimT_Pk_Fd_Struct_Copy_Proc) (void* org_ptr, size_t size);
#else
/* An open parameter list is exactly what -Wstrict-prototypes exists to refuse, and it is meant
 * here; Clang has the warning on for this module's own C, GCC does not. */
#  if defined(__clang__)
#    pragma clang diagnostic push
#    pragma clang diagnostic ignored "-Wstrict-prototypes"
#  endif
typedef void*           (*SimT_Pk_Fd_Struct_Copy_Proc) ();
#  if defined(__clang__)
#    pragma clang diagnostic pop
#  endif
#endif
typedef struct SimT_Apptrack_State* Apptrackhandle;
typedef void*           Modulation_Handle;
typedef void*           Pattern_Handle;
typedef void            (*SimT_Pk_Fd_Struct_Dealloc_Proc) (void* ptr);
/* OPC_OBJTYPE_* are #defines above rather than enumerators, so the reference's enum tag is an
 * int here. The two sources that name it only pass and compare the OPC_OBJTYPE_* values. */
typedef int             OpT_Obj_Type;
typedef enum OpT_Anim_Modtype {
    OPC_ANIM_MODTYPE_NONE    = -2,
    OPC_ANIM_MODTYPE_NETWORK = 0,
    OPC_ANIM_MODTYPE_NODE    = 1,
    OPC_ANIM_MODTYPE_PROCESS = 2
} OpT_Anim_Modtype;

/* The reference's own printf conversions for the widened types. sys/include/vos.h:1172-1191
 * selects them per host: on a 64-bit host where VosT_Int64 is int64_t it defines VOSC_INT64_FMT
 * "%ld" and VOSC_INT64_PREFIX "l", and only on the LLP64 hosts "%lld"/"ll"; p_pk_base_type.h:38
 * builds OPC_PACKET_ID_FMT from that prefix. Hardcoding "%lld" here was wrong for this host --
 * OpT_Int64 is int64_t, which is `long` under LP64 -- and cost 69 -Wformat= diagnostics and
 * undefined behaviour at every one of the 142 OPC_INT64_FMT call sites. PRId64/PRIu64 express the
 * same per-host selection the reference makes by hand. */
#define OPC_INT64_FMT           "%" PRId64
#define OPC_UINT64_FMT          "%" PRIu64
#define OPC_PACKET_ID_FMT       "%" PRIu64
#define OPC_PACKET_SIZE_FMT     OPC_INT64_FMT   /* p_pk_base_type.h:36 -- a size is an int64 */
#define OPC_SAR_SIZE_FMT        OPC_INT64_FMT   /* p_sr_type.h:41 */

/* Virtual-OS layer. In C this is the reference's own vos.h, under ref/include/; it replaced nine
 * hand-written lines here, four of which were wrong -- VosT_Obtype is VosT_Poolmem_Class_Desc* and
 * not void*, VosT_Ll_Desc is a struct with members and not opaque, VOSC_STR_LEN is 512 where the
 * corpus bounds it only from below, and VOSC_NIL is an integer zero (corrected separately).
 *
 * It is C-only, and that is forced rather than chosen: vos.h:1771 declares `operator new` with a
 * dynamic exception specification, which C++17 removed, and the only #if reaching it tests
 * defined (__GNUC__), so it cannot be switched off. Every C++ translation unit that includes this
 * header -- the four in src/ -- would fail there. Those keep the three declarations below, which
 * restate vos.h's types rather than differ from them; C permits the duplicate typedef, and the
 * reference C and our C++ therefore agree on the type at the shim boundary.
 *
 * VOSD_NO_FIN is the reference's own optimised-kernel mode. Under it vos.h's FIN expands to
 * FIN_PREAMBLE_DEC FIN_PREAMBLE_CODE and FOUT/FRET to a braced return -- which is what this
 * header had already reconstructed from the call sites. It is set here so that vos.h supplies the
 * FIN family and this header does not define it twice.
 *
 * vos.h:31 is an #error without a host macro; sim/modules/refport/CMakeLists.txt sets it. */
#if defined(__cplusplus)
typedef struct VosT_Poolmem_Class_Desc  VosT_Poolmem_Class_Desc;
typedef VosT_Poolmem_Class_Desc*        VosT_Obtype;
typedef void*           VosT_Address;
typedef int64_t         VosT_Int64;
typedef uint64_t        VosT_uInt64;
typedef void*           VosT_Ll_Elemptr;
typedef struct VosT_Ll_Cell {
    struct VosT_Ll_Cell*    _op_next;
    struct VosT_Ll_Cell*    _op_prev;
    VosT_Ll_Elemptr         _op_elem_ptr;
} VosT_Ll_Cell;
typedef struct VosT_Ll_Desc {
    int                     _op_size;
    VosT_Ll_Cell*           _op_head_ptr;
    VosT_Ll_Cell*           _op_tail_ptr;
    VosT_Ll_Cell*           _op_current_ptr;
    int                     _op_current_pos;
    int                     _op_status;
} VosT_Ll_Desc;
#else
#define VOSD_NO_FIN
#include <vos.h>
#endif
typedef void*           VosT_Fun;

/* Segmentation-and-reassembly buffer handle: what op_sar_buf_create returns, held by value in
 * state variables (79 occurrences, e.g. ethernet/ethernet_mac_v2.pr.c:231). */
typedef void*           Sbhandle;

/* One range of bits of one packet, as a SAR segment carries it. Opaque, as in the kernel:
 * kernel_include/p_sr_type.h:33 is `typedef struct SimT_Sar_Bitrange Sar_Bitrange;` and no kernel
 * header defines the struct. The property names are p_sr_type.h:45-54, copied in the kernel's
 * order (PROVENANCE: the reference installation's kernel header; not our work). */
typedef struct SimT_Sar_Bitrange	Sar_Bitrange;
typedef enum
	{
		OPC_SAR_BITRANGE_PROPERTY_LABEL,
		OPC_SAR_BITRANGE_PROPERTY_STARTBIT,
		OPC_SAR_BITRANGE_PROPERTY_COUNT,
		OPC_SAR_BITRANGE_PROPERTY_PKSIZE,
		OPC_SAR_BITRANGE_PROPERTY_STARTBIT_INT64,
		OPC_SAR_BITRANGE_PROPERTY_COUNT_INT64,
		OPC_SAR_BITRANGE_PROPERTY_PKSIZE_INT64,
		OPC_SAR_BITRANGE_PROPERTY_LABEL_INT64
	} Sar_Bitrange_Info_Property;

/* Log categories, in the kernel's order: kernel_include/p_prg_type.h:46-53. Lowlevel and Results
 * were the other way round here until 2026-12-22 (finding K57) and Unknown was missing. */
typedef enum {
    OpC_Log_Category_Configuration = 0,
    OpC_Log_Category_Protocol = 1,
    OpC_Log_Category_Lowlevel = 2,
    OpC_Log_Category_Results = 3,
    OpC_Log_Category_Unknown = 4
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
typedef struct Distribution     Distribution;
typedef struct Subqueue         Subqueue;

/* ------------------------------------------------------------------------------------------
 * List is NOT opaque, and it is NOT the kernel's own type: it is the prg library's PrgT_List.
 *
 * Both halves of that are measured. It cannot be opaque because reference model structs embed a
 * List BY VALUE -- include/ip_qos_support.h declares ten such members, include/oms_bgutil.h five,
 * include/oms_qm.h and include/ams_interfaces_v2.h one each -- and with an incomplete type the
 * corpus produces 7104 "field has incomplete type" diagnostics across about 380 of the 555
 * sources, which was the single largest remaining obstacle once the prg headers existed.
 *
 * It is the same type as PrgT_List because reference code passes one list to BOTH families
 * without a cast. ip/ip_acl_support.ex.c:2793-2816 is the whole argument in four lines: it
 * declares `List* key_lptr`, assigns it from prg_string_hash_table_keys_get, measures it with
 * op_prg_list_size, sorts it with prg_list_sort and empties it with op_prg_list_remove. A
 * reference .pr.c does the same the other way round (manet/aodv_rte.pr.c:2993-3050: a `List*`
 * filled by a model procedure, sized with op_prg_list_size, cleared with prg_list_clear).
 *
 * prg_types.h is included for the layout rather than the layout being restated here, and it is
 * included at the TOP because it depends on nothing: unlike the rest of the prg library it needs
 * no kernel type, which is also why the rest of it comes in at the bottom of this file instead.
 * ---------------------------------------------------------------------------------------- */
#include <prg_types.h>
typedef PrgT_List               List;
/* p_prg_type.h:36-37 -- the opnet-side names for the two list callbacks. servers/
 * server_import.ex.c casts to List_Compare_Proc at :595, :696 and :760; without the typedef the
 * cast does not parse and the call appears to take two arguments instead of five. */
typedef PrgT_List_Compare_Proc  List_Compare_Proc;
typedef PrgT_List_Map_Proc      List_Map_Proc;

/* Kernel handles the model code holds BY VALUE, as state variables and struct members. Their
 * layouts mirror the C++ ones one-for-one and the shim static_asserts that; see
 * src/opnet_c_shim.cpp. */
typedef struct {
    unsigned int    module;
    unsigned int    index;
    unsigned int    gen;
} Stathandle;

/* REFUSED, not missing. p_pro_type.h:22-30 gives the reference's Prohandle two members,
 * `VosT_Address process_desc_ptr` and `int process_id`, and this has our own three identity words
 * instead. Do not add the reference's names here.
 *
 * It looks closeable and it is not. ip/ip_rte_distrib_cpu.pr.c:432-433 is the ONLY source in all
 * 555 that names either field, and it only COMPARES them, so no pointer is ever dereferenced and
 * the names could be aliased over these words with a union. Probed on 2026-12-21: such a union
 * compiles and keeps sizeof 12 / alignof 4, so the layout static_assert in src/opnet_c_shim.cpp
 * still passes. It is wrong anyway. Identity here is (module, slot, gen) and the reference's test
 * reads two fields, so two handles differing only in `gen` -- a restarted process and the one it
 * replaced -- compare EQUAL under that test and unequal under ours. The file's whole job is
 * deciding whether a packet arrived from its own parent process.
 *
 * So the cost of refusing is one .pr.c, and the cost of accepting is a process-identity test that
 * compiles, passes, and quietly answers wrongly. Closing it properly means giving
 * netlab::process::ProHandle the reference's own two members, not aliasing ours. */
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
/* p_ev_const.h:43 spells it { OPC_EV_ID_INVALID, OPC_NIL }; here the all-zero blob, which the shim
 * reads as the default handle, naming no event (wlan_mac.pr.c:883 initialises a local with it). */
#define OPC_EV_HANDLE_INVALID   { { { 0 } } }

/* Log_Handle, Pmohandle and Cmohandle are value types in reference code too, but ours own
 * std::strings, so the C side carries an id into a registry the shim keeps. ADAPTED.
 *
 * Cmohandle was missing until the prg library was written. It is a kernel type, not a prg one:
 * ip/ip_addr_v4.ex.c:211 assigns prg_cmo_define's result to one and the same file's :159-162
 * assign prg_pmo_define's results to `Pmohandle`, so the two memory families share their handle
 * types with the kernel across the prg boundary. 57 occurrences in the reference. */
typedef struct { unsigned int id; } Log_Handle;

/* Pmohandle and Cmohandle are POINTER types, which is forced by usage and not chosen. Across the
 * corpus a Pmohandle is initialised from five different spellings of a null pointer -- 32 sites
 * use OPC_PMO_INVALID, 15 OPC_NIL, 6 PRGC_NIL, 5 NULL, 2 VOSC_NIL -- and compared back against
 * OPC_PMO_INVALID with == (servers/server_support.ex.c:1632). All five are interchangeable only
 * if the type is a pointer and OPC_PMO_INVALID is a null pointer constant, which it therefore is;
 * it was (-1) here until the corpus was compiled and 12 reference sources failed with "invalid
 * initializer". */
typedef void*   Pmohandle;
typedef void*   Cmohandle;

/* ------------------------------------------------------------------------------------------
 * Names the first cut of this header missed, each found by compiling the corpus against it and
 * counting what was still undeclared. The occurrence figure after each is how many of the 555
 * reference sources could not compile without it.
 * ---------------------------------------------------------------------------------------- */

/* The simulation kernel's own spelling of a packet id, and its printf conversion. It is the same
 * type as OpT_Packet_Id: include/ip_notif_log_support.h:88 declares
 * `ipnl_protwarn_pkformat (SimT_Pk_Id, SimT_Pk_Id, const char*)` and its callers pass
 * op_pk_id's result straight in. 2091 diagnostics, from that one header. */
typedef OpT_Packet_Id   SimT_Pk_Id;
#define SIMC_PK_ID_FMT          OPC_PACKET_ID_FMT

/* OpT_Boolean is Boolean under the OpT_ naming the widened types use; 609 diagnostics. */
typedef Boolean         OpT_Boolean;
typedef int             Anvid;                                  /* animation value id */
typedef int             Vartype;                                /* ODB variable kind */
typedef int             SimT_Stat_Scope;
typedef int             OpT_Sim_Selfdesc_Characteristic_Type;
/* Two parameters: sys/include/irpt_prim_prototypes.h:34 is
 * `typedef void (*SimT_Intrpt_Callback) (void * state_ptr, int code);`. With one, every reference
 * procedure handed to a scheduled call (utilities/oms/oms_resource_support.ex.c:625) is an
 * incompatible pointer type. */
typedef void            (*SimT_Intrpt_Callback) (void* state_ptr, int code);

/* The routing-topology map pnni/pnni_rte_support.ex.c:39 keeps a `static Topology*` of. */
typedef struct Topology         Topology;

/* The queue-wait estimator's state, taken from the reference's own sys/include/p_dist_type.h:31-71
 * in place of the nine-member reconstruction that stood here: three DISTINCT callback signatures
 * rather than one OpT_Qwait_Work_Proc, the real member order, and the status enumerators' real
 * values (77777/88888/99999, not 0/1). The single callback type made
 * utilities/oms/oms_bkg_util.ex.c:366-367 three incompatible-pointer errors. The three procedures
 * that take it are still abort stubs in the shim, so the layout is for compiling, not computing. */
typedef double  (*SimT_Qwait_Job_Work_Proc) (void* job_work_proc_state, double start_service_time);
typedef double  (*SimT_Qwait_Job_Inter_Arrvl_Proc) (void* job_inter_arrvl_proc_state,
                                                    double est_job_arrival_rate,
                                                    double last_job_arrival_time);
typedef double  (*SimT_Qwait_Long_Interval_Work_Proc) (void* job_work_proc_state, double start_time,
                                                       double end_time, double work_in_q);
typedef SimT_Qwait_Job_Work_Proc            Qw_job_procedure;
typedef SimT_Qwait_Job_Inter_Arrvl_Proc     Qw_job_inter_arrvl_procedure;
typedef SimT_Qwait_Long_Interval_Work_Proc  Qw_interval_procedure;
typedef enum SimT_Qwait_Handle_Status {
    SIMC_DIST_QWAIT_HANDLE_INVALID  = 77777,
    SIMC_DIST_QWAIT_HANDLE_NEW      = 88888,
    SIMC_DIST_QWAIT_HANDLE_USED     = 99999
} SimT_Qwait_Handle_Status;
typedef struct SimT_Qwait_Handle {
    double                                  est_start_time;
    double                                  residual_work_in_q;
    double                                  prev_est_end_time;
    SimT_Qwait_Job_Work_Proc                est_job_work_proc;
    SimT_Qwait_Job_Inter_Arrvl_Proc         est_job_inter_arrvl_proc;
    SimT_Qwait_Long_Interval_Work_Proc      long_interval_work_proc;
    int                                     long_interval_ia_num;
    int                                     long_interval_single_job_num;
    SimT_Qwait_Handle_Status                status;
} SimT_Qwait_Handle;
typedef SimT_Qwait_Handle Qwhandle;

/* Callback shapes used by the field setters that take copy/destroy procedures. */
typedef void*   (*OpT_Field_Copy_Proc)    (void* field_ptr, unsigned size);
typedef void    (*OpT_Field_Destroy_Proc) (void* field_ptr);
typedef void    (*OpT_Field_Print_Proc)   (void* field_ptr);
/* Two parameters, not one: every reference procedure passed to op_intrpt_schedule_call is a
 * `void (*) (void*, int)` -- the state pointer and the interrupt code
 * (utilities/oms/oms_qm.ex.c:744, oms_log_support.ex.c:100, oms_failrec_support.ex.c:284). */
typedef void    (*OpT_Sched_Call_Proc)    (void* state_ptr, int code);
typedef int     (*OpT_Compare_Proc)       (const void* a, const void* b);

/* ------------------------------------------------------------------------------------------
 * Constants. Every name below occurs in the reference sources; the counts in the comments are
 * occurrences across the 1040 reference files studied.
 * ---------------------------------------------------------------------------------------- */
/* OPC_NIL and OPC_EOL: taken from the reference's own sys/include/vos.h:356-369 and
 * p_kp_const.h:25-28 (OPC_NIL is VOSC_NIL, OPC_EOL is VOSC_EOL). VOSC_NIL is an INTEGER zero,
 * 0LL on a 64-bit host, not a void pointer -- the comment in vos.h says why: "sizeof VOSC_NIL
 * vararg argument must match the size of pointer". It was ((void*) 0) here, which is what made
 * `Objid x = OPC_NIL;` (applications/gna_custom_attr_support.ex.c:56) a -Wint-conversion error.
 * VOSC_EOL is (void*) -1, not (void*) 0; the reference's 56 OPC_EOL call sites pass it as a
 * variadic terminator, where the two values are not interchangeable. */
#define OPC_NIL                 (0LL)
#define OPC_TRUE                1
#define OPC_FALSE               0
#define OPC_EOL                 ((void*) (unsigned long) -1)

/* Doubles. The reference's sentinels are the exact values +-1e100, not the IEEE infinities;
 * netlab::process::kInfiniteDouble / kDisabledDouble are the same two values. */
#define OPC_DBL_INFINITY        1e100
#define OPC_DBL_NEG_INFINITY    (-2.0E100)
#define OPC_DBL_INVALID         (3 * 1.0E100)
#define OPC_DBL_UNDEF           (2 * 1.0E100)
#define OPC_INFINITY            OPC_DBL_INFINITY
/* What op_ev_time answers for a handle that names no event: kernel_include/p_ev_const.h:36,
 * (-VOSC_DBL_INFINITY), and vos.h:261,351 make that -1e100. Not OPC_DBL_NEG_INFINITY, which is
 * -2e100. Added for fddi/fddi_mac_v4.pr.m, whose fddi_tk_block compares against it. */
#define OPC_TIME_INVALID        (-OPC_DBL_INFINITY)

#define OPC_INT_INFINITY        2147483647
/* p_attr_const.h:25: a double attribute's "disabled" value (wlan_mac.pr.c:1612 compares a
 * statistic wire's threshold with it). */
#define OPC_BOOLDBL_DISABLED    (-OPC_DBL_INFINITY)
#define OPC_INT_INVALID         (-2147483645)
#define OPC_INT_UNDEF           2147483646
#define OPC_INT64_MIN           (-9223372036854775807LL - 1)
#define OPC_UINT64_INVALID      0xFFFFFFFFFFFFFFFFULL

/* The reference's own sys/include/p_objid_const.h:23-26 gives four distinct values:
 * OPC_OBJID_INVALID -VOS_INT_INFINITY, OPC_OBJID_UNIVERSAL -1, OPC_OBJID_KERNEL -2 and
 * OPC_OBJID_NULL -3, and all four are now the reference's. VOS_INT_INFINITY is vos.h:265's
 * 0x7FFFFFFF, so INVALID is -2147483647.
 *
 * INVALID used to be 0xFFFFFFFF here, to match netlab::process::kInvalidObjId, and that made it
 * equal to OPC_OBJID_UNIVERSAL -- the same collapse that, one constant over, turned
 * `case OPC_OBJID_NULL: case OPC_OBJID_INVALID:` (atm/ams_support_v2.ex.c:985-987) into a
 * duplicate case value. kInvalidObjId took the reference's value instead. */
#define OPC_OBJID_INVALID       ((Objid) -2147483647)
#define OPC_OBJID_UNIVERSAL     ((Objid) -1)
#define OPC_OBJID_KERNEL        ((Objid) -2)
#define OPC_OBJID_NULL          ((Objid) -3)

/* SUCCESS is -1 and FAILURE is 0, as kernel_include/p_kp_type.h:25-30 has them:
 *     typedef enum Compcode { OPC_COMPCODE_SUCCESS = -1, OPC_COMPCODE_FAILURE = 0 } Compcode;
 * They were 0 and 1 here until 2026-12-22 -- values of ours, and INVERTED IN TRUTH VALUE. The
 * reference tests a completion code as a condition wherever it likes, and each such site ran the
 * wrong arm: utilities/oms/oms_resource_support.ex.c:213-220 assigns oms_pr_process_discover's
 * result to a Boolean and takes "no resource of that type on this node" when one WAS found, which
 * is how this was caught. Finding K55 has the count of such sites in the files already ported. */
#define OPC_COMPCODE_SUCCESS    (-1)
#define OPC_COMPCODE_FAILURE    0

#define OPC_BOOLINT_DISABLED    0
#define OPC_BOOLINT_ENABLED     1
#define OPC_COND_DISABLED       0
#define OPC_COND_ENABLED        1

/* List positions. */
#define OPC_LISTPOS_HEAD        -2
#define OPC_LISTPOS_TAIL        -1

/* Queue positions / insertion results / queue statistics. */
#define OPC_QPOS_HEAD           -2
#define OPC_QPOS_TAIL           -1
#define OPC_QPOS_PRIO           (-3)
#define OPC_QINS_OK             0
#define OPC_QINS_FAIL           1
/* p_q_const.h:79-92, all eight and the two bounds. This list had seven names the kernel does not
 * have (PKSIZE_MAX, BITSIZE_MAX, PKSIZE_AVG, BITSIZE_AVG, UNDERFLOWS, DELAY_MAX, UTIL); no
 * reference source can name them, and with the kernel's numbers adopted they would have aliased
 * the real ones (finding K57). */
#define OPC_QSTAT_MAX           7
#define OPC_QSTAT_MIN           0
#define OPC_SUBQSTAT_MAX        7
#define OPC_SUBQSTAT_MIN        0
#define OPC_QSTAT_IN_PKSIZE     1
#define OPC_QSTAT_IN_BITSIZE    4
#define OPC_QSTAT_PKSIZE        0
#define OPC_QSTAT_BITSIZE       3
#define OPC_QSTAT_OVERFLOWS     7
#define OPC_QSTAT_DELAY         6
#define OPC_QSTAT_FREE_PKSIZE   2
#define OPC_QSTAT_FREE_BITSIZE  5

/* Interrupt types, with the kernel's numbers: kernel_include/p_irpt_const.h:22-45, and :55 for
 * INVALID, which is -VOSC_INT_INFINITY and not a member of the enumeration.
 *
 * Until 2026-12-22 these were 0..13 in an order of our own, chosen to equal
 * netlab::process::IntrptType so that the shim could cast one to the other. Every one of the
 * fourteen differed from the reference (finding K57). A model that only compares
 * op_intrpt_type() against the symbol cannot tell; one that prints the number, indexes with it
 * or orders two of them can, and OPC_INTRPT_INVALID being 0 made it equal to the reference's
 * OPC_INTRPT_RECOVER. The shim now translates in both directions (c_intrpt / k_intrpt in
 * src/opnet_c_shim.cpp) and casts nothing. The six kinds this product never raises are listed so
 * that a model naming one compiles; k_intrpt refuses them. */
#define OPC_INTRPT_RECOVER              0
#define OPC_INTRPT_FAIL                 1
#define OPC_INTRPT_PROCEDURE            2
#define OPC_INTRPT_SELF                 3
#define OPC_INTRPT_STRM                 4
#define OPC_INTRPT_REGULAR              5
#define OPC_INTRPT_STAT                 6
#define OPC_INTRPT_REMOTE               7
#define OPC_INTRPT_BEGSIM               8
#define OPC_INTRPT_ENDSIM               9
#define OPC_INTRPT_ESYS_DIRECT          10
#define OPC_INTRPT_ACCESS               11
#define OPC_INTRPT_MCAST                12
#define OPC_INTRPT_PROCESS              13
#define OPC_INTRPT_ESYS_INTERFACE       14
#define OPC_INTRPT_ESYS_INTERFACE_EXT   15
#define OPC_INTRPT_REMOTE_START_RCV     16
#define OPC_INTRPT_REMOTE_END_RCV       17
#define OPC_INTRPT_REMOTE_START_XMT     18
#define OPC_INTRPT_SELF_END_XMT         19
#define OPC_INTRPT_INVALID              (-2147483647)
/* `failure intrpts` / `recovery intrpts` scope, and the end-of-simulation time marker that
 * op_intrpt_schedule_call takes in place of a time (52 call sites).
 *
 * The marker is -1, as kernel_include/p_irpt_const.h:52 defines it. It was OPC_DBL_INFINITY here
 * until 2026-12-22, a value of ours, and nothing on our side looked for either: the shim's
 * op_intrpt_schedule_call converted the "time" to picoseconds and asked for an event then, which
 * the process module refused as "interrupt scheduled in the past" -- so every one of the six
 * sites already ported (apptrack_support.ex.c:119, oms_ot_support.ex.c:131, tr_mac_op_v2.pr.c:3257
 * among them) logged an error and its end-of-simulation procedure NEVER RAN. Finding K54.
 * oms_ot_support.ex.c:444 also stores the marker in a double and :399/:408 compare a list of
 * times against OPC_DBL_INFINITY, so the two values are distinct in the reference too. */
#define OPC_INTRPT_LOCAL_ONLY       1    /* p_irpt_const.h: 1 and 2; 0 and 1 here until K57 */
#define OPC_INTRPT_NETWORK_WIDE     2
#define OPC_INTRPT_SCHED_CALL_ENDSIM    -1

#define OPC_PROINV_INDIRECT     1
#define OPC_PROINV_DIRECT       0
#define OPC_PROINV_ERROR        -1
#define OPC_PRO_DESTROY_OPT_NONE    0
#define OPC_PRO_ID_INVALID      (-1)

/* Topology associations and object types. The model library writes NDFIX where the kernel's own
 * name list has NODE_FIX; both are the same fixed node. */
#define OPC_TOPO_ASSOC_IN       0
#define OPC_TOPO_ASSOC_OUT      1
#define OPC_TOPO_ASSOC_THROUGH  2

#define OPC_OBJTYPE_INVALID     2147483647
#define OPC_OBJTYPE_NDFIX       3
#define OPC_OBJTYPE_NODE_FIX    3
#define OPC_OBJTYPE_PROC        13
#define OPC_OBJTYPE_QUEUE       14
#define OPC_OBJTYPE_STRM        24
#define OPC_OBJTYPE_STATWIRE    25
#define OPC_OBJTYPE_SUBQ        26
#define OPC_OBJTYPE_GENERIC     45
#define OPC_OBJTYPE_NDMOB       4
#define OPC_OBJTYPE_NODE_MOB    4
#define OPC_OBJTYPE_NDSAT       5
#define OPC_OBJTYPE_NODE_SAT    5
#define OPC_OBJTYPE_SUBNET_FIX  0
#define OPC_OBJTYPE_SUBNET_MOB  1
#define OPC_OBJTYPE_SUBNET_SAT  2
#define OPC_OBJTYPE_LKSIMP      6
#define OPC_OBJTYPE_LKDUP       7
#define OPC_OBJTYPE_LKBUS       8
#define OPC_OBJTYPE_LKTAP       9
#define OPC_OBJTYPE_PTTX        17
#define OPC_OBJTYPE_PTRX        18
#define OPC_OBJTYPE_PTTXCH      28
#define OPC_OBJTYPE_PTRXCH      27
#define OPC_OBJTYPE_RATX        21
#define OPC_OBJTYPE_RARX        22
#define OPC_OBJTYPE_RATXCH      32
#define OPC_OBJTYPE_RARXCH      31
#define OPC_OBJTYPE_BUTX        19
#define OPC_OBJTYPE_BURX        20
#define OPC_OBJTYPE_BUTXCH      30
#define OPC_OBJTYPE_BURXCH      29
#define OPC_OBJTYPE_ANT         23
#define OPC_OBJTYPE_COMP        44
#define OPC_OBJTYPE_PATH        10
#define OPC_OBJTYPE_DEMAND_FLOW 12
#define OPC_OBJTYPE_DEMAND_CONN 11
#define OPC_OBJTYPE_WDOMAIN     48
/* Traffic generators: the reference has them, this product does not model them as objects. */
#define OPC_OBJTYPE_CGEN        16
#define OPC_OBJTYPE_IGEN        15
/* The 2.3-era spellings, kernel_include/p_objtype_const.h:104-119, each the same number as the
 * name it stands for. jammers/jam_sweep_proc.pr.c:183 writes OPC_OBJTYPE_RA_TX_CH. */
#define OPC_OBJTYPE_NODE_FIXED  OPC_OBJTYPE_NODE_FIX
#define OPC_OBJTYPE_NODE_MOBILE OPC_OBJTYPE_NODE_MOB
#define OPC_OBJTYPE_PT_LINK     OPC_OBJTYPE_LKSIMP
#define OPC_OBJTYPE_BUS_LINK    OPC_OBJTYPE_LKBUS
#define OPC_OBJTYPE_TAP         OPC_OBJTYPE_LKTAP
#define OPC_OBJTYPE_PT_RX       OPC_OBJTYPE_PTRX
#define OPC_OBJTYPE_PT_TX       OPC_OBJTYPE_PTTX
#define OPC_OBJTYPE_BU_RX       OPC_OBJTYPE_BURX
#define OPC_OBJTYPE_BU_TX       OPC_OBJTYPE_BUTX
#define OPC_OBJTYPE_RA_RX       OPC_OBJTYPE_RARX
#define OPC_OBJTYPE_RA_TX       OPC_OBJTYPE_RATX
#define OPC_OBJTYPE_PT_RX_CH    OPC_OBJTYPE_PTRXCH
#define OPC_OBJTYPE_PT_TX_CH    OPC_OBJTYPE_PTTXCH
#define OPC_OBJTYPE_BU_RX_CH    OPC_OBJTYPE_BURXCH
#define OPC_OBJTYPE_BU_TX_CH    OPC_OBJTYPE_BUTXCH
#define OPC_OBJTYPE_RA_RX_CH    OPC_OBJTYPE_RARXCH
#define OPC_OBJTYPE_RA_TX_CH    OPC_OBJTYPE_RATXCH

/* Object META types. The kernel numbers them straight after the last object type
 * (kernel_include/p_obj_mtype_const.h:29-39, `OPC_OBJTYPE_COUNT + n`) and so do we: each is the
 * value of the netlab::process::ObjType::Meta* it means, asserted in opnet_c_shim.cpp. Until
 * finding K48 these were bit masks handed to the KP layer as TYPES, and six of them were the
 * number of an unrelated object type -- LINK was a node, MODULE a queue, NODE the network. */
#define OPC_OBJMTYPE_SITE       49
#define OPC_OBJMTYPE_NODE       50
#define OPC_OBJMTYPE_LINK       51
#define OPC_OBJMTYPE_MODULE     52
#define OPC_OBJMTYPE_QPS        53
#define OPC_OBJMTYPE_XMIT       54
#define OPC_OBJMTYPE_RECV       55
#define OPC_OBJMTYPE_CONN       56
#define OPC_OBJMTYPE_SUBNET     57
#define OPC_OBJMTYPE_DEMAND     58
#define OPC_OBJMTYPE_ALL        59

/* Attribute (model-interface) value types. */
#define OPC_IMA_INTEGER         0
#define OPC_IMA_DOUBLE          1
#define OPC_IMA_STRING          2
#define OPC_IMA_TOGGLE          3
/* kernel_include/p_ima_const.h:31-33, the options of op_ima_obj_pos_notification_register, which
 * refuses here whatever it is passed (src/opnet_c_shim.cpp). */
#define OPC_IMA_NOTIFY_NO_OPTS              0
#define OPC_IMA_NOTIFY_ONLY_WHEN_CHANGED    1
#define OPC_IMA_PTTXCH_EVENT_PK_DEQUEUE     0
#define OPC_SELFDESC_CHARACTERISTIC_CONTAINS 3
#define OPC_STRING              OPC_IMA_STRING
/* The kernel's own names for the value types, kernel_include/p_kp_type.h:56-59; the OPC_IMA_ ones
 * above are the same numbers under p_ima_const.h:25-28. utilities/oms/oms_sim_stat_collect.pr.c:168
 * asks op_sim_info_get for OPC_DOUBLE. */
#define OPC_INTEGER             OPC_IMA_INTEGER
#define OPC_DOUBLE              OPC_IMA_DOUBLE
#define OPC_TOGGLE              OPC_IMA_TOGGLE

/* Statistic registration. */
#define OPC_STAT_LOCAL          0
#define OPC_STAT_GLOBAL         1
#define OPC_STAT_INDEX_NONE     (-1)

/* Packet fields. */
#define OPC_FIELD_TYPE_UNSPEC   0x0FFFFFF
#define OPC_FIELD_TYPE_INTEGER  0
#define OPC_FIELD_TYPE_DOUBLE   1
#define OPC_FIELD_TYPE_STRUCT   2
#define OPC_FIELD_TYPE_PACKET   4
#define OPC_FIELD_TYPE_PACKET_ID 6
/* p_pk_const.h:25-33. INTEGER64 and OBJID stood here; the kernel's names are INT64 and OBJECT_ID
 * and their numbers are not the ones those two had (finding K57). */
#define OPC_FIELD_TYPE_FLOATING_POINT 1
#define OPC_FIELD_TYPE_INFO     3
#define OPC_FIELD_TYPE_INT64    5
#define OPC_FIELD_TYPE_OBJECT_ID 7
#define OPC_FIELD_TYPE_COUNT    8
#define OPC_FIELD_INDEX_INVALID (-2147483647)
#define OPC_FIELD_SIZE_INVALID  ((OpT_Packet_Size) 0x7FFFFFFFFFFFFFFDLL)
#define OPC_FIELD_SIZE_UNCHANGED ((OpT_Packet_Size) 0x7FFFFFFFFFFFFFFELL)

/* Streams. */
#define OPC_STRM_INVALID        (-2147483647)
#define OPC_STRM_ALL            -1
#define OPC_PORT_TYPE_STRM      0    /* p_objtype_const.h:132-133 */
#define OPC_PORT_TYPE_STAT      1

/* Simulation errors and messages. */
#define OPC_SIM_ERROR_ABORT         1
#define OPC_SIM_ERROR_WARNING       3
#define OPC_SIM_ERROR_RECOVER       2
#define OPC_SIM_ERROR_DIAGNOSTIC    4
/* kernel_include/sim_prim_prototypes.h:27-37, SimT_Info_Type. What op_sim_info_get answers for
 * each is in src/opnet_c_shim.cpp. */
#define OPC_SIM_INFO_ELAPSED_TIME       1   /* sim_prim_prototypes.h:29 */
#define OPC_SIM_INFO_EXECUTED_EVENTS    2   /* sim_prim_prototypes.h:30 */
#define OPC_SIM_INFO_OPNET_RELEASE      3   /* sim_prim_prototypes.h:31 */
#define OPC_SIM_INFO_OPNET_PATCH_LEVEL  4
#define OPC_SIM_INFO_OPNET_BUILD_NUMBER 5
#define OPC_SIM_INFO_NETWORK_NAME       6
#define OPC_SIM_INFO_NETWORK_DIR        7   /* sim_prim_prototypes.h:35 */
#define OPC_SIM_INFO_OUTPUT_FILE_NAME   8

/* Logging. */
/* kernel_include/p_prg_const.h:52-55. NO_EVENT, NO_NODE and NO_TIME were 0x1, 0x2 and 0x4 here
 * until 2026-12-22 and NO_SEVERITY was missing (finding K57). */
#define OPC_LOG_ENTRY_OPTION_NO_SEVERITY    (0x1 << 0)
#define OPC_LOG_ENTRY_OPTION_NO_TIME        (0x1 << 1)
#define OPC_LOG_ENTRY_OPTION_NO_EVENT       (0x1 << 2)
#define OPC_LOG_ENTRY_OPTION_NO_NODE        (0x1 << 3)

/* Segmentation-and-reassembly buffers. */
#define OPC_SAR_BUF_TYPE_SEGMENT        0
#define OPC_SAR_BUF_TYPE_RESEGMENT      1    /* p_sr_const.h:25-27; these two were swapped (K57) */
#define OPC_SAR_BUF_TYPE_REASSEMBLY     2
#define OPC_SAR_BUF_OPT_DEFAULT         0x0
#define OPC_SAR_BUF_OPT_PK_BNDRY        0x1
#define OPC_SAR_BUF_OPT_SEG_PAD         0x2
#define OPC_SAR_BUF_OPT_FLUSH_AUTO      0x4
#define OPC_SAR_BUF_OPT_FLUSH_TIMED     0x8

/* Transceiver-pipeline transmission-data-attribute indices. */
#define OPC_TDA_PT_LINK_OBJID           15
#define OPC_TDA_PT_TX_CH_OBJID          16
#define OPC_TDA_PT_PK_INSERT_TIME       12
#define OPC_TDA_BU_MAX_INDEX            20
/* The radio pipeline's, COPIED from kernel_include/p_td_const.h:80-161 with the same numbers;
 * wimax/wimax_bs_control.pr.c:1462 reads OPC_TDA_RA_RCVD_POWER. Which of them a transmission in
 * this product carries is the pipeline's business: op_td_get_dbl refuses, by index, one the
 * packet's transmission did not set (src/opnet_c_shim.cpp). */
#define OPC_TDA_RA_NUM_COLLS            0
#define OPC_TDA_RA_TX_DELAY             1
#define OPC_TDA_RA_CLOSURE              2
#define OPC_TDA_RA_START_PROPDEL        3
#define OPC_TDA_RA_RCVD_POWER           4
#define OPC_TDA_RA_RX_LAT               5
#define OPC_TDA_RA_RX_LONG              6
#define OPC_TDA_RA_RX_ALT               7
#define OPC_TDA_RA_RX_REL_X             8
#define OPC_TDA_RA_RX_REL_Y             9
#define OPC_TDA_RA_RX_GEO_X             10
#define OPC_TDA_RA_RX_GEO_Y             11
#define OPC_TDA_RA_RX_GEO_Z             12
#define OPC_TDA_RA_NUM_ERRORS           13
#define OPC_TDA_RA_PK_ACCEPT            14
#define OPC_TDA_RA_MATCH_STATUS         15
#define OPC_TDA_RA_BKGNOISE             16
#define OPC_TDA_RA_NOISE_ACCUM          17
#define OPC_TDA_RA_SNR                  18
#define OPC_TDA_RA_SNR_CALC_TIME        19
#define OPC_TDA_RA_BER                  20
#define OPC_TDA_RA_ACTUAL_BER           21
#define OPC_TDA_RA_END_PROPDEL          22
#define OPC_TDA_RA_TX_GAIN              23
#define OPC_TDA_RA_RX_GAIN              24
#define OPC_TDA_RA_RX_PHI_POINT         25
#define OPC_TDA_RA_RX_THETA_POINT       26
#define OPC_TDA_RA_RX_BORESIGHT_PHI     27
#define OPC_TDA_RA_RX_BORESIGHT_THETA   28
#define OPC_TDA_RA_START_DIST           29
#define OPC_TDA_RA_END_DIST             30
#define OPC_TDA_RA_RX_MOD               31
#define OPC_TDA_RA_RX_FREQ              32
#define OPC_TDA_RA_RX_BW                33
#define OPC_TDA_RA_RX_DRATE             34
#define OPC_TDA_RA_RX_CODE              35
#define OPC_TDA_RA_RX_PATTERN           36
#define OPC_TDA_RA_RX_NOISEFIG          37
#define OPC_TDA_RA_PROC_GAIN            38
#define OPC_TDA_RA_ECC_THRESH           39
#define OPC_TDA_RA_TX_MOD               40
#define OPC_TDA_RA_TX_LAT               41
#define OPC_TDA_RA_TX_LONG              42
#define OPC_TDA_RA_TX_ALT               43
#define OPC_TDA_RA_TX_REL_X             44
#define OPC_TDA_RA_TX_REL_Y             45
#define OPC_TDA_RA_TX_GEO_X             46
#define OPC_TDA_RA_TX_GEO_Y             47
#define OPC_TDA_RA_TX_GEO_Z             48
#define OPC_TDA_RA_TX_FREQ              49
#define OPC_TDA_RA_TX_BW                50
#define OPC_TDA_RA_TX_DRATE             51
#define OPC_TDA_RA_TX_POWER             52
#define OPC_TDA_RA_TX_CODE              53
#define OPC_TDA_RA_TX_PATTERN           54
#define OPC_TDA_RA_TX_PHI_POINT         55
#define OPC_TDA_RA_TX_THETA_POINT       56
#define OPC_TDA_RA_TX_BORESIGHT_PHI     57
#define OPC_TDA_RA_TX_BORESIGHT_THETA   58
#define OPC_TDA_RA_END_TX               59
#define OPC_TDA_RA_START_RX             60
#define OPC_TDA_RA_END_RX               61
#define OPC_TDA_RA_ND_FAIL              62
#define OPC_TDA_RA_ND_RECOV             63
#define OPC_TDA_RA_RX_OBJID             64
#define OPC_TDA_RA_RX_CH_OBJID          65
#define OPC_TDA_RA_RX_CH_INDEX          66
#define OPC_TDA_RA_TX_OBJID             67
#define OPC_TDA_RA_TX_CH_OBJID          68
#define OPC_TDA_RA_TX_CH_INDEX          69
#define OPC_TDA_RA_START_TX             70
#define OPC_TDA_RA_MAX_INDEX            70
#define OPC_TDA_RA_MATCH_VALID          0
#define OPC_TDA_RA_MATCH_NOISE          1
#define OPC_TDA_RA_MATCH_IGNORE         2

/* Application-track handles. */
#define OPC_APPTRACK_APP_INSTANCE_INVALID   0xFFFFFFFF
#define OPC_APPTRACK_APP_TYPE_INVALID       0xFFFFFFFF
#define OPC_PMO_INVALID                     OPC_NIL
#define OPC_CMO_INVALID                     OPC_NIL
#define OPC_PRO_HANDLE_INVALID              { OPC_OBJID_INVALID, 0u, 0u }

/* ------------------------------------------------------------------------------------------
 * Animation. This product has no animation subsystem; the constants exist so that a model which
 * only mentions them still compiles, and every op_anim_* below answers as the reference's own
 * kernel built without animation does (op_kp_cover.h:172-226; src/opnet_c_shim.cpp says more).
 * ---------------------------------------------------------------------------------------- */
#define OPC_ANIM_ANVID_NONE     -4
#define OPC_ANIM_ID_NIL         (-2)
#define OPC_ANIM_DEFPROPS       0
#define OPC_ANIM_RETAIN         262144
#define OPC_ANIM_ERASE_MODE_XOR 2
#define OPC_ANIM_PIXOP_XOR      6
#define OPC_ANIM_STYLE_SOLID    0
#define OPC_ANIM_STYLE_DOTS     3145728
#define OPC_ANIM_FONT_OPEN_18   805306368
#define OPC_ANIM_ALIGNH_CENTER  16777216
#define OPC_ANIM_ALIGNV_BOTTOM  134217728
#define OPC_ANIM_COLOR_BLACK    0
#define OPC_ANIM_COLOR_RED      768
#define OPC_ANIM_COLOR_ORANGE   832     /* p_an_const.h:135, adp_pub.h:173: 0x340 */
#define OPC_ANIM_COLOR_GREEN    192
#define OPC_ANIM_COLOR_BLUE     48
#define OPC_ANIM_COLOR_CYAN     240
#define OPC_ANIM_COLOR_YELLOW   960
#define OPC_ANIM_COLOR_VIOLET   624
#define OPC_ANIM_COLOR_RGB123   432
#define OPC_ANIM_COLOR_RGB131   464
#define OPC_ANIM_COLOR_RGB221   656
#define OPC_ANIM_COLOR_RGB323   944
#define OPC_ANIM_MODTYPE_NETWORK    0
#define OPC_ANIM_MOD_OPTION_NONE    0
#define OPC_ANIM_OBJTYPE_NODE       1
#define OPC_ANIM_OBJTYPE_SUBNET     0
#define OPC_ANIM_OBJTYPE_SIMPLINK   2
#define OPC_ANIM_OBJTYPE_DUPLINK    3
#define OPC_ANIM_OBJTYPE_TAPLINK    5
#define OPC_ANIM_OBJ_ATTR_COLOR     0
#define OPC_ANIM_OBJ_ATTR_ICON      1
#define OPC_ANIM_OBJ_ATTR_XPOS      2
#define OPC_ANIM_OBJ_ATTR_YPOS      3
/* Animation registers, from the reference's own p_an_const.h:273-288 and :309-338 with the
 * register ids of adp_pub.h:448-473. The integer registers are bit-encoded and the string
 * registers are POINTERS into the reference's own alias array, not small integers: four sources
 * pass OPC_ANIM_REG_*_STR where a const char* is wanted, which a plain integer cannot be. The
 * array is the reference's global; nothing in this build defines it, and nothing reads it
 * because every op_anim_* entry point ignores its arguments, as the no-animation kernel does. */
#define OPC_ANIM_REG_TYPE_INT   ((int)(0xDE870000))
#define OPC_ANIM_REG_TYPE_STR   ((int)(0xDE880000))
/* The kernel DEFINES this array (p_an_const.h:311-315 declares it extern DLLIMPORT, so it lives in the
 * kernel's own image) and no model does: until the shim defined it, every model that names an
 * OPC_ANIM_REG_*_STR linked against nothing (the bulk census's "defined and declared nowhere:
 * AdpS_String_Reg_Alias"). src/opnet_c_shim.cpp defines it, ADPC_REGID_COUNT (adp_pub.h:479)
 * entries long; only addresses into it are taken, and they go to op_anim_* that ignore them. */
extern char AdpS_String_Reg_Alias[];
#define OPC_ANIM_REG_A_INT      ((int)(OPC_ANIM_REG_TYPE_INT | 0))
#define OPC_ANIM_REG_B_INT      ((int)(OPC_ANIM_REG_TYPE_INT | 1))
#define OPC_ANIM_REG_C_INT      ((int)(OPC_ANIM_REG_TYPE_INT | 2))
#define OPC_ANIM_REG_D_INT      ((int)(OPC_ANIM_REG_TYPE_INT | 3))
#define OPC_ANIM_REG_E_INT      ((int)(OPC_ANIM_REG_TYPE_INT | 4))
#define OPC_ANIM_REG_F_INT      ((int)(OPC_ANIM_REG_TYPE_INT | 5))
#define OPC_ANIM_REG_G_INT      ((int)(OPC_ANIM_REG_TYPE_INT | 6))
#define OPC_ANIM_REG_H_INT      ((int)(OPC_ANIM_REG_TYPE_INT | 7))
#define OPC_ANIM_REG_I_INT      ((int)(OPC_ANIM_REG_TYPE_INT | 8))
#define OPC_ANIM_REG_J_INT      ((int)(OPC_ANIM_REG_TYPE_INT | 9))
#define OPC_ANIM_REG_K_INT      ((int)(OPC_ANIM_REG_TYPE_INT | 10))
#define OPC_ANIM_REG_L_INT      ((int)(OPC_ANIM_REG_TYPE_INT | 11))
#define OPC_ANIM_REG_M_INT      ((int)(OPC_ANIM_REG_TYPE_INT | 12))
#define OPC_ANIM_REG_N_INT      ((int)(OPC_ANIM_REG_TYPE_INT | 13))
#define OPC_ANIM_REG_O_INT      ((int)(OPC_ANIM_REG_TYPE_INT | 14))
#define OPC_ANIM_REG_P_INT      ((int)(OPC_ANIM_REG_TYPE_INT | 15))
#define OPC_ANIM_REG_Q_INT      ((int)(OPC_ANIM_REG_TYPE_INT | 16))
#define OPC_ANIM_REG_R_INT      ((int)(OPC_ANIM_REG_TYPE_INT | 17))
#define OPC_ANIM_REG_S_INT      ((int)(OPC_ANIM_REG_TYPE_INT | 18))
#define OPC_ANIM_REG_T_INT      ((int)(OPC_ANIM_REG_TYPE_INT | 19))
#define OPC_ANIM_REG_U_INT      ((int)(OPC_ANIM_REG_TYPE_INT | 20))
#define OPC_ANIM_REG_V_INT      ((int)(OPC_ANIM_REG_TYPE_INT | 21))
#define OPC_ANIM_REG_W_INT      ((int)(OPC_ANIM_REG_TYPE_INT | 22))
#define OPC_ANIM_REG_X_INT      ((int)(OPC_ANIM_REG_TYPE_INT | 23))
#define OPC_ANIM_REG_Y_INT      ((int)(OPC_ANIM_REG_TYPE_INT | 24))
#define OPC_ANIM_REG_Z_INT      ((int)(OPC_ANIM_REG_TYPE_INT | 25))
#define OPC_ANIM_REG_A_STR      (&AdpS_String_Reg_Alias[0])
#define OPC_ANIM_REG_B_STR      (&AdpS_String_Reg_Alias[1])
#define OPC_ANIM_REG_C_STR      (&AdpS_String_Reg_Alias[2])
#define OPC_ANIM_REG_D_STR      (&AdpS_String_Reg_Alias[3])
#define OPC_ANIM_REG_E_STR      (&AdpS_String_Reg_Alias[4])
#define OPC_ANIM_REG_F_STR      (&AdpS_String_Reg_Alias[5])
#define OPC_ANIM_REG_G_STR      (&AdpS_String_Reg_Alias[6])
#define OPC_ANIM_REG_H_STR      (&AdpS_String_Reg_Alias[7])
#define OPC_ANIM_REG_I_STR      (&AdpS_String_Reg_Alias[8])
#define OPC_ANIM_REG_J_STR      (&AdpS_String_Reg_Alias[9])
#define OPC_ANIM_REG_K_STR      (&AdpS_String_Reg_Alias[10])
#define OPC_ANIM_REG_L_STR      (&AdpS_String_Reg_Alias[11])
#define OPC_ANIM_REG_M_STR      (&AdpS_String_Reg_Alias[12])
#define OPC_ANIM_REG_N_STR      (&AdpS_String_Reg_Alias[13])
#define OPC_ANIM_REG_O_STR      (&AdpS_String_Reg_Alias[14])
#define OPC_ANIM_REG_P_STR      (&AdpS_String_Reg_Alias[15])
#define OPC_ANIM_REG_Q_STR      (&AdpS_String_Reg_Alias[16])
#define OPC_ANIM_REG_R_STR      (&AdpS_String_Reg_Alias[17])
#define OPC_ANIM_REG_S_STR      (&AdpS_String_Reg_Alias[18])
#define OPC_ANIM_REG_T_STR      (&AdpS_String_Reg_Alias[19])
#define OPC_ANIM_REG_U_STR      (&AdpS_String_Reg_Alias[20])
#define OPC_ANIM_REG_V_STR      (&AdpS_String_Reg_Alias[21])
#define OPC_ANIM_REG_W_STR      (&AdpS_String_Reg_Alias[22])
#define OPC_ANIM_REG_X_STR      (&AdpS_String_Reg_Alias[23])
#define OPC_ANIM_REG_Y_STR      (&AdpS_String_Reg_Alias[24])
#define OPC_ANIM_REG_Z_STR      (&AdpS_String_Reg_Alias[25])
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
/* In C, vos.h supplies FIN_PREAMBLE_DEC, FIN_PREAMBLE_CODE, FIN_TRACING, FOUTRET_TRACING,
 * FIN_LOCAL_FIELD, FIN, FIN_MT, FOUT, FRET, BIN and BOUT. It does not supply BINIT, FOUT_MT,
 * FRET_MT, VOSD_NO_FIN_UNUSED or VosT_Fun, so those stay here in both modes. */
#define VOSD_NO_FIN_UNUSED
#if defined(__cplusplus)
#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE
#define FIN_TRACING
#define FOUTRET_TRACING
#define FIN_LOCAL_FIELD(_name)      _name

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
/* Block-entry markers a .pr.c defines over these; empty by default. */
#define BIN
#define BOUT
#endif /* __cplusplus */

#define FOUT_MT             FOUT
#define FRET_MT(_v)         FRET(_v)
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
/* All three return void in the kernel: irpt_prim_prototypes.h:83-87 and :116-117. They were
 * declared Compcode here, and refused by the shim, until 2026-12-22 (finding K52). */
extern void         op_intrpt_port_register (int port_type, int port_index, Prohandle prohandle);
extern void         op_intrpt_port_deregister (int port_type, int port_index);
extern void         op_intrpt_type_register (int intrpt_type, Prohandle prohandle);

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
/* ev_prim_prototypes.h:58 -- returns the client state pointer that was installed before this call. */
extern void*        op_ev_state_install (void* client_state_ptr, void* state_print_proc);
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
/* The print procedure a structured field registers, as the kernel declares it:
 * kernel_include/p_pk_type.h:75 is
 *     typedef void (*SimT_Pk_Fd_Struct_Print_Meth) (void *structure_ptr, PrgT_List *dest_lptr);
 * and :77 makes Pk_Fd_Struct_Print_Proc the SAME type. kernel_include/pk_prim_prototypes.h:383-385
 * gives op_pk_format_print_proc_set that type for its third parameter.
 *
 * Until 2026-12-22 both were reconstructions here and both were wrong: Pk_Fd_Struct_Print_Proc
 * took `const void*` first, read off the procedure ip/ip_icmp_pk_support.ex.c:79 declares rather
 * than off the type :514 CASTS it to, and the parameter was `void*`. That compiled the two sites
 * that cast (the other is applications/gna_support.ex.c:287) and made the one that does not --
 * utilities/oms/oms_basetraf.ex.c:1820-1821, which passes a procedure of exactly the kernel's type
 * -- an ISO C violation under -Wpedantic. Finding K52. The procedure appends one list element per
 * line of output, which ip_icmp_pk_support.ex.c:204-209 then walks and prints. */
typedef void (*SimT_Pk_Fd_Struct_Print_Meth) (void* structure_ptr, PrgT_List* dest_lptr);
typedef SimT_Pk_Fd_Struct_Print_Meth Pk_Fd_Struct_Print_Proc;
extern Compcode     op_pk_format_print_proc_set (const char* format_name, const char* field_name,
                                                 SimT_Pk_Fd_Struct_Print_Meth print_proc);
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
/* pk_prim_prototypes.h:291-294. The two procedures were `void*` here until 2026-12-22, which no
 * caller noticed because the callers ported so far use the variadic form; oms_rr.ex.c:352 passes
 * functions, and ISO C does not convert those to `void*` (finding K52). */
extern Compcode     op_pk_nfd_set_ptr (Packet* pkptr, const char* field_name, void* value,
                                       SimT_Pk_Fd_Struct_Copy_Proc copy_proc,
                                       SimT_Pk_Fd_Struct_Dealloc_Proc dealloc_proc, int alloc_size);
extern Compcode     op_pk_nfd_get_int32 (const Packet* pkptr, const char* field_name, OpT_Int32* value_ptr);
extern Compcode     op_pk_nfd_get_int64 (const Packet* pkptr, const char* field_name, OpT_Int64* value_ptr);
extern Compcode     op_pk_nfd_get_dbl (const Packet* pkptr, const char* field_name, double* value_ptr);
extern Compcode     op_pk_nfd_get_objid (const Packet* pkptr, const char* field_name, Objid* value_ptr);
extern Compcode     op_pk_nfd_get_pkid (const Packet* pkptr, const char* field_name, OpT_Packet_Id* value_ptr);
extern Compcode     op_pk_nfd_get_pkt (Packet* pkptr, const char* field_name, Packet** value_ptr);
extern Compcode     op_pk_nfd_get_ptr (const Packet* pkptr, const char* field_name, void** value_ptr);
extern Compcode     op_pk_nfd_access_pkt (const Packet* pkptr, const char* field_name, Packet** value_ptr);
extern Compcode     op_pk_nfd_access_read_only_ptr (const Packet* pkptr, const char* field_name, const void** value_ptr);
extern Boolean      op_pk_nfd_is_set (const Packet* pkptr, const char* field_name);
extern Boolean      op_pk_nfd_exists (const Packet* pkptr, const char* field_name);
extern Compcode     op_pk_nfd_strip (Packet* pkptr, const char* field_name);
extern OpT_Packet_Size op_pk_nfd_size (const Packet* pkptr, const char* field_name);   /* pk_prim_prototypes.h:296-297 */
extern Compcode     op_pk_nfd_size_set (Packet* pkptr, const char* field_name, int size_bits);
extern int          op_pk_nfd_name_to_index (const Packet* pkptr, const char* field_name);
extern int          op_pk_nfd_type (const Packet* pkptr, const char* field_name);
extern int          op_pk_fd_type (const Packet* pkptr, int field_index);
extern int          op_pk_name_to_index (const char* format_name, const char* field_name);
/* Indexed fields. The 8-argument op_pk_fd_set is (pkptr, index, type, value, size_bits,
 * copy_proc, destroy_proc, size_bytes); the 5-argument form drops the three struct arguments. */
extern Compcode     op_pk_fd_set_int32 (Packet* pkptr, int index, OpT_Int32 value, OpT_Packet_Size size_bits);
extern Compcode     op_pk_fd_set_int64 (Packet* pkptr, int index, OpT_Int64 value, OpT_Packet_Size size_bits);
extern Compcode     op_pk_fd_set_dbl (Packet* pkptr, int index, double value, OpT_Packet_Size size_bits);
extern Compcode     op_pk_fd_set_objid (Packet* pkptr, int index, Objid value, OpT_Packet_Size size_bits);
extern Compcode     op_pk_fd_set_pkid (Packet* pkptr, int index, OpT_Packet_Id value, OpT_Packet_Size size_bits);
extern Compcode     op_pk_fd_set_pkt (Packet* pkptr, int index, Packet* value, OpT_Packet_Size size_bits);
/* pk_prim_prototypes.h:188-191. */
extern Compcode     op_pk_fd_set_ptr (Packet* pkptr, int index, void* value, OpT_Packet_Size field_size,
                                      SimT_Pk_Fd_Struct_Copy_Proc copy_proc,
                                      SimT_Pk_Fd_Struct_Dealloc_Proc dealloc_proc, int alloc_size);
/* The third argument is a SIZE, not a value: pk_prim_prototypes.h:180-181 is
 * `prim_pk_fd_set_info (SimT_Packet*, int field_index, OpT_Packet_Size field_size)`, and the one
 * call site passes 0 (ip/ip_rte_support.ex.c:2140). It was `void* value` here (finding K52). */
extern Compcode     op_pk_fd_set_info (Packet* pkptr, int field_index, OpT_Packet_Size field_size);
extern Compcode     op_pk_fd_get_int32 (const Packet* pkptr, int index, OpT_Int32* value_ptr);
extern Compcode     op_pk_fd_get_int64 (const Packet* pkptr, int index, OpT_Int64* value_ptr);
extern Compcode     op_pk_fd_get_dbl (const Packet* pkptr, int index, double* value_ptr);
extern Compcode     op_pk_fd_get_objid (const Packet* pkptr, int index, Objid* value_ptr);
extern Compcode     op_pk_fd_get_pkid (const Packet* pkptr, int index, OpT_Packet_Id* value_ptr);
extern Compcode     op_pk_fd_get_pkt (Packet* pkptr, int index, Packet** value_ptr);
extern Compcode     op_pk_fd_get_ptr (const Packet* pkptr, int index, void** value_ptr);
extern Compcode     op_pk_fd_access_ptr (const Packet* pkptr, int index, void** value_ptr);
/* const void**, as sys/include/pk_prim_prototypes.h:137 has it. wireless_lan/wlan_support.ex.c:1118
 * casts its argument to (const void **) and cannot pass it to a void** parameter. Its sibling
 * above keeps void**, which is what the same header's :135 declares. */
extern Compcode     op_pk_fd_access_read_only_ptr (const Packet* pkptr, int index,
                                                   const void** value_ptr);
extern Boolean      op_pk_fd_is_set (const Packet* pkptr, int index);
extern int          op_pk_fd_max_index (const Packet* pkptr);
extern OpT_Packet_Size op_pk_fd_size (const Packet* pkptr, int index);                /* pk_prim_prototypes.h:193-194 */
extern Compcode     op_pk_fd_strip (Packet* pkptr, int index);
/* pk_prim_prototypes.h:26-27: a node, and no result. It took the packet alone here, which made
 * both reference callers a wrong argument count (jammers/comm_station.pr.c:265,
 * docsis/docsis_cm_mac.pr.c:1845); the shim refuses it by name. */
extern void         op_pk_bcast_unique (Packet* pkptr, Objid node_objid);
/* Encapsulation. */
extern void         op_pk_encap_flag_set (Packet* pkptr, int flag_index);    /* pk_prim_prototypes.h:125-126 */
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
/* The print procedure an ICI structure attribute is shown with by the debugger. The reference's
 * own kernel header declares the parameter as a typedef'd function pointer, not as void*:
 * p_ici_type.h:43 is `typedef void (*SimT_Ici_Struct_Print_Meth) (void *structure_ptr,
 * PrgT_List *dest_lptr);` and ici_prim_prototypes.h:74-75 declares the procedure taking one.
 * All 11 call sites in the installation pass a function of that shape (ip_addr_v4.h:310 and :395
 * declare the two that exist). Declaring it void* here was ours and made every one of those call
 * sites raise `ISO C forbids passing argument 3 between function pointer and void*`
 * [-Wpedantic] -- five of the nine diagnostics ip/ip_encap_v4.pr.c raised. */
typedef void (*SimT_Ici_Struct_Print_Meth) (void* structure_ptr, PrgT_List* dest_lptr);
extern Compcode     op_ici_format_print_proc_set (const char* format_name, const char* attr_name,
                                                  SimT_Ici_Struct_Print_Meth print_proc);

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

#if defined(__GNUC__)
#  define NETLAB_REFPORT_NORETURN __attribute__((noreturn))
#else
#  define NETLAB_REFPORT_NORETURN
#endif

/* ---- op_sim_* ---- */
extern double       op_sim_time (void);
/* Counted over the whole reference with string literals and comments skipped: op_sim_end is
 * always called with exactly 4 arguments (741 sites), op_sim_message with 2 (37) and
 * op_sim_error with 3 (83). They are not variadic; op_prg_odb_print_* and
 * op_prg_log_entry_write are, and differently from each other -- see below. */
/* DOES NOT RETURN, and that is the whole of finding K42. The reference's own header does not say
 * so -- kernel_include/sim_prim_prototypes.h:64 declares `SIM_EXPORT void prim_sim_end (...)` with
 * no attribute, and those headers have no noreturn convention at all -- but the reference's
 * IMPLEMENTATION ends the process, and 2057 of the 2539 sites that reach it in the 555 sources
 * carry on into code that runs only because it never comes back. Declaring it here is what lets
 * the compiler agree with the shim: measured on this machine 2026-12-21, it removes exactly the
 * two direct-call sites (oms_dt.ex.c:225) from the flow gate and cannot remove the ones that go
 * through the reference's own 174 error procedures, which Clang does not see through. */
extern void         op_sim_end (const char* line1, const char* line2, const char* line3, const char* line4)
                        NETLAB_REFPORT_NORETURN;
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
/* Five arguments, like its prg spelling, and the same procedure: a comparison, a key, and two
 * out positions bracketing the run of matches. It was declared here as a two-argument identity
 * search, which no reference site uses -- all 54 pass five. */
extern void*        op_prg_list_elem_find (const List* list_ptr, OpT_Compare_Proc compare_proc,
                                           const void* key, int* low_pos_ptr, int* high_pos_ptr);
extern Compcode     op_prg_list_elems_copy (const List* from, List* to);
/* prg_prim_prototypes.h:77-79 and prg.h:61: returns nothing, and the procedure is called as
 * mapfun (state, element) -- the state FIRST. */
typedef int (*PrgT_List_Map_Proc) (void* state, void* element);
typedef PrgT_List_Map_Proc List_Map_Proc;
extern void         op_prg_list_map (List* list_ptr, PrgT_List_Map_Proc mapfun, void* state);
extern void*        op_prg_mem_alloc (size_t size);
extern void*        op_prg_mem_realloc (void* ptr, size_t size);
extern void         op_prg_mem_free (void* ptr);
/* FROM first, TO second: op_kp_cover.h:1474 and prg_prim_prototypes.h:105. Finding K33. */
extern void         op_prg_mem_copy (const void* from_ptr, void* to_ptr, size_t size);
extern void*        op_prg_mem_copy_create (const void* src, unsigned size);
extern List*        op_prg_str_decomp (const char* string, const char* delimiters);
extern Log_Handle   op_prg_log_handle_create (Log_Category category, const char* class_name,
                                              const char* subclass, int max_entries);
/* printf-style, NOT a line list: the 2-to-15 argument spread is a format string carrying %s and
 * %d followed by its arguments (isis/isis_notif_log_support.ex.c:149 is a 27-line format with two
 * %s). The two log procedures and the two odb procedures above therefore differ in kind, which
 * only the call sites say. */
extern void         op_prg_log_entry_write (Log_Handle handle, const char* format, ...);
/* Both are printf-style and return a Compcode: prg_prim_prototypes.h:197-203. write_t took a
 * fixed text and both returned void here until 2026-12-22 (finding K52). */
extern Compcode     op_prg_log_entry_write_t (Log_Handle handle, double tval, const char* format, ...);
extern Compcode     op_prg_log_entry_write_options (Log_Handle handle, int options, const char* format, ...);
/* By address, unlike the rest of the family: utilities/oms/oms_log_support.ex.c:325 passes
 * `&(oms_loghandle->loghandle)` while op_prg_log_entry_write takes the handle by value. */
extern Compcode     op_prg_log_handle_severity_set (Log_Handle* handle_ptr, int severity);    /* :205-207 */
extern void         op_prg_log_handle_destroy (Log_Handle handle);
/* A NIL-terminated list of lines: 2427 of the 2455 op_prg_odb_print_major calls end in OPC_NIL,
 * and the arity runs from 1 to 8. */
extern void         op_prg_odb_print_major (const char* line1, ...);
extern void         op_prg_odb_print_minor (const char* line1, ...);
extern Boolean      op_prg_odb_ltrace_active (const char* label);
extern Boolean      op_prg_odb_trace_active (void);
extern Boolean      op_prg_odb_pktrace_active (const Packet* pkptr);
extern void         op_prg_odb_bkpt (const char* label);
/* Eight arguments, not three: both reference call sites pass eight. */
/* prg_prim_prototypes.h:135-139 and p_prg_type.h:40-41. Eight untyped pointers here until
 * 2026-12-22 (finding K52). */
typedef int  (*SimT_Prg_Odb_Command_Callback) (const char* arguments, void* state_ptr);
typedef void (*SimT_Prg_Odb_State_Destroy) (void* state_ptr);
typedef SimT_Prg_Odb_Command_Callback   Prg_Odb_Command_Callback;
typedef SimT_Prg_Odb_State_Destroy      Prg_Odb_State_Destroy;
extern Compcode     op_prg_odb_command_register (const char* command_name, const char* usage,
                                                 const char* category, const char* short_desc,
                                                 const char* long_desc,
                                                 SimT_Prg_Odb_Command_Callback callback, void* state_ptr,
                                                 SimT_Prg_Odb_State_Destroy destroy_callback);
extern Pmohandle    op_prg_pmo_define (const char* name, unsigned size, int capacity);
extern void*        op_prg_pmo_alloc (Pmohandle handle);
extern void         op_prg_pmo_dealloc (void* ptr);
/* The chunked-memory family's arities were wrong here until the whole corpus was counted, and
 * they are not the pooled family's. Measured over the 555 sources: op_prg_cmo_define takes ONE
 * argument (4 sites), op_prg_cmo_alloc TWO -- handle and size, because unlike the pooled kind the
 * element size is given at the allocation (80 sites) -- and op_prg_cmo_dealloc ONE, the pointer
 * (26 sites). op_prg_pmo_dealloc has no call site in the reference at all; it is given the
 * pointer-only shape its prg counterpart is observed to have. */
extern Cmohandle    op_prg_cmo_define (const char* name);
extern void*        op_prg_cmo_alloc (Cmohandle handle, size_t size);
extern void         op_prg_cmo_dealloc (void* ptr);
extern List*        op_prg_gdf_read (const char* file_name);
/* `op_prg_insert_sorted` was declared here until 2026-12-22. It is not a kernel procedure: no
 * kernel header names it, and its one occurrence in the 555 sources is a COMMENT
 * (ip/ip_rte_support.ex.c:2775, which means op_prg_list_insert_sorted). Finding K52.
 *
 * The lock procedures as prg_prim_prototypes.h:114-130 has them. The two global ones return a
 * Compcode; the mutex ones take options and a rank at creation and an option when locking, none
 * of which our declarations had. No reference source calls a mutex procedure at all. */
typedef struct PrgT_Mutex PrgT_Mutex;
extern Compcode     op_prg_mt_global_lock (void);
extern Compcode     op_prg_mt_global_unlock (void);
/* The mutex options and lock modes, p_prg_const.h:37-49 over prg.h:470-485. */
#define OPC_MT_MUTEX_NO_OPTIONS     0x00
#define OPC_MT_MUTEX_RECURSIVE      0x01
#define OPC_MT_MUTEX_READER_WRITER  0x02
#define OPC_MT_MUTEX_RANK_CHECK     0x10
#define OPC_MT_MUTEX_LOCK_READER    0x01
#define OPC_MT_MUTEX_LOCK_WRITER    0x02
extern PrgT_Mutex*  op_prg_mt_mutex_create (int options, int rank, const char* description);
extern Compcode     op_prg_mt_mutex_lock (PrgT_Mutex* mutex_ptr, int option);
extern Compcode     op_prg_mt_mutex_unlock (PrgT_Mutex* mutex_ptr);
extern void*        op_prg_random_gen_create (int seed);    /* :169-170 */
/* One argument: the single reference call site passes the generator alone. */
extern OpT_Int32    op_prg_random_integer_gen (void* gen);
extern double       op_prg_random_double_gen (void* gen);
extern char*        op_prg_string_copy (const char* string);
/* One argument and a list result; declared with three and a Boolean until the corpus was
 * compiled (utilities/oms/oms_dist_support.ex.c:521). */
extern List*        op_prg_tfile_name_list_get (int tfile_type);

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
extern Compcode     op_ima_sim_attr_get_str (const char* attr_name, size_t size, char* value);
extern Boolean      op_ima_sim_attr_exists (const char* attr_name);
extern Compcode     op_ima_obj_hname_get (Objid objid, char* name, int size);
/* The kernel's three arguments (op_kp_cover.h:565-567 over ima_prim_prototypes.h:47): object,
 * attribute name, and a PrgT_Color, which is int (kernel_include/prg_color.h:31). This said two,
 * (Objid, int*), until 2026-12-31, when the 3dnv examples were the first callers to reach it. */
extern Compcode     op_ima_obj_attr_get_color (Objid objid, const char* attr_name, int* value_ptr);
/* COPIED from kernel_include/p_ima_type.h:33-56: the unit a subnet's `unit` attribute is given in.
 * wireless/random_waypoint.pr.c:188 declares one and :231 reads the attribute into it. */
typedef enum
    {
    OpC_Ima_Obj_Position_Unit_Degrees   = 0,
    OpC_Ima_Obj_Position_Unit_Meters,
    OpC_Ima_Obj_Position_Unit_Kilometers,
    OpC_Ima_Obj_Position_Unit_Feet,
    OpC_Ima_Obj_Position_Unit_Miles,
    OpC_Ima_Obj_Position_Unit_Arc_Seconds
    } OpT_Ima_Obj_Position_Unit_Type;
typedef OpT_Ima_Obj_Position_Unit_Type  SimT_Ima_Obj_Position_Unit_Type;
#define SimC_Ima_Obj_Position_Unit_Degrees      OpC_Ima_Obj_Position_Unit_Degrees
#define SimC_Ima_Obj_Position_Unit_Meters       OpC_Ima_Obj_Position_Unit_Meters
#define SimC_Ima_Obj_Position_Unit_Kilometers   OpC_Ima_Obj_Position_Unit_Kilometers
#define SimC_Ima_Obj_Position_Unit_Feet         OpC_Ima_Obj_Position_Unit_Feet
#define SimC_Ima_Obj_Position_Unit_Miles        OpC_Ima_Obj_Position_Unit_Miles
#define SimC_Ima_Obj_Position_Unit_Arc_Seconds  OpC_Ima_Obj_Position_Unit_Arc_Seconds
extern Compcode     op_ima_obj_pos_get (Objid objid, double* lat_ptr, double* long_ptr,
                                        double* alt_ptr, double* x_ptr, double* y_ptr, double* z_ptr);
extern Compcode     op_ima_obj_pos_notification_register (Objid objid, OpT_Int32 code, int options);
extern Compcode     op_ima_obj_command (Objid objid, const char* command_name);
extern Compcode     op_ima_obj_event_notify (Objid objid, int event_type, double begin_time,
                                             double end_time, double size, double load);
/* Returns VosT_Address, NOT int: kernel_include/ima_prim_prototypes.h:81-82 is
 * `SIM_EXPORT VosT_Address prim_ima_obj_state_get (SimT_Objid objid);`. This line said `int`
 * until 2026-12-22, which on this host is half a pointer; nothing ported called it, so nothing
 * noticed until utilities/oms/oms_bgutil.ex.c, whose nine call sites each cast the result to a
 * structure pointer and so each raised -Wint-to-pointer-cast (:736 is the first). Finding K52. */
extern VosT_Address op_ima_obj_state_get (Objid objid);
extern Compcode     op_ima_obj_state_set (Objid objid, VosT_Address state);
extern void*        op_ima_obj_svar_get (Objid objid, const char* name);
extern Compcode     op_ima_obj_selfdesc_characteristic_get (Objid objid, const char* characteristic_name,
                                                            int dest_buffer_len, char* dest_buffer_str,
                                                            OpT_Sim_Selfdesc_Characteristic_Type* dest_characteristic_type);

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
extern Objid        op_topo_connect (Objid objid, Objid module_objid, int objtype, int index);
extern int          op_topo_connect_count (Objid objid, Objid module_objid, int objtype);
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
extern Prohandle    op_pro_root (Objid module_objid);
extern Boolean      op_pro_valid (Prohandle prohandle);
extern Boolean      op_pro_equal (Prohandle a, Prohandle b);
extern Prohandle    op_pro_invoker (Prohandle prohandle, int* mode_ptr);
extern void*        op_pro_argmem_access (void);
extern void*        op_pro_parmem_access (void);
extern Compcode     op_pro_modmem_install (void* mem);
extern void*        op_pro_modmem_access (void);
extern Objid        op_pro_mod_objid (Prohandle prohandle);
extern Compcode     op_pro_tag_set (Prohandle prohandle, const char* tag);
extern void*        op_pro_svar_get (Prohandle prohandle, const char* name);

/* ---- op_dist_* ---- */
extern Distribution* op_dist_load (const char* name, double arg0, double arg1);
extern double       op_dist_outcome (Distribution* dist_ptr);
extern double       op_dist_uniform (double limit);
extern double       op_dist_exponential (double mean);
extern void         op_dist_unload (Distribution* dist_ptr);
/* The queue-wait estimator. Its three arities were 2, 2 and 0 here and are 5, 7 and 7 in the
 * corpus; the handle it fills is the Qwhandle struct declared above, taken by address. */
extern double       op_dist_qwait_est (double until_time, double arrival_rate, void* work_proc_state,
                                       double service_time, Qwhandle* qwhandle_ptr);
extern double       op_dist_qwait_estimate (double until_time, double arrival_rate,
                                            void* work_proc_state, double service_time,
                                            Boolean removal, double processed_work,
                                            Qwhandle* qwhandle_ptr);
/* sys/include/dist_prim_prototypes.h:53-68: both handle-create procedures RETURN the handle by
 * value and take the pre-existing work, which is where the seventh argument
 * utilities/oms/oms_bkg_util.ex.c:367 passes goes. */
extern Qwhandle     op_dist_qwait_gg1_handle_create (double est_start_time,
                                                     SimT_Qwait_Job_Work_Proc est_job_work_proc,
                                                     SimT_Qwait_Job_Inter_Arrvl_Proc est_job_inter_arrvl_proc,
                                                     SimT_Qwait_Long_Interval_Work_Proc long_interval_work_proc,
                                                     double pre_existing_work,
                                                     int long_interval_ia_num,
                                                     int long_interval_single_job_num);
extern Qwhandle     op_dist_qwait_mg1_handle_create (double est_start_time,
                                                     SimT_Qwait_Job_Work_Proc est_job_work_proc,
                                                     SimT_Qwait_Long_Interval_Work_Proc long_interval_work_proc,
                                                     double pre_existing_work,
                                                     int long_interval_ia_num,
                                                     int long_interval_single_job_num);

/* ---- op_subq_* / op_q_* ---- */
extern int          op_subq_pk_insert (int subq_index, Packet* pkptr, int position);
extern Packet*      op_subq_pk_remove (int subq_index, int position);
extern Packet*      op_subq_pk_access (int subq_index, int position);
extern Boolean      op_subq_empty (int subq_index);
extern Compcode     op_subq_flush (int subq_index);
extern double       op_subq_stat (int subq_index, int stat);
/* `op_subq_priority_set` was declared here until 2026-12-22. No kernel header names it and no
 * reference source calls it. `op_subq_sort` takes the subqueue alone and returns nothing
 * (q_prim_prototypes.h:68-69, op_kp_cover.h:2107-2108); ours took a comparison procedure the
 * reference has no parameter for. No reference source calls it either. Finding K52. */
extern void         op_subq_sort (int subq_index);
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
/* sar_prim_prototypes.h, each at the line given. Seven of these nine had a return type or a
 * parameter type of our own until 2026-12-22 (finding K52): sizes are SimT_Sar_Size, which is a
 * 64-bit integer (p_sr_type.h:37-38) and was `int` or `double` here, and the label of a segmented
 * packet is a VosT_Int64. */
extern void         op_sar_buf_destroy (Sbhandle sb_hndl);                                  /* :36 */
extern void         op_sar_buf_options_set (Sbhandle sb_hndl, int options, double flush_time);   /* :65 */
extern OpT_Sar_Size op_sar_buf_size (Sbhandle buf);
extern Boolean      op_sar_pk_is_segment (const Packet* pkptr);
extern void         op_sar_segbuf_pk_insert (Sbhandle sb_hndl, Packet* parpk_ptr, VosT_Int64 label);   /* :112 */
extern Packet*      op_sar_srcbuf_seg_remove (Sbhandle sb_hndl, SimT_Sar_Size num_bits);        /* :120 */
extern Packet*      op_sar_srcbuf_seg_access (Sbhandle sb_hndl, SimT_Sar_Size num_bits);        /* :109 */
extern Compcode     op_sar_srcbuf_bits_flush (Sbhandle sb_hndl, SimT_Sar_Size first_bit,
                                              SimT_Sar_Size num_bits);                           /* :116 */
extern Compcode     op_sar_rsmbuf_seg_insert (Sbhandle buf, Packet* pkptr);
extern Packet*      op_sar_rsmbuf_pk_remove (Sbhandle buf);
extern int          op_sar_rsmbuf_pk_count (Sbhandle buf);
extern void         op_sar_rsmbuf_pk_flush (Sbhandle sb_hndl, double flush_time);              /* :106 */
/* sys/include/anim_prim_prototypes.h:77 -- `void prim_anim_ime_nobj_update (int anvid, ...)`,
 * which op_kp_cover.h:156 is the cover macro for. Variadic, terminated by OPC_EOL
 * (utilities/oms/oms_failrec_support.ex.c:727-728). */
extern void         op_anim_ime_nobj_update (int anvid, ...);
extern int          op_anim_macro_create (const char* name);
extern Anvid        op_anim_lprobe_anvid (const char* label);
extern void         op_anim_macro_close (int macro_id);
extern Apptrackhandle op_apptrack_create (const char* dir_path_name, const char* base_file_name);
extern Compcode     op_apptrack_destroy (Apptrackhandle apptrack_hndl);
/* radio_prim_prototypes.h:28-34: the count is unsigned and the set takes a const array. */
extern Compcode     op_radio_txch_rxgroup_get (Objid txch_objid, unsigned int* count_ptr, Objid** objid_arr_ptr);
extern Compcode     op_radio_txch_rxgroup_set (Objid txch_objid, unsigned int count, const Objid* objid_arr);
extern void         op_rte_topo_print (Topology* topology_ptr);
/* pnni/pnni_rte_support.ex.c:39,84 assigns the result to a `static Topology*` initialised to
 * OPC_NIL, and passes a protocol name and a state mask. */
extern Topology*    op_rte_topo_from_objids_mask (const char* protocol_name, const char* mask);
extern void         op_sar_buf_print (Sbhandle buf);
/* sar_prim_prototypes.h:43-54, under op_kp_cover.h:1906-1918. The list is the caller's: the one
 * model that asks for it (wimax/wimax_mac.pr.m, twice) removes every element and frees the list
 * with op_prg_mem_free. */
extern List*        op_sar_seg_bitrange_list_get (Packet* pkptr);
extern void         op_sar_bitrange_print (Sar_Bitrange* bitrange_ptr);
extern Compcode     op_sar_bitrange_info_get (Sar_Bitrange* bitrange_ptr, Sar_Bitrange_Info_Property property, void* dest);
extern void         op_sar_bitrange_destroy (Sar_Bitrange* bitrange_ptr);
/* The virtual OS's object allocator. Every one of the 61 reference sources that calls it is a
 * .pr.c -- it is how a generated process model allocates its state block -- so this declaration
 * is here for the .pr.c form's sake and the shim aborts on all three. */
extern VosT_Obtype  Vos_Define_Object_Prstate (const char* name, size_t size);
extern void*        Vos_Alloc_Object (VosT_Obtype obtype);
extern void         Vos_Poolmem_Dealloc (VosT_Address ptr);

/* Animation, apptrack, segmentation-and-reassembly, antenna pattern. Arity and argument types
 * taken from the reference's own anim_prim_prototypes.h, apptrack_prim_prototypes.h,
 * sar_prim_prototypes.h, radio_prim_prototypes.h and tbl_prim_prototypes.h, whose op_* spellings
 * op_kp_cover.h maps onto these prim_* names. None has an analogue in this product; all abort by
 * name in the shim. */
extern Andid        op_anim_igp_circle_draw (Anvid anvid, int props, int ctr_x, int ctr_y, int radius);
extern void         op_anim_igp_drawing_erase (Anvid anvid, Andid andid, int mode);
extern Andid        op_anim_igp_line_draw (Anvid anvid, int props, int x1, int y1, int x2, int y2);
extern Andid        op_anim_igp_rect_draw (Anvid anvid, int props, int x, int y, int width, int height);
extern Andid        op_anim_igp_text_draw (Anvid anvid, int props, int x, int y, const char* text);
extern Andid        op_anim_igp_macro_draw (int anvid, ...);
extern void         op_anim_igp_macro_redraw (int anvid, int andid, int mode, ...);
extern void         op_anim_ime_gen_pos (Anvid anvid, double mod_x, double mod_y, int* view_x_ptr, int* view_y_ptr);
extern void         op_anim_ime_nmod_draw (Anvid anvid, OpT_Anim_Modtype mod_type, const char* mod_name,
                                           const char* view_name, int mod_options, int props);
extern void         op_anim_mgp_text_draw (Anmid anmid, int props, int x, int y, const char* text);
extern void         op_anim_mgp_reg_set (int anmid, ...);
/* anim_prim_prototypes.h:141-143; the no-animation arm makes it nothing (op_kp_cover.h:224).
 * jammers/comm_station.pr.c:579 and :583 call it. The object type is an int here, as the other
 * OPC_ANIM_OBJTYPE_* values are. */
extern void         op_anim_mme_nobj_pos (Anmid anmid, int object_type, const char* object_name,
                                          int x_reg_tid, int y_reg_tid, int vertex);
/* anim_prim_prototypes.h:116-117 and :134; both nothing in the no-animation arm
 * (op_kp_cover.h:208, :217). comm_station.pr.c:586-590 builds its line-drawing macro with them. */
extern void         op_anim_mgp_line_draw (Anmid anmid, int props, int x1, int y1, int x2, int y2);
extern void         op_anim_mgp_setup_end (Anmid anmid);
#define OPC_ANIM_VERTEX_ICON_CTR    0   /* p_an_const.h:382, adp_pub.h:364 */

extern OpT_uInt32   op_apptrack_type_register (Apptrackhandle apptrack_hndl, const char* app_type_name);
extern char*        op_apptrack_type_name_get (Apptrackhandle apptrack_hndl, OpT_uInt32 app_type_id);
extern OpT_uInt32   op_apptrack_instance_create (Apptrackhandle apptrack_hndl, Objid source,
                                                 OpT_uInt32 app_type_id, const char* app_instance_name);
extern Compcode     op_apptrack_instance_complete (Apptrackhandle apptrack_hndl, OpT_uInt32 instance_id);
extern Compcode     op_apptrack_pk_tag (Apptrackhandle apptrack_hndl, Packet* pkptr, OpT_uInt32 app_instance_id);
extern Compcode     op_apptrack_pk_type_info_get (Apptrackhandle apptrack_hndl, Packet* pkptr,
                                                  int* num_types, OpT_uInt32** app_types_array);
extern Compcode     op_apptrack_pk_reception_record (Apptrackhandle apptrack_hndl, Packet* pkptr);
extern Compcode     op_apptrack_rx_record (Apptrackhandle apptrack_hndl, Packet* pkptr);
extern Compcode     op_apptrack_rx_processing_disable (Objid rx_objid);
extern Compcode     op_apptrack_tx_enqueue_flag (Packet* pkptr);

extern Compcode     op_sar_rsgbuf_bits_flush_abs (Sbhandle sb_hndl, SimT_Sar_Size first_bit, SimT_Sar_Size num_bits);
extern Compcode     op_sar_rsgbuf_lbl_seg_range_get (Sbhandle sb_hndl, VosT_Int64 label,
                                                     SimT_Sar_Size* first_bit_ptr, SimT_Sar_Size* num_bits_ptr);
extern void         op_sar_rsgbuf_seg_insert (Sbhandle sb_hndl, Packet* segpk_ptr, VosT_Int64 label, SimT_Sar_Size index);
extern List*        op_sar_seg_parent_packets_access (Packet* segpk_ptr);

extern Compcode     op_radio_antenna_point_info_get (Objid antenna_objid, double* point_phi_ptr, double* point_theta_ptr);
extern Pattern_Handle op_tbl_pattern_get (Objid antenna_id);

extern void*        op_tbl_modulation_get (const char* name);
extern double       op_tbl_pat_gain (void* pattern, double phi, double theta);
extern double       op_td_get_dbl (const Packet* pkptr, int index);
extern int          op_td_get_int (const Packet* pkptr, int index);
extern void         op_td_set_dbl (Packet* pkptr, int index, double value);
extern void         op_td_set_int (Packet* pkptr, int index, int value);

/* ---- the External System Interface: REFUSED BY NAME (issue #249, 2026-12-22) ----
 * Co-simulation through an `esys` module. Nothing in the studied installation calls any of these
 * seven (0 of the 555 sources under ~/opnet_std/std) and none of its 404 node models holds an
 * esys module, so there is no behaviour to match and no caller to serve; sim/docs/process.md
 * section 13.1 has the counts and what implementing it would take. They are declared so that a
 * file which mentions them compiles, and each definition in the shim aborts naming itself.
 *
 * PROVENANCE: the types, the constants and the seven signatures below are the reference's own,
 * copied from the kernel include tree at ~/opnet_std/kernel_include/ (sys/include on the VM):
 *   SimT_Esys_Compcode, Esys_Compcode, Esys_Interface   p_esys_type.h:28-43
 *   OPC_ESYS_NAME_*, _INTERFACE_DIMENSION_INVALID,
 *   OPC_ESYS_NOTIFY_*                                   p_esys_const.h:24-32
 *   OPC_ESYS_TYPE_*, OPC_ESYS_DIR_*, OPC_ESYS_SIDE_*    opnet_constants.h:208-226
 *   SimT_Vvec_Vstruct, SimT_Vvec_Vector                 p_vvec_type.h:31-37
 *   the six prim_esys_interface_* prototypes            esys_prim_prototypes.h:21-41
 *   prim_intrpt_esys_interface                          irpt_prim_prototypes.h:66-67
 * ADAPTED in one respect: the reference spells the seven as cover macros over prim_* that pass a
 * simulation context (op_kp_cover.h:332-341, :652); here, as everywhere in this header, the op_*
 * name is the function and there is no context argument. `OpT_uInt32` is written `unsigned int`. */
typedef enum
    {
        OPC_ESYS_SUCCESS,
        OPC_ESYS_INTERFACE_INVALID,
        OPC_ESYS_INTERFACE_DIRECTION_INVALID,
        OPC_ESYS_INTERFACE_UNCONNECTED,
        OPC_ESYS_INTERFACE_NOTVECTOR,
        OPC_ESYS_VALUE_TYPE_INVALID,
        OPC_ESYS_INDEX_INVALID,
        OPC_ESYS_NOMEM,
        OPC_ESYS_BAD_SCHEDULE_TIME
    } SimT_Esys_Compcode;

typedef SimT_Esys_Compcode      Esys_Compcode;
typedef Objid                   SimT_Esys_Interface;
typedef SimT_Esys_Interface     Esys_Interface;

/* opaque internal type */
typedef struct SimT_Vvec_Vstruct SimT_Vvec_Vstruct;

typedef struct SimT_Vvec_Vector
    {
    SimT_Vvec_Vstruct*  vector_ptr;
    unsigned int        id_validation;
    } SimT_Vvec_Vector;

/* port name-type request flag */
#define OPC_ESYS_NAME_GLOBAL    1
#define OPC_ESYS_NAME_LOCAL     2

/* interface dimension constant */
#define OPC_ESYS_INTERFACE_DIMENSION_INVALID    -1

/* Special time values */
#define OPC_ESYS_NOTIFY_IMMEDIATELY (-3.0)
#define OPC_ESYS_NOTIFY_NEVER       (-4.0)

#define OPC_ESYS_TYPE_INTEGER       0
#define OPC_ESYS_TYPE_DOUBLE        1
#define OPC_ESYS_TYPE_STRING        2
#define OPC_ESYS_TYPE_BOOLEAN       3
#define OPC_ESYS_TYPE_STDLOGIC      4
#define OPC_ESYS_TYPE_BIT           5
#define OPC_ESYS_TYPE_CHARACTER     6
#define OPC_ESYS_TYPE_POINTER       7
#define OPC_ESYS_TYPE_UNDEFINED     8

#define OPC_ESYS_DIR_IN             0
#define OPC_ESYS_DIR_OUT            1
#define OPC_ESYS_DIR_INOUT          2
#define OPC_ESYS_DIR_NC             3

#define OPC_ESYS_SIDE_TOP           1
#define OPC_ESYS_SIDE_BOTTOM        2
#define OPC_ESYS_SIDE_LEFT          3
#define OPC_ESYS_SIDE_RIGHT         4

extern Esys_Compcode  op_esys_interface_array_get (Esys_Interface iface, void * array, int start_offset);
extern Evhandle       op_esys_interface_array_set (Esys_Interface iface, double schedule_time, void * array, int start_offset);
extern Esys_Compcode  op_esys_interface_value_get (Esys_Interface iface, void * value, int index);
extern Evhandle       op_esys_interface_value_set (Esys_Interface iface, double schedule_time, ...);
extern Esys_Compcode  op_esys_interface_vector_get (Esys_Interface iface, SimT_Vvec_Vector vector, int offset);
extern Evhandle       op_esys_interface_vector_set (Esys_Interface iface, double schedule_time, SimT_Vvec_Vector vector, int start_offset);
extern Esys_Interface op_intrpt_esys_interface (void);

#if defined(__cplusplus)
}   /* extern "C" */
#endif

/* ------------------------------------------------------------------------------------------
 * Typed pointers handed to the kernel's untyped out-parameters, in C only.
 *
 * The prototypes above are the kernel's own and are NOT what is adapted here: pk_prim_prototypes.h
 * :157, :189-191, :256, :263 and ici_prim_prototypes.h:42 declare `void **value_ptr` and the two
 * procedure types of p_pk_type.h:79-80, exactly as above. What does not fit them is the reference's
 * own call sites. gdc/gdc_server.pr.c:641 passes `&registration_message_ptr`, a `GdcT_...**`, where
 * the parameter is `void**`; docsis/docsis_cm.pr.c:413-414 passes docsis_msg_mac_hdr_copy, which
 * is `DocsisT_MAC_Header* (DocsisT_MAC_Header*)` (include/docsis_msg_support.h:34), where the
 * parameter is SimT_Pk_Fd_Struct_Copy_Proc. Both are constraint violations in ISO C. The compilers
 * the reference was built with warn and convert; GCC 14 and later refuse them outright
 * (-Wincompatible-pointer-types became an error by default, and -w does not lower it), which is
 * what stopped gdc_client, gdc_dispatch, gdc_server, haipe_ike, ike_dispatch, tdma_mac, docsis_cm
 * and h323_mgr in the bulk census (sim/docs/bulk-import.md, causes 1, 10, 12 and 13).
 *
 * In the reference every one of these names is itself a macro over the kernel's prim_* procedure
 * (op_kp_cover.h:496, :1130-1132, :1188-1190, :1243-1245, :1274-1276, :1294-1296), so covering
 * them with a macro changes nothing a model can observe. Each cover converts what the reference's
 * compilers converted -- the out-parameter to `void**` (or `const void**`), the copy and destroy
 * procedures to the kernel's procedure types -- and nothing else: the packet, the name, the index,
 * the size and the value keep their prototype's type checks. The call goes to the very same
 * procedure, so the cover is a conversion at the call site and not a behaviour.
 *
 * What it costs: a pointer of the wrong level -- an `int*` where a pointer's address belongs --
 * passes as well, where the prototype alone would have refused it. The reference's compilers let
 * that through too. C++ is not covered: no reference file is C++, and the shim's own definitions
 * (src/opnet_c_shim.cpp) must see the plain names.
 * ---------------------------------------------------------------------------------------- */
#if !defined(__cplusplus)
#define op_pk_nfd_get_ptr(pkptr, fd_name, value_ptr) \
    (op_pk_nfd_get_ptr) ((pkptr), (fd_name), (void**) (value_ptr))
#define op_pk_nfd_access_read_only_ptr(pkptr, fd_name, value_ptr) \
    (op_pk_nfd_access_read_only_ptr) ((pkptr), (fd_name), (const void**) (value_ptr))
#define op_pk_fd_get_ptr(pkptr, fd_index, value_ptr) \
    (op_pk_fd_get_ptr) ((pkptr), (fd_index), (void**) (value_ptr))
#define op_pk_fd_access_ptr(pkptr, fd_index, value_ptr) \
    (op_pk_fd_access_ptr) ((pkptr), (fd_index), (void**) (value_ptr))
#define op_pk_fd_access_read_only_ptr(pkptr, fd_index, value_ptr) \
    (op_pk_fd_access_read_only_ptr) ((pkptr), (fd_index), (const void**) (value_ptr))
#define op_ici_attr_get_ptr(iciptr, attr_name, value_ptr) \
    (op_ici_attr_get_ptr) ((iciptr), (attr_name), (void**) (value_ptr))
#define op_pk_fd_set_ptr(pkptr, fd_index, value, fd_size, copy_proc, dealloc_proc, alloc_size) \
    (op_pk_fd_set_ptr) ((pkptr), (fd_index), (value), (fd_size), \
                        (SimT_Pk_Fd_Struct_Copy_Proc) (copy_proc), \
                        (SimT_Pk_Fd_Struct_Dealloc_Proc) (dealloc_proc), (alloc_size))
#define op_pk_nfd_set_ptr(pkptr, fd_name, value, copy_proc, dealloc_proc, alloc_size) \
    (op_pk_nfd_set_ptr) ((pkptr), (fd_name), (value), \
                         (SimT_Pk_Fd_Struct_Copy_Proc) (copy_proc), \
                         (SimT_Pk_Fd_Struct_Dealloc_Proc) (dealloc_proc), (alloc_size))
#endif

/* ------------------------------------------------------------------------------------------
 * The kernel header pulls the prg (program support) library in for its callers, exactly as it
 * pulls <stdio.h> in at the top. This was NOT assumed; it is what the corpus says. Two reference
 * headers settle it on their own: include/oms_dt.h includes `<opnet.h>` and nothing else, and
 * declares a `PrgT_List` member at line 55; include/oms_dim_stat_support.h includes "opnet.h" and
 * nothing else, and declares a `PrgT_String_Hash_Table*` at line 49. Neither can see a prg header
 * by any other route, so opnet.h is the route.
 *
 * It has to be LAST. Three prg headers need the kernel's own types -- prg_mem_funcs.h takes
 * Pmohandle and Cmohandle, prg_string_funcs.h takes OpT_Int64 -- and they include <opnet.h> to
 * get them. Placed here, both include orders work: a file that reaches opnet.h first has the
 * types declared before prg.h is read, and a file that reaches a prg header first re-enters
 * opnet.h, runs it to this line, finds prg.h's guard already set, and returns with the types in
 * hand.
 * ---------------------------------------------------------------------------------------- */
#include <prg.h>

/* The FSM macros a generated .pr.c is written against. Separate file because they are a
 * different kind of thing from everything above: the declarations above are a calling
 * convention, those are an execution model, and which of the two a reader is looking at matters.
 * It comes after <prg.h> for the same reason <prg.h> comes last: it needs VosT_Obtype and size_t
 * from above, and nothing in prg needs it. */
#include <opnet_fsm.h>

/* The ETS names the simulation kernel implements, ref/include/p_ets.h, copied verbatim. The
 * reference's own opnet.h includes it (kernel_include/opnet.h:154), after the KP prototypes and
 * the prg headers, as here. kernel_include/ovis_base.h:311-312 relies on that: under OPD_DES it
 * includes "opnet.h" and nothing else, then declares a procedure taking EtsT_Model_Handle (:318).
 * p_ets.h is empty unless OPD_DES is set (kernel_include/p_ets.h:19), and
 * sim/modules/refport/CMakeLists.txt sets it. C only, for the reason vos.h is: EtsT_Boolean is
 * vos.h's VosT_Boolean (kernel_include/p_ets.h:40). Line numbers are the kernel file's; the copies
 * under ref/include are offset by their provenance header. */
#if !defined(__cplusplus)
#include <p_ets.h>
#endif

#endif /* NETLAB_OPNET_H_INCL_ */
