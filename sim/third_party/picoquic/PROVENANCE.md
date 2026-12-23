# picoquic, as embedded in netlab

| | |
|---|---|
| upstream | https://github.com/private-octopus/picoquic |
| commit | `55c3553324cec2a93c5910957b9fd1bc03e49f60` (2026-12-22, "Merge pull request #2488 from private-octopus/signal-failed-path") |
| licence | MIT, `LICENSE` here, verbatim ("Copyright (c) 2017 Private Octopus") |
| imported | 2026-12-23, for `sim/modules/quic` (issue #298) |
| used by | `sim/modules/quic` only, through `picoquic.h`, `picoquic_internal.h` and `tls_api.h` (included by `src/endpoint.cpp` and nothing else) |

## What was taken

35 of the 61 files of upstream's `picoquic-core` library target (`picoquic/*.c`), and the 21
headers they include, copied unchanged into `picoquic/` except for the change listed below:

    bbr.c bbr1.c c4.c cc_common.c cubic.c ech.c fastcc.c frames.c intformat.c loss_recovery.c
    newreno.c pacing.c packet.c paths.c picohash.c picoquic_ptls_minicrypto.c picorbtree.c
    picosplay.c port_blocking.c prague.c quicctx.c register_all_cc_algorithms.c sacks.c scone.c
    sender.c siphash.c spinbit.c streams.c ticket_store.c timing.c tls_api.c token_store.c
    transport.c unified_log.c util.c

**How the set was chosen: the link closure, measured.** The native oracle
(`~/netlab-oracles/picoquic/quic_dumbbell.c`, which drives the same API this module does) was
linked against upstream's own `libpicoquic-core.a`, `libpicotls-core.a` and
`libpicotls-minicrypto.a` with `-Wl,-Map`, and the archive members the linker pulled in are the
list above plus `sim_link.c` (the oracle's link, not needed here). Measured 2026-12-23. The 26
files left out are sockets and event loops (`picosocks.c`, `sockloop.c`, `picoquic_af_xdp.c`,
`picoquic_l3tx.c`, `picoquic_neigh.c`), the OpenSSL and mbedTLS bindings, logging back ends
(`logger.c`, `logwriter.c`, `performance_log.c` and the `*_names.c` tables), `config.c`,
`bytestream.c`, `qmux.c`, `picoquic_lb.c`, `dualq_aqm.c` and `sim_link.c`. 35 files, 43 977
lines of C; with headers 50 679.

Build: `CMakeLists.txt` here (ours), C (gnu11), definitions `PTLS_WITHOUT_OPENSSL` and
`DISABLE_DEBUG_PRINTF`, warnings off (`-w`: upstream's to fix, not ours), sanitizers on in the
development build like the rest of the tree.

## What was changed

**Q1. The public random generator's state is per endpoint (`picoquic/tls_api.c`).** Upstream
keeps the state of its non-cryptographic generator (`public_random_seed[16]`,
`public_random_index`, `public_random_obfuscator`) in process-wide statics, written by every
picoquic context of the process. Two endpoints driven by two threads would race on it, and even
on one thread the values each endpoint draws would depend on how their calls interleave. The
same state is now a struct (`picoquic_netlab_public_random_t`, new header
`picoquic/picoquic_netlab.h`, ours), one per endpoint, selected for the calling thread with
`picoquic_netlab_public_random_select` around every call into picoquic; a draw with nothing
selected aborts. The generator's arithmetic (xorshift1024*, the multiplier, the obfuscation, the
seeding) is upstream's line for line. The block is marked `NETLAB MODIFICATION` in the file.

Nothing else is changed. In particular `picoquic_crypto_random_provider_fn` stays a
process-wide pointer, set once at initialisation to minicrypto's `ptls_minicrypto_random_bytes`:
what it reaches is made per endpoint in picotls instead (picotls change P1), because picotls
calls that function from places that have no picoquic context to consult (x25519 key generation).

## Process-wide state that remains, and why it is safe

- Registration tables (`picoquic_cipher_suites`, `picoquic_key_exchanges`, the congestion
  algorithm list, `tls_api_is_init`): written once by `picoquic_tls_api_init` and
  `picoquic_register_all_congestion_control_algorithms`, which `sim/modules/quic` calls under
  `std::call_once` before any endpoint exists, and only read afterwards.
- `util.c`'s `debug_out` / `debug_suspended`: never set (debug printing is compiled out).
- Wall-clock reads (`picoquic_current_time`, `quicctx.c` and `util.c`): reached only when a
  context has no simulated time; every netlab endpoint is created with `p_simulated_time`.
