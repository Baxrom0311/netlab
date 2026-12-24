#ifndef NETLAB_REFPORT_IGRP_STRUCT_H
#define NETLAB_REFPORT_IGRP_STRUCT_H
/* The reference's IgrpT_Rte_Update_Set, read and built in C (src/igrp_struct.c).
 * PROVENANCE: ours. */
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
/* The number of updates, or -1 for a set that is not well formed. */
int netlab_igrp_updates_count (const void* set);
/* Update i: its destination, delay, bandwidth, mtu, reliability and load, and its hop count. */
void netlab_igrp_update_read (const void* set, int i, unsigned int* dest, double values[5], int* hopcount);
void* netlab_igrp_updates_create (int n);
void netlab_igrp_update_write (void* set, int i, unsigned int dest, const double values[5], int hopcount);
void* netlab_igrp_updates_copy (void* set, size_t size);
void netlab_igrp_updates_destroy (void* set);
#ifdef __cplusplus
}
#endif
#endif
