/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/fddi_addr_resolve_sup_v4.h (3116 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of fddi/fddi_addr_resolve_sup_v4.ex.c.
 */
/* fddi3_addr_resolve_sup.h */


/****************************************/
/*      Copyright (c) 1986-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_FDDI_ADDR_RESOLVE_SUP_H_INCLUDED_
#define _FDDI_ADDR_RESOLVE_SUP_H_INCLUDED_

#if defined (__cplusplus)
extern "C" {
#endif

/* Defines. */
#define RING_NUMBER_STATIC		0
#define RING_NUMBER_DYNAMIC		-2
#define	RING_REGISTER			0
#define	RING_INFO_QUERY			1
#define RING_NEEDS_TO_BE_REGISTERED	2
#define	RING_ALREADY_REGISTERED		3
#define	RING_REG_STATUS_QUERY		4

#define ADDR_STATIC			 0
#define ADDR_DYNAMIC			-2
#define ADDR_UNINITIALIZED		-1

#define AUTO_CALCULATED			-1.0

#define	ADDR_REGISTER			0
#define ADDR_QUERY			1

#define	INITIALIZE		0
#define ADDRC_CHECK 	1

#define FDDI_GATEWAY		-1
#define FDDI_GENERATOR	1

#define	FDDI_MAX_STATIONS	1024	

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
    }Fddi_Dest_Addr;

/***** FDDI Ring Attribute Structures. *****/
typedef struct
    {
    int		enabled;
    double	start_time;
    double	accum;
    double	target_accum;
    }FddiT_Timer;

typedef struct	
    {
    double			fddi_t_opr;
    int				fddi_claim_start;
    double			fddi_tk_block_base_time;
    OpT_Int64		fddi_tk_block_base_station;
    int				fddi_tk_blocked;
    OpT_Int64		fddi_min_station;
    int				fddi_num_stations;
    int				fddi_num_registered;
    Objid			fddi_address_table[FDDI_MAX_STATIONS];
    Evhandle		fddi_trt_handle[FDDI_MAX_STATIONS];
    FddiT_Timer*	fddi_trt[FDDI_MAX_STATIONS];
    double			fddi_trt_exp_time[FDDI_MAX_STATIONS];
    int				fddi_late_ct[FDDI_MAX_STATIONS];
    } FddiT_Ring_Attrs;

/***** Dynamic Ring ID Resolution. *****/
typedef struct
	{
	int			identifier;
        int			type;
        FddiT_Ring_Attrs*	fddi_ring_attrs_ptr;
        List*			mod_objids_list;
        int			status;
        List*	addr_list;
        int	max_address;
        int	highest_addr;
        int	lowest_addr;
        } Fddi_Ring_Info;

typedef struct
	{
	int				num_valid;
	int*			valid_addr_array;
	} FddiT_Valid_Array;



/* Functions */
FddiT_Ring_Attrs*	fddi_ring_id_resolve (int* ring_id_ptr, const char attr_name[256], List* module_id_list, int* mode_ptr);
int					fddi_ring_register_status_get (int ring_identifier, Objid mod_objid);
FddiT_Ring_Attrs*	fddi_ring_attr_ptr_get (int ring_identifier);
int					fddi_address_resolve (List * module_id_list, const char attr_name [256], int index, int code);
double				fddi_sync_bandwidth_assign (const char attr_name[256], List* module_id_list, int ring_identifier);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif


/* End if for protection against multiple includes. */
#endif /* _FDDI_ADDR_RESOLVE_SUP_H_INCLUDED_ */
