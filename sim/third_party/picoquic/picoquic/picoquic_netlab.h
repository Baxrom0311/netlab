/*
 * NETLAB ADDITION (not from upstream picoquic; sim/third_party/picoquic/PROVENANCE.md, change Q1).
 * Written for netlab, same terms as the rest of netlab. The per-context state of picoquic's
 * public (non-cryptographic) random generator, which upstream keeps in process-wide statics in
 * tls_api.c. The caller selects one for the calling thread around every call into picoquic.
 */
#ifndef PICOQUIC_NETLAB_H
#define PICOQUIC_NETLAB_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct st_picoquic_netlab_public_random_t {
    uint64_t seed[16];
    int index;
    uint64_t obfuscator;
} picoquic_netlab_public_random_t;

/* Upstream's initial state: seed {1, ..., 16}, index 0, obfuscator 0x5555555555555555. */
void picoquic_netlab_public_random_init(picoquic_netlab_public_random_t* r);
/* Every public random draw of this thread uses `r` until the next call; NULL deselects, and a
 * draw with nothing selected aborts. */
void picoquic_netlab_public_random_select(picoquic_netlab_public_random_t* r);

#ifdef __cplusplus
}
#endif

#endif
