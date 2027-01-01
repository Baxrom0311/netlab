#pragma once
// A reference process model -- one of the 172 generated .pr.c files -- compiled into this
// product and driven by netlab::process::FsmEngine.
//
// PROVENANCE: ours. The reference's contribution is the .pr.c under ref/src and the entry-point
// names below, which are its generator's. Everything here is this product's.
//
// The seam is described at length in include/opnet_fsm.h. In short: one call into the generated
// function runs ONE WHOLE INVOCATION - the generated `goto`s walk the forced chain, so an
// invocation is one C frame and the model's temporary variables survive it, as they do in the
// reference - and the engine, in chain mode, checks every phase and chooses every transition
// from its own table rather than driving the blocks itself.
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "netlab/netmodel/pipeline.hpp"
#include "netlab/packet/format.hpp"
#include "netlab/process/fsm.hpp"
#include "netlab/process/process.hpp"
#include "netlab/process/types.hpp"

namespace netlab::process {
class Network;
}

// ref/include/vos.h:1490-1491 and include/opnet.h:134-135: `VosT_Obtype` is a pointer to this
// incomplete struct and NOT `void*`. The generated entry points below are declared with it, so the
// function-pointer types here have to use it too -- calling a function through a pointer of a
// different type is undefined behaviour even when the two are the same width, and Clang's
// -fsanitize=function says so at run time. It did, at refport_fsm.cpp:101 and :133, from the first
// Clang build this tree ever completed; GCC has no equivalent check. Finding K46.
struct VosT_Poolmem_Class_Desc;

namespace netlab::wireless {
class WirelessShared;
}  // namespace netlab::wireless

namespace netlab::refport {

// Thrown by the C boundary's op_sim_end, which does not return -- the reference's does not either
// (finding K42). The end itself is already recorded in Network::end_simulation before this is
// thrown, so what unwinding changes is only that the reference's own error path does not carry on
// into code it never meant to run. RefProcess::run_invocation catches it at the one place a
// generated model is entered; a reference SUPPORT procedure called straight from a test unwinds
// into that test, which is loud and is the point.
struct SimEnded {
    std::string message;
};

// The six entry points a .pr.c defines, in the reference generator's own spelling, plus the
// state table read out of its FSM_* macros (sim/tools/opnet/pr_fsm_table.py).
//
//   invoke      <model> (OP_SIM_CONTEXT_ARG_OPT)          the block dispatcher
//   init        _op_<model>_init (int* init_block_ptr)    once per model: state-block obtype
//                                                         and the block the machine starts at
//   alloc       _op_<model>_alloc (VosT_Obtype, int)      once per process: the state block
//   terminate   _op_<model>_terminate ()                  termination block; frees the block
//   diagnostic  _op_<model>_diag ()                       diagnostic block
//   svar        _op_<model>_svar (void*, const char*, void**)  a state variable by name
struct RefModel {
    const char* name = nullptr;
    const process::FsmDef* def = nullptr;
    void (*invoke)() = nullptr;
    ::VosT_Poolmem_Class_Desc* (*init)(int* init_block_ptr) = nullptr;
    void* (*alloc)(::VosT_Poolmem_Class_Desc* obtype, int init_block) = nullptr;
    void (*terminate)() = nullptr;
    void (*diagnostic)() = nullptr;
    void (*svar)(void* state, const char* name, void** out) = nullptr;
    // The model, or a reference file it calls straight into, keeps NETWORK-WIDE state in
    // file-scope variables: every instance in the run reads and writes the same C objects, with
    // nothing of ours in between to order them. Such a model may run in ONE partition of a
    // network and no more; RefProcess refuses, by the model's name and before its first
    // executive, when the network holds modules of this model in two (finding K50). Last, so the
    // positional initialisers of models without it keep their meaning.
    bool network_wide_state = false;
};

// Calls `fn (arg, code)` as the current module's current process when that is a reference
// process, so a procedure interrupt reads the state block of the process that scheduled it.
void run_as_current_process(void (*fn)(void*, int), void* arg, int code);

class RefProcess final : public process::Process {
public:
    explicit RefProcess(const RefModel& model);
    ~RefProcess() override;

    RefProcess(const RefProcess&) = delete;
    RefProcess& operator=(const RefProcess&) = delete;

    const process::FsmDef& fsm() const override { return *model_.def; }
    void bind(process::Binder& b) override;
    std::function<void(std::size_t state, bool entering)> chain_runner() override;
    void diagnostic() override;
    void terminate() override;
    void* svar(std::string_view name) override;
    // The reference's code polls statistic wires it has masked (finding K89).
    bool polls_masked_stat_wires() const override { return true; }
    // ... and reads 0.0 from an input statistic nothing has written yet (finding K89).
    bool unwritten_instat_reads_zero() const override { return true; }

    // The generated model's state-variable block, as _op_<model>_alloc returned it. The engine
    // hands it to the generated code through op_sim_context_ptr()->_op_mod_state_ptr.
    void* state_block() const { return sv_; }

    // Everything the driver found wrong while running this model: a block the generated code
    // does not handle, a transition target the engine and the generated code disagree on, a
    // condition read before the block that computes it ran. Empty is the only acceptable value
    // and the tests assert it; each entry is also reported through op_sim_error (recoverable),
    // so it lands in Network::errors() with the module and the time.
    const std::vector<std::string>& driver_errors() const { return errors_; }

    // How many times the generated model's one function has been called. Equal to the engine's
    // invocation count is the whole claim of chain mode: one call, one invocation, one C frame,
    // however many states the forced chain inside it crosses. Under the block dispatch this
    // replaced it was one call per PHASE, so the two counts are what tells the seams apart.
    std::uint64_t generated_calls() const { return calls_; }

    // How many invocations left through op_sim_end rather than returning. A test that drives a
    // reference error path asserts on this rather than on the absence of a hang.
    std::uint64_t generated_ends() const { return ends_; }

    // ---- called by the extern "C" driver in src/refport_fsm.cpp; not a public API ----
    int driver_block() const { return block_; }
    void driver_phase(int state_index, bool entering, const char* state_name);
    void driver_cond(bool first, bool truth);
    void driver_dflt();
    void driver_logic(const char* state_name);
    int driver_select();
    int driver_transit(int to_state_index);
    void driver_missing(const char* state_name);
    void driver_check_sv(void* sv);
    void driver_release_sv(void* sv);

private:
    void run_invocation(std::size_t state_index, bool entering);
    // What the names the table gives this model's enter and exit executives are bound to. In
    // chain mode the engine calls none of them, so reaching this is a defect in the engine, not
    // in the model.
    void exec_called(std::size_t state_index, bool entering);
    // The engine's answer for the state the generated code is leaving, computed once per
    // transition: op_netlab_fsm_select asks for it and op_netlab_fsm_transit checks against it,
    // and a state whose single transition is unconditional reaches only the second.
    const process::ChainStep* chain_step();
    bool cond_at(std::size_t k);
    void fail(std::string message);

