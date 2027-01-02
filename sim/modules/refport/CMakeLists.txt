# netlab_refport -- compiles reference C into this product.
#
# Two kinds of file live here and they are kept apart on purpose:
#   include/, src/   ours: the reconstructed <opnet.h> and the extern "C" shim over
#                    netlab::process::kp. See sim/CONTRACT.md on provenance marks.
#   ref/             the reference's own sources, byte-for-byte, each with a provenance header
#                    naming the file it came from.
#
# ref/include/ also holds the reference's own kernel-side headers -- atc.h, oma_ot.h, vos.h and
# their closure -- copied from the reference VM's sys\include. include/opnet.h now includes vos.h
# from there in place of nine hand-written lines, so every translation unit in this module reaches
# it, and vos.h:31 is an #error without a host macro.
#
# The root CMakeLists declares LANGUAGES CXX only, because until now nothing in this tree was C.
# Reference model code is plain C and must be compiled as C: compiling it as C++ would change
# what `ref/` means (it would stop being the reference's file and start being a C++ reading of
# it) and would reject valid C that the reference relies on.
enable_language(C)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

add_library(netlab_refport
  src/opnet_c_shim.cpp
  src/prg_c_shim.cpp
  src/refport_fsm.cpp
  src/refport_models.cpp
  src/refport_tail_models.cpp
  src/ref_shared_state.cpp
  src/refport_bulk_models.cpp
  src/refport_host_models.cpp
  src/refport_atm_devices.cpp
  src/refport_wlan_models.cpp
  src/ref_wlan_stages.cpp
  src/ref_prm_defaults.cpp
  src/ref_ip_support.cpp
  src/ref_ethernet_support.cpp
  src/ref_state.cpp
  src/tr_formats.cpp
  src/atm_formats.cpp
  src/fddi_formats.cpp
  src/wlan_formats.cpp
  src/ref_ici_formats.cpp
  src/oma_ot_shim.c
  src/ovis_shim.c
  src/ip_rte_bridge.c
  src/ip_rte_bridge.cpp
  src/refport_rrp_models.cpp
  src/refport_igrp_models.cpp
  src/igrp_formats.cpp
  src/igrp_struct.c
  src/ref_ip_rte_view.c
  src/struct_fields.cpp
  src/failrec_prerun.c
  src/ref_wlan_power.c
  src/refport_failrec.cpp
  # the tail, src/refport_tail_models.cpp: models that each complete one or two devices
  ref/src/test_flow_parameters.pr.c
  ref/src/no_attributes.pr.c
  ref/src/at_attribute_definer.pr.c
  ref/src/dist_source.pr.c
  ref/src/jam_pulse_proc.pr.c
  ref/src/simple_jammer_source.pr.c
  ref/src/oms_packet_discarder.pr.c
  ref/src/pnni_overload_proc.pr.c
  ref/src/oms_bgutil_attr_definer.pr.c
  ref/src/oms_buffer_pool_demo.pr.c
  ref/src/starburst_end_sim_info.pr.c
  ref/src/smart_mac_config.pr.c
  ref/src/docsis_attribute_definer.pr.c
  ref/src/smart_mac_support.ex.c
  ref/src/docsis_log_support.ex.c
  ref/src/serial_hub.pr.c
  ref/src/oms_failrec.pr.c
  ref/src/manet_rte_mgr.pr.c
  ref/src/oms_failrec_support.ex.c
  ref/src/oms_stat_support.ex.c
  ref/src/oms_gw.ex.c
  ref/src/isakmp_support.ex.c
  ref/src/sink.pr.c
  ref/src/ip_encap_v4.pr.c
  ref/src/oms_string_support.ex.c
  ref/src/ip_addr_v4.ex.c
  ref/src/oms_data_def.ex.c
  ref/src/nato.ex.c
  ref/src/oms_dt.ex.c
  ref/src/tcp_support.ex.c
  ref/src/oms_tan.ex.c
  ref/src/oms_sv.ex.c
  ref/src/oms_ext_file_support.ex.c
  ref/src/apptrack_support.ex.c
  ref/src/oms_sim_attr_cache.ex.c
  ref/src/oms_ot_support.ex.c
  ref/src/oms_dist_support.ex.c
  ref/src/ams_support_v2.ex.c
  ref/src/tr_support.ex.c
  ref/src/tr_notif_log_support.ex.c
  ref/src/oms_pkt_analyzer.ex.c
  ref/src/oms_auto_addr_support.ex.c
  ref/src/tr_addr_resolve_sup.ex.c
  ref/src/tr_mac_op_v2.pr.c
  ref/src/ip_system_management.pr.c
  ref/src/legacy_protocols.pr.c
  ref/src/router_security.pr.c
  ref/src/oms_resource_manager.pr.c
  ref/src/oms_simple_cpu.pr.c
  ref/src/tr_llc_interface_v2.pr.c
  ref/src/tr_mac_interface.pr.c
  ref/src/fddi_mac_interface.pr.c
  ref/src/Plane.pr.c
  ref/src/ip_traf_gen.pr.c
  ref/src/ip_vpn_config.pr.c
  ref/src/rpg_dispatcher.pr.c
  ref/src/rpg_mgr.pr.c
  ref/src/rpg_flow.pr.c
  ref/src/rpg_source.pr.c
  ref/src/rpg_onoff_source.pr.c
  ref/src/wlan_support.ex.c
  ref/src/wlan_mac.pr.c
  ref/src/wlan_mac_hcf.pr.c
  ref/src/wlan_dispatch.pr.c
  ref/src/wlan_mac_interface.pr.c
  ref/src/ip_vpn_support.ex.c
  ref/src/ip_vpn_conf_log_support.ex.c
  ref/src/oms_vlan_support.ex.c
  ref/src/oms_resource_support.ex.c
  ref/src/ams_basetraf_supp.ex.c
  ref/src/oms_basetraf.ex.c
  ref/src/oms_bgutil.ex.c
  ref/src/oms_pipeline.ex.c
  ref/src/ip_higher_layer_proto_reg_sup.ex.c
  ref/src/ip_mcast_support.ex.c
  ref/src/ip_rte_slot.ex.c
  ref/src/ip_sim_attr_cache.ex.c
  ref/src/umts_gtp_support.ex.c
  # umts/umts_gtp.pr.c and umts/umts_sgsn.pr.c, the core network's GTP and SGSN processes
  # (sim/umts-gtp, 2026-12-30), registered in src/refport_tail_models.cpp, with the one file of
  # their closure the build did not already hold: umts_logical_ch_support.ex.c. The other three --
  # umts_support.ex.c, umts_pathloss_file_support.ex.c, oms_wireless_support.ex.c -- came in with
  # the bulk import's umts_layer1_mgr (cmake/bulk_models.cmake).
  ref/src/umts_gtp.pr.c
  ref/src/umts_sgsn.pr.c
  ref/src/umts_logical_ch_support.ex.c
  ref/src/oms_buffer.ex.c
  ref/src/oms_dim_stat_support.ex.c
  ref/src/oms_dl.ex.c
  ref/src/oms_log_support.ex.c
  ref/src/oms_path_support.ex.c
  ref/src/oms_ptree.ex.c
  ref/src/oms_rr.ex.c
  ref/src/mpls_notif_log_support.ex.c
  ref/src/oms_buffer_pk.ex.c
  ref/src/igrp_notif_log_support.ex.c
  ref/src/oms_routing_convergence.ex.c
  ref/src/oms_micro_sim.ex.c
  ref/src/oms_qm.ex.c
  ref/src/tr_hub_proc.pr.c
  ref/src/fddi_hub_proc.pr.c
  ref/src/fddi_notif_log_support.ex.c
  ref/src/fddi_support.ex.c
  ref/src/telecom_switch.pr.c
  ref/src/ams_atm_gw.ex.c
  ref/src/ams_atm_sim_attr_cache.ex.c
  ref/src/ams_pk_support.ex.c
  ref/src/ams_qm_support.ex.c
  ref/src/ams_sscop_support.ex.c
  ref/src/oms_atm_pvc_notif_log_support.ex.c
  ref/src/pnni_gbl_support.ex.c
  ref/src/pnni_rte_notif_log_support.ex.c
  ref/src/ams_atm_ima_support.ex.c
  ref/src/ams_atm_rte_support.ex.c
  ref/src/ams_atm_api.ex.c
  ref/src/ams_atm_global_support.ex.c
  ref/src/ams_atm_notif_log_support_v2.ex.c
  ref/src/ams_atm_support_v3.ex.c
  ref/src/ams_tm_support.ex.c
  ref/src/ams_atm_address_support.ex.c
  ref/src/ams_atm_trans_v3.pr.c
  ref/src/ams_atm_sw_v3.pr.c
  ref/src/ams_atm_layer_v3.pr.c
  ref/src/ams_aal_disp_v3.pr.c
  ref/src/ams_atm_call_control.pr.c
  ref/src/ams_atm_signaling.pr.c
  ref/src/ams_atm_rte.pr.c
  ref/src/pnni_support.ex.c
  ref/src/pnni_tdb_api.ex.c
  ref/src/pnni_tdb_translate.ex.c
  ref/src/pnni_rte_support.ex.c
  ref/src/pnni_rte_djk.ex.c
  ref/src/pnni_sig_support.ex.c
  ref/src/ams_ipif_v4.pr.c
  ref/src/ams_traf_gen_v3.pr.c
  ref/src/ams_traf_sink_v3.pr.c
  ref/src/ams_atm_dr_v3.pr.c
  ref/src/ams_aal5_conn_v3.pr.c
  ref/src/ams_aal_sscop.pr.c
  ref/src/ams_atm_call_src_v3.pr.c
  ref/src/ams_atm_call_net_v3.pr.c
  ref/src/ams_atm_call_dst_v3.pr.c
  # the ATM SPVC configuration: the ATM_SPVx_Config node's root process and its parser, and the
  # background-traffic pair call control spawns for a node with a demand -- sim/docs/atm.md, section 20
  ref/src/oms_atm_spvx_conf.pr.c
  ref/src/atm_spvx_conf.pr.c
  ref/src/ams_basetraf.pr.c
  ref/src/oms_basetraf_src.pr.c
  ref/src/fddi_addr_resolve_sup_v4.ex.c
  ref/src/fddi_mac_v4.pr.c
  ref/src/eth_mac_v2.pr.c
  # the host models, src/refport_host_models.cpp: dhcp_mgr and server_mgr, with the support files
  # their own text calls -- sim/docs/node-models.md, "The host models"
  ref/src/dhcp_mgr.pr.c
  ref/src/dhcp_pk_support.ex.c
  ref/src/server_mgr.pr.c
  ref/src/server_support.ex.c
  ref/src/server_log_support.ex.c
  ref/src/oms_tps_ia_support.ex.c
  # the IP support layer: sim/tools/opnet/README.md component 26, one 23-file cycle, so all 23
  # together -- sim/docs/node-models.md, "The IP support layer"
  ref/src/ip_acl_support.ex.c
  ref/src/ip_cmn_rte_table.ex.c
  ref/src/ip_dgram_sup.ex.c
  ref/src/ip_firewall.ex.c
  ref/src/ip_notif_log_support.ex.c
  ref/src/ip_ot_support.ex.c
  ref/src/ip_qos_notif_log_support.ex.c
  ref/src/ip_qos_support.ex.c
  ref/src/ip_rtab_sup_v4.ex.c
  ref/src/ip_rte_map_support.ex.c
  ref/src/ip_rte_support.ex.c
  ref/src/ip_rte_table_v4.ex.c
  ref/src/ip_support.ex.c
  ref/src/ip_te_support.ex.c
  ref/src/ip_vrf_table.ex.c
  ref/src/ipv6_extension_headers_sup.ex.c
  ref/src/mipv6_signaling_sup.ex.c
  ref/src/mipv6_sup.ex.c
  ref/src/mobile_ip_support.ex.c
  ref/src/mpls_lib_support.ex.c
  ref/src/mpls_path_support.ex.c
  ref/src/mpls_support.ex.c
  ref/src/oms_devices.ex.c
  # the router redundancy models, src/refport_rrp_models.cpp: rrp_mgr, hsrp and hsrp_group, their
  # support file, and the IP observer registry hsrp registers with -- sim/docs/node-models.md,
  # "The router redundancy models"
  ref/src/rrp_mgr.pr.c
  ref/src/hsrp.pr.c
  ref/src/hsrp_group.pr.c
  ref/src/hsrp_support.ex.c
  ref/src/ip_observer.ex.c
  # igrp, src/refport_igrp_models.cpp: the model and its two support files -- sim/docs/
  # node-models.md, "igrp"
  ref/src/igrp.pr.c
  ref/src/igrp_support.ex.c
  ref/src/igrp_ot_support.ex.c
  # llm/llm_mac.pr.c and its link closure, 2026-12-25. The model was copied in a step before it
  # joined the build: it calls ip_support_ip_pkt_socket_info_extract and
  # ip_support_ip_pkt_socket_info_contents_destroy (ip/ip_support.ex.c), which the IP support layer
  # above compiles since sim/ip-support (#346). Registered in src/refport_tail_models.cpp.
  ref/src/llm_mac.pr.c
  ref/src/llm_support.ex.c
  ref/src/llms_notif_log_support.ex.c
  ref/src/ethernet_support.ex.c
  ref/src/oms_bkg_util.ex.c)

target_include_directories(netlab_refport PUBLIC include ref/include)
# The reference's own data files (ref/data, ref/data/PROVENANCE.tsv): the first directory
# op_prg_gdf_read looks in (src/opnet_c_shim.cpp). An absolute path into the source tree, as every
# other data directory of this project is (model/library/devices, validation/reference).
target_compile_definitions(netlab_refport PRIVATE
  NETLAB_REFPORT_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/ref/data")


# Finding K50: every C object of this library has its .data and .bss moved into two named sections
# after it is compiled, so that src/ref_state.cpp can put the reference's statics back to their
# load-time image when a Network begins. The launcher and its reasons: cmake/cc_ref_state_sections.sh.
find_program(NETLAB_OBJCOPY NAMES objcopy llvm-objcopy REQUIRED)
find_program(NETLAB_READELF NAMES readelf llvm-readelf REQUIRED)
find_program(NETLAB_OBJDUMP NAMES objdump llvm-objdump REQUIRED)
set_target_properties(netlab_refport PROPERTIES
  C_COMPILER_LAUNCHER "${CMAKE_COMMAND};-E;env;NETLAB_OBJCOPY=${NETLAB_OBJCOPY};NETLAB_READELF=${NETLAB_READELF};NETLAB_OBJDUMP=${NETLAB_OBJDUMP};${CMAKE_CURRENT_SOURCE_DIR}/cmake/cc_ref_state_sections.sh")
# vos.h:31 is `#error ** Missing host type definition **` unless one host macro is set; of the
# ones it accepts this is the one that matches this machine. Without it 255 of the 555 reference
# sources stop at the preprocessor.
# OPD_PARALLEL is the configuration this simulator IS: a partitioned parallel DES, not the
# reference's sequential kernel. Measured both ways over the whole 555-source corpus on
# 2026-12-20, per file and not just in total:
#   --mode syntax  421 -> 424 clear   (gains tpal/tpal_api.ex.c, utilities/oms/oms_topo_table.ex.c
#                                      and utilities/oms/oms_routing_convergence.ex.c; loses none)
#   --mode warn    130 -> 132 clear   (gains the first two of those; loses none)
# and none of the seven ref/src files already compiled into this target changes.
#
# It does not reach the reference's prg_mt.h:77-80, where the define turns the spinlock macros from
# no-ops into Vos_Spinlock_Acquire: that header is not in ref/include/ and is on no include path
# (measured -- `#include "prg_mt.h"` does not resolve), and include/prg.h declares
# prg_mt_spinlock_acquire/release as PROCEDURES. src/prg_c_shim.cpp implements them over
# std::atomic_ref, so they are real mutual exclusion with or without this define and there is no
# configuration in which they silently do nothing.
#
# OPD_DES (2026-12-31) is the macro that says "this is a simulation compile". The reference's op_mko
# sets it for every process model, and its kernel headers are written for it:
# kernel_include/opnet.h:141-143 declares the TMM procedures only under it, p_ets.h (the ETS names
# the simulation implements) is empty without it, ovis_base.h:311-315 reaches opnet.h through it
# rather than the editor's ets_api.h, and ovis_entity.h:40-53 declares Ovis_Entity_From_Objid_Get
# only under it -- ospf/ospf_v2.pr.c:2749, a shipped model, calls that procedure, so the reference
# compiled it with OPD_DES set. In the reference's own model sources it is read in five files: the
# four include/dci_*.h, where it includes opnet.h, and ip/ip_addr_v4.ex.c:4782-4813, where
# ip_addr_error_abort and ip_addr_error_recover call op_sim_error under it and otherwise print to
# stderr and carry on (prg_mem_alloc (0) "to create a recoverable error"). That file is in this
# target, so without the define an abort the reference raises was a message and a continue here
# (finding K240).
#
# VOSD_NO_FIN (2026-12-31) is the reference's optimised-kernel mode, in which vos.h's FIN, FOUT and
# FRET are a preamble and a braced return rather than its call-stack tracing; include/opnet.h has
# set it since the shim began, because the tracing reads kernel state (VosI_Globals, the per-thread
# fstack) that this kernel does not keep. Set THERE it held only for a file that reaches opnet.h
# before vos.h, and vos.h's include guard makes the first reading final: a file that includes
# prg_mapping.h first (fc/fc_rtebrowse_supp.ex.c:12, through include/prg_types.h) or atc.h,
# osys_random.h or oma_export.h (each includes vos.h itself) read vos.h in the TRACING mode, and its
# FIN/FRET referred to VosI_Globals and Vos_Error_Fstack_Discrepancy_Detected -- which is what
# stopped fc_trans and fc_rtebrowse at link in the bulk census (finding K243). Defined here, empty,
# as opnet.h and opnet_fsm.h define it, it holds for every file whatever it includes first.
target_compile_definitions(netlab_refport PUBLIC HOST_PC_INTEL_LINUX OPD_PARALLEL OPD_DES VOSD_NO_FIN=)
# The one model directory: the reference's own data files, with their provenance (ref/data). Only
# the shim's op_prg_gdf_read reads it (src/opnet_c_shim.cpp).
set_source_files_properties(src/opnet_c_shim.cpp TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_DEFINITIONS "NETLAB_REFPORT_DATA_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/ref/data\"")
target_link_libraries(netlab_refport PUBLIC netlab_process netlab_packet netlab_rng netlab_core)
# netlab_netmodel: op_ima_obj_pos_get samples a node's trajectory by netmodel::Trajectory's own rule
# (src/opnet_c_shim.cpp). netlab_netmodel does not link netlab_refport, so there is no cycle.
target_link_libraries(netlab_refport PUBLIC netlab_netmodel)
# netlab_ip: ref/src/ip_encap_v4.pr.c is an IP model, and src/ref_ip_support.cpp satisfies the
# reference's own ip support library over this module's formats and protocol table rather than
# over a second copy of them. netlab_ip does not link netlab_refport, so there is no cycle.
target_link_libraries(netlab_refport PUBLIC netlab_ip)
# netlab_udp: ip_encap_v4's DECAP hands up an `inet_encap_ind` ICI, and `udp` OWNS that format --
# `tcp` adopted its declaration on 2026-12-17 and netlab_format_agreement_tests refuses a second,
# different one, which is how a first attempt to declare it in `ip` was caught. This module needs
# the format's name and its attributes' declared kinds, not any of udp's behaviour. netlab_udp
# depends on neither netlab_ip nor netlab_refport, so there is no cycle.
target_link_libraries(netlab_refport PUBLIC netlab_udp)
# netlab_wireless: src/ref_wlan_stages.cpp, the reference's wlan_txdel and wlan_ber stages, choose
# the curve and the processing gain through the wireless module's own port of wlan_ber.ps.c
# (wireless::stages). netlab_wireless does not link netlab_refport, so there is no cycle.
target_link_libraries(netlab_refport PUBLIC netlab_wireless)
# netlab_ethernet: src/ref_ethernet_support.cpp materialises the reference's ethernet_v2 `fields`
# structure over the ethernet module's own format, and sizes the frame as its MAC does
# (ethernet::refresh_frame_size). netlab_ethernet does not link netlab_refport, so there is no cycle.
target_link_libraries(netlab_refport PUBLIC netlab_ethernet)

# ---- the warning bar, and the one exception to it -----------------------------------------------
#
# netlab_warnings is -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror plus ASan and UBSan,
# and it applies to every file in this module, ours and the reference's alike.
target_link_libraries(netlab_refport PUBLIC netlab_warnings)

# THE EXCEPTION, and the whole of it. Three classes of diagnostic are switched off for the
# reference's own C -- the files under ref/src/ and the ref/include/ headers they pull in -- and
# for nothing else. The owner authorised it on 2026-12-20 after the measurement below; sim/AGENTS.md
# section 10 carries the rule it creates.
#
# WHY these three and not a lower bar generally: each is a mechanical consequence of 2008 C that
# cannot be fixed without editing code that ref/ marks as verbatim, and CONTRACT.md's one condition
# on using the reference's source at all is that its provenance stays answerable. A category that
# is NOT such a consequence is a category where the reference may be telling us something, so
# -Wpedantic as a whole, -Wformat=, -Wswitch and the pointer-cast classes are deliberately NOT
# here -- they would have taken the count to 356 and 456, and that extra 100 is refused.
#
# Measured on this machine, 2026-12-20, by running the bar over all 555 reference sources against
# this module's headers (sim/tools/opnet/port_gap.py --mode warn for the first row; the same scan
# with each flag set added for the rest). "clears" means would survive the build's flags; it still
# says nothing about linking or behaviour.
#
#   full bar, as it stood                                                  130 of 555
#   + strict-prototypes + the conversion family                            184 of 555   (+54)
#   + the unused family as well                                            314 of 555   (+184)
#
set(NETLAB_REFPORT_VERBATIM_C_RELAXATION
    # A non-prototype declaration -- `typedef void (*vproc) ();` at ref/include/oms_gw.h:47 is the
    # one this module hits today. Clang's -Wpedantic implies -Wstrict-prototypes and GCC's does
    # not, so without this the tree builds under GCC 15 and not under Clang 21. Compiling ref/src
    # as C23 was measured as the alternative that costs no relaxation, and REGRESSES: C23 makes
    # `()` mean `(void)`, which turns the reference's own forward declarations into conflicts with
    # its own definitions and takes 421 of 555 compiling down to 414, in seven files with the
    # identical cause (gna_http_mgr.pr.c, gna_phase_cli.pr.c, traffic_engine.pr.c,
    # frms_fr_ipif_v3.pr.c, frms_frad_mgr_v2.pr.c, lane_auto_addr.ex.c, sip_UAS.pr.c).
    -Wno-strict-prototypes
    # The conversion family: the reference's own signed/unsigned and double/int mixing, inside its
    # own macros. ip/ip_addr_v4.ex.c -- the natural next port, whose header puts prg_ip_address.h
    # on 444 of the 555 sources' include paths -- raises exactly 17 and all 17 are these, inside
    # IP_ADDRESS_COMPONENT_GET/SET, its own IpT_Address typedef, and size_t from strlen/memcpy.
    # The control says the reconstruction is not the cause: against the reference's OWN kernel
    # headers only 80 of 476 clear the same bar, and that file raises 19 there against 17 here.
    -Wno-conversion
    -Wno-sign-conversion
    -Wno-float-conversion
    -Wno-sign-compare
    -Wno-type-limits
    # The unused family: a macro artefact, established by #204. -Wunused-but-set-variable fires on
    # the generated `op_sv_ptr` in a function-block helper that touches no state variable, because
    # FSM_ENTER covers a model's own FSM procedure and nothing covers its helpers;
    # -Wunused-parameter fires on the generated _op_<model>_svar of a model with no state
    # variables, whose body is `*var_p_ptr = OPC_NIL;`. Neither is reachable from a header change
    # that does not also change what FIN means.
    -Wno-unused-but-set-variable
    -Wno-unused-but-set-parameter
    -Wno-unused-parameter
    -Wno-unused-variable
    -Wno-unused-function)

# WHAT THIS DOES NOT COVER, and this is the justification rather than a caveat:
#   * ASan and UBSan are untouched. A ported file is still exercised by a test under both, which is
#     what catches the conversion defects that bite at runtime -- a truncating assignment, a
#     negative index, a signed overflow. The relaxation silences the compiler, not the sanitizers.
#   * OUR code keeps the full bar, with no exception: src/opnet_c_shim.cpp, src/prg_c_shim.cpp,
#     src/refport_fsm.cpp, src/refport_models.cpp, include/, and tests/chain_probe_fsm.c, which is
#     ours in the reference's generated FORM but not one line of its text.
#   * A ref/include/ header included by one of OUR files is compiled under the full bar there,
#     because this is a property of the reference's translation units and not of the headers.
#   * It is not a licence to port a file that merely compiles. "Ported" still means compiled in AND
#     exercised by a test (sim/AGENTS.md section 6).
#
# TO REVERT: delete the set(NETLAB_REFPORT_VERBATIM_C_RELAXATION ...) block above and the
# set_source_files_properties call below. Nothing else depends on either.
set_source_files_properties(
  ref/src/oms_stat_support.ex.c
  ref/src/oms_gw.ex.c
  ref/src/isakmp_support.ex.c
  ref/src/sink.pr.c
  ref/src/ip_encap_v4.pr.c
  ref/src/oms_string_support.ex.c
  ref/src/oms_data_def.ex.c
  ref/src/nato.ex.c
  ref/src/tcp_support.ex.c
  ref/src/oms_sv.ex.c
  ref/src/apptrack_support.ex.c
  ref/src/oms_sim_attr_cache.ex.c
  ref/src/oms_ot_support.ex.c
  ref/src/oms_dist_support.ex.c
  ref/src/ams_support_v2.ex.c
  ref/src/tr_support.ex.c
  ref/src/tr_notif_log_support.ex.c
  ref/src/oms_pkt_analyzer.ex.c
  ref/src/oms_auto_addr_support.ex.c
  ref/src/tr_addr_resolve_sup.ex.c
  ref/src/tr_mac_op_v2.pr.c
  ref/src/ip_system_management.pr.c
  ref/src/legacy_protocols.pr.c
  ref/src/router_security.pr.c
  ref/src/oms_resource_manager.pr.c
  ref/src/oms_simple_cpu.pr.c
  ref/src/tr_llc_interface_v2.pr.c
  ref/src/tr_mac_interface.pr.c
  ref/src/fddi_mac_interface.pr.c
  ref/src/Plane.pr.c
  ref/src/ip_traf_gen.pr.c
  ref/src/ip_vpn_config.pr.c
  ref/src/rpg_dispatcher.pr.c
  ref/src/rpg_mgr.pr.c
  ref/src/rpg_flow.pr.c
  ref/src/rpg_source.pr.c
  ref/src/rpg_onoff_source.pr.c
  ref/src/wlan_support.ex.c
  ref/src/wlan_mac.pr.c
  ref/src/wlan_mac_hcf.pr.c
  ref/src/wlan_dispatch.pr.c
  ref/src/wlan_mac_interface.pr.c
  ref/src/ip_vpn_support.ex.c
  ref/src/ip_vpn_conf_log_support.ex.c
  ref/src/oms_vlan_support.ex.c
  ref/src/ams_basetraf_supp.ex.c
  ref/src/oms_pipeline.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}")
# The wireless LAN MAC's three files that need more than the block above. Counts from a pass on this
# machine, GCC 15.2 and Clang 21.1.8, 2026-12-23, with the target's own flags; each flag is spelled
# for the compiler that raises the class (K45). wlan_dispatch.pr.c and wlan_support.ex.c need none.
#
# ref/src/wlan_mac.pr.c
#   * -Wstringop-overread, 2 diagnostics at 1 site (:911), GCC alone: oms_aa_address_handle_get
#     declares its parameters `const char x [128]` (oms_auto_addr_support.h:99) and is handed two
#     shorter literals; it reads them as strings. The shape of oms_resource_support.ex.c above.
#   * -Wformat-overflow, 1 site (:5049), GCC alone: "%s is received from AP" of a 256-byte buffer
#     into 120 bytes; wlan_frame_type_conv writes only short literals into it (wlan_support.ex.c).
#   * -Wsometimes-uninitialized, 1 site (:4177), Clang alone. Recorded in tests/flow_gate_baseline.txt
#     and read in finding K111.
#
# ref/src/wlan_mac_interface.pr.c
#   * -Wsometimes-uninitialized, 1 site (:322), Clang alone: `pkptr`, K96's shape (K111).
#
# ref/src/wlan_mac_hcf.pr.c
#   * -Wstringop-overread, 2 diagnostics at 1 site (:1199), GCC alone: as wlan_mac.pr.c:911.
#   * -Wswitch, 1 site (:2924), both compilers: the switch over WlanT_Act_Mgmt_Action has no case for
#     WlanC_Action_Bit_Map, a mask value; all seven callers pass one of the three cases (K111).
#   * -Wparentheses, 1 site (:9638), Clang alone: `block_size + (policy == Delayed) ? x : 0` -- the
#     reference's defect, finding K112, compiled as written.
#   * -Wsometimes-uninitialized, 2 sites (:4368), Clang alone: K111 and the flow gate's baseline.
set_source_files_properties(ref/src/wlan_mac.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:GNU>:-Wno-stringop-overread>;$<$<C_COMPILER_ID:GNU>:-Wno-format-overflow>;$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")
set_source_files_properties(ref/src/wlan_mac_interface.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")
set_source_files_properties(ref/src/wlan_mac_hcf.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};-Wno-switch;$<$<C_COMPILER_ID:GNU>:-Wno-stringop-overread>;$<$<C_COMPILER_ID:Clang>:-Wno-parentheses>;$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")
# ref/src/rpg_flow.pr.c and ref/src/rpg_mgr.pr.c: -Wsometimes-uninitialized, one site each, Clang
# alone (finding K96). rpg_flow.pr.c:567 `current_time` is the fddi_mac_v4 shape below: the switch
# case is the generated FSM's entry for a FORCED state's enter block (GENERATE), never resumed, and
# its one way in is FLOW_ON's exit, which assigned the variable. rpg_mgr.pr.c:729 `k` is assigned
# for the two F-FSNDP types and its procedure is called only for them (:1438). Not reached in a
# run; the flow gate's baseline carries both sites, so the class is off for these two files only.
set_source_files_properties(ref/src/rpg_flow.pr.c ref/src/rpg_mgr.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")

# The resource tier's three files that need more than the block above. Every count below is from a
# syntax-only pass on this machine, GCC 15.2 and Clang 21.1.8, 2026-12-22, with the target's own
# include path and defines; each flag is spelled for the compiler that raises the class (K45).
#
# ref/src/oms_resource_support.ex.c
#   * -Wswitch, 1 site, both compilers: the switch at :646 over OmsT_Resource_Recompute_Trigger has
#     no case for OmsC_Resource_Recompute_Trigger_Bgutil_Update and no default. That is the
#     reference's code and it is correct as written -- the trigger is handled by the `if` at
#     :590-611 before the switch is reached -- so the class is silenced for this one file.
#   * -Wstringop-overread, 4 diagnostics at 2 sites (:292, :1072), GCC alone: the file's own
#     oms_resource_fatal_error declares its parameters `const char msg_str1 [128]` (:1371) and is
#     handed string literals shorter than that. The same shape as oms_dist_support.ex.c below; the
#     procedure passes them to op_sim_end, which reads them as strings, so nothing is over-read.
#
# ref/src/oms_basetraf.ex.c -- Clang alone, 2 sites:
#   * -Wparentheses-equality at :2804, `if ((a == b))`. Style.
#   * -Wsometimes-uninitialized at :453. RECORDED, not waved through: tests/flow_gate_baseline.txt
#     counts it and finding K53 names it.
#
# ref/src/oms_bgutil.ex.c
#   * -Wformat-overflow, 3 sites (:8073, :11303, :11304), GCC alone: sprintf of a 512- or 520-byte
#     name into a buffer of the same size behind a fixed prefix. The reference's defect, K53.
#   * the `%p` at :10234 is handed an `OmsT_Pipeline_Channel_State*` with no cast to void*. GCC
#     reports it as -Wformat= under -Wpedantic and has no narrower switch than -Wno-pedantic or
#     -Wno-format; measured, -Wno-pedantic hides this one site in the file and nothing else, and
#     keeps the format checks. Clang names it -Wformat-pedantic.
#   * -Wsometimes-uninitialized, 3 sites (:4548, :4653, :5952), Clang alone. Recorded in
#     tests/flow_gate_baseline.txt and in K53.
set_source_files_properties(ref/src/oms_resource_support.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};-Wno-switch;$<$<C_COMPILER_ID:GNU>:-Wno-stringop-overread>")
set_source_files_properties(ref/src/oms_basetraf.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:Clang>:-Wno-parentheses-equality>;$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")
set_source_files_properties(ref/src/oms_bgutil.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:GNU>:-Wno-format-overflow>;$<$<C_COMPILER_ID:GNU>:-Wno-pedantic>;$<$<C_COMPILER_ID:Clang>:-Wno-format-pedantic>;$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")

# The support tier, 2026-12-22: twelve files that sit in every remaining model's link closure. Nine
# need nothing beyond the block above. Counts are from a syntax-only pass on this machine, GCC 15.2
# and Clang 21.1.8, with the target's own include path and defines.
#
# ref/src/oms_buffer.ex.c -- -Wswitch, 3 switches (:589, :1231, :1359), both compilers. The first
#   two are over OmsT_Buffer_Stat_Type and leave out the standard-deviation statistic and the
#   enumeration's own count; the third is over the insert procedure's verdict and leaves out the
#   three values the loop above it has already acted on. The reference's code, correct as written.
# ref/src/oms_dl.ex.c -- 6 sites (:108 .. :184), GCC alone, under -Wpedantic: the result of
#   prg_dl_sym_get, a `void*`, cast to a procedure type. That is what a symbol lookup is, and ISO C
#   has no other spelling for it. GCC has no narrower switch than -Wno-pedantic for this class;
#   measured, it hides these six sites in the file and nothing else.
# ref/src/oms_ptree.ex.c -- 1 site (:2753), both compilers under different names: a `void*`
#   printed with `%x` through a cast to `unsigned int`. On the 32-bit host the reference was
#   written for that is the whole pointer; here it is half of one, in a debugging print
#   (oms_ptree_print) that returns nothing. The reference's defect, finding K61.
set_source_files_properties(
  ref/src/ip_higher_layer_proto_reg_sup.ex.c
  ref/src/ip_mcast_support.ex.c
  ref/src/ip_rte_slot.ex.c
  ref/src/ip_sim_attr_cache.ex.c
  ref/src/umts_gtp_support.ex.c
  ref/src/oms_dim_stat_support.ex.c
  ref/src/oms_log_support.ex.c
  ref/src/oms_path_support.ex.c
  ref/src/oms_rr.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}")
set_source_files_properties(ref/src/oms_buffer.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};-Wno-switch")
# umts/umts_gtp.pr.c, umts/umts_sgsn.pr.c and their one new support file umts_logical_ch_support.ex.c,
# 2026-12-30 (sim/umts-gtp), measured with GCC 15.2 Debug when they joined the build: everything
# they raise beyond the block above's classes (the generated `op_sv_ptr`, the conversion family,
# unused parameters) is one more, in umts_gtp.pr.c alone:
#   * -Wformat-overflow, 3 sites (:1170, :1383, :1575), GCC: sprintf into a 128-byte `msg1`, each
#     inside `if (ltrace_active)`, the ODB trace. At :1170 and :1383 the `%s` is an address
#     ip_address_print wrote, at most 15 characters, which GCC cannot see. At :1575 it is an SGSN's
#     node name and its address, which a long enough name would overflow: the reference's defect,
#     reached only with the trace on. Compiled as written.
# And, measured with Clang 21.1.8 Debug, one class in the two process models:
#   * -Wsometimes-uninitialized, Clang alone: 16 sites in umts_gtp.pr.c and 1 in umts_sgsn.pr.c
#     (:2470), each a local the FSM switch leaves unassigned on a path. RECORDED, not waved through:
#     tests/flow_gate_baseline.txt lists every one by line, and the gate fails if a count rises.
# And with GCC 15.2 Release, the same locals seen by the optimiser in all three files:
#   * -Wmaybe-uninitialized, GCC at -O3 alone: 11 diagnostics in umts_gtp.pr.c (first at :2424,
#     `packet_size`), 8 in umts_sgsn.pr.c (first at :3943, `type`), 1 in
#     umts_logical_ch_support.ex.c (:538, `max_prio_queue_index`), every variable one the flow gate's
#     baseline records; the same switch-off cmake/bulk_models.cmake gives the bulk import's files.
set_source_files_properties(ref/src/umts_logical_ch_support.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:GNU>:-Wno-maybe-uninitialized>")
set_source_files_properties(ref/src/umts_sgsn.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>;$<$<C_COMPILER_ID:GNU>:-Wno-maybe-uninitialized>")
set_source_files_properties(ref/src/umts_gtp.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:GNU>:-Wno-format-overflow>;$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>;$<$<C_COMPILER_ID:GNU>:-Wno-maybe-uninitialized>")
# The first six files of igrp's 33-file link closure, 2026-12-22: the ones sim/tools/opnet/
# port_rank.py says link as the product stands. Three need nothing beyond the block above. Counts
# are from this machine's GCC 15.2 build of the target; each class below is the reference's code,
# not patched (sim/AGENTS.md section 7), and the ones that are defects are finding K78.
#
# ref/src/oms_routing_convergence.ex.c -- -Wswitch, 1 switch (:934): oms_routing_convergence_
#   hash_init has a case for ten of OmsT_Convergence_Object_Type's twelve values and none for
#   OmsC_Protocol_ISIS or OmsC_Protocol_IGRP, and no default; for those two it falls out of the
#   switch to the FRET (OPC_NIL) beneath. K78 (a).
#   -Wsometimes-uninitialized, 1 site (:1045), Clang alone. Recorded in
#   tests/flow_gate_baseline.txt and K78 (e).
# ref/src/oms_qm.ex.c
#   * -Wimplicit-fallthrough, 1 site (:3651): in oms_qm_statistics_update's switch the
#     OmsC_Qm_Dropped_Packet case has no break and runs on into OmsC_Qm_Queued_Packet, so a
#     dropped packet is written to the received statistics too. Kept as it runs. K78 (b).
#   * -Wlogical-not-parentheses, 1 site (:1817), Clang alone: `if (!qpool_ptr->
#     total_active_weight == 0)`. It parses as `(!w) == 0`, which is `w != 0`, which is what the
#     division beneath it needs. Style.
#   * -Wsometimes-uninitialized, 3 sites (:1334, :4754, :4810), Clang alone. Recorded in
#     tests/flow_gate_baseline.txt, each read there; :4810 is K78 (d).
#   * -Wformat-security, 1 site (:3501): a line this file has just sprintf'd from its own literal
#     format and a double is handed to fprintf as the format. No percent sign can be in it.
# ref/src/oms_micro_sim.ex.c
#   * -Wformat-security, 4 sites (:593, :1120, :1133, :1146): the same shape as oms_qm.ex.c:3501.
#   * -Wformat-overflow, 1 site (:205), GCC alone: sprintf of a node name of up to 255 bytes and a
#     suffix of 25 or more into `char fname_ext [256]`. K78 (c).
# Process models GENERATED from the reference's .pr.m by the reference's own op_mko (each file's
# header names its manifest row), 2026-12-22. They are the same generated form as a shipped
# .pr.c and take the same relaxation.
# llm_mac's support files, 2026-12-25. Measured with this target's flags, GCC 15.2 and Clang
# 21.1.8: three need nothing beyond the relaxation block.
# ref/src/llm_support.ex.c -- -Wsometimes-uninitialized, 1 site (:933), Clang alone: `temp_dsptr`
#   after a switch over the LAN type whose default assigns nothing. Recorded in
#   tests/flow_gate_baseline.txt and finding K132, and read there.
set_source_files_properties(ref/src/llm_support.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")
set_source_files_properties(
  ref/src/llms_notif_log_support.ex.c
  ref/src/ethernet_support.ex.c
  ref/src/oms_bkg_util.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}")
# ref/src/llm_mac.pr.c, the model itself, 2026-12-25, measured with the same two compilers when it
# joined the build (sim/llm-mac-register):
#   * -Wimplicit-fallthrough, 1 site (:482), GCC: in llm_mac_sv_init the `LlmC_Shared_Lan` case of
#     the switch over the LAN technology ends without a break (:576), so a shared LAN also runs the
#     `LlmC_Switched_Lan` case: it reads `switching_speed` and creates the IP fragment list as a
#     switched LAN does. Kept as the reference wrote it.
#   * -Wstringop-overread, 2 diagnostics at 1 site (:398), GCC alone: oms_aa_address_handle_get
#     declares its two parameters `const char [128]` and is passed 14- and 8-byte literals. It reads
#     them with strcmp and strcpy only (ref/src/oms_auto_addr_support.ex.c), up to the terminator.
#     The same shape as ams_atm_sw_v3.pr.c:233.
#   * -Wsometimes-uninitialized, 4 sites (:3359, :3572, :3896, :4578), Clang alone. All four are in
#     tests/flow_gate_baseline.txt and read in finding K132: :4578 `pk_fd_ptr` and :3359
#     `llc_pkptr` are reachable on an Ethernet frame with no `data` field and are the reference's
#     defects; :3572 `source_address` and :3896 `pkptr` need a LAN_type outside the six the
#     attribute's symbol map allows. Compiled as written; the flow gate's ratchet keeps the count.
set_source_files_properties(ref/src/llm_mac.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};-Wno-implicit-fallthrough;$<$<C_COMPILER_ID:GNU>:-Wno-stringop-overread>;$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")
set_source_files_properties(
  ref/src/tr_hub_proc.pr.c
  ref/src/fddi_hub_proc.pr.c
  ref/src/telecom_switch.pr.c
  ref/src/fddi_notif_log_support.ex.c
  ref/src/fddi_support.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}")
# The ATM family's first tier, 2026-12-22: the ten support files sim/tools/opnet/census/
# atm_closure.py says need nothing but the product as it stood (its "landing order", tier 1).
# Six need nothing beyond the relaxation block. Counts are from this machine's GCC 15.2 and
# Clang 21.1 builds of the target; none of the three below is patched (sim/AGENTS.md section 7).
#
# ref/src/ams_pk_support.ex.c -- 1 site (:271), both compilers, -Wpointer-to-int-cast: a
#   structure pointer printed with `%x` through a cast to `unsigned int`, in a debugging print
#   (ams_atm_cell_fdstruct_print) nothing in the library calls. Half a pointer on this host; the
#   shape of finding K61.
# ref/src/ams_qm_support.ex.c -- 1 site (:651), GCC alone, -Wmisleading-indentation: an `else`
#   whose one statement is followed by a line indented as if it were a second. Read: the second
#   line runs on both branches and is meant to. Style.
# ref/src/ams_atm_ima_support.ex.c -- -Wsometimes-uninitialized, 1 site, Clang alone. Recorded
#   in tests/flow_gate_baseline.txt and read there.
# ref/src/ams_sscop_support.ex.c, GCC alone:
#   * -Wformat-overflow, 2 sites (:440, :483): `sprintf (temp_str, "List Elem#%d", elem_index)`
#     into `char temp_str [20]`. Ten bytes of literal, so an index of ten digits (or a negative
#     one of nine) writes the terminating nul one past the end. The index counts the elements of
#     one STAT or USTAT PDU's list, in a packet-print procedure.
#   * -Wstringop-overread, 4 sites (:134, :147, :560, :625): the file's own ams_sscop_sup_fatal_error declares
#     its parameters `const char msg_str1 [80]` (:495) and is handed shorter literals; it passes
#     them to op_sim_end as strings. The shape of oms_resource_support.ex.c:1371.
set_source_files_properties(
  ref/src/ams_atm_gw.ex.c
  ref/src/ams_atm_sim_attr_cache.ex.c
  ref/src/oms_atm_pvc_notif_log_support.ex.c
  ref/src/pnni_gbl_support.ex.c
  ref/src/pnni_rte_notif_log_support.ex.c
  ref/src/ams_atm_rte_support.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}")
set_source_files_properties(ref/src/ams_sscop_support.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:GNU>:-Wno-format-overflow>;$<$<C_COMPILER_ID:GNU>:-Wno-stringop-overread>")
set_source_files_properties(ref/src/ams_pk_support.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};-Wno-pointer-to-int-cast")
set_source_files_properties(ref/src/ams_qm_support.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:GNU>:-Wno-misleading-indentation>")
set_source_files_properties(ref/src/ams_atm_ima_support.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")
# The ATM family's second tier, 2026-12-22: the five files atm_closure.py says land together
# (ams_atm_api, ams_atm_global_support, ams_atm_notif_log_support_v2, ams_atm_support_v3,
# ams_tm_support) and ams_atm_address_support. One symbol of theirs is outside the product,
# ip_support_traf_characteristic_destroy, refused by name in src/ref_ip_support.cpp. Counts are
# from this machine's GCC 15.2 and Clang 21.1; none of the files is patched.
#
# ref/src/ams_atm_support_v3.ex.c, GCC alone, -Wformat-overflow, 34 sites: `sprintf` of a
#   hierarchical name (OMSC_HNAME_MAX_LEN, 1024 bytes) or of a 128- or 256-byte string into a
#   smaller buffer -- the statistic-name builders at :5297-:5415 (twenty-four sites, 1024 into
#   989-1007 bytes), :5688-:5775 (four, 1024 into 512), the report and trace prints at :1044,
#   :4670, :7707, :7710, :7771 and :8039. The shape of K78 (c).
# ref/src/ams_atm_support_v3.ex.c, ams_atm_notif_log_support_v2.ex.c and
#   ams_atm_address_support.ex.c -- -Wsometimes-uninitialized, Clang alone, five sites, each
#   read in tests/flow_gate_baseline.txt.
set_source_files_properties(
  ref/src/ams_atm_api.ex.c
  ref/src/ams_atm_global_support.ex.c
  ref/src/ams_tm_support.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}")
set_source_files_properties(
  ref/src/ams_atm_notif_log_support_v2.ex.c
  ref/src/ams_atm_address_support.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")
set_source_files_properties(ref/src/ams_atm_support_v3.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:GNU>:-Wno-format-overflow>;$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")
# The ATM family's three process models, 2026-12-23: ams_atm_trans_v3, ams_atm_sw_v3 and
# ams_atm_layer_v3, each needing only its own file. Every diagnostic below was read; counts are this
# machine's GCC 15.2 and Clang 21.1, and none of the files is patched.
#
# ref/src/ams_atm_sw_v3.pr.c
#   * -Wformat-overflow, GCC alone, 18 sites. Eight are the configuration-error messages at :819,
#     :933, :1046, :1063, :1168, :1182, :1194 and :1204: a node `name` read into char [128] and
#     printed with a fixed prefix into another char [128]. Only a node name longer than 100 to 122
#     characters (by site) overflows, and each sits on a path that ends in op_sim_end. Harmless at
#     any name this product's devices carry. Ten are the statistic renames at :4629-:4713: a 16-byte
#     queue scheme and a 1024-byte annotation into char [1024]. The annotation is a port and queue
#     label well under 900 bytes. Harmless.
#   * -Wmisleading-indentation, Clang alone, :3965: the preceding `if` at :3953 is indented with
#     spaces and its body with eight, and :3965 is one tab. The code does what it means. Harmless.
# ref/src/ams_atm_trans_v3.pr.c -- -Wsometimes-uninitialized, Clang alone, four sites, at the case
#   labels of the forced states `ATM cell` (:896) and `control cell` (:944). The engine never resumes
#   at a forced state's enter block (include/opnet_fsm.h), so those labels are entered only by the
#   `goto` from the state before, which wrote the variables. Read in tests/flow_gate_baseline.txt.
# ref/src/ams_atm_layer_v3.pr.c
#   * -Wsometimes-uninitialized, Clang alone, three sites, at the forced states `AAL int` (:1024)
#     and `from mgmt` (:1053). Same shape as the translator's.
#   * -Waddress, GCC alone, :1362: `&pdesc_ptr->vp_data.vp_array[vpi_value] == OPC_NIL` is the
#     address of an array element and is never nil, so the check never fires. A reference defect,
#     finding K90 (h).
#   * -Wstringop-overread, GCC alone, two sites at :233: oms_aa_address_handle_get declares its two
#     parameters `const char [128]` and is passed 12- and 8-byte literals. It reads them with strcmp
#     and strcpy only (ref/src/oms_auto_addr_support.ex.c), up to the terminator. Harmless.
set_source_files_properties(ref/src/ams_atm_sw_v3.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:GNU>:-Wno-format-overflow>;$<$<C_COMPILER_ID:Clang>:-Wno-misleading-indentation>")
set_source_files_properties(ref/src/ams_atm_trans_v3.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")
set_source_files_properties(ref/src/ams_atm_layer_v3.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:GNU>:-Wno-address>;$<$<C_COMPILER_ID:GNU>:-Wno-stringop-overread>;$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")

# The ATM family's device models, 2026-12-23: the four further processes every ATM switch names
# (ams_aal_disp_v3, ams_atm_call_control, ams_atm_signaling and the generated ams_atm_rte) and the
# six PNNI support files the router's own code needs (pnni_support, pnni_tdb_api and
# pnni_tdb_translate for pnni_mem_init and pnni_support_ptc_mem_create; pnni_rte_support,
# pnni_rte_djk and pnni_sig_support for pnni_rte_routing_protocol_set). One symbol of theirs is
# outside the product, ip_support_traf_characteristic_copy, refused by name in
# src/ref_ip_support.cpp beside its `destroy`. Every diagnostic below was read; counts are this
# machine's GCC 15.2 and Clang 21.1, line numbers are our copies', and none of the files is patched.
#
# ref/src/ams_aal_disp_v3.pr.c -- -Wsometimes-uninitialized, Clang alone, three sites, each read in
#   tests/flow_gate_baseline.txt.
# ref/src/ams_atm_call_control.pr.c
#   * -Waddress (GCC) and -Wtautological-pointer-compare (Clang), the same six sites at :2791, :2797,
#     :2804, :2811 and twice at :3100: a hard-PVX row's four name fields are char arrays inside the
#     row, and each is tested against OPC_NIL before it is copied. The test is always true and the
#     copy always runs, which is what the row needs. Harmless.
#   * -Wformat-overflow, GCC alone, six sites: a hierarchical module name (OMSC_HNAME_MAX_LEN, 1024
#     bytes) printed into a 512-byte trace or error buffer at :488, :2394 and :2395, a 256-byte
#     circuit name into a 128-byte trace line at :2819, and `"%s "` of a 256-byte name into a
#     256-byte buffer at :3111 and :3128. A node name past ~480 bytes, or a 255-byte PVX name,
#     overflows; the product's names are far shorter. Harmless at any name its devices carry.
# ref/src/ams_atm_signaling.pr.c
#   * -Wformat-overflow, GCC alone, three sites: a 128-byte link name with its object id into a
#     128-byte trace line at :465, and two node names into a 256-byte trunk name at :1669 and :1740,
#     on a link-failure report. Harmless at the product's names.
#   * -Wsometimes-uninitialized, Clang alone, six sites, read in tests/flow_gate_baseline.txt.
# ref/src/pnni_support.ex.c
#   * -Wformat-overflow, GCC alone, :3049: a 1000-byte name column into a 1000-byte report row, in
#     the PTSE database printer. Harmless at the product's names.
#   * -Wparentheses-equality, Clang alone, :237: `if ((a == b))`. Style.
# ref/src/pnni_rte_djk.ex.c
#   * -Wpointer-to-int-cast, both compilers, :934: a hash-table pointer printed with `%x` through
#     `unsigned int`, in the "djk" trace. Half a pointer on this host; the shape of finding K61.
#   * -Wparentheses-equality, Clang alone, :247. Style.
# ref/src/pnni_sig_support.ex.c
#   * -Wformat-security, both compilers, :3292 and :3359: `printf (msg0)` of a DTL row the file
#     built from node names and port numbers, in the DTL stack printers. A node name holding `%`
#     would be read as a conversion; no name the product's devices carry does.
#   * -Wformat-overflow, GCC alone, :3893: a 128-byte cause string with a prefix into a 128-byte
#     line, in the crankback printer. Harmless.
#   * -Wsometimes-uninitialized, Clang alone, :1863: REAL, finding K120 (b), read in
#     tests/flow_gate_baseline.txt.
# ref/src/ams_atm_rte.pr.c, pnni_tdb_api.ex.c, pnni_tdb_translate.ex.c, pnni_rte_support.ex.c --
#   nothing beyond the relaxation block.
#
# Then ams_ipif_v4 (IP over ATM) and the generated traffic pair, ams_traf_gen_v3 and
# ams_traf_sink_v3. IP over ATM calls eight procedures of the IP group that the product does not
# carry, each refused by name in src/ref_ip_support.cpp with the lines that reach it.
# ref/src/ams_ipif_v4.pr.c
#   * -Wformat, both compilers, :504: the process id, an OpT_Pro_Id, printed with %d into the
#     trace prefix. Finding K39's shape; there is no narrower spelling than -Wno-format, and
#     measured, it hides this one site in the file and nothing else.
#   * -Wsometimes-uninitialized, Clang alone, :4338, read in tests/flow_gate_baseline.txt.
# ref/src/ams_traf_gen_v3.pr.c
#   * -Wint-to-pointer-cast (GCC) and -Wint-to-void-pointer-cast (Clang), :1332: a row number
#     passed as the state pointer of op_intrpt_schedule_call, which ams_traf_gen_call_start
#     declares PRG_ARG_UNUSED and never reads (:593). Harmless.
#   * -Wformat, both compilers, :1772: K39's shape, as above.
#   * -Wsometimes-uninitialized, Clang alone, two sites, read in tests/flow_gate_baseline.txt.
# ref/src/ams_traf_sink_v3.pr.c -- -Wformat, both compilers, :366: K39's shape, as above.
#
# Then the router's distance-vector child, ams_atm_dr_v3, generated by op_mko.
# ref/src/ams_atm_dr_v3.pr.c
#   * -Wformat, both compilers, :1829: K39's shape, as above.
#   * -Wsometimes-uninitialized, Clang alone, two sites, read in tests/flow_gate_baseline.txt.
#
# Then the children a signalled call needs: AAL5 and SSCOP (from the dispatcher) and the three
# call processes (from signalling). All five ship as .pr.c.
# ref/src/ams_aal5_conn_v3.pr.c -- Clang -Wsometimes-uninitialized, one site, in the baseline.
# ref/src/ams_aal_sscop.pr.c
#   * -Wsequence-point (GCC) and -Wunsequenced (Clang), :795: `index_i = INCMOD2P24 (index_i)`,
#     and the macro (:41) assigns `t` itself, so the loop's step stores the same value twice
#     with no sequence point between. Undefined in C11 in form. Both compilers here store that one
#     value, and the loop steps as it reads.
#   * -Warray-parameter, GCC, :1985 and :2009: prototypes of `const char*` (:104) and `[80]`
#     (:105) against definitions of `[80]`, and -Wstringop-overread, GCC, every call that passes
#     a literal shorter than 80 bytes: both functions only hand the strings on to
#     op_prg_odb_print_minor and op_sim_end, which read them as strings. Harmless.
#   * -Wsometimes-uninitialized, Clang alone, one site, in the baseline.
# ref/src/ams_atm_call_src_v3.pr.c -- Clang -Wsometimes-uninitialized, five sites, in the baseline.
# ref/src/ams_atm_call_net_v3.pr.c
#   * -Wmisleading-indentation, both compilers, :2388-2394: at the destination switch, the route
#     is validated whether or not its port to the destination was found. Finding K120 (g).
#   * -Wsometimes-uninitialized, Clang alone, three sites, in the baseline.
# ref/src/ams_atm_call_dst_v3.pr.c -- Clang -Wsometimes-uninitialized, 21 sites, in the baseline.
set_source_files_properties(
  ref/src/ams_atm_rte.pr.c
  ref/src/pnni_tdb_api.ex.c
  ref/src/pnni_tdb_translate.ex.c
  ref/src/pnni_rte_support.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}")
set_source_files_properties(ref/src/ams_aal_disp_v3.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")
set_source_files_properties(ref/src/ams_atm_call_control.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:GNU>:-Wno-address>;$<$<C_COMPILER_ID:GNU>:-Wno-format-overflow>;$<$<C_COMPILER_ID:Clang>:-Wno-tautological-pointer-compare>")
set_source_files_properties(ref/src/ams_atm_signaling.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:GNU>:-Wno-format-overflow>;$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")
set_source_files_properties(ref/src/pnni_support.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:GNU>:-Wno-format-overflow>;$<$<C_COMPILER_ID:Clang>:-Wno-parentheses-equality>")
set_source_files_properties(ref/src/pnni_rte_djk.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};-Wno-pointer-to-int-cast;$<$<C_COMPILER_ID:Clang>:-Wno-parentheses-equality>")
set_source_files_properties(ref/src/pnni_sig_support.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};-Wno-format-security;$<$<C_COMPILER_ID:GNU>:-Wno-format-overflow>;$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")
set_source_files_properties(ref/src/ams_ipif_v4.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};-Wno-format;$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")
set_source_files_properties(ref/src/ams_traf_gen_v3.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};-Wno-format;-Wno-int-to-pointer-cast;$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")
set_source_files_properties(ref/src/ams_traf_sink_v3.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};-Wno-format")
set_source_files_properties(ref/src/ams_atm_dr_v3.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};-Wno-format;$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")
set_source_files_properties(ref/src/ams_aal5_conn_v3.pr.c ref/src/ams_atm_call_src_v3.pr.c ref/src/ams_atm_call_dst_v3.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")
set_source_files_properties(ref/src/ams_aal_sscop.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:GNU>:-Wno-sequence-point>;$<$<C_COMPILER_ID:GNU>:-Wno-array-parameter>;$<$<C_COMPILER_ID:GNU>:-Wno-stringop-overread>;$<$<C_COMPILER_ID:Clang>:-Wno-unsequenced>;$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")
# Then the ATM SPVC configuration (sim/atm-spvc, 2027-01-02): the node ATM_SPVx_Config's root,
# oms_atm_spvx_conf (generated by op_mko), its parser atm_spvx_conf, and the background-traffic pair
# ams_basetraf / oms_basetraf_src that call control spawns in a node with a demand. Measured with
# this module's flags, GCC 15.2 with ASan and UBSan at -O0 and Clang 21.1 at -O0; line numbers are
# our copies' (the shipped file's plus the five-line provenance header). Every site below was read.
# ref/src/oms_atm_spvx_conf.pr.c -- nothing beyond the relaxation block.
# ref/src/atm_spvx_conf.pr.c -- -Wformat-overflow, GCC alone, 18 sites, every one a trace or log
#   line: a 128-byte preferred-route node or port name into a 128-byte `str0` with a prefix at
#   :1495, :4273, :4288 and :4296; a 1024-byte hierarchical node name into the same at :4085 and
#   :4113; two 256-byte circuit name fields as "%s (%s)" into a 512-byte `pvx_name` at :3313, :3510
#   and :4662; a 256-byte port name into a 256-byte `ltrace_msg` at :5422-5484 (eight sites); a node
#   name into a 512-byte `elem_msg` at :5679. Harmless at any name the product's devices carry.
# ref/src/ams_basetraf.pr.c
#   * -Wformat, both compilers, :140: the process id, an OpT_Pro_Id, printed with %d into the trace
#     prefix. Finding K39's shape, as for ams_ipif_v4 above.
#   * -Wformat-overflow, GCC alone, six sites (:369, :456, :458, :521, :523, :604): a 1024-byte
#     hierarchical node name into a 512-byte trace or log line. Harmless at the product's names.
# ref/src/oms_basetraf_src.pr.c
#   * -Wshadow, both compilers, :2312: `OmsT_Basetraf_Event* traf_event_ptr` in the loop that copies
#     the agenda's list into its array shadows the function's own `traf_event_ptr`; the inner one is
#     the only one the loop reads. Harmless.
#   * -Wformat-security, both compilers, :2389: `sprintf (line_info_string, reason_str)`, in the IP
#     unrouted-demand report. A reason holding `%` would be read as a conversion; every reason the
#     file passes is one of its own literals.
#   * -Wformat-overflow, GCC alone, five sites (:584, :709, :1707, :1887, :2163): a 1024-byte node
#     name into a trace or log line of about 500 bytes. Harmless at the product's names.
#   * -Wsometimes-uninitialized, Clang alone, :1331, read in tests/flow_gate_baseline.txt.
set_source_files_properties(ref/src/atm_spvx_conf.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:GNU>:-Wno-format-overflow>")
set_source_files_properties(ref/src/ams_basetraf.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};-Wno-format;$<$<C_COMPILER_ID:GNU>:-Wno-format-overflow>")
set_source_files_properties(ref/src/oms_basetraf_src.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};-Wno-shadow;-Wno-format-security;$<$<C_COMPILER_ID:GNU>:-Wno-format-overflow>;$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")
set_source_files_properties(ref/src/oms_atm_spvx_conf.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}")
set_source_files_properties(ref/src/ams_atm_call_net_v3.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};-Wno-misleading-indentation;$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")

# The tail models are GENERATED from the reference's .pr.m by the reference's own op_mko (each
# file's header names its manifest row). They are the same generated form as a shipped .pr.c and
# take the same relaxation.
set(NETLAB_REFPORT_TAIL_MODELS
  ref/src/test_flow_parameters.pr.c
  ref/src/no_attributes.pr.c
  ref/src/at_attribute_definer.pr.c
  ref/src/dist_source.pr.c
  ref/src/jam_pulse_proc.pr.c
  ref/src/simple_jammer_source.pr.c
  ref/src/oms_packet_discarder.pr.c
  ref/src/oms_bgutil_attr_definer.pr.c
  ref/src/oms_buffer_pool_demo.pr.c
  ref/src/starburst_end_sim_info.pr.c
  ref/src/smart_mac_config.pr.c
  ref/src/docsis_attribute_definer.pr.c
  ref/src/serial_hub.pr.c
  ref/src/oms_failrec.pr.c
  ref/src/manet_rte_mgr.pr.c
)
set_source_files_properties(${NETLAB_REFPORT_TAIL_MODELS}
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}")
# ref/src/pnni_overload_proc.pr.c -- -Wsometimes-uninitialized, 2 sites (:345, :428), Clang alone.
#   Recorded in tests/flow_gate_baseline.txt and as finding K87 (a) and (b): `rte_protocol` is read
#   when the simulation has no `ATM Dynamic Routing Protocol`, `pnni_pr_handle` returned when
#   discovery does not find one PNNI process. Kept as the reference wrote them.
set_source_files_properties(ref/src/pnni_overload_proc.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")
# ref/src/oms_buffer_pool_demo.pr.c -- -Wswitch, 2 switches, GCC 15.2 of this tree. :174 is over the
#   pool's creation status and names three of its values, then ends the run whatever the status
#   was (:192); :306 is over the enqueue verdict and names every value but
#   OmsC_Buffer_Enqueue_Memory_Alloc_Failed, which our oms_buffer.ex.c returns only when an
#   allocation fails. The reference's code, kept as written.
# ref/src/smart_mac_support.ex.c, ref/src/docsis_log_support.ex.c -- nothing beyond the relaxation
#   block; measured, each also compiles clean without it. ref/src/oms_failrec_support.ex.c the same.
# The host models (src/refport_host_models.cpp). Measured with this tree's flags under GCC 15.2 and
# Clang 21 on 2026-12-23: five of the six raise nothing beyond the relaxation block. server_mgr.pr.c
# raises one -Wshadow, the same under both: `char attr_string [512]` at :2248, inside the `Measured
# Access` block of server_mgr_local_storage_partition_parse, shadows the function's own of the same
# name and type at :2098. Read: the inner one is written and read only inside its block (:2245-2256)
# and the outer is not read across it, so nothing is lost; kept as the reference wrote it.
set_source_files_properties(
  ref/src/dhcp_mgr.pr.c
  ref/src/dhcp_pk_support.ex.c
  ref/src/server_log_support.ex.c
  ref/src/oms_tps_ia_support.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}")
# ref/src/server_mgr.pr.c -- also -Wformat-overflow, 2 sites (:2136, :2394), GCC alone: sprintf of a
#   512-byte attribute string into a 512-byte message behind a fixed prefix. The reference's defect,
#   recorded as finding K98 (a); both are on `Detailed`-mode configuration errors.
# ref/src/server_support.ex.c -- -Wstringop-overflow, 4 sites (:2588-:2595), GCC alone: the four of
#   eleven strncat calls whose bound is the source's own length that GCC can see, building a
#   1024-byte result out of a 1024-byte copy plus a 22-byte separator. The reference's defect, finding K98 (b); its
#   only caller, server_lookup_server_type, is not called by server_mgr.
set_source_files_properties(ref/src/server_mgr.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};-Wno-shadow;$<$<C_COMPILER_ID:GNU>:-Wno-format-overflow>")
set_source_files_properties(ref/src/server_support.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:GNU>:-Wno-stringop-overflow>")
# The IP support layer (sim/tools/opnet/README.md component 26), 2026-12-23: the 23 files of one
# cycle, verbatim. Every one takes the relaxation block; thirteen need more, measured with this
# tree's flags under GCC 15.2 and Clang 21 on 2026-12-23 and named per file below, the reference's
# code kept as written in every case.
#   * -Wformat-overflow, GCC alone, 24 sites in 9 files (ip_dgram_sup.ex.c's is set on its own
#     entry below); -Wstringop-overread, GCC alone, 5 sites in ip_rte_support.ex.c; -Wstrncat-size,
#     Clang alone, ip_notif_log_support.ex.c :6284. Fixed buffers the reference can overrun while it
#     formats a message, and a 15-byte array parameter given 14. Finding K101 lists every site.
#   * -Wuninitialized, Clang alone, ip_qos_support.ex.c :417, and -Wsometimes-uninitialized, Clang
#     alone, 10 sites in 6 files: finding K100 (a) and (b). RECORDED, not waved through:
#     tests/flow_gate_baseline.txt counts every one and fails on a rise.
#   * -Wswitch: ip_qos_support.ex.c :1632 (eight enumerators) and :3742, mpls_path_support.ex.c
#     :278 (three): switches that leave enumerators out, as many of the tail's do.
#   * -Wempty-body: ip_firewall.ex.c :4912, mpls_support.ex.c :870, the second also
#     -Wmisleading-indentation at the same line: an `if` whose body is a lone `;`.
#   * -Waddress: ip_ot_support.ex.c :1552 tests an array's address against NULL.
#   * ip_rte_map_support.ex.c: -Wpedantic at :3554-3555, an object pointer from prg_dl_sym_get
#     converted to a function pointer, as every dlsym caller must; -Wformat at :3564, `%p` given a
#     typed pointer; -Wformat-security at :3608 and :3643, a non-literal format with no arguments.
#   * mipv6_signaling_sup.ex.c :806: -Wpedantic, a function pointer passed where include/opnet.h:917
#     declares op_ev_state_install's print procedure `void*`. The reference kernel types it
#     SimT_Ev_State_Print_Meth (kernel_include/p_ev_type.h:50), so the disagreement is our header's.
#   * mpls_path_support.ex.c :188: -Warray-parameter, GCC alone: the definition says `[512]`
#     where its declaration does not.
set_source_files_properties(
  ref/src/ip_qos_notif_log_support.ex.c
  ref/src/ip_rte_table_v4.ex.c
  ref/src/ip_te_support.ex.c
  ref/src/ip_vrf_table.ex.c
  ref/src/ipv6_extension_headers_sup.ex.c
  ref/src/mipv6_sup.ex.c
  ref/src/mobile_ip_support.ex.c
  ref/src/oms_devices.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}")
set_source_files_properties(ref/src/ip_acl_support.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:GNU>:-Wno-format-overflow>;$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")
set_source_files_properties(ref/src/ip_firewall.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:GNU>:-Wno-format-overflow>;-Wno-empty-body")
set_source_files_properties(ref/src/ip_notif_log_support.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:GNU>:-Wno-format-overflow>;$<$<C_COMPILER_ID:Clang>:-Wno-strncat-size>")
set_source_files_properties(ref/src/ip_ot_support.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:GNU>:-Wno-format-overflow>;-Wno-address;$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")
set_source_files_properties(ref/src/ip_qos_support.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:GNU>:-Wno-format-overflow>;-Wno-switch;$<$<C_COMPILER_ID:Clang>:-Wno-uninitialized>;$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")
# ref/src/ip_rtab_sup_v4.ex.c -- inet_rtab_network_convert and ip_rtab_num_networks_registered
# renamed, on this file alone, and ip_rte_add_routes_to_nato_table on ip_rte_support.ex.c below:
# the three reference procedures that reach the network-wide IP networks table, which the bridge
# builds before the run, and src/ip_rte_bridge.c wraps them so that a use of the table from a
# second partition once it has been written during the run is refused by name (finding K50;
# ref_state_kinds.tsv marks the table `guarded`). The files themselves are byte for byte the
# reference's.
set_source_files_properties(ref/src/ip_rtab_sup_v4.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:GNU>:-Wno-format-overflow>"
  COMPILE_DEFINITIONS "inet_rtab_network_convert=netlab_ref_inet_rtab_network_convert;ip_rtab_num_networks_registered=netlab_ref_ip_rtab_num_networks_registered")
set_source_files_properties(ref/src/ip_rte_map_support.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};-Wno-format;-Wno-format-security;-Wno-pedantic;$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")
set_source_files_properties(ref/src/ip_rte_support.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:GNU>:-Wno-format-overflow>;$<$<C_COMPILER_ID:GNU>:-Wno-stringop-overread>;$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>"
  COMPILE_DEFINITIONS "ip_rte_add_routes_to_nato_table=netlab_ref_ip_rte_add_routes_to_nato_table")
set_source_files_properties(ref/src/mipv6_signaling_sup.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};-Wno-pedantic")
set_source_files_properties(ref/src/mpls_lib_support.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")
set_source_files_properties(ref/src/mpls_path_support.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:GNU>:-Wno-array-parameter>;-Wno-implicit-fallthrough;-Wno-switch")
set_source_files_properties(ref/src/mpls_support.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:GNU>:-Wno-format-overflow>;-Wno-empty-body;-Wno-misleading-indentation")
# The router redundancy models, verbatim (sim/docs/node-models.md, "The router redundancy models").
#   * -Wformat, all three .pr.c files: a trace message prints op_pro_id's OpT_Pro_Id, 64 bits in
#     this product's opnet.h, with %d -- rrp_mgr.pr.c :168, :234, :284; hsrp.pr.c :728, :927,
#     :1044, :1157. Each is inside an op_prg_odb_ltrace_active test, so it runs only with a trace
#     on. Finding K105.
#   * -Wpointer-to-int-cast, hsrp.pr.c :1152: a list pointer printed as `(unsigned int)` with %x,
#     also a trace. Finding K105.
#   * -Wformat-overflow, GCC alone, hsrp.pr.c (6 sites, :907 to :1229) and hsrp_group.pr.c (6,
#     :559 to :2453): sprintf of a name of up to 255 or 511 bytes into a buffer with less room.
#     Finding K105.
#   * -Wstringop-overread, GCC alone, hsrp_group.pr.c :3401: oms_aa_address_handle_get's
#     `const char [128]` parameters given a literal, finding K40's header defect.
set_source_files_properties(ref/src/hsrp_support.ex.c ref/src/ip_observer.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}")
set_source_files_properties(ref/src/rrp_mgr.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};-Wno-format")
set_source_files_properties(ref/src/hsrp.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};-Wno-format;-Wno-pointer-to-int-cast;$<$<C_COMPILER_ID:GNU>:-Wno-format-overflow>")
set_source_files_properties(ref/src/hsrp_group.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:GNU>:-Wno-format-overflow>;$<$<C_COMPILER_ID:GNU>:-Wno-stringop-overread>")
# igrp, verbatim (sim/docs/node-models.md, "igrp"). Under the relaxation alone on GCC 15.2: the
# conversion family (igrp.pr.c 11 sites, igrp_support.ex.c 1) and the unused family (the
# generated op_sv_ptr in 18 helpers; three set-but-unused locals, igrp.pr.c :2931, :2734, :3511
# and igrp_ot_support.ex.c :118; the debug print igrp_rte_route_table_print, :2351, never called).
set_source_files_properties(ref/src/igrp.pr.c ref/src/igrp_support.ex.c ref/src/igrp_ot_support.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}")

# ref/src/ip_cmn_rte_table.ex.c -- the four public mutators of the common route table renamed, on
# this file alone, so that src/ip_rte_bridge.c can keep the reference's table and this product's
# ip::Fib in step: its wrappers run the reference's and then make the same call into ip::Fib, and
# its writes the other way call these names, past the wrappers, so nothing comes back. The file's
# own calls to the four (:2345, :2396, :2574, :2948, all static-route handling) reach the
# reference's directly. The file itself is byte for byte the reference's.
set_source_files_properties(ref/src/ip_cmn_rte_table.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}"
  COMPILE_DEFINITIONS "Inet_Cmn_Rte_Table_Entry_Add_Options=netlab_ref_Inet_Cmn_Rte_Table_Entry_Add_Options;Inet_Cmn_Rte_Table_Entry_Delete=netlab_ref_Inet_Cmn_Rte_Table_Entry_Delete;Inet_Cmn_Rte_Table_Route_Delete=netlab_ref_Inet_Cmn_Rte_Table_Route_Delete;Inet_Cmn_Rte_Table_Entry_Update=netlab_ref_Inet_Cmn_Rte_Table_Entry_Update")
# ref/src/ip_support.ex.c -- three definitions renamed, on this file alone. The node-from-address
# lookups read the reference's network-wide address table, and this product's IP does not build
# it: src/ip_rte_bridge.c answers "absent" while the table does not exist and calls these
# otherwise. ip_support_module_data_get answers OPC_NIL, "not an IP node", for a node with no
# module data, and here an IP node may have none: src/ip_rte_bridge.c refuses that case by name.
# The file itself is byte for byte the reference's.
set_source_files_properties(ref/src/ip_support.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}"
  COMPILE_DEFINITIONS "inet_support_node_id_from_ip_address_get=netlab_ref_inet_support_node_id_from_ip_address_get;inet_address_to_nodename=netlab_ref_inet_address_to_nodename;ip_support_module_data_get=netlab_ref_ip_support_module_data_get")
# ref/src/ip_dgram_sup.ex.c -- six of its definitions renamed, on this file alone, exactly as
# ip_higher_layer_proto_reg_sup.ex.c is above, and for a measured reason. The reference's
# ip_dgram_v4 carries its whole header in ONE structure field, `fields`, and ip_dgram_fields_set
# writes it there (ip_dgram_sup.ex.c:135, :155, op_pk_fd_set with OPC_FIELD_TYPE_STRUCT); this
# product's ip_dgram_v4 declares the members as named fields instead (sim/docs/spec-ip-icmp.md
# 20.23), and the native IP reads them by name. So the reference's datagram constructors cannot
# run against this product's packet, and src/ref_ip_support.cpp keeps its own six, which translate,
# as the face every caller reaches. The file itself is byte for byte the reference's.
set_source_files_properties(ref/src/ip_dgram_sup.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:GNU>:-Wno-format-overflow>"
  COMPILE_DEFINITIONS "ip_dgram_create=netlab_ref_ip_dgram_create;ip_dgram_fdstruct_create=netlab_ref_ip_dgram_fdstruct_create;ip_dgram_fields_set=netlab_ref_ip_dgram_fields_set;ip_dgram_option_name_find=netlab_ref_ip_dgram_option_name_find;ip_rte_ind_ici_fdstruct_create=netlab_ref_ip_rte_ind_ici_fdstruct_create;ip_rte_ind_ici_fdstruct_destroy=netlab_ref_ip_rte_ind_ici_fdstruct_destroy")
set_source_files_properties(ref/src/oms_buffer_pool_demo.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};-Wno-switch")
set_source_files_properties(ref/src/smart_mac_support.ex.c ref/src/docsis_log_support.ex.c
  ref/src/oms_failrec_support.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}")
set_source_files_properties(
  ref/src/mpls_notif_log_support.ex.c
  ref/src/oms_buffer_pk.ex.c
  ref/src/igrp_notif_log_support.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}")
set_source_files_properties(ref/src/oms_routing_convergence.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};-Wno-switch;$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")
set_source_files_properties(ref/src/oms_qm.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};-Wno-implicit-fallthrough;-Wno-format-security;$<$<C_COMPILER_ID:Clang>:-Wno-logical-not-parentheses>;$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")
set_source_files_properties(ref/src/oms_micro_sim.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};-Wno-format-security;$<$<C_COMPILER_ID:GNU>:-Wno-format-overflow>")
# ref/src/ip_higher_layer_proto_reg_sup.ex.c defines ip_higher_layer_proto_id_find, and so does
# src/ref_ip_support.cpp, which asks the reference's table first and answers from this product's
# own table for a label no process registered (finding K63; the reason is there). The reference's
# definition is renamed for this one translation unit; the file is not edited.
# Its two other procedures are renamed the same way since the audit of finding K50 named the table
# they keep (`ip_higher_layer_protocol_id_table`, a C static every partition would share): all
# three now go through src/ref_ip_support.cpp, which refuses the table to a second partition once
# anything has registered in it.
set_source_files_properties(ref/src/ip_higher_layer_proto_reg_sup.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_DEFINITIONS "ip_higher_layer_proto_id_find=netlab_ref_ip_higher_layer_proto_id_find;ip_higher_layer_proto_tbl_entry_add=netlab_ref_ip_higher_layer_proto_tbl_entry_add;ip_higher_layer_proto_name_find=netlab_ref_ip_higher_layer_proto_name_find")
set_source_files_properties(ref/src/oms_dl.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:GNU>:-Wno-pedantic>")
set_source_files_properties(ref/src/oms_ptree.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:GNU>:-Wno-pointer-to-int-cast>;$<$<C_COMPILER_ID:Clang>:-Wno-void-pointer-to-int-cast>")

# ref/src/oms_tan.ex.c needs one class the block above does not cover, and it is a DEFECT in the
# reference rather than a style the relaxation was written for. oms_tan.ex.c:687 tests
# `subnet_name != OPC_NIL` where subnet_name is the `char [OMSC_HNAME_MAX_LEN]` declared at :647, so
# the comparison is always true and the `else` beneath it is dead. GCC says -Waddress, Clang says
# -Wtautological-pointer-compare; the two name the same line. It is not patched here (sim/AGENTS.md
# section 7) -- finding K22 records what it costs, and tests/test_oms_tan.cpp pins the behaviour.
set_source_files_properties(ref/src/oms_tan.ex.c TARGET_DIRECTORY netlab_refport PROPERTIES
  COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};-Wno-address;-Wno-tautological-pointer-compare")

# ref/src/apptrack_support.ex.c and ref/src/ams_support_v2.ex.c each carry the same defect K24 is,
# in their own buffers, and GCC refuses both without being asked. Neither is patched (sim/AGENTS.md
# section 7).
#   * apptrack_support.ex.c:357 and :372 print `char name [1000]` through `%s` into `char msg
#     [1000]` behind a 12-byte literal prefix, so 999 bytes of name go into 988. Finding K29. Both
#     sites are inside `if (ltrace_apptrack_full_active)`, so only a trace run reaches them.
#   * ams_support_v2.ex.c:915 prints `char error_string2 [256]` into `char error_string1 [256]`
#     (:891, :892) behind 45 bytes of literal, so 255 bytes go into 241. Finding K30. It is on the
#     path that reports a second neighbour notification and then terminates the simulation.
# AddressSanitizer is in every development build and would stop the run at either write, which is
# the mitigation rather than a fix. The tests drive neither: overflowing a buffer on purpose tests
# nothing.
set_source_files_properties(ref/src/apptrack_support.ex.c ref/src/ams_support_v2.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};-Wno-format-overflow")

# The token-ring subtree adds two more of K24's kind, both the same shape and neither patched:
#   * oms_auto_addr_support.ex.c:333 and :372 print char temp_obj_name_str [1024] (:175) through
#     %s into char err_msg2 [128] (:173, :411) behind 43 bytes of literal, so 1023 bytes go into
#     85. Both are on the path that reports a duplicate explicit MAC address and ends the run.
#   * oms_pkt_analyzer.ex.c:174 builds char new_file_name [256] (:134) from char model_name [256]
#     (:130) and char node_name [OMSC_HNAME_MAX_LEN] (:132, 1024) with no bound at all.
# Finding K41.
set_source_files_properties(ref/src/oms_auto_addr_support.ex.c ref/src/oms_pkt_analyzer.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};-Wno-format-overflow")

# ref/src/tr_addr_resolve_sup.ex.c and ref/src/tr_mac_op_v2.pr.c: the reference's OWN header
# contradicts the reference's OWN callers. ref/include/tr_addr_resolve_sup.h:120 and :123 declare
# `const char attr_name [256]`, and ref/include/oms_auto_addr_support.h:99 declares two
# `const char [128]` parameters; in C those sizes are a promise that the caller supplies that many
# bytes, which GCC 15 checks as -Wstringop-overread. Every call site in the library passes a string
# literal -- "Ring ID" is 8 bytes, "MAC Address" is 12 -- so the header asks for 256 and the
# reference's own code supplies 8. The procedures read only as far as the terminator, so nothing is
# actually over-read; the declaration is simply wrong. sim/AGENTS.md section 7 forbids bending a
# reference header to fit, and here the header IS the defect, so neither it nor the sources are
# touched. Finding K40.
# -Wstringop-overread is GCC'S SPELLING and Clang does not know it. Under -Werror an unknown
# warning option is itself an error (-Wunknown-warning-option), so the unconditional form did not
# relax these two files -- it failed the Clang compile of them and of every target that links this
# library. Measured on this machine 2026-12-21 on main at 48bb6205: 2 errors, one per file, and no
# other diagnostic reached, which is the part that cost something, because the two real defects
# Clang alone sees in this library were behind it. CONTRACT.md:203 requires both compilers.
# Finding K45, and sim/AGENTS.md section 7a is the rule. All twenty -Wno-* flags this module passes
# were probed against both compilers the same day: this is the ONLY one Clang rejects, so the guard
# is needed here and the Clang-only spellings below need none -- they are guarded anyway, because a
# flag that names one compiler should say so.
set_source_files_properties(ref/src/tr_addr_resolve_sup.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:GNU>:-Wno-stringop-overread>")

# ref/src/tr_mac_op_v2.pr.c needs K40's flag and one more that is Clang's alone, and the second one
# SURVIVES THE op_sim_end FIX ON PURPOSE. tr_mac_op_v2.pr.c:2207 is
#   if (op_ima_obj_attr_get (..., "Station Latency", &st_latency) == OPC_COMPCODE_FAILURE ||
#       op_ima_obj_attr_get (..., "Hop Propagation Delay", &prop_delay) == OPC_COMPCODE_FAILURE)
#           tr_mac_error (...);
# and :2214 then reads prop_delay, which the short-circuited second call never wrote. It is a third
# site of finding K42, found by Clang rather than by reading -- the register's own site list had
# :1646 and :2550 and missed it. Since 2026-12-21 op_sim_end does not return at the C boundary, so
# the read is not REACHED any more, but Clang does not propagate noreturn through tr_mac_error:
# measured, declaring op_sim_end noreturn removes the two DIRECT-call sites (oms_dt.ex.c:225) and
# none of the four behind a wrapper. Behaviour fixed, diagnostic kept, and the flow gate's baseline
# carries the site.
set_source_files_properties(ref/src/tr_mac_op_v2.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:GNU>:-Wno-stringop-overread>;$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")

# ref/src/fddi_addr_resolve_sup_v4.ex.c and ref/src/fddi_mac_v4.pr.c, 2026-12-22 (finding K80).
#   * -Wstringop-overread, GCC alone: K40's defect in a second header.
#     ref/include/fddi_addr_resolve_sup_v4.h declares `const char attr_name [256]` for
#     fddi_ring_id_resolve, fddi_address_resolve and fddi_sync_bandwidth_assign, and every caller
#     passes a literal ("Ring ID", "Address", "Synchronous Bandwidth"): the support file's own
#     :139 and :161, the model's :3935, :3940, :3952, and :4473 for oms_aa_address_handle_get.
#   * -Wformat at fddi_mac_v4.pr.c:832, both compilers: `sprintf (str0, "adjusting state of
#     station (%d)", FDDI_ADDR_DENORM (i))`, and FDDI_ADDR_DENORM adds Fddi_Min_Station, an
#     OpT_Int64, so a 64-bit value is passed for %d. Only under the `fddi_tk` trace. There is no
#     narrower spelling than -Wno-format for a type mismatch; measured, it hides this one site
#     in the file and nothing else (the file has no other format diagnostic under -Wall -Wextra).
#   * -Wsometimes-uninitialized at :2438 (`tk_usable`) and :2492 (`pkptr`), Clang alone: "used
#     uninitialized whenever switch case is taken". The case labels are the generated FSM's entry
#     points for the enter blocks of two FORCED states, ISSUE_TK and RCV_TK; a process never
#     blocks in a forced state, so it is never resumed at either label, and every transition INTO
#     them comes from a block that assigned the variable (:2256, :2344). An artefact of the
#     generated form and not a defect; the flow gate's baseline carries both sites.
set_source_files_properties(ref/src/fddi_addr_resolve_sup_v4.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:GNU>:-Wno-stringop-overread>")
set_source_files_properties(ref/src/fddi_mac_v4.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};-Wno-format;$<$<C_COMPILER_ID:GNU>:-Wno-stringop-overread>;$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")

# ref/src/tr_mac_interface.pr.c: -Wsometimes-uninitialized at :558, Clang alone, and the same shape
# as the file above: when reading `low dest address` fails, `high dest address` is not read (`||`
# short-circuits) and tr_gen_error is called, which ends the simulation through op_sim_end behind a
# wrapper the compiler cannot see is final; :568 then appears to read `high_dest_addr` unwritten.
# It is not reached in a run. Diagnostic kept by the flow gate's baseline, which carries the site.
set_source_files_properties(ref/src/tr_mac_interface.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")
# ref/src/fddi_mac_interface.pr.c: the same site, the same shape, at :575 (the FDDI twin of the file
# above, generated the same way): `high dest address` is not read when reading `low dest address`
# fails, and fddi_gen_error ends the run behind a wrapper the compiler cannot see is final. Not
# reached in a run; the flow gate's baseline carries the site.
set_source_files_properties(ref/src/fddi_mac_interface.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")
# ref/src/ip_vpn_config.pr.c (generated, 2026-12-23):
#   * -Wformat-overflow, 1 site (:208), GCC alone: sprintf of the two tunnel end names, each a
#     `char [512]` read from the attribute, and 37 bytes of text into `char str0 [512]`, which two
#     names longer than 474 bytes between them overrun. Under LTRACE_ACTIVE only, and only for a tunnel row;
#     the model's default has none. The reference's own; kept as it is.
set_source_files_properties(ref/src/ip_vpn_config.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:GNU>:-Wno-format-overflow>")

# ref/src/eth_mac_v2.pr.c, generated by the reference's op_mko from ethcoax/eth_mac_v2.pr.m (the
# file's header names the manifest row): the generated form's relaxation and K40's flag. One site,
# :686 (2 diagnostics), GCC alone -- oms_aa_address_handle_get ("MAC Addresses", "Address") against
# the two `const char [128]` parameters of ref/include/oms_auto_addr_support.h:99. The same call
# and the same wrong declaration as tr_mac_op_v2.pr.c's; nothing is over-read.
set_source_files_properties(ref/src/eth_mac_v2.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:GNU>:-Wno-stringop-overread>")

# ref/src/oms_dist_support.ex.c: `dist_handle` is genuinely read uninitialised. In the "scripted"
# branch it is assigned only inside `if (dist_arg_count == 1)` (:191 and :305), and the branch falls
# through to use it when that condition is false. Clang reports it as -Wsometimes-uninitialized at
# every optimisation level; GCC 15.2 reports it at none of -O0, -O1 or -O2, which is the measurement
# #223 made for this exact conditional shape and the reason netlab_refport_flow_gate exists. The
# reference reads a variable it never wrote. **This is finding K34**, filed on 2026-12-21 with these
# same two line numbers, and not a new one -- it was recorded a second time as K44 the same day by a
# Clang build that found it independently; K44's entry now points here. The suppression is
# Clang-only because GCC has nothing to suppress.
set_source_files_properties(ref/src/oms_dist_support.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};$<$<C_COMPILER_ID:Clang>:-Wno-sometimes-uninitialized>")

# ref/src/oms_pr.ex.c IS NOT COMPILED IN, and the reason is measured rather than chosen. It was,
# for one commit on 2026-12-21, and ip_encap_v4 then DEADLOCKED: its INIT state calls oms_pr_attr_set
# (ip_encap_v4.pr.c:604), which spins forever in prg_mt_spinlock_acquire at oms_pr.ex.c:578 because
# the record's spinlock is still held from oms_pr_attr_get, which takes it at :735 and on the
# attribute-type-mismatch path at :765 calls oms_pr_error -> op_sim_end with no release, relying on
# that call not returning. Ours returns (finding K42). The file stays in ref/src with its provenance
# so that the day K42 is resolved it is one line here to put it back; src/ref_ip_support.cpp says
# the same at the five procedures it keeps. Its two -Wno-format sites, one of them finding K39's
# OpT_Pro_Id formatting, are recorded in that comment and will be needed again then.
# ref/src/oms_ext_file_support.ex.c needs two classes the block above does not cover, and BOTH are
# defects in the reference rather than styles. Neither is patched (sim/AGENTS.md section 7).
#   * -Wformat-security, four sites (:232, :264, :318, :414): each passes a CALLER'S string as
#     fprintf's format argument, so a model that writes a line containing a percent sign has that
#     line reinterpreted as a conversion specification. Finding K23. tests/test_oms_ext_file.cpp
#     pins it with `%%`, which is defined behaviour and still wrong -- the file gets one `%` where
#     the model asked for two. A line with a single `%s` in it is undefined behaviour and the test
#     does not write one.
#   * -Wformat-overflow, one site (:170): `sprintf (file_name, "%s%s", dir_name,
#     requested_file_name)` where all three are `char [1024]` (:69, :71, :74), so a long model
#     directory and a long file name together write up to 2049 bytes into 1024. Finding K24. What
#     stands between that and silent corruption in this product is AddressSanitizer, which is in
#     every development build and would stop the run at the write; the test does not drive names
#     long enough to reach it, because doing so on purpose is not a test of anything.
set_source_files_properties(ref/src/oms_ext_file_support.ex.c TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};-Wno-format-security;-Wno-format-overflow")

# ref/src/ip_addr_v4.ex.c needs FOUR classes the block above does not cover, and they are CLANG'S
# ALONE. Measured on this machine 2026-12-20, both compilers, this tree's include/ and
# ref/include/: GCC 15 raises 17 on this file and all 17 are the conversion family, exactly as the
# comment above says. Clang 21 raises THIRTEEN MORE, in four classes, and every other file in
# ref/src is Clang-clean -- this is the first that is not. The classes, and what is behind them:
#   * -Wsometimes-uninitialized, 10 sites (:557, :1512, :2263, :2403, :2586, :2966, :3104, :3376,
#     :3640, :3842). Each is a `switch (addr_family)` whose `default:` falls through to FRET
#     without assigning the value being returned, so an InetT_Address of family Invalid or
#     Unknown returns an indeterminate value. A REAL defect of the reference's, and one the
#     sanitizers do NOT catch -- an uninitialised read is MSan's class, and this tree runs ASan
#     and UBSan. Reported, not corrected.
#   * -Wuninitialized, 1 site (:4353). `prg_addr = prg_ip_address_type_set (prg_addr, ...)` reads
#     prg_addr before anything has written it, directly under a comment that says "Initialize the
#     prg_addr". In inet_address_subnet_next's IPv6 path.
#   * -Wtautological-overlap-compare, 1 site (:4275).
#     `(PrgC_IP_Address_Type_No_IP_Address == type) && (PrgC_IP_Address_Type_Unnumbered == type)`
#     cannot be true, so that branch is dead and a no-IP-address or unnumbered PrgT_IP_Address
#     falls to the else and is converted as an ordinary address. The reference meant `||`.
#   * -Wtautological-constant-out-of-range-compare, 1 site (:852). `high_order_comp < 256` where
#     high_order_comp is `unsigned char`. Harmless; the class boundaries it guards are pinned in
#     tests/test_ip_addr_v4.cpp.
# The first three are findings about the reference, filed as such. The flags are here, on this one
# file, rather than in the shared block, because no other ported file needs them and the block
# above is #207's authorised policy, which this does not touch.
set_source_files_properties(
  ref/src/ip_addr_v4.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS
    "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};-Wno-sometimes-uninitialized;-Wno-uninitialized;-Wno-tautological-overlap-compare;-Wno-tautological-constant-out-of-range-compare")

# ref/src/ip_encap_v4.pr.c is in the list above, and the exception covers it exactly. Measured on
# this machine 2026-12-20, so that what was waved through for this file is on the record:
#   * -Wsign-conversion fires ONCE, at :985, on
#       op_prg_mem_alloc (record_handle_list_size * sizeof (IpT_Encap_Interface *))
#     where record_handle_list_size is `int`. The conversion happens at the multiplication, inside
#     the reference's own expression, so no declaration in include/opnet.h can reach it.
#   * -Wunused-but-set-variable fires on exactly three sites, all in this model's own function
#     block -- ip_encap_proto_get, ip_encap_pk_destory and ip_encap_error -- because the model
#     redefines FIN_PREAMBLE_DEC/CODE at :103-104 to declare and assign op_sv_ptr, and since #206
#     vos.h owns FIN (ref/include/vos.h:782), so no macro of ours is in the expansion.
#   * -Wno-strict-prototypes is Clang's alone: 23 sites across nine ref/include headers declare
#     procedures as `foo ()`, valid C89 and not ours to rewrite. None is in the .pr.c itself.

# ref/src/oms_dt.ex.c needs ONE class the block above does not cover, and it is Clang's alone.
# Measured 2026-12-21: GCC 15 raises 11 and all 11 are -Wsign-conversion, inside the block. Clang 21
# raises 8 of those plus TWO -Wsometimes-uninitialized, both at oms_dt.ex.c:214, where `item` is read
# after an `if` whose true arm and whose `||` short circuit both leave it unassigned. That is finding
# K14's class exactly, in the first file ported since the flow gate was built -- so the gate recorded
# the two sites rather than this relaxation hiding them, which is the whole point of it.
set_source_files_properties(
  ref/src/oms_dt.ex.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION};-Wno-sometimes-uninitialized")

# Which reference files were taken and why belongs here; the figures move with every change to
# opnet.h and live in sim/tools/opnet/README.md.
#
# ip/ip_addr_v4.ex.c IS taken, with tests/test_ip_addr_v4.cpp exercising it, and it brought
# utilities/oms/oms_string_support.ex.c with it: oms_string_char_count, oms_string_to_int and
# oms_string_white_space_trim were the only three symbols of its link closure this product did not
# already provide, and taking the reference's own file for them beats writing three of ours.
# Measured on this machine 2026-12-20, against this tree's include/ and ref/include/:
#   * ip_addr_v4.ex.c      0 errors, 17 diagnostics -- 10 -Wsign-conversion, 5 -Wconversion,
#                          1 -Wsign-compare, 1 -Wtype-limits. All four are in the block above.
#   * oms_string_support.ex.c  0 errors, 13 diagnostics -- 6 -Wsign-conversion, 6 -Wsign-compare,
#                          1 -Wconversion. Same four classes, nothing new.
# Between them they define 115 + 26 external procedures and replaced six that
# src/ref_ip_support.cpp used to write for itself, two of which were `unimplemented` aborts.
#
# ip_encap_v4's DECAP state is no longer refused. It was, for one reason stated here and in the
# test's header: its first two statements read a STRUCTURE packet field and a STRUCTURE ICI
# attribute, the reference carries a pointer to its own heap struct in each, and this product
# refuses a pointer-valued field because a result must not depend on a pointer value. What changed
# is a measurement, not that rule: all sixteen of DECAP's dereferences through those two pointers
# are READS, so the struct need not be stored. src/struct_fields.cpp materialises it instead, from
# the named fields the format does carry, and src/ref_ip_support.cpp registers the two the model
# needs. Nothing opaque reaches a packet or an ICI. tests/test_ip_encap_v4.cpp drives a datagram
# through DECAP and checks the ip_encap_ind_v4 ICI it hands up, over 2 partitions x 1/2/4/8 threads.
# DECAP's other branch, inet_encap_ind (:792-830), is covered too: `udp` declares that format and
# the test drives it by registering the transport stand-in as a protocol that
# ip_higher_layer_proto_id_find reports inet_address_supported TRUE for. No part of the state is
# left unrun.
#
# utilities/oms/oms_resource_manager.pr.c is PORTED (2026-12-22), with the model it spawns. The
# paragraph that stood here refused it because "`oms_simple_cpu` does not compile". Re-measured,
# that was false: oms_simple_cpu.pr.c compiles under both compilers with no diagnostic, and what it
# lacked was its link closure -- oms_resource_support, oms_bgutil, oms_basetraf, oms_pipeline and
# ams_basetraf_supp, plus eight more Oma_Ot_* names that oms_bgutil's report procedures reach
# (src/oma_ot_shim.c, which aborts by name as it does for the first thirteen). Finding K52.
# tests/test_oms_resource.cpp runs the pair: a job handed to Oms_Resource_Job_Insert comes back as
# an OMSC_JOB_COMPLETE remote interrupt at the time the reference's processor-sharing arithmetic
# says it must. oms_basetraf, oms_pipeline and ams_basetraf_supp are compiled and linked for that
# closure and are NOT counted as ported: nothing here runs them, and what they model -- demands
# and point-to-point channel state -- needs the link objects of finding K43.
#
# The Oma_Ot_* family -- 21 procedures -- is REFUSED, and this is a refusal to invent rather than a
# refusal to port. It is the reference's output-table API, declared in kernel_include/oma_ot.h and
# defined in none of the 555 model sources: open a writer on an .ot file, define a template and its
# columns, add tables to the writer, write rows, set and get typed cell values, attach "hot links"
# that point a cell back at a network object or attribute, and a reader side that takes an .ot file
# apart again. Every one of OmaT_Ot_Writer, _Reader, _Table, _Template and _Hot_Link is an opaque
# forward declaration (oma_ot.h:97-101), so the header states no layout, and nothing on this machine
# describes the .ot file format. A writer that wrote nothing would be the plausible zero this shim
# exists to prevent; a writer that invented a format would be worse. So when the first of its four
# callers is ported, each of the 21 takes a body that aborts naming itself, with the signature
# transcribed from oma_ot.h -- the same shape every other procedure with no analogue has here.
# Nothing is written for it before then: a stub no caller reaches is not a port and not a test.
#
# It is the ONLY thing missing from tpal_v3's 56-source link closure, and all four of its callers
# reach it through a configuration or feature gate, not through forwarding: ip_ot_support.ex.c's
# ip_ot_security_demand_results_log runs only for a security-policy-checker tracer packet
# (OMSC_SECURITY_ENCAP_FLAG_INDEX, ip_rte_support.ex.c:1290,1359,2945,2986), and
# ip_cmn_rte_table_import_from_ot only when a node is configured IP_RTE_TABLE_IMPORT
# (ip_dispatch.pr.c:4155). An ordinary datagram never reaches an abort.
# sim/tools/opnet/README.md carries the closure and the order it has to be ported in.


# The reference models the bulk import landed, and the files their closures need: GENERATED by
# sim/tools/opnet/bulk_import.py land, from the measurement in sim/tools/opnet/bulk_import.tsv that
# sim/docs/bulk-import.md renders. Every one of them compiled, linked and ran to its wait as it
# stands, with no fix; the fragment carries each file's own measured warning classes, as the
# per-file lists above do for the hand-landed ones. src/refport_bulk_models.cpp registers them.
include(cmake/bulk_models.cmake)


# tests/chain_probe_fsm.c is OURS, in the generated form, and is a TEST fixture rather than part
# of the library: it exists because the one generated file the product ships -- sink.pr.c -- has
# no temporary that crosses a state, so it cannot test the engine's chain mode. Its header says
# what was taken from the reference (the form) and what was not (any line of it). It is compiled
# as C, under the same warning set and sanitizers as ref/src, with no relaxation.
add_executable(netlab_refport_tests
  tests/test_wlan_mac.cpp
  tests/test_llm_support.cpp
  tests/test_llm_mac.cpp
  tests/test_oms_stat_support.cpp
  tests/test_oms_gw.cpp
  tests/test_isakmp_support.cpp
  tests/test_sink_pr.cpp
  tests/chain_probe_fsm.c
  tests/test_chain_mode.cpp
  tests/test_ip_encap_v4.cpp
  tests/test_ip_addr_v4.cpp
  tests/test_tpal_support.cpp
  tests/test_oms_tan.cpp
  tests/test_oms_sv.cpp
  tests/test_oms_ext_file.cpp
  tests/test_ams_support.cpp
  tests/test_oms_dist_attr.cpp
  tests/test_apptrack_support.cpp
  tests/test_oms_ot_support.cpp
  tests/test_tr_mac_op_v2.cpp
  tests/test_fddi_ring.cpp
  tests/test_tr_ring.cpp
  tests/test_pr_pointer.cpp
  tests/test_pr_discover_neighbour.cpp
  tests/test_confined_models.cpp
  tests/test_shared_state.cpp
  tests/test_esys_refusal.cpp
  tests/test_placeholder_models.cpp
  tests/test_oms_resource.cpp
  tests/test_kp_wired.cpp
  tests/test_ici_identity.cpp
  tests/test_kernel_constants.cpp
  tests/test_oms_ptree.cpp
  tests/tier4_c_probe.c
  tests/test_tier4_support.cpp
  tests/igrp_tier_c_probe.c
  tests/test_igrp_tier_support.cpp
  tests/test_tr_hub.cpp
  tests/atm_tier1_c_probe.c
  tests/test_atm_tier1.cpp
  tests/atm_tier2_c_probe.c
  tests/test_atm_tier2.cpp
  tests/atm_models_c_probe.c
  tests/test_atm_models.cpp
  tests/tail_c_probe.c
  tests/test_tail_models.cpp
  tests/test_host_models.cpp
  tests/test_prm_defaults.cpp
  tests/test_serial_hub.cpp
  tests/ip_view_loopback_c_probe.c
  tests/test_ip_view_loopback.cpp
  tests/test_pr_prohandle.cpp
  tests/test_oms_failrec.cpp
  tests/k81_field_width_probe.c
  tests/ip_bridge_c_probe.c
  tests/test_ip_bridge.cpp
  tests/test_rrp_models.cpp
  tests/test_igrp_model.cpp
  tests/test_k81_field_width.cpp
  tests/k6_struct_probe.c
  tests/test_k6_struct_fields.cpp
  tests/k121_ici_probe.c
  tests/test_k121_ici_probe.cpp
  tests/test_ici_unset_attrs.cpp
  tests/nlua_probe.c
  tests/test_nlua_probe.cpp
  tests/encap_req_ptr_probe.c
  tests/test_encap_req_pointer.cpp
  tests/typed_ptr_probe.c
  tests/test_typed_ptr_probe.cpp
  tests/test_kernel_constants_behaviour.cpp
  tests/ovis_ets_probe.c
  tests/test_ovis_ets.cpp
  tests/ref_ici_probe.c
  tests/test_ref_ici_formats.cpp
  tests/test_k242_topo_parent.cpp
  tests/k243_vos_mode_probe.c
  tests/test_k243_vos_mode.cpp
  tests/k240_ip_addr_abort_probe.c
  tests/test_k240_ip_addr_abort.cpp
  tests/test_mobile_ip_reg.cpp
  tests/test_k124_atm_cell_size.cpp
  tests/test_atm_spvc.cpp
  tests/test_plane.cpp
  tests/test_ip_traf_gen.cpp
  tests/test_ip_vpn_config.cpp
  tests/test_rpg.cpp)
# tests/tier4_c_probe.c is OURS and is C because it has to include ref/include/ip_rte_support.h,
# which no C++ file can (tests/tier4_c_probe.h says why). It gets the reference's relaxation for
# the same reason a ref/src file does: the diagnostics it would raise are all in the reference
# headers it includes, not in its own sixty lines.
set_source_files_properties(tests/tier4_c_probe.c
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}")
# tests/igrp_tier_c_probe.c is OURS and is C for the same reason (tests/igrp_tier_c_probe.h), and
# gets the same relaxation for the same reason.
set_source_files_properties(tests/igrp_tier_c_probe.c
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}")
# tests/atm_tier1_c_probe.c is OURS and is C for the same reason (tests/atm_tier1_c_probe.h), and
# gets the same relaxation for the same reason.
set_source_files_properties(tests/atm_tier1_c_probe.c
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}")
set_source_files_properties(tests/atm_tier2_c_probe.c
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}")
set_source_files_properties(tests/atm_models_c_probe.c
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}")
# netlab_atm: tests/test_atm_tier2.cpp runs the reference's GCRA and ours on one cell sequence.
# netlab_wireless for test_wlan_mac.cpp: the reference's WLAN MAC over this product's radio medium
# (the library links it too, for src/ref_wlan_stages.cpp; named here because the test uses it).
target_link_libraries(netlab_refport_tests PRIVATE netlab_refport netlab_atm netlab_model_json netlab_ethernet
                      netlab_wireless Catch2::Catch2WithMain)
target_compile_definitions(netlab_refport_tests PRIVATE
  NLM_DEVICE_LIB_DIR="${CMAKE_SOURCE_DIR}/modules/model/library/devices"
  NETLAB_REFPORT_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/ref/data")
# tests/tail_c_probe.c is OURS and is C for the same reason (tests/tail_c_probe.h), and gets the
# same relaxation for the same reason.
set_source_files_properties(tests/tail_c_probe.c
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}")
# tests/ip_bridge_c_probe.c is OURS and is C for the same reason (tests/ip_bridge_c_probe.h), and
# gets the same relaxation for the same reason.
set_source_files_properties(tests/ip_bridge_c_probe.c
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}")
# tests/ip_view_loopback_c_probe.c is OURS and is C for the same reason
# (tests/ip_view_loopback_c_probe.h), and gets the same relaxation for the same reason.
set_source_files_properties(tests/ip_view_loopback_c_probe.c
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}")
# tests/k81_field_width_probe.c is OURS: the process code of the K81 VM probe, compiled against
# our kernel (tests/k81_field_width_probe.h). Same relaxation, same reason: what it would raise
# is in the reference headers it includes.
set_source_files_properties(tests/k81_field_width_probe.c
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}")
# tests/k6_struct_probe.c is OURS: the process code of the K6 VM probe, the same way.
set_source_files_properties(tests/k6_struct_probe.c
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}")
# tests/k121_ici_probe.c is OURS: the process code of the K121/K2 VM probe, the same way.
set_source_files_properties(tests/k121_ici_probe.c
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}")
# tests/encap_req_ptr_probe.c is OURS and C for the reason tests/tail_c_probe.h gives.
set_source_files_properties(tests/encap_req_ptr_probe.c
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}")
# tests/typed_ptr_probe.c is OURS: reference-shaped calls with typed pointers and procedures and no
# cast, which compile only through the C covers in include/opnet.h.
set_source_files_properties(tests/typed_ptr_probe.c
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}")
# tests/ovis_ets_probe.c is OURS: the reference's OVIS and ETS headers, copied verbatim into
# ref/include, used the way the reference's models use them.
set_source_files_properties(tests/ovis_ets_probe.c
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}")
set_source_files_properties(tests/k240_ip_addr_abort_probe.c
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}")
# tests/k243_vos_mode_probe.c and tests/ref_ici_probe.c are OURS, written the way the reference's
# C is: FIN/FRET expand vos.h's macros, and the ICI probe calls the varargs KPs.
set_source_files_properties(tests/k243_vos_mode_probe.c tests/ref_ici_probe.c
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}")
# tests/nlua_probe.c is OURS: the unset-attribute VM probe's process code, INCLUDED from the probe's
# own directory so that the text the reference runs and the text run here are one file.
set_source_files_properties(tests/nlua_probe.c
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}"
             INCLUDE_DIRECTORIES "${CMAKE_SOURCE_DIR}/tools/opnet/probes/unset-attrs")
# What the reference printed for the unset-attribute probe (2026-12-28).
target_compile_definitions(netlab_refport_tests PRIVATE
  NETLAB_NLUA_CAPTURE="${CMAKE_SOURCE_DIR}/tools/opnet/probes/unset-attrs/run.txt")
# And for the twelve modes of its second visit (2026-12-30, finding K149).
target_compile_definitions(netlab_refport_tests PRIVATE
  NETLAB_NLUA_CAPTURE2="${CMAKE_SOURCE_DIR}/tools/opnet/probes/unset-attrs/run2.txt")
# What the reference printed for that probe, which the test compares against line for line.
target_compile_definitions(netlab_refport_tests PRIVATE
  NETLAB_K81_CAPTURE="${CMAKE_SOURCE_DIR}/tools/opnet/probes/k81-field-width/run.txt")
target_compile_definitions(netlab_refport_tests PRIVATE
  NETLAB_K6_CAPTURE="${CMAKE_SOURCE_DIR}/tools/opnet/probes/k6-struct-fields/run.txt")
# tests/test_ip_bridge.cpp runs the bridge on real routers: this product's IP with native RIP, built
# by the RIP suite's own harness, rip/tests/ripnet.hpp, which is header-only.
target_link_libraries(netlab_refport_tests PRIVATE netlab_rip)
# tests/test_nlua_probe.cpp registers the three packet formats the probe creates.
target_link_libraries(netlab_refport_tests PRIVATE netlab_apps netlab_tcp)
# tests/test_atm_spvc.cpp builds the ATM devices from the device library (model::instantiate_device).
target_link_libraries(netlab_refport_tests PRIVATE netlab_devices)
target_include_directories(netlab_refport_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../rip/tests)
add_test(NAME netlab_refport_tests COMMAND netlab_refport_tests)

# One smoke test per bulk-landed model and nothing deeper (tests/test_bulk_smoke.cpp, generated):
# each reaches the wait state the bulk import measured with no error, and two instances give the
# same digest at 1 and 2 threads. It links the registry rather than refport alone because what is
# asserted is the PRODUCT's registration of each model -- the one the device census counts -- and
# a bulk model's children may be any product model.
add_executable(netlab_refport_bulk_smoke tests/test_bulk_smoke.cpp tests/bulk_smoke.cpp)
target_link_libraries(netlab_refport_bulk_smoke PRIVATE netlab_registry netlab_apps Catch2::Catch2WithMain)
add_test(NAME netlab_refport_bulk_smoke COMMAND netlab_refport_bulk_smoke)
# sim/docs/bulk-import.md is what bulk_import.py renders from bulk_import.tsv and the device index.
# Needs neither a build nor the reference library.
add_test(NAME netlab_bulk_import_doc_current
  COMMAND ${CMAKE_COMMAND} -E env python3 -I ${CMAKE_SOURCE_DIR}/tools/opnet/bulk_import.py --check)
# The files bulk_import.py land generates (src/refport_bulk_models.cpp, tests/test_bulk_smoke.cpp,
# cmake/bulk_models.cmake) are what its writers emit from the committed tables, so a hand edit to one
# fails here instead of being undone by the next landing (#423's K50 registration was, 2027-01-02).
# Needs no build; the .cpp needs the reference installation and the generated sources (skipped, 77,
# without them, after checking the other two).
add_test(NAME netlab_bulk_import_generated_current
  COMMAND ${CMAKE_COMMAND} -E env python3 -I ${CMAKE_SOURCE_DIR}/tools/opnet/bulk_import.py check-generated)
set_tests_properties(netlab_bulk_import_generated_current PROPERTIES SKIP_RETURN_CODE 77)
# bulk_import.py land writes a flow-gate baseline line for every landed file without one, including
# a file a re-land finds already in ref/src (#399 reached main without three; #401). Needs no build.
add_test(NAME netlab_bulk_import_land_tests
  COMMAND ${CMAKE_COMMAND} -E env python3 -I ${CMAKE_SOURCE_DIR}/tools/opnet/test_bulk_import_land.py)
# Finding K166: the census models whose string buffers no attribute writes alone (bulk_import.py,
# ZERO_INIT) give identical digests at 1, 2 and 4 threads; one refport compiles by hand
# (atm_spvx_conf, since sim/atm-spvc) is named and not swept. Measures them with this tree's flags, so it
# needs the reference installation and the generated sources (skipped, 77, without them) and
# compiles the census corpus once into the scratch (ccache and the verdict cache serve it after):
# label `extended`.
add_test(NAME netlab_bulk_census_det_sweep
  COMMAND ${CMAKE_COMMAND} -E env python3 -I ${CMAKE_SOURCE_DIR}/tools/opnet/bulk/det_sweep.py
          --build ${CMAKE_BINARY_DIR} --scratch ${CMAKE_BINARY_DIR}/bulk-det-sweep)
set_tests_properties(netlab_bulk_census_det_sweep PROPERTIES LABELS extended SKIP_RETURN_CODE 77
  TIMEOUT 5400 PROCESSORS 4)

# The one test in this module that is MEANT to abort. src/oma_ot_shim.c gives the five Oma_Ot_*
# procedures oms_ot_support.ex.c reaches a body that aborts naming itself, because the `.ot` output
# format is described nowhere on this machine; the rule in sim/AGENTS.md section 7 is that such a
# procedure is never a silent no-op. A refusal nothing ever runs is a claim, so this runs it and
# requires the message to name the procedure AND requires the process not to have exited normally.
# It goes through tests/oma_ot_refusal.cmake rather than PASS_REGULAR_EXPRESSION because ctest
# reports a process killed by SIGABRT as "Subprocess aborted" whatever its output said, so the
# regular expression never gets to decide. The case is tagged [.ot_abort] and so is hidden from
# netlab_refport_tests above.
add_test(NAME netlab_refport_oma_ot_refusal
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/oma_ot_refusal.cmake)

# Refusals that keep the determinism contract (findings K49 and K50), each as a gate: the case is
# hidden, must abort, and must abort in the name given. A normal return, or an abort in any other
# name, fails. What each refuses, and what was measured before it did, is at the case.
# Written out one by one, not in a loop: netlab_doc_citation_tests looks a cited target's name up
# in this text, and a name assembled from a variable is not in it.
add_test(NAME netlab_refport_refuses_pr_pointer_cross_partition
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.pr_pointer_abort]
          "-DNETLAB_MESSAGE=oms_pr_attr_get (OMSC_PR_POINTER on a record of another partition)"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_pr_pointer_cross_partition PROPERTIES TIMEOUT 120)
add_test(NAME netlab_refport_refuses_attr_write_cross_partition
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.attr_write_abort]
          "-DNETLAB_MESSAGE=op_ima_obj_attr_set (object of another partition)"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_attr_write_cross_partition PROPERTIES TIMEOUT 120)
# Finding K58: an ICI that left its partition is a snapshot, and the three things that would
# need it to be the sender's object are refused by name.
add_test(NAME netlab_refport_refuses_ici_destroy_cross_partition
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.ici_destroy_abort]
          "-DNETLAB_MESSAGE=op_ici_destroy (an ICI that arrived from another partition; finding K58)"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_ici_destroy_cross_partition PROPERTIES TIMEOUT 120)
add_test(NAME netlab_refport_refuses_ici_write_cross_partition
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.ici_write_abort]
          "-DNETLAB_MESSAGE=op_ici_attr_set_int32 (an ICI that arrived from another partition; finding K58)"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_ici_write_cross_partition PROPERTIES TIMEOUT 120)
add_test(NAME netlab_refport_refuses_ici_write_in_flight
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.ici_in_flight_abort]
          "-DNETLAB_MESSAGE=op_ici_attr_set_int32 (an ICI with a copy on its way to another partition; finding K58)"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_ici_write_in_flight PROPERTIES TIMEOUT 120)
# Findings K144 and K143 (tests/test_ici_unset_attrs.cpp): a structure this product carries as text
# crosses to reference C as a whole pointer or not at all, and the two places where the reference
# itself would dereference the nil an unset attribute reads as are refused by name.
add_test(NAME netlab_refport_refuses_text_struct_get
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.k144_get_abort]
          "-DNETLAB_MESSAGE=op_ici_attr_get (a structure attribute carried as text, with no materialiser registered for it; finding K144)"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_text_struct_get PROPERTIES TIMEOUT 120)
add_test(NAME netlab_refport_refuses_text_struct_set
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.k144_set_abort]
          "-DNETLAB_MESSAGE=op_ici_attr_set (a structure attribute carried as text, with no store registered for it; finding K144)"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_text_struct_set PROPERTIES TIMEOUT 120)
add_test(NAME netlab_refport_refuses_unset_encap_dest_addr
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.k143_encap_abort]
          "-DNETLAB_MESSAGE=op_ici_attr_get (inet_encap_req dest_addr reads nil, and the reference's ip_encap_v4 dereferences it; finding K143)"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_unset_encap_dest_addr PROPERTIES TIMEOUT 120)
add_test(NAME netlab_refport_refuses_unset_arp_next_addr
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.k143_ipif_abort]
          "-DNETLAB_MESSAGE=op_ici_attr_get_ptr (ip_arp_req_v4 next_addr reads nil, and the reference's ams_ipif_v4 dereferences it; finding K143)"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_unset_arp_next_addr PROPERTIES TIMEOUT 120)
# Finding K179 (tests/test_ip_view_loopback.cpp): oms_pr_attr_get on a nil handle, which the
# reference dereferences at utilities/oms/oms_pr.ex.c:731, is refused by name.
add_test(NAME netlab_refport_refuses_pr_attr_get_nil_handle
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.k179_pr_attr_get_nil_abort]
          "-DNETLAB_MESSAGE=oms_pr_attr_get (a nil process handle, which the reference dereferences at utilities/oms/oms_pr.ex.c:731, finding K179)"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_pr_attr_get_nil_handle PROPERTIES TIMEOUT 120)
# OMSC_PR_PROHANDLE (tests/test_pr_prohandle.cpp): the registry carries only a record's own
# "process handle" (utilities/oms/oms_pr.ex.c:132), and a set of anything else is refused by name.
add_test(NAME netlab_refport_refuses_pr_prohandle_set_foreign
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.prohandle_set_foreign_abort]
          "-DNETLAB_MESSAGE=oms_pr_attr_set (OMSC_PR_PROHANDLE other than the record's own"
          -DNETLAB_MESSAGE_IS_PREFIX=1
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_pr_prohandle_set_foreign PROPERTIES TIMEOUT 120)
# oms_pr_attr_get's two rules together: a valid handle answers OMSC_PR_PROHANDLE "process handle",
# and a nil handle after it is refused by name (finding K179). The message is K179's, reached only
# if the read before it answered.
add_test(NAME netlab_refport_pr_prohandle_then_nil_handle
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.prohandle_then_nil_abort]
          "-DNETLAB_MESSAGE=oms_pr_attr_get (a nil process handle, which the reference dereferences at utilities/oms/oms_pr.ex.c:731, finding K179)"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_pr_prohandle_then_nil_handle PROPERTIES TIMEOUT 120)
# Finding K50, the read: a cross-partition read and a run-time write of one object exclude each
# other for the whole run, whichever comes first.
add_test(NAME netlab_refport_refuses_attr_read_of_written
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.attr_read_abort]
          "-DNETLAB_MESSAGE=op_ima_obj_attr_get (object of another partition, written during the run)"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_attr_read_of_written PROPERTIES TIMEOUT 120)
add_test(NAME netlab_refport_refuses_attr_write_after_read
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.attr_write_after_read_abort]
          "-DNETLAB_MESSAGE=op_ima_obj_attr_set (object another partition has read during the run)"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_attr_write_after_read PROPERTIES TIMEOUT 120)
# The reference's higher-layer protocol table is a C static (ip_higher_layer_proto_reg_sup.ex.c):
# written during the run and used from two partitions, it is refused in whichever order they come.
add_test(NAME netlab_refport_refuses_proto_table_read_of_written
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.proto_table_read_abort]
          "-DNETLAB_MESSAGE=ip_higher_layer_proto_id_find (the protocol table, registered in during this run and used from two partitions)"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_proto_table_read_of_written PROPERTIES TIMEOUT 120)
add_test(NAME netlab_refport_refuses_proto_table_write_after_read
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.proto_table_write_abort]
          "-DNETLAB_MESSAGE=ip_higher_layer_proto_tbl_entry_add (the protocol table, registered in during this run and used from two partitions)"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_proto_table_write_after_read PROPERTIES TIMEOUT 120)
add_test(NAME netlab_refport_refuses_ip_bridge_split
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.ip_bridge_split_abort]
          "-DNETLAB_MESSAGE=the IP support layer's bridge with reference models of the layer in more than one partition (the reference keeps its module-data table and route-table pools as C objects for the whole network)"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_ip_bridge_split PROPERTIES TIMEOUT 120)
add_test(NAME netlab_refport_refuses_igrp_split
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.igrp_split_abort]
          "-DNETLAB_MESSAGE=igrp in more than one partition (it keeps network-wide state in file-scope variables)"
          -DNETLAB_MESSAGE_IS_PREFIX=1
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_igrp_split PROPERTIES TIMEOUT 120)
add_test(NAME netlab_refport_refuses_igrp_no_delay_table
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.igrp_no_delay_table_abort]
          "-DNETLAB_MESSAGE=igrp with an interface delay of \"Default\" and no row in its delay table \"no_such_igrp_metric_table\" (ref/src/igrp.pr.c:1592 reads the first row unchecked)"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_igrp_no_delay_table PROPERTIES TIMEOUT 120)
add_test(NAME netlab_refport_refuses_tr_ring_split
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.tr_ring_split_abort]
          "-DNETLAB_MESSAGE=tr_mac_op_v2 in more than one partition (it keeps network-wide state in file-scope variables)"
          -DNETLAB_MESSAGE_IS_PREFIX=1
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_tr_ring_split PROPERTIES TIMEOUT 120)
add_test(NAME netlab_refport_refuses_tr_ring_two_partitions
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.tr_ring_two_abort]
          "-DNETLAB_MESSAGE=tr_mac_op_v2 in more than one partition (it keeps network-wide state in file-scope variables)"
          -DNETLAB_MESSAGE_IS_PREFIX=1
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_tr_ring_two_partitions PROPERTIES TIMEOUT 120)
# fddi_mac_v4 keeps network-wide state too (finding K80 (a)): two FDDI rings in two partitions.
# A flow of ip_traf_gen is not refused: the PDF file names oms_dist_load asks for
# (ref/src/oms_dist_support.ex.c:525) are answered (finding K85), and tests/test_ip_traf_gen.cpp
# runs flows. Plane's op_ima_obj_pos_get is not refused either (finding K84; tests/test_plane.cpp).
add_test(NAME netlab_refport_refuses_fddi_ring_two_partitions
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.fddi_two_abort]
          "-DNETLAB_MESSAGE=fddi_mac_v4 in more than one partition (it keeps network-wide state in file-scope variables)"
          -DNETLAB_MESSAGE_IS_PREFIX=1
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_fddi_ring_two_partitions PROPERTIES TIMEOUT 120)
# Two DIFFERENT reference models that reach one network-wide C object (ref_shared_state.inc, from
# sim/tools/opnet/ref_state_audit.py) in two partitions: refused before the run, naming the object,
# both models and a module of each (src/ref_shared_state.cpp; sim/docs/process.md 8.3b).
add_test(NAME netlab_refport_refuses_shared_state_two_partitions
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.shared_state_split_abort] -DNETLAB_MESSAGE_IS_PREFIX=1
          "-DNETLAB_MESSAGE=dist_source and simple_jammer_source share oms_dist_support.ex.c:known_dist_handle_mapping in two partitions: source.proc in partition 0, jammer.proc in partition 1"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_shared_state_two_partitions PROPERTIES TIMEOUT 120)
# The reference's WLAN MAC keeps network-wide state too (wlan_support.ex.c's BSS mapping, the field
# indices wlan_dispatch.pr.c defines): a WLAN MAC in a second partition.
add_test(NAME netlab_refport_refuses_wlan_two_partitions
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.wlan_two_abort]
          "-DNETLAB_MESSAGE=wlan_dispatch in more than one partition (it keeps network-wide state in file-scope variables)"
          -DNETLAB_MESSAGE_IS_PREFIX=1
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_wlan_two_partitions PROPERTIES TIMEOUT 120)
# The reference's WLAN MAC -- the two-station exchange and its determinism -- is the "[wlan]"
# cases of netlab_refport_tests. Until finding K72 closed they ran a second time as a ctest entry
# of their own that set the reference's order of one instant, which is now the kernel's.
# Finding K50, the lifetime half: one set of reference statics per process, so reference processes
# in a Network that began while another was alive are refused (src/ref_state.cpp).
add_test(NAME netlab_refport_refuses_second_live_network
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.second_network_abort]
          "-DNETLAB_MESSAGE=tr_mac_op_v2 in a second Network while another is alive (the reference library's state is one per process)"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_second_live_network PROPERTIES TIMEOUT 120)
# The audit of the reference's static objects is current: every object has a declared kind, none
# that holds state sits in a section the reset does not put back, and the committed table and the
# generated list of models that reach network-wide state are what the script prints today.
add_test(NAME netlab_refport_state_audit
  COMMAND ${CMAKE_COMMAND} -E env python3 -I
          ${CMAKE_SOURCE_DIR}/tools/opnet/ref_state_audit.py --check)
set_tests_properties(netlab_refport_state_audit PROPERTIES TIMEOUT 300)
# src/ref_prm_defaults.inc is what sim/tools/opnet/prm_attrs.py reads out of the reference's .pr.m
# files today, the decoder still reproduces the defaults known another way, and the files it
# cannot read through are exactly the ones it names. Skipped (77) without the reference library.
# src/ref_ici_formats.inc is what sim/tools/opnet/ici_default_check.py --write-inc writes from
# sim/tools/opnet/ici_reference_defaults.tsv: the reference's ICI formats, which op_ici_create falls
# back to for a format no module declares (finding K241). It needs no installation.
# The table's first use from eight threads at once, alone in a fresh process so that nothing has
# built it before (finding K241).
add_test(NAME netlab_refport_ici_table_first_use
  COMMAND netlab_refport_tests "the reference ICI table is built once by whichever thread asks first")
add_test(NAME netlab_refport_ici_formats_current
  COMMAND ${CMAKE_COMMAND} -E env python3 -I
          ${CMAKE_SOURCE_DIR}/tools/opnet/ici_default_check.py --check-inc)
add_test(NAME netlab_refport_prm_defaults_current
  COMMAND ${CMAKE_COMMAND} -E env python3 -I
          ${CMAKE_SOURCE_DIR}/tools/opnet/prm_attrs.py --check)
set_tests_properties(netlab_refport_prm_defaults_current PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 300)
add_test(NAME netlab_refport_refuses_cpu_two_partitions
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.cpu_two_abort]
          "-DNETLAB_MESSAGE=oms_resource_manager in more than one partition (it keeps network-wide state in file-scope variables)"
          -DNETLAB_MESSAGE_IS_PREFIX=1
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_cpu_two_partitions PROPERTIES TIMEOUT 120)
# server_mgr creates an oms_simple_cpu (ref/src/server_mgr.pr.c:2837) and so reaches the CPU's
# network-wide state; it is refused in its own name in a second partition (tests/test_host_models.cpp).
add_test(NAME netlab_refport_refuses_server_mgr_two_partitions
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.server_mgr_two_abort]
          "-DNETLAB_MESSAGE=server_mgr in more than one partition (it keeps network-wide state in file-scope variables)"
          -DNETLAB_MESSAGE_IS_PREFIX=1
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_server_mgr_two_partitions PROPERTIES TIMEOUT 120)
# dhcp_mgr creates the DHCPv6 client or server its Status names (ref/src/dhcp_mgr.pr.c:84-97) and
# server_mgr in Mainframe mode creates mframe_base (ref/src/server_mgr.pr.c:431); none is in this
# product's registry, and op_pro_create refuses each in its name (src/opnet_c_shim.cpp).
add_test(NAME netlab_refport_refuses_dhcp_client
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.dhcp_client_abort]
          "-DNETLAB_MESSAGE=op_pro_create (process model 'dhcp_client', which is not in this product's registry)"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_dhcp_client PROPERTIES TIMEOUT 120)
add_test(NAME netlab_refport_refuses_dhcp_server
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.dhcp_server_abort]
          "-DNETLAB_MESSAGE=op_pro_create (process model 'dhcp_server', which is not in this product's registry)"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_dhcp_server PROPERTIES TIMEOUT 120)
add_test(NAME netlab_refport_refuses_server_mgr_mainframe
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.server_mgr_mainframe_abort]
          "-DNETLAB_MESSAGE=op_pro_create (process model 'mframe_base', which is not in this product's registry)"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_server_mgr_mainframe PROPERTIES TIMEOUT 120)
# llm_mac keeps the previous statistics bin in two function statics, one per run (finding K131;
# ref_state_kinds.tsv): two LANs in two partitions.
add_test(NAME netlab_refport_refuses_llm_mac_two_partitions
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.llm_two_abort]
          "-DNETLAB_MESSAGE=llm_mac in more than one partition (it keeps network-wide state in file-scope variables)"
          -DNETLAB_MESSAGE_IS_PREFIX=1
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_llm_mac_two_partitions PROPERTIES TIMEOUT 120)
# The Raw Packet Generator keeps network-wide state too (ref_state_kinds.tsv): two dispatchers in
# two partitions.
add_test(NAME netlab_refport_refuses_rpg_two_partitions
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.rpg_two_abort]
          "-DNETLAB_MESSAGE=rpg_dispatcher in more than one partition (it keeps network-wide state in file-scope variables)"
          -DNETLAB_MESSAGE_IS_PREFIX=1
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_rpg_two_partitions PROPERTIES TIMEOUT 120)
add_test(NAME netlab_refport_refuses_starburst_two_partitions
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.starburst_two_abort]
          "-DNETLAB_MESSAGE=op_sim_info_get (OPC_SIM_INFO_EXECUTED_EVENTS) with more than one partition"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_starburst_two_partitions PROPERTIES TIMEOUT 120)
# Three kernel procedures the bulk census found declared wrong or missing, which select behaviour
# this product does not have: each refuses by name (tests/test_kernel_constants_behaviour.cpp).
add_test(NAME netlab_refport_refuses_sim_info_network_dir
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.sim_info_network_dir_abort]
          "-DNETLAB_MESSAGE=op_sim_info_get (OPC_SIM_INFO_NETWORK_DIR) -- no network model is read from a directory"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_sim_info_network_dir PROPERTIES TIMEOUT 120)
add_test(NAME netlab_refport_refuses_prg_mem_stats_print
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.prg_mem_stats_short_abort]
          "-DNETLAB_MESSAGE=prg_mem_stats_print (PRGC_MEMSTATS_SHORT) -- this product keeps no per-category memory accounting to tabulate"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_prg_mem_stats_print PROPERTIES TIMEOUT 120)
add_test(NAME netlab_refport_refuses_pk_bcast_unique
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.pk_bcast_unique_abort]
          "-DNETLAB_MESSAGE=op_pk_bcast_unique -- the bus and radio transmission here deliver to every receiver and cannot be restricted to one node"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_pk_bcast_unique PROPERTIES TIMEOUT 120)
# OVIS, the kernel's 3D network visualization: this product has none, and a model that draws
# without asking first (src/ovis_shim.c) stops in the procedure's own name (tests/test_ovis_ets.cpp).
# A reference ICI format whose declared default is a name defined nowhere is refused by name rather
# than given a value (src/ref_ici_formats.cpp, finding K241).
add_test(NAME netlab_refport_refuses_ici_vpn_init_req
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.ici_vpn_init_req_abort]
          "-DNETLAB_MESSAGE=op_ici_create (ip/vpn_init_req.ic.m declares the default of `type` as IpC_Rte_IcI_Vpn, a name defined nowhere in the installation, so what the reference's kernel reads for it is not known; finding K241)"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_ici_vpn_init_req PROPERTIES TIMEOUT 120)
add_test(NAME netlab_refport_refuses_ovis_root_layer_get
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.ovis_root_layer_get_abort]
          "-DNETLAB_MESSAGE=Ovis_Root_Layer_Get -- this product has no 3D network visualization: no OVIS entity, layer or decoration exists (Ovis_Network_Visualization_Is_Enabled answers OvisC_False)"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_ovis_root_layer_get PROPERTIES TIMEOUT 120)
add_test(NAME netlab_refport_refuses_ovis_animation_enable
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.ovis_animation_enable_abort]
          "-DNETLAB_MESSAGE=Ovis_Wireless_Transmitter_Animation_Enable -- this product's bus, radio and point-to-point pipelines have no transmission-animation hooks to call the callbacks from"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_ovis_animation_enable PROPERTIES TIMEOUT 120)
# serial_hub reads each linked router's IP interface table at its initialisation, which in another
# partition that partition's thread is building concurrently: ip_support_module_data_get refuses it
# by name (src/ref_ip_support.cpp), decided from the node's partition and modules before any
# registry lookup, so whichever thread runs first (finding K172).
add_test(NAME netlab_refport_refuses_serial_hub_cross_partition
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.serial_hub_cross_partition_abort]
          "-DNETLAB_MESSAGE=ip_support_module_data_get (node of another partition)"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_serial_hub_cross_partition PROPERTIES TIMEOUT 120)
# A node's or a link's `condition` changes only on the timeline fixed before the run; the reference's
# Failure Recovery writes it at each scheduled instant (ref/src/oms_failrec_support.ex.c:549), which
# agrees with the timeline its schedules were read into (src/refport_failrec.cpp). A write from inside
# the run that does not agree is refused by name (src/opnet_c_shim.cpp, condition_write_agrees).
add_test(NAME netlab_refport_refuses_failrec_condition
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.failrec_condition_abort]
          "-DNETLAB_MESSAGE=op_ima_obj_attr_set (condition of a node or link: failing one during a run, other than as its timeline already says)"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_failrec_condition PROPERTIES TIMEOUT 120)
# A schedule the timeline cannot hold -- one object failed and recovered at one instant -- is refused
# before the run in the name of the reference procedure that would make the second write.
add_test(NAME netlab_refport_refuses_failrec_same_instant
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_refport_tests>
          -DNETLAB_CASE=[.failrec_same_instant_abort]
          "-DNETLAB_MESSAGE=oms_failrec_object_status_update (condition of b set to 1 at 3 s"
          -DNETLAB_MESSAGE_IS_PREFIX=1
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_abort.cmake)
set_tests_properties(netlab_refport_refuses_failrec_same_instant PROPERTIES TIMEOUT 120)
set_tests_properties(netlab_refport_oma_ot_refusal PROPERTIES TIMEOUT 120)

# Requires EVERY object in this library to resolve. An ordinary link does not: a static archive
# contributes an object only when a symbol in it is wanted, so a reference file compiled in here can
# carry an undefined symbol and never make a link fail. tests/whole_archive_link.cmake says which
# file that happened to.
add_test(NAME netlab_refport_whole_archive_link
  COMMAND ${CMAKE_COMMAND}
          -DNETLAB_CXX=${CMAKE_CXX_COMPILER}
          -DNETLAB_ARCHIVE=$<TARGET_FILE:netlab_refport>
          "-DNETLAB_LIBS=$<JOIN:$<TARGET_FILE:netlab_wireless>|$<TARGET_FILE:netlab_ethernet>|$<TARGET_FILE:netlab_process>|$<TARGET_FILE:netlab_kernel>|$<TARGET_FILE:netlab_packet>|$<TARGET_FILE:netlab_core>|$<TARGET_FILE:netlab_rng>|$<TARGET_FILE:netlab_results>|$<TARGET_FILE:netlab_ip>|$<TARGET_FILE:netlab_netaddr>|$<TARGET_FILE:netlab_udp>|$<TARGET_FILE:netlab_netmodel>,>"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/whole_archive_link.cmake)
set_tests_properties(netlab_refport_whole_archive_link PROPERTIES TIMEOUT 600)

# ---- the flow-analysis gate ------------------------------------------------------------------
# Finding K14 is that ASan and UBSan, which this tree builds with and leans on, are both blind to
# an uninitialised read of a live automatic object -- the class ip_addr_v4.ex.c has eleven of. That
# was a hole in OUR verification story, not the reference's: every "ported and tested under
# ASan+UBSan" claim rested on sanitizers that cannot see it. MSan sees it and cannot be combined
# with ASan; a separate MSan build was measured and is not available on this machine, for the reason
# tests/flow_gate_baseline.txt records. Clang's flow analysis found all eleven, so it is the gate.
#
# Its own warning set, NOT the target's: -Wconditional-uninitialized is in neither -Wall nor
# -Wextra, so no build in this project had ever run it, and it finds four more sites than the two
# classes -Wall does run. The gate is a ratchet over tests/flow_gate_baseline.txt, which is the
# measured truth about the reference's own C and is not a claim that the count should be zero.
# It uses the same two include directories and the same two defines as netlab_refport itself.
#
# It SKIPS, rather than passes, when clang is not installed: the project builds with GCC alone and
# a gate that silently reports nothing is the thing this gate exists to prevent.
find_program(NETLAB_CLANG NAMES clang clang-21)
add_test(NAME netlab_refport_flow_gate
  COMMAND ${CMAKE_COMMAND} -E env python3 -I
          ${CMAKE_CURRENT_SOURCE_DIR}/tests/flow_gate.py
          "$<IF:$<BOOL:${NETLAB_CLANG}>,${NETLAB_CLANG},>"
          ${CMAKE_CURRENT_SOURCE_DIR}/ref/src
          ${CMAKE_CURRENT_SOURCE_DIR}/tests/flow_gate_baseline.txt
          "${CMAKE_CURRENT_SOURCE_DIR}/include;${CMAKE_CURRENT_SOURCE_DIR}/ref/include"
          "HOST_PC_INTEL_LINUX;OPD_PARALLEL;OPD_DES;VOSD_NO_FIN=")
set_tests_properties(netlab_refport_flow_gate PROPERTIES SKIP_RETURN_CODE 77)

# The same four classes over OUR OWN C++, at zero rather than as a ratchet, because the whole
# product measures clean. It is a separate test because it is slow -- 191 s standalone, 244 s under
# ctest, over 815 translation units four at a time on the Debug tree, 2026-12-21 -- and because the
# two phases answer different questions.
#
# It is not redundant with the project's -Werror bar. That bar is GCC's, and GCC 15 on this machine,
# -Wall -Wextra, compiling for real, reports `int p; if (c) p = 1; return p;` at NO optimisation
# level -- -O0, -O1 and -O2 alike -- while Clang reports it at all three. GCC catches only the
# unconditional `int p; return p;`. The conditional shape is the shape of all eleven K14 sites, so
# until now it had no check over our own C++ at all.
#
# It drives compile_commands.json, so every unit is measured with the flags it is really built with
# and the gate reproduces from the build rather than from a list someone maintains. Like the phase
# above it skips without clang, and it proves on every run that it can still go red, by compiling a
# conditionally uninitialised read with a real unit's own flags.
add_test(NAME netlab_refport_flow_gate_cxx
  COMMAND ${CMAKE_COMMAND} -E env python3 -I
          ${CMAKE_CURRENT_SOURCE_DIR}/tests/flow_gate.py --cxx
          "$<IF:$<BOOL:${NETLAB_CLANG}>,${NETLAB_CLANG},>"
          ${CMAKE_BINARY_DIR})
set_tests_properties(netlab_refport_flow_gate_cxx PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 1200)

# Every generated entry point our C++ names must carry the type `vos.h` gives it. Calling through a
# function pointer of a different type is undefined behaviour at equal widths too, GCC has no check
# for it, and clang's -fsanitize=function reports it only at run time and only when a test actually
# calls the pointer. That asymmetry is how `VosT_Obtype` written as `void*` survived in four places
# through every green GCC round this project has had: finding K46, issue #261. `vos.h` became the
# layout authority in e4d5059c; this test is what makes that answerable instead of conventional. It
# reads the typedefs out of `vos.h` and each signature out of the generated file that defines it,
# so it asserts no type of its own, and it exits 3 rather than 0 if it extracted nothing.
add_test(NAME netlab_refport_entry_point_types
  COMMAND ${CMAKE_COMMAND} -E env python3 -I
          ${CMAKE_CURRENT_SOURCE_DIR}/tests/entry_point_types.py
          ${CMAKE_CURRENT_SOURCE_DIR})

# ---- the optimised build: what GCC 15 says only at -O2 and above, about the reference's C --------
#
# A Release tree (-O3, the build an interface ships in) did not build with -Werror until
# 2026-12-24: GCC 15.2 reports four classes over ref/src/ that it never reports at -O0, because
# they come from inlining, from _FORTIFY_SOURCE (which Ubuntu's GCC turns on whenever it
# optimises) or from NDEBUG. Measured on that day over main at 0726a5b9, `ninja -k 0` of a Release
# tree: 45 -Wmaybe-uninitialized, 7 -Wstringop-truncation, 2 -Wunused-result and one redefinition
# of NDEBUG, in 20 files of ref/src/ and in nothing else of the reference's; over main at ffccb44b
# (#329) five more -Wmaybe-uninitialized, in the three wlan files #328 brought; over main at
# 2b2585c8 (#330, the ATM devices) 52 more in 19 ATM and PNNI files, one more -Wunused-result and
# one -Warray-bounds (with -Wstringop-overflow behind it). The reference's C
# stays verbatim (CONTRACT.md); each class is switched off for the files that raise it and for
# nothing else, and APPENDED, so the per-file options above are kept. This block is last so that no
# set_source_files_properties call can replace what it appends.
#
# NDEBUG. ref/src/oms_ptree.ex.c:22 defines it itself, to turn its own assert()s off, and the
# Release flags define it again on the command line (-Werror: "NDEBUG redefined"). No other file of
# ref/src/ calls assert. The reference's C is compiled the same way in every build type, so NDEBUG
# is the reference's to define: -UNDEBUG on every ref/src/ C file undoes the build type's, and
# oms_ptree's own #define is then the only one, as in a Debug build.
get_target_property(_netlab_refport_sources netlab_refport SOURCES)
list(FILTER _netlab_refport_sources INCLUDE REGEX "^ref/src/.*\\.c$")
set_property(SOURCE ${_netlab_refport_sources} TARGET_DIRECTORY netlab_refport
  APPEND PROPERTY COMPILE_OPTIONS -UNDEBUG)
#
# -Wmaybe-uninitialized, GCC only (Clang has no such class; its counterpart is the flow gate). GCC
# 15 at -O0 reports none of these. Every site is a read of a local the reference leaves unassigned
# on some path, and they fall in five kinds ((e), the last, is defined at its one site below):
#   (a) The variable Clang's flow analysis already reports in that file, so the site is counted and
#       ratcheted by netlab_refport_flow_gate (tests/flow_gate_baseline.txt), the check this product
#       holds the reference's uninitialised reads to; GCC names the line it inlined the read into,
#       Clang the line it is made on. fddi_addr_resolve_sup_v4.ex.c `temp_addr_list_ptr`;
#       fddi_mac_v4.pr.c `next_mac_node_objid`, `tk_usable`, `pkptr`, `fddi_trace_active`,
#       `accum_bandwidth`; oms_basetraf.ex.c `tpal_objid`, `pps_profile_hndl`; oms_bgutil.ex.c
#       `time`, `bg_pk_delay`, `background_work_in_q`; oms_buffer.ex.c `del_dev`;
#       oms_dist_support.ex.c `dist_handle`; oms_packet_discarder.pr.c `list_reordering_required`;
#       oms_pkt_analyzer.ex.c `frag_segptr`; oms_ptree.ex.c `curr_node_ptr`; oms_qm.ex.c
#       `num_packets`; pnni_overload_proc.pr.c `pnni_pr_handle` (K87 b); rpg_flow.pr.c
#       `current_time` and rpg_mgr.pr.c `k` (K96), `arrival_proc_objid`; tr_addr_resolve_sup.ex.c
#       `temp_addr_list_ptr`; tr_mac_op_v2.pr.c `next_mac_node_objid`; wlan_mac.pr.c
#       `wlan_transmit_frame_ptr`, `ap_phy_char_flag`; wlan_mac_hcf.pr.c `ap_phy_char_flag`,
#       `max_cw_ac`; wlan_mac_interface.pr.c `pkptr` (the three wlan files came with #328 and raised
#       these five the day this block was written). From #330:
#       ams_aal5_conn_v3.pr.c `aal_argmem_ptr`, `intrpt_code`; ams_aal_disp_v3.pr.c `if_iciptr`;
#       ams_atm_call_dst_v3.pr.c `atm_signal_pkptr`, `intrpt_type`; ams_atm_call_net_v3.pr.c
#       `atm_signal_pkptr`, `intrpt_code`, `intrpt_type`; ams_atm_call_src_v3.pr.c
#       `atm_signal_pkptr`, `intrpt_type`; ams_atm_dr_v3.pr.c `pk_ptr`; ams_atm_ima_support.ex.c
#       `lead_port_index`, `num_active_ports`; ams_atm_layer_v3.pr.c `intrpt_code`, `intrpt_ici`,
#       `intrpt_strm`; ams_atm_notif_log_support_v2.ex.c `pcr`, `protocol_str`;
#       ams_atm_signaling.pr.c `intrpt_code`, `intrpt_ici`, `intrpt_strm`, `intrpt_type`;
#       ams_atm_support_v3.ex.c `port_num`, `pvx_info`, `vp_ptr`; ams_atm_sw_v3.pr.c `CCR`,
#       `assoc_slot_credit`, `assoc_slot_offset`; ams_atm_trans_v3.pr.c `atm_cell_pkptr`,
#       `intrpt_strm`, `port_value`, `vci_value`, `vpi_value`; ams_ipif_v4.pr.c `local_minor_port`;
#       ams_qm_support.ex.c `q_index`; ams_tm_support.ex.c `per_vc_queue_index`;
#       pnni_sig_support.ex.c `x`; pnni_support.ex.c `lower_avcr_bound`, `upper_avcr_bound`.
#   (b) A switch over every enumerator of its type with no default, which GCC reads as open to a
#       value outside the enumeration and Clang does not: oms_bgutil.ex.c:5154 `new_dist_handle`
#       (oms_bgutil_distribution_update) and :5384 `new_dist_ptr` (the service-time update), each
#       assigned in all six OmsT_Bgutil_Pdf cases.
#   (c) Across a call, which flow analysis cannot see, on a path this product does not reach:
#       oms_rr.ex.c:552 `inner_pkptr` and `pk_fmt` are left unset by oms_rr_route_pkt_get when no
#       registered format is in the packet, and oms_rr_info_record_in_file ignores its status --
#       nothing in this tree calls oms_rr_info_record_in_file; oms_sv.ex.c:1057
#       `protocol_set_array` is read for a mapping line seen before any _SECTION_ line of the gdf
#       file -- the file is read by prg_gdf_read, which src/prg_c_shim.cpp refuses
#       (NETLAB_NO_ANALOGUE), so the parse stops before it reads one; ams_ipif_v4.pr.c:2934
#       `ATM_addr`, which ams_arp_rtab_phys_addr_get leaves unset when the lookup fails, is read
#       only by the `LTRACE_ACTIVE` trace, which needs a debugger to enable a label (process/src/
#       coverage.cpp, op_prg_odb_ltrace_active) and this product has none; on that failure the
#       caller (:1255-1259) then sets it to the broadcast address.
#   (d) Written through a pointer by a getter on every path the caller reaches, which GCC does not
#       follow: ams_atm_address_support.ex.c:634-636 `node_{1,2}_current_level_id`,
#       `_child_level_id`, `_hierarchy_info_size`, `_atm_address`, and :704 `pg_{1,2}_level_id`,
#       `pg_{1,2}_size`. atm_node_id_param_get and atm_peer_group_id_param_get leave the value
#       unset only for a nil id, which both equality checks have already returned on (:606-617,
#       :680-690), and each is called with a constant that has its case.
#   llm_support.ex.c, 2026-12-25, measured by the GCC 15.2 Release build of this branch: (a)
#       `temp_dsptr` (:755, :820, :937, inlined from llm_support_dist_load, whose site is :933) and
#       `lan_speed` (:780), both K132; (d) `low_index` (:723), written by
#       llm_lan_station_index_find (:867-910) on every path once the table is in ascending station
#       order, which llm_lan_perf_table_create sorts it into (:602-604).
#   llm_mac.pr.c, 2026-12-25, measured by `ninja -k 0` of a GCC 15.2 Release tree of
#       sim/llm-mac-register at c9e2886d: two reports, both kind (a) and both K132. `pkptr` (GCC
#       names the FRET at :3906, declared :3782) in llm_mac_higher_layer_pkt_encap, Clang's
#       sometimes-uninitialized site at :3896 (a LAN_type outside the attribute's six values);
#       `mac_address` (GCC names its declaration, :983) in
#       llm_mac_external_member_update_in_lanhandle, Clang's conditional-uninitialized site at
#       :1070 (a linked member whose MAC has no "MAC Parameters" attribute).
#   From #346 (ip-support), 2026-12-25, measured by `ninja -k 0` of a GCC 15.2 Release tree over
#   main at d7d3f0e6: 38 reports of 31 variables in 13 files (a variable inlined into two callers
#   is reported once for each). 28 are kind (a), each checked to be the variable Clang reports in
#   the same function: hsrp.pr.c `ith_intf_objid`; igrp.pr.c `pkptr`, `interface_table_marker`;
#   ip_acl_support.ex.c `acl_list_ptr`, `comm_number`; ip_cmn_rte_table.ex.c `next_hop_ptr`,
#   `old_best_default_route_proto`; ip_dgram_sup.ex.c `old_size` (GCC names the sprintf it is
#   inlined into, bits/stdio2.h), `ext_hdr_size`; ip_firewall.ex.c `out_intf_info_ptr`;
#   ip_ot_support.ex.c `hl_ptr3`, and `metric`, `rte_proto_id`, `route_pref` (:2161, which GCC
#   names at the Inet_Cmn_Rte_Table_Entry_Add macro, ip_cmn_rte_table.h:586);
#   ip_qos_support.ex.c `seg_pkptr`, `potential_compounded_debt`, `q_index`, `temp_prio_label`,
#   `outstanding_entries` (two functions); ip_rte_map_support.ex.c `list_array_ptr`, `ret_code`;
#   ip_rte_support.ex.c `gre_pkptr`, `decompressed_size`, `intf_info_ptr` (:7315, after the
#   error_proc call GCC cannot know does not return; GCC names the ip_rte_intf_mcast_enabled
#   macro, ip_rte_support.h:725); ip_support.ex.c `seg_pkptr`; mpls_lib_support.ex.c
#   `vector_size` (two functions), `match_nhlfe_ptr`; server_mgr.pr.c `temp_iface`. The other
#   three:
#     (c) igrp.pr.c `ext_rte_proto` (:4555), filled through a pointer by igrp_redist_get_best_route
#       (:3532 on a withdrawal, :3636, :3743, :3847 for a route that passes the filters) and read at
#       :5459 when none did, only inside the `ip_redist` LTRACE branch (:5457) -- the trace no
#       label can enable here, as for ams_ipif_v4.pr.c above.
#     (c) ip_rte_support.ex.c `output_intf_info_ptr` (:6886, read at :6940), which
#       ip_rte_destination_local_network writes only on success (:6900-6902), read when the
#       route lookup then returns a direct route. Inside the MANET branch of
#       ip_rte_host_lower_layer_datagram_dest_get, and the bridge's module data has no MANET
#       (src/ip_rte_bridge.c:359 zeroes it, so manet_info_ptr is OPC_NIL); the function is static
#       and reached only through ip_rte_datagram_dest_get (:5954) from ip_rte_packet_arrival
#       (:1693), which nothing in this tree calls (its reference caller, ip_dispatch, is not here).
#       decompressed_size and intf_info_ptr above sit on the same uncalled chain.
#     (e) Across a call, on a path this product's reach of was NOT established: igrp.pr.c
#       `received_intf_index` (:4524; GCC names :1517, inlined from :5162). igrp_pk_receive
#       (:2166-2205) writes it through a pointer only when the arrival has an ICI and one of the
#       router's interfaces holds its `interface_received` (:2196-2206); otherwise it indexes the
#       interface table uninitialised. Clang cannot see it (its address is taken), so the flow
#       gate does not count it. igrp runs here (tests/test_igrp_model.cpp) behind our IP, whose
#       ICI carries `interface_received` when IP holds the arrival's routing record
#       (ip/src/forwarding.cpp:1039-1048); that no arrival takes the unset path was not shown.
#   From sim/atm-spvc, 2027-01-02, measured by GCC 15.2 at -O3 -DNDEBUG over each file alone with
#   this module's flags: seven reports in three files.
#     (a) oms_basetraf_src.pr.c `dest_atm_addr` (:1347 and :1411, inlined), Clang's
#       sometimes-uninitialized site at :1331: atm_basetraf_src_pk_send reads it when called with a
#       nil conversation.
#     (c) atm_spvx_conf.pr.c `stitch_src_objid` (GCC names :5791, inlined from the call at :5089),
#       set at :4717-4721 only when the first row of a hard PVx circuit is not a stump, and read
#       at :5089 only when `first_end_stump` is false -- the same condition by another name, across
#       oms_atm_is_hop_dummy_stitch. On the hard-PVx path, which no case of this product builds.
#     (d) ams_basetraf.pr.c `my_aal_type`, `my_qos_class`, `my_vc_objid` (:419), temporaries the
#       exit executive of `wait` sets from the argument memory the child invokes it with
#       (:312-319); :419 is in `send_packet`, entered only on INVOKED_BY_CHILD (:346), and
#       oms_basetraf_src's ATM send invokes with its conversation's information (:1417), which is
#       nil only for a nil conversation, the (a) path above. And `dest_atm_addr`
#       (:514), set at :411 in the same branch that reaches :514's. And `atm_conn_handle` (:747),
#       set unconditionally in `wait`'s exit executive (:331) of the same invocation.
set_property(SOURCE
  ref/src/fddi_addr_resolve_sup_v4.ex.c ref/src/fddi_mac_v4.pr.c ref/src/oms_basetraf.ex.c
  ref/src/oms_bgutil.ex.c ref/src/oms_buffer.ex.c ref/src/oms_dist_support.ex.c
  ref/src/oms_packet_discarder.pr.c ref/src/oms_pkt_analyzer.ex.c ref/src/oms_ptree.ex.c
  ref/src/oms_qm.ex.c ref/src/oms_rr.ex.c ref/src/oms_sv.ex.c ref/src/pnni_overload_proc.pr.c
  ref/src/rpg_flow.pr.c ref/src/rpg_mgr.pr.c ref/src/tr_addr_resolve_sup.ex.c
  ref/src/tr_mac_op_v2.pr.c ref/src/wlan_mac.pr.c ref/src/wlan_mac_hcf.pr.c
  ref/src/wlan_mac_interface.pr.c
  ref/src/ams_aal5_conn_v3.pr.c ref/src/ams_aal_disp_v3.pr.c ref/src/ams_atm_address_support.ex.c
  ref/src/ams_atm_call_dst_v3.pr.c ref/src/ams_atm_call_net_v3.pr.c ref/src/ams_atm_call_src_v3.pr.c
  ref/src/ams_atm_dr_v3.pr.c ref/src/ams_atm_ima_support.ex.c ref/src/ams_atm_layer_v3.pr.c
  ref/src/ams_atm_notif_log_support_v2.ex.c ref/src/ams_atm_signaling.pr.c
  ref/src/ams_atm_support_v3.ex.c ref/src/ams_atm_sw_v3.pr.c ref/src/ams_atm_trans_v3.pr.c
  ref/src/ams_ipif_v4.pr.c ref/src/ams_qm_support.ex.c ref/src/ams_tm_support.ex.c
  ref/src/pnni_sig_support.ex.c ref/src/pnni_support.ex.c
  ref/src/llm_support.ex.c ref/src/llm_mac.pr.c
  ref/src/hsrp.pr.c ref/src/igrp.pr.c ref/src/ip_acl_support.ex.c ref/src/ip_cmn_rte_table.ex.c
  ref/src/ip_dgram_sup.ex.c ref/src/ip_firewall.ex.c ref/src/ip_ot_support.ex.c
  ref/src/ip_qos_support.ex.c ref/src/ip_rte_map_support.ex.c ref/src/ip_rte_support.ex.c
  ref/src/ip_support.ex.c ref/src/mpls_lib_support.ex.c ref/src/server_mgr.pr.c
  ref/src/atm_spvx_conf.pr.c ref/src/ams_basetraf.pr.c ref/src/oms_basetraf_src.pr.c
  TARGET_DIRECTORY netlab_refport
  APPEND PROPERTY COMPILE_OPTIONS $<$<C_COMPILER_ID:GNU>:-Wno-maybe-uninitialized>)
#
# -Wstringop-truncation, GCC only, from _FORTIFY_SOURCE: docsis_attribute_definer.pr.c, seven
# sites (:192, :364, :605, :801, :944, :1024, :1153), each the same statement in the branch that
# has just logged a profile name longer than DOCSISC_MAX_PROFILE_NAME_LENGTH (80):
# `strncat (dst, temp_name, 80 - 1)` into a fresh 80-byte op_prg_mem_alloc, which is calloc here
# (process/src/kp.cpp), so 79 bytes and the terminator fit. Truncating is what the branch is for.
set_property(SOURCE ref/src/docsis_attribute_definer.pr.c TARGET_DIRECTORY netlab_refport
  APPEND PROPERTY COMPILE_OPTIONS $<$<C_COMPILER_ID:GNU>:-Wno-stringop-truncation>)
# server_support.ex.c:2573 (#346), `strncpy (spec_str, orig_string, sizeof (spec_str))` into
# char spec_str[1024] in update_server_benchmark_string: GCC's "bound equals destination size".
# Read 2026-12-25: a real truncation only for a name of 1024 bytes or more, which then leaves
# spec_str unterminated for the strstr and strtok after it (and `result`, :2568, likewise). Not a
# finding: no input reaches it here. Its one caller, server_lookup_server_type (:2604), has no
# caller in this tree; in the reference it is called from server_cpu.pr.c (:311, :1034, not
# ported) with server_mgr's type name -- read into char server_type[1024] (server_mgr.pr.c:823,
# :847), so at most 1023 bytes and the terminator is copied -- or with a job's measured-system
# name (server_cpu.pr.c:1032-1034), whose length nothing in the reference's code bounds. Read
# beside it and also not reached: a name with neither "Thread" nor ":: " leaves tmp NULL at
# :2575, and :2576 then computes a length from it.
set_property(SOURCE ref/src/server_support.ex.c TARGET_DIRECTORY netlab_refport
  APPEND PROPERTY COMPILE_OPTIONS $<$<C_COMPILER_ID:GNU>:-Wno-stringop-truncation>)
#
# -Wunused-result, from _FORTIFY_SOURCE's warn_unused_result on fscanf: oms_ext_file_support.ex.c
# :305 and :323, the two `while (!feof (fp)) { fscanf (fp, "%c", &buffer); ... }` copy loops of
# Oms_Ext_File_Info_Prepend. Ignoring that result is finding K28 (the last byte is copied twice),
# which tests/test_oms_ext_file.cpp pins; not patched. ams_atm_support_v3.ex.c:7846, the
# `while (!feof (fp)) { buf = op_prg_mem_alloc (256); fgets (buf, 256, fp); ... }` read of the
# trunk report (ams_atm_trunk_report_sorted_print): the pass that meets end of file reads nothing
# into a buffer that op_prg_mem_alloc (calloc here) zeroed, and `buf[0] != '\0'` skips it.
set_property(SOURCE ref/src/oms_ext_file_support.ex.c ref/src/ams_atm_support_v3.ex.c
  TARGET_DIRECTORY netlab_refport APPEND PROPERTY COMPILE_OPTIONS -Wno-unused-result)
#
# -Warray-bounds and -Wstringop-overflow, GCC only, one site reported twice (the second shows only
# once the first is off): ams_atm_call_control.pr.c:821, `strcpy (pvx_element_ptr->
# source_port_name, "Unassigned")` in ams_call_control_setup. Finding K123: in sequential setup
# mode (spvx_setup_mode 1) with a call in progress, :802 sets pvx_element_ptr to OPC_NIL, and :816
# and :821 use it before the nil test at :824; GCC sees the write through nil on that path. The
# reference's defect, not patched. Reachable since sim/atm-spvc: an ATM_SPVx_Config node whose
# SPVX Demand Sequencing Mode is 1 sets the mode (atm_spvx_conf.pr.c:5933); no test of this tree
# runs a second SPVC from one source past the first's start (tests/test_atm_spvc.cpp stops at 0.5 s).
set_property(SOURCE ref/src/ams_atm_call_control.pr.c TARGET_DIRECTORY netlab_refport
  APPEND PROPERTY COMPILE_OPTIONS $<$<C_COMPILER_ID:GNU>:-Wno-array-bounds>
  $<$<C_COMPILER_ID:GNU>:-Wno-stringop-overflow>)
#
# -ftrivial-auto-var-init=pattern, both compilers, one file: sna_sess_cntl.pr.c. Not a warning this
# time but a behaviour, and finding K163. sna_sess_cntl_strm_ids_get (:224-328) declares
# `Objid server_app_objid;` with no initialiser, assigns it only when the "sna_server" discovery
# finds exactly one record (:302-308), and then tests `server_app_objid != OPC_OBJID_INVALID` (:318) on
# every path. Alone in a node -- the bulk smoke test -- the discovery finds none and the test reads
# an unassigned local. A Debug build reads whatever the stack holds there, and the GCC Debug
# smoke test passed. Clang at -O3 treats a branch on that value as undefined, concludes the
# path cannot happen, and folds `else if (record_handle_list_size == 1)` (:302) to true: the empty
# list's head goes to oms_pr_attr_get as a nil handle and K179's refusal ends the process.
# Measured 2027-01-01 at 1dd46a8c: Clang 21.1.8 Release aborted 3 of 3 runs, the two sna_sess_cntl
# cases and no other; Clang Debug with this option on every file passed every case.
# The reference's C stays verbatim. The option gives the local a fixed value before the code runs,
# which removes the undefined branch in every build type; `pattern` rather than `zero` because a
# pattern value (0xAA.. under Clang, 0xFE.. under GCC) is negative and names no object, so
# oms_tan_neighbor_streams_find finds no stream and sets both indices to OMSC_TAN_STRM_INVALID --
# what the reference does for any stack value that is not OPC_OBJID_INVALID and not a module joined
# to this one -- where zero is object id 0, which can be a real module.
# The file is named by a filter over the target's sources rather than by its path, because
# bulk_import.py reads every ref/src path of this file as a hand-compiled model (refport_models)
# and sna_sess_cntl is the bulk import's (cmake/bulk_models.cmake); the configure stops if the
# filter finds nothing, so the measure cannot drop out unnoticed.
get_target_property(_netlab_k163_sources netlab_refport SOURCES)
list(FILTER _netlab_k163_sources INCLUDE REGEX "/sna_sess_cntl\\.pr\\.c$")
if(NOT _netlab_k163_sources)
  message(FATAL_ERROR "K163: sna_sess_cntl.pr.c is not a source of netlab_refport")
endif()
set_property(SOURCE ${_netlab_k163_sources} TARGET_DIRECTORY netlab_refport
  APPEND PROPERTY COMPILE_OPTIONS -ftrivial-auto-var-init=pattern)
