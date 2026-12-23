/*
 * NETLAB ADDITION (not from upstream picotls; sim/third_party/picotls/PROVENANCE.md, change P1).
 * Written for netlab, same terms as the rest of netlab. The per-thread random hook that replaces
 * minicrypto's operating-system entropy: see lib/cifra/random.c.
 */
#ifndef picotls_netlab_random_h
#define picotls_netlab_random_h

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*ptls_netlab_random_fn)(void *ctx, void *buf, size_t len);

/* Selects the stream every random draw of this thread comes from until the next call; NULL
 * deselects. ptls_minicrypto_random_bytes aborts when nothing is selected. */
void ptls_netlab_random_select(ptls_netlab_random_fn fn, void *ctx);
int ptls_netlab_random_selected(void);

#ifdef __cplusplus
}
#endif

#endif
