# picotls (core + minicrypto), as embedded in netlab

| | |
|---|---|
| upstream | https://github.com/h2o/picotls |
| commit | `e446233b4100ebcdec60901c05bfb7f4cd369c5d` (2026-10-27) - the commit picoquic `55c35533` pins as `PICOQUIC_FETCH_PTLS_DEFAULT_TAG` |
| licence | MIT (`LICENSE` here: picotls has no licence file, so its README's licence section and the notice every source file carries are reproduced verbatim) |
| bundled in picotls | `deps/cifra` - CC0 1.0, `deps/cifra/COPYING`, verbatim; `deps/micro-ecc` - BSD 2-clause, "Copyright (c) 2014, Kenneth MacKay", `deps/micro-ecc/LICENSE.txt`, verbatim. Both are plain directories of the picotls repository at that commit, not submodules. |
| imported | 2026-12-23, as picoquic's TLS 1.3 stack (`sim/third_party/picoquic`) |

## What was taken

The files of upstream's `picotls-core` and `picotls-minicrypto` targets that picoquic's link
closure reaches (measured the same way as picoquic's, PROVENANCE.md there), with the headers
they include, at the same paths:

    lib/picotls.c lib/hpke.c lib/pembase64.c lib/asn1.c lib/minicrypto-pem.c lib/uecc.c
    lib/cifra/aes128.c lib/cifra/aes256.c lib/cifra/chacha20.c lib/cifra/x25519.c lib/cifra/random.c
    deps/micro-ecc/uECC.c
    deps/cifra/src/{aes,blockwise,chacha20,curve25519,gcm,gf128,modes,poly1305,sha256,sha512}.c
    deps/cifra/src/curve25519.tweetnacl.c   (not compiled: curve25519.c includes it)

23 C files, 22 compiled; 20 184 lines with headers. Left out: the OpenSSL, mbedTLS, fusion and AEGIS
bindings, `lib/cifra.c` (the binding's suite list, which picoquic does not use), cifra's DRBG,
HMAC and hash-wrapper sources (only the replaced `random.c` used them) and every test.

Build: `CMakeLists.txt` here (ours), C (gnu11), `PTLS_WITHOUT_OPENSSL`, `_GNU_SOURCE`, and
`CF_SIDE_CHANNEL_PROTECTION=0` - a cifra configuration macro, not a code change: with it on (the
default) every AES S-box lookup reads all 256 entries to defeat a cache-timing attacker, which a
simulation has none of, at a cost measured on the oracle (gprof, 2026-12-23) as 96 % of a
transfer's run time; the cipher's output is the same either way (a 3 s oracle transfer delivered
the same 2 242 582 bytes with and without it).

## What was changed

**P1. minicrypto's random source is a selectable per-thread hook (`lib/cifra/random.c`).**
Upstream's `ptls_minicrypto_random_bytes` draws from a thread-local SHA-256 DRBG seeded from
`/dev/urandom`. It is what picoquic installs as every TLS context's `random_bytes`, and x25519
key generation calls it directly. It now forwards to the function and context the caller
selected for the thread (`ptls_netlab_random_select`, new header
`include/picotls/netlab_random.h`, ours), and aborts when nothing is selected. `sim/modules/quic`
selects the endpoint's own stream, seeded from the simulation's random streams, around every call
into picoquic. The upstream licence notice at the head of the file is kept; the entropy reader and
the DRBG are removed from the file, and the replacement is marked `NETLAB MODIFICATION`.

micro-ecc's own RNG pointer (`uECC_set_rng`; by default `/dev/urandom` on Linux) is not changed
in the source: `sim/modules/quic` points it once, at initialisation, at the same hook.

Nothing else is changed.
