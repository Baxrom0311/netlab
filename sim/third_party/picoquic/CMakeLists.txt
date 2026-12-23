# picoquic's core library, reduced to its link closure for netlab's use (35 of the 61 files of
# upstream's picoquic-core target; PROVENANCE.md lists them and why the rest are absent).
add_library(netlab_picoquic STATIC
  picoquic/bbr.c
  picoquic/bbr1.c
  picoquic/c4.c
  picoquic/cc_common.c
  picoquic/cubic.c
  picoquic/ech.c
  picoquic/fastcc.c
  picoquic/frames.c
  picoquic/intformat.c
  picoquic/loss_recovery.c
  picoquic/newreno.c
  picoquic/pacing.c
  picoquic/packet.c
  picoquic/paths.c
  picoquic/picohash.c
  picoquic/picoquic_ptls_minicrypto.c
  picoquic/picorbtree.c
  picoquic/picosplay.c
  picoquic/port_blocking.c
  picoquic/prague.c
  picoquic/quicctx.c
  picoquic/register_all_cc_algorithms.c
  picoquic/sacks.c
  picoquic/scone.c
  picoquic/sender.c
  picoquic/siphash.c
  picoquic/spinbit.c
  picoquic/streams.c
  picoquic/ticket_store.c
  picoquic/timing.c
  picoquic/tls_api.c
  picoquic/token_store.c
  picoquic/transport.c
  picoquic/unified_log.c
  picoquic/util.c)
target_include_directories(netlab_picoquic SYSTEM PUBLIC picoquic)
target_compile_definitions(netlab_picoquic PRIVATE DISABLE_DEBUG_PRINTF)
target_link_libraries(netlab_picoquic PUBLIC netlab_picotls PRIVATE netlab_third_party_flags)
