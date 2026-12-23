# picotls core + the minicrypto binding (cifra, micro-ecc) - see PROVENANCE.md. The file list is
# upstream's picotls-core and picotls-minicrypto targets reduced to what picoquic links (the link
# closure measured on 2026-12-23, PROVENANCE.md).
add_library(netlab_picotls STATIC
  lib/picotls.c
  lib/hpke.c
  lib/pembase64.c
  lib/asn1.c
  lib/minicrypto-pem.c
  lib/uecc.c
  lib/cifra/aes128.c
  lib/cifra/aes256.c
  lib/cifra/chacha20.c
  lib/cifra/x25519.c
  lib/cifra/random.c
  deps/micro-ecc/uECC.c
  deps/cifra/src/aes.c
  deps/cifra/src/blockwise.c
  deps/cifra/src/chacha20.c
  deps/cifra/src/curve25519.c
  deps/cifra/src/gcm.c
  deps/cifra/src/gf128.c
  deps/cifra/src/modes.c
  deps/cifra/src/poly1305.c
  deps/cifra/src/sha256.c
  deps/cifra/src/sha512.c)
target_include_directories(netlab_picotls SYSTEM PUBLIC include deps/micro-ecc)
target_include_directories(netlab_picotls PRIVATE deps/cifra/src/ext deps/cifra/src)
# PTLS_WITHOUT_OPENSSL: minicrypto only. CF_SIDE_CHANNEL_PROTECTION=0: cifra's constant-time
# table scans (every S-box lookup reads all 256 entries) protect a key from a co-resident
# attacker, which a simulation has none of; they cost 96 % of a transfer's run time (gprof of
# the oracle, 2026-12-23) and the cipher's output is the same either way.
target_compile_definitions(netlab_picotls PUBLIC PTLS_WITHOUT_OPENSSL PRIVATE _GNU_SOURCE CF_SIDE_CHANNEL_PROTECTION=0)
target_link_libraries(netlab_picotls PRIVATE netlab_third_party_flags)