    const RefModel& model_;
    void* sv_ = nullptr;
    int block_ = -1;              // the block the driver wants the generated code to start at
    bool phase_started_ = false;  // did the generated code recognise it?
    std::vector<int> conds_;      // truth values of the chain the current state's block evaluated
    bool conds_valid_ = false;
    int dflt_index_ = -1;         // where the generated chain put its default, or -1
    std::size_t cur_state_ = 0;   // the state whose block is running
    std::uint64_t calls_ = 0;     // calls into the generated function: one per invocation
    std::uint64_t ends_ = 0;      // of those, the ones that left through op_sim_end
    std::optional<process::ChainStep> step_;
    std::string cond_state_;
    std::vector<std::string> errors_;
};

// Registers every reference process model this build compiles in, under the reference's own
// model name, so that a node model naming it finds it.
// Publishes every ported reference model under the reference's own model name, which is what a
// node model from the device library asks for. Returns the registry's answer, because
// ProcessModelRegistry::add REFUSES a duplicate rather than replacing it: if
// netlab::process::models::register_std_models has already published a hand-written model of the
// same name, this would otherwise do nothing at all and say nothing.
process::KpStatus register_ref_models(process::ProcessModelRegistry& reg);

// The packet and ICI formats the ported token-ring MAC creates -- tr_mac_tk, tr_mac_fr,
// tr_mac_ind -- field for field from the reference's format files (src/tr_formats.cpp). Shared:
// an identical declaration by someone else is accepted, a different one is the refusal returned.
packet::Status register_tr_formats(packet::FormatRegistry& reg);
// The packet format ethcoax/eth_mac_v2 creates, `ethernet` (ethcoax/ethernet.pk.m), and the ICI it
// hands the layer above, `eth_mac_ind` (ethernet/eth_mac_ind.ic.m) -- the latter only when the
// registry does not hold one already, which it does once ethernet::register_models has run.
packet::Status register_ethcoax_formats(packet::FormatRegistry& reg);
// The same for the ported FDDI MAC: fddi_mac_fr, fddi_mac_tk, fddi_mac_ind (src/fddi_formats.cpp).
packet::Status register_fddi_formats(packet::FormatRegistry& reg);
// igrp's packet format `igrp_message` and ICI format `igrp_timer` (igrp/igrp_message.pk.m,
// igrp/igrp_timer.ic.m), whose `routing information` is a structure field (src/igrp_formats.cpp).
// A format already registered is left as it is.
packet::Status register_igrp_formats(packet::FormatRegistry& reg);
// The four the reference's WLAN MACs create: wlan_mac, wlan_control, wlan_beacon_body and
// wlan_action_mmpdu_body, whose headers and bodies are structure fields (src/wlan_formats.cpp).
packet::Status register_wlan_formats(packet::FormatRegistry& reg);
// The reference's wlan_txdel and wlan_ber pipeline stages (src/ref_wlan_stages.cpp), for a radio
// pipeline whose MACs are the reference's: the reference's MAC sends its control frames at a rate
// of their own (1 Mbit/s for an 11 Mbit/s station's ACK) and says so only in the frame's
// `Tx Data Rate` field, which these two read and the kernel's txdel does not (finding K113).
// Install with wireless::RadioPipeline::replace(StageId::TxDel, ...) and (StageId::Ber, ...).
netmodel::Stage wlan_txdel_stage();
netmodel::Stage wlan_ber_stage();
// The reference's wlan_power stage (src/ref_wlan_power.c, src/ref_wlan_stages.cpp): `power`, the
// received power, then the receiver lock -- a frame arriving while the receiver is busy, or below
// its threshold, is noise -- and the reception end times the reference's MAC reads out of the state
// it hangs on its receiver channel (`rx_end_time`, wlan_mac.pr.c:4366 and :6721). Without it a
// reference MAC on this medium reads an `rx_end_time` that nothing writes (finding W35). Install
// with replace(StageId::Power, wlan_power_stage(shared, pipeline.stage(StageId::Power))).
netmodel::Stage wlan_power_stage(const wireless::WirelessShared& shared, netmodel::Stage power);
// The reference's wlan_ecc stage over `ecc`: a frame wlan_power marked as a neighbouring BSS's
// ("Accept" WLANC_NEIGHBOR_BSS_PKT_REJECT, wlan_power.ps.c:199-201) is not accepted
// (wlan_ecc.ps.c:59-63). Install with replace(StageId::Ecc, wlan_ecc_stage(pipeline.stage(StageId::Ecc))).
netmodel::Stage wlan_ecc_stage(netmodel::Stage ecc);
// The four together, on `shared`'s pipeline: wlan_txdel, wlan_ber, wlan_power over the power stage
// it replaces and wlan_ecc over the ecc stage. What every medium a reference WLAN MAC runs on needs (findings K113 and W35);
// the error names the stage that could not be installed. `shared` must outlive the pipeline's use.
std::expected<void, std::string> install_wlan_stages(wireless::WirelessShared& shared);

// The formats the ported ATM translator, switch and layer create -- ams_atm_cell,
// ams_neighbor_notify, ams_qos -- from the reference's format files (src/atm_formats.cpp).
packet::Status register_atm_formats(packet::FormatRegistry& reg);

// Declares the ICI formats the ported models create and no other module of this product owns.
// Today that is one: `oms_job_data`, which ref/src/oms_resource_support.ex.c installs on the
// interrupt that tells a process its job on the CPU has completed. A network that runs
// oms_resource_manager and submits a job needs it; op_ici_create fails by name without it.
process::KpStatus register_ref_formats(packet::FormatRegistry& reg);

// Gives `module` the COMPOUND model attributes its ported process model declares, with the
// defaults the .pr.m declares, wherever the module does not already carry them. Scalar model
// attributes need no call: they are in the model's FsmDef and Network::add_module applies them. A
// compound default is rows of a table, which an AttrDef cannot state, and the reference's models
// read them unchecked -- oms_simple_cpu with no `Resource Parameters` comes up with ZERO
// processors and says nothing -- so a module built from a device document, which carries no
// attributes at all today (sim/docs/node-models.md section 2), must be given them before the run
// starts. A module running any other model is left alone and the call succeeds.
// NOBODY NEEDS TO CALL THIS: register_ref_models registers it as the model's attribute declarer
// (process::ProcessModelRegistry::add_declarer), and Network::run_until runs it for every module
// of the model at the start of the run. It is declared for the tests that check what it builds.
process::KpStatus declare_model_attributes(process::Network& net, process::ObjId module);

// One more row on `compound`, an existing compound object of a module running `process_model`,
// filled as the FIRST default row the model's .pr.m declares for the compound named
// `compound_name` (ref_prm_defaults.inc), nested compounds and their rows included. The row the
// declarer gives a module and the rows this adds are the same. NotFound when the model or the
// compound is not in the .inc, or the compound declares no row.
// For a device whose node model assigns more rows than the .pr.m declares: the device library
// carries no node-level attribute assignment (sim/docs/node-models.md section 2, finding K125).
process::KpResult<process::ObjId> add_default_row(process::Network& net, process::ObjId compound,
                                                  std::string_view process_model, std::string_view compound_name);

// Finding K125, until the device library carries node-level attribute assignments. An ATM
// switch's node model assigns one `Per-Port Configuration` row per port, P0..P<n-1>, on its
// ATM_layer's `ATM Parameters` (atm4_crossconn_adv: four, read from its EMA dump,
// ~/netlab-oracles/opnet/ema/nodes/atm4_crossconn_adv.em.c:2944-3131), and every value in them is
// the .pr.m's row default but the port's number and name. The .pr.m declares one row, so a
// library device has one: ports 1..n-1 then read their QoS parameters from a row that does not
// exist, into uninitialised locals (ref/src/ams_atm_sw_v3.pr.c:1367, :1414-1443, :1725-1747).
// This gives `atm_layer` (a module running ams_atm_layer_v3, before the run) the node model's
// rows: row 0 named P0, and rows 1..ports-1 added with Port Number p and Port Name "P<p>".
// Duplicate when the table does not hold exactly the one default row.
process::KpStatus add_atm_switch_port_rows(process::Network& net, process::ObjId atm_layer, int ports);

// The models themselves, for tests that want the table without a network.
const RefModel& sink_model();
const RefModel& ip_encap_v4_model();
// tr/tr_mac_op_v2.pr.c, the token-ring MAC. Twelve states, four of them with no default
// transition, which is what tests/test_tr_mac_op_v2.cpp is for.
const RefModel& tr_mac_op_v2_model();
// The three one-state placeholders (src/refport_models.cpp says how they differ).
const RefModel& ip_system_management_model();
const RefModel& legacy_protocols_model();
const RefModel& router_security_model();
// utilities/oms/oms_resource_manager.pr.c and the child it spawns, utilities/oms/oms_simple_cpu.pr.c.
const RefModel& oms_resource_manager_model();
const RefModel& oms_simple_cpu_model();
// tr/tr_llc_interface_v2.pr.c, the child tr_mac_op_v2 creates for the layer above it.
const RefModel& tr_llc_interface_v2_model();
// tr/tr_mac_interface.pr.m, the layer above the MAC in tr_station_adv (C form made by op_mko).
const RefModel& tr_mac_interface_model();
// ethcoax/eth_mac_v2, generated the same way: the coax Ethernet MAC (CSMA/CD on a bus). It needs
// a bus transmitter on its output stream 0 (finding K88) and the two formats below.
const RefModel& eth_mac_v2_model();
// tr/tr_hub_proc, generated from the reference's .pr.m by the reference's op_mko: the token-ring hub.
const RefModel& tr_hub_proc_model();
// fddi/fddi_hub_proc and pricing/telecom_switch, generated the same way: the FDDI hub, and the
// empty process of the six telecom_* devices.
const RefModel& fddi_hub_proc_model();
const RefModel& telecom_switch_model();
// atm/ams_atm_trans_v3, ams_atm_sw_v3 and ams_atm_layer_v3: the ATM translator, switch fabric and layer.
const RefModel& ams_atm_trans_v3_model();
const RefModel& ams_atm_sw_v3_model();
const RefModel& ams_atm_layer_v3_model();
// fddi/fddi_mac_v4.pr.m, the FDDI MAC (C form made by op_mko).
const RefModel& fddi_mac_v4_model();
// fddi/fddi_mac_interface.pr.m, the layer above the MAC in fddi_station_adv (C form made by op_mko).
const RefModel& fddi_mac_interface_model();
// tutorial_req/module/hla/Plane.pr.m, the one process of the tutorial's `Plane` node (C form made by op_mko).
const RefModel& Plane_model();
// ip/ip_traf_gen.pr.m, the raw-IP source and sink of ethernet_ip_station_adv and ppp_ip_station_adv.
const RefModel& ip_traf_gen_model();
// traf_gen/rpg_dispatcher.pr.m, the Raw Packet Generator of ethernet_rpg_station_adv,
// ethernet_rpg_wkstn_adv and ppp_rpg_wkstn_adv, and the four models below it.
const RefModel& rpg_dispatcher_model();
const RefModel& rpg_mgr_model();
const RefModel& rpg_flow_model();
const RefModel& rpg_source_model();
const RefModel& rpg_onoff_source_model();
// ip/ip_vpn_config.pr.m, the process of the VPN configuration object (`ip_vpn_config`, `IP VPN Config`).
const RefModel& ip_vpn_config_model();
// wireless_lan/wlan_dispatch.pr.m, the process of every WLAN MAC module, and the two MACs it creates
// by name: wlan_mac.pr.m (registered as `ref:wlan_mac`, src/refport_wlan_models.cpp) and
// wlan_mac_hcf.pr.m (C forms made by op_mko).
const RefModel& wlan_dispatch_model();
const RefModel& wlan_mac_model();
const RefModel& wlan_mac_hcf_model();
// wireless_lan/wlan_mac_interface.pr.m, registered as `ref:wlan_mac_interface` for the same reason.
const RefModel& wlan_mac_interface_model();

}  // namespace netlab::refport
