/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5,
 * C:\Program Files\OPNET\14.5.A\sys\include\ovis_mapping.h on the reference VM, via the local copy at
 * ~/opnet_std/kernel_include/ovis_mapping.h (5405 bytes). Not our work. Used under the permission
 * recorded in sim/CONTRACT.md. The only change is this header.
 *
 * OVIS entity mapping. Included by ovis.h:17.
 */
/* ovis_mapping.h */
/* Public definitions for mapping library */

/****************************************/
/*  	    Copyright (c)  1986-2007			*/
/*      by OPNET Technologies, Inc.     */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*          All Rights Reserved.        */
/****************************************/

#ifndef HDR_OVIS_MAPPING_H
#define HDR_OVIS_MAPPING_H

#include "ovis_entity.h"

#if defined (__cplusplus)
extern "C" {
#endif

/* loading specified network model */
/* string_arg is an arbitrary string from the pref.  */
typedef void * (*OvisT_Mapping_Load_Proc) (EtsT_Model_Handle network_model,
	const char * string_arg, OvisT_Compcode * compcode_ptr);

/* unload network model */
typedef void (*OvisT_Mapping_Unload_Proc) (void * state_ptr);

/* enable 3DNV visualization for site ('top' first time, specific site when creating */
typedef OvisT_Compcode (*OvisT_Mapping_Enable_Proc) (
	EtsT_Obj_Handle obj_handle, void * state_ptr);

/* disable 3DNV visualization for site ('top' when turning off entire visualization, specific site when destroying site) */
typedef OvisT_Compcode (*OvisT_Mapping_Disable_Proc) (
	EtsT_Obj_Handle obj_handle, void * state_ptr);

/* React to potential attribute changes */
typedef void (*OvisT_Mapping_Attribute_Change_Proc) (EtsT_Obj_Handle obj_handle,
	const char * attr_name, void * state_ptr);

/* GUI configuration of library */
#if defined (OPD_GUI)
/* None at the moment */
#endif

/* Access to node-specific mapping */
typedef enum OvisT_Mapping_Stage 
	{
	OvisC_Mapping_Enable,
	OvisC_Mapping_Disable,
	OvisC_Mapping_Attribute_Change
	} OvisT_Mapping_Stage;

/* user_info_ptr is arbitrary data passed from global to node.  */
/* Not tied to the state_ptr of the global callback.            */
/* 'attribute_name' is only appropriate for OvisC_Mapping_Attribute_Change */
typedef OvisT_Entity * (*OvisT_Mapping_Node_Proc) (EtsT_Obj_Handle node_hndl, 
	OvisT_Mapping_Stage stage, const char * attribute_name,
	void * user_info_ptr);
	
OVIS_EXPORT OvisT_Mapping_Node_Proc 
Ovis_Node_Mapping_Get (EtsT_Obj_Handle node_hndl);

#if defined (OPD_DES) && defined (__cplusplus)
} /* end of 'extern "C" {' */
#  if defined (OPD_OVIS_VRLINK_API)
/* VR-LINK version of RTI Discover event */
typedef OvisT_Entity * (*OvisT_Mapping_Discover_Proc_Vrlink) (
	DtHlaObject * obj_ptr, void * user_state_ptr);
#else
typedef OvisT_Entity * (*OvisT_Mapping_Discover_Proc_Vrlink)(void);
#  endif /* OPD_OVIS_VRLINK_API */

#  if defined (OPD_OVIS_RTI_API)
#    if !defined (OPD_OVIS_RTI1516)
/* RTI version of RTI Discover event (unused if VR-LINK version provided) */
typedef OvisT_Entity * (*OvisT_Mapping_Discover_Proc_Rti) (
	RTI::ObjectHandle rti_obj_handle,
	RTI::ObjectClassHandle obj_class, const char * obj_name,
	const RTI::AttributeHandleValuePairSet & attributes,
	void * user_state_ptr);

/* API available to HLA module to allow 3DNV module to perform its mapping */
#      if !defined (OPD_PARALLEL) && !defined (OPD_64BIT_SPACE)
OVIS_EXPORT SimT_Objid 
Ovis_Mapping_Check (RTI::ObjectHandle rti_obj_handle,
	RTI::ObjectClassHandle obj_class, const char * obj_name,
	const RTI::AttributeHandleValuePairSet & attributes);
#      else /* Parallel or 64-bit */
#define Ovis_Mapping_Check (rti_obj_handle, obj_class, obj_name, attributes) \
	OPC_OBJID_INALID
#      endif /* Parallel or 64 bit? */
#    else /* HLA 1516 */
typedef OvisT_Entity * (*OvisT_Mapping_Discover_Proc_Rti) (
	RTI::ObjectHandle rti_obj_handle,
	RTI::ObjectClassHandle obj_class, 
	std::wstring const & obj_name,
	AttributeHandleValueMap const & attributes,
	VariableLengthData const & tag,
	void * user_state_ptr);
#    endif /* HLA 1.3 or 1516? */
#  else
typedef OvisT_Entity * (*OvisT_Mapping_Discover_Proc_Rti)(void);
#define Ovis_Mapping_Check (rti_obj_handle, obj_class, obj_name, attributes) \
	OPC_OBJID_INALID
#  endif /* OPD_OVIS_RTI_API */

/* Resume C linkage */
extern "C" {

#  else /* GUI invocation or not compiling with C++ */
/* Just a placeholder for later struct.  						*/
/* One must NOT provide such a function, just a NIL pointer.	*/
typedef OvisT_Entity * (*OvisT_Mapping_Discover_Proc_Vrlink)(void);
typedef OvisT_Entity * (*OvisT_Mapping_Discover_Proc_Rti)(void);
#define Ovis_Mapping_Check (rti_obj_handle, obj_class, obj_name, attributes) \
	OPC_OBJID_INALID
#endif /* OPD_DES */

/* Loading library X...dll/so will invoke X_init to obtain the following data.*/
struct OvisT_Mapping_Init
	{
	const char * 				description;
	OvisT_Mapping_Load_Proc 	load_proc;
	OvisT_Mapping_Unload_Proc 	unload_proc;
	OvisT_Mapping_Enable_Proc 	enable_proc;
	OvisT_Mapping_Disable_Proc	disable_proc;
	OvisT_Mapping_Attribute_Change_Proc	attribute_proc;
	OvisT_Mapping_Node_Proc 	node_proc;
#if defined (OPD_DES)
	/* Either MUST be NIL if corresponding API support is not available */
	OvisT_Mapping_Discover_Proc_Vrlink vrlink_proc;
	OvisT_Mapping_Discover_Proc_Rti rti_proc; /* only used if vrlink _proc is nil */
#else /* GUI-specific callbacks */
	/* None for the moment */
#endif
};

typedef struct OvisT_Mapping_Init OvisT_Mapping_Init;

/* The returned value should be a pointer to a static internal structure */
typedef OvisT_Mapping_Init * (*OvisT_Mapping_Init_Proc)(void);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* HDR_OVIS_MAPPING_H */
