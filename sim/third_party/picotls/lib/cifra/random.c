/*
 * Copyright (c) 2016-2019 DeNA Co., Ltd., Kazuho Oku, Christian Huitema
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to
 * deal in the Software without restriction, including without limitation the
 * rights to use, copy, modify, merge, publish, distribute, sublicense, and/or
 * sell copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
 * FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS
 * IN THE SOFTWARE.
 */
/*
 * NETLAB MODIFICATION (sim/third_party/picotls/PROVENANCE.md, change P1). Upstream draws from a
 * thread-local SHA-256 DRBG seeded from /dev/urandom (or CryptGenRandom / BCryptGenRandom). In
 * netlab every random byte must come from the simulation's own random streams, or two runs of
 * one scenario differ: this function, which picotls installs as `ptls_context_t::random_bytes`
 * and which x25519.c calls directly, now forwards to a per-thread hook that the caller selects
 * around every call into picotls/picoquic (sim/modules/quic/src/endpoint.cpp selects the stream
 * of the endpoint it is driving). With no hook selected it aborts instead of falling back to the
 * operating system: a draw nobody owns is a determinism defect to be found, not hidden.
 * The upstream entropy reader and DRBG are removed from this file; nothing else is changed.
 */
#include <stdio.h>
#include <stdlib.h>
#include "picotls.h"
#include "picotls/minicrypto.h"
#include "picotls/netlab_random.h"

static PTLS_THREADLOCAL ptls_netlab_random_fn netlab_random_fn = NULL;
static PTLS_THREADLOCAL void *netlab_random_ctx = NULL;

void ptls_netlab_random_select(ptls_netlab_random_fn fn, void *ctx)
{
    netlab_random_fn = fn;
    netlab_random_ctx = ctx;
}

int ptls_netlab_random_selected(void)
{
    return netlab_random_fn != NULL;
}

void ptls_minicrypto_random_bytes(void *buf, size_t len)
{
    if (netlab_random_fn == NULL) {
        fprintf(stderr, "ptls_minicrypto_random_bytes: no netlab random stream selected (determinism defect)\n");
        abort();
    }
    netlab_random_fn(netlab_random_ctx, buf, len);
}
