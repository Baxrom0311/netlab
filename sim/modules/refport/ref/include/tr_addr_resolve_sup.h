/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/tr_addr_resolve_sup.h (2820 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of tr/tr_mac_op_v2.pr.c.
 */
/* tr_addr_resolve_sup.h */


/****************************************/
/*      Copyright (c) 1986-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Prevent multiple includes */
#ifndef	HEADER_FILE_tr_addr_resolve
#define	HEADER_FILE_tr_addr_resolve


#if defined (__cplusplus)
extern "C" {
#endif

/* Defines. */
#define RING_NUMBER_STATIC		 	0
#define RING_NUMBER_DYNAMIC		   -2
#define	RING_REGISTER				0
#define	RING_INFO_QUERY				1
#define RING_NEEDS_TO_BE_REGISTERED	2
#define	RING_ALREADY_REGISTERED		3
#define	RING_REG_STATUS_QUERY		4

#define ADDR_STATIC		 	0
#define ADDR_DYNAMIC	   -2
#define ADDR_UNINITIALIZED -1

#define	ADDR_REGISTER		0
#define ADDR_QUERY			1

#define	INITIALIZE			0
#define ADDRC_CHECK 		1

#define TR_GATEWAY		   -1
#define TR_GENERATOR		1

#define TR_MAX_STATIONS  	1024

/* Symbolic constant for export */
#ifndef TRC_EXPORT
#define TRC_EXPORT
#endif

/* Data Structures. */
/***** Dynamic Address Resolution. *****/


typedef struct
	{
	int		address;
	Objid		module_id;
        int		type;
	} Addr_Info;

typedef struct
    {
    int		high_addr;
    int		low_addr;
    }Tr_Dest_Addr;


/***** Token Ring Attribute Structures. *****/
typedef struct	
    {
    /* Ring Attributes */
    double	BPS;
    double	Round_Trip_Time;

    /* Token Acceleration Mechanism */
    double			Tk_Block_Base_Time;
    OpT_Int64		Tk_Block_Base_Station;
    int				Tk_Blocked;
    double			Tk_Hop_Delay [TR_MAX_STATIONS];
    int				Tk_Accelerate;
    int				Num_Stations;
    OpT_Int64		Min_Address;
    Objid			Address_Table [TR_MAX_STATIONS];
    int				Last_Written_Prio;
	int				spawn_token_station;

    /* A Boolean flag toggled by the diagnostic flag of the module. */
    int				Trace;

    } TrT_Ring_Attrs;

/***** Dynamic Ring ID Resolution. *****/
typedef struct
	{
	int					identifier;
	int					type;
	TrT_Ring_Attrs*		tr_ring_attrs_ptr;
	List*				mod_objids_list;
	int					status;
	List*				addr_list;
	int					max_address;
	int					highest_addr;
	int					lowest_addr;
	} Tr_Ring_Info;

typedef struct
	{
	int				num_valid;
	int*			valid_addr_array;
	} TrT_Valid_Array;


/* Functions */
TRC_EXPORT TrT_Ring_Attrs*		tr_ring_id_resolve (int* ring_id_ptr, const char attr_name[256], List* module_id_list, int* mode_ptr);
TRC_EXPORT int					tr_ring_register_status_get (int ring_identifier, Objid mod_objid);
TRC_EXPORT TrT_Ring_Attrs*		tr_ring_attr_ptr_get (int ring_identifier);
TRC_EXPORT int					tr_address_resolve (List* module_id_list, const char attr_name[256], int index, int code);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif
