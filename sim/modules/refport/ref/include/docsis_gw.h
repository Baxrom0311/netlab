/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/docsis_gw.h (1177 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of docsis_cmts, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/****************************************/
/*        Copyright (c) 2000-2008       */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*     7255 Woodmont Av., Suite 250     */
/*     Bethesda, MD 20814, U.S.A.       */
/*         All Rights Reserved.         */
/****************************************/

#ifndef DOCSIS_GW_H
#define DOCSIS_GW_H

#if defined (__cplusplus)
extern "C" {
#endif

#define DOCSIS_ETH_MAP_ADDR_NULL	-21

typedef struct DocsisT_Node_Object
    {
    Objid           objid;
	Objid			prev_nd_objid;
    int             eth_address;
    } DocsisT_Node_Object;

/* DocsisT_Node_Collection: used to walk through the DOCSIS	*/
/* network as part of the ethernet address mapping creation	*/
typedef struct
    {
	List*			useful_node_collection_lptr;
    List*			visited_node_lptr;
    } DocsisT_Node_Collection;

/* Functions from docsis_gw.ex.c 		*/
void 		docsis_ethernet_mac_addr_map_build (int root_node_address);
int 		docsis_ethernet_to_docsis_address_convert (int ethernet_address);
void 		docsis_ethernet_to_docsis_addr_map_print (void);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif
