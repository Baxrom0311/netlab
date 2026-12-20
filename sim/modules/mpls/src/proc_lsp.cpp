// `mpls_lsp_mgr` (spec-mpls.md section 10) and `mpls_ldp_topo` (section 11).
#include <algorithm>
#include <format>

#include "netlab/ip/routing_api.hpp"
#include "netlab/mpls/log.hpp"
#include "netlab/mpls/processes.hpp"

namespace netlab::mpls {

using namespace netlab::process::kp;

namespace {

bool send_pdu(const LdpShared& s, std::int32_t iface, packet::Packet pk) {
    const LdpLink* link = s.link_of_iface(iface);
    if (link == nullptr || link->out_strm < 0) {
        (void)op_pk_destroy(pk);
        return false;
    }
    return op_pk_send(std::move(pk), link->out_strm).has_value();
}

}  // namespace

// ==============================================================================================
// mpls_lsp_mgr
// ==============================================================================================
const process::FsmDef& MplsLspMgr::fsm() const {
    static const process::FsmDef def = [] {
        process::FsmDef d;
        d.model = std::string(model::mpls_lsp_mgr);
        d.initial = "init";
        d.states = {
            {"init", true, "init", "", "read the start parameters"},
            {"idle", false, "idle", "idle_exit", "send the request, or answer as the egress"},
            {"response", false, "", "response_exit", "the label mapping comes back"},
            {"estab", false, "estab", "estab_exit", "the LSP is up"},
            // Unreachable: both guards into it are the constant 0 (spec 10.1).
            {"release", false, "", "", "unreachable in 14.5"},
        };
        d.transitions = {
            {"init", "idle", "default", "", "tr_0"},
            {"idle", "response", "LDP_REQUEST_1", "", "tr_1"},
            {"idle", "estab", "LDP_REQUEST_2", "", "tr_2"},
            {"idle", "idle", "ERROR", "", "tr_3"},
            {"response", "estab", "LDP_MAPPING", "", "tr_4"},
            {"response", "release", "ERROR_1", "", "tr_5"},
            {"response", "idle", "ERROR", "", "tr_6"},
            {"response", "response", "default", "", "tr_7"},
            {"estab", "release", "LDP_WITHDRAW", "", "tr_8"},
            {"estab", "idle", "LABEL_RELEASE_OR_ERROR", "", "tr_9"},
            {"estab", "estab", "default", "DEFAULT", "tr_10"},
            {"release", "idle", "ERROR", "", "tr_11"},
        };
        d.doc = "The downstream-on-demand label distribution of one CR-LSP.";
        return d;
    }();
    return def;
}

void MplsLspMgr::bind(process::Binder& b) {
    b.exec("init", &MplsLspMgr::init_enter);
    b.exec("idle", &MplsLspMgr::idle_enter);
    b.exec("idle_exit", &MplsLspMgr::idle_exit);
    b.exec("response_exit", &MplsLspMgr::response_exit);
    b.exec("estab", &MplsLspMgr::estab_enter);
    b.exec("estab_exit", &MplsLspMgr::estab_exit);
    b.cond("LDP_MAPPING", &MplsLspMgr::cond_ldp_mapping);
    b.cond("ERROR", &MplsLspMgr::cond_error);
    b.cond("LDP_REQUEST_1", &MplsLspMgr::cond_ldp_request_1);
    b.cond("LDP_REQUEST_2", &MplsLspMgr::cond_ldp_request_2);
    b.cond("LABEL_RELEASE_OR_ERROR", &MplsLspMgr::cond_label_release);
    // Both of these are literally 0 in the reference model, so the `release` state and the two
    // arcs into it are unreachable; they are kept so the table is the same table.
    b.cond("ERROR_1", &MplsLspMgr::cond_never);
    b.cond("LDP_WITHDRAW", &MplsLspMgr::cond_never);
    b.exec("DEFAULT", &MplsLspMgr::act_default);
}

void MplsLspMgr::init_enter() {
    if (const auto* info = static_cast<const LspManagerInfo*>(argmem())) info_ = *info;
    egress_ = info_.ldp_request == MPLSC_EGRESS_ROUTER_REQUEST;
    // The head end stamps the start of this setup attempt in its OWN runtime record, which is
    // what the setup-time sample is measured against when the LSP comes up. A transit hop stamps
    // nothing and writes no sample: the figure belongs to the node that began the setup, and the
    // path object it would otherwise have to read the stamp out of is shared by every node of
    // the scenario (see `LspRuntime`).
    if (info_.from_core_lsr) return;
    LdpShared* s = info_.shared;
    if (s == nullptr || s->nd == nullptr || s->nd->paths == nullptr) return;
    if (const PathObject* p = s->nd->paths->by_name(info_.lsp_id.lsp_name)) {
        LspRuntime& rt = s->nd->lsp_rt(p->objid);
        rt.estab_start_time = module().now();
        rt.establishing = true;
    }
}

void MplsLspMgr::idle_enter() {
    if (transition_ == LDP_RELEASE_TRUE || transition_ == LDP_INTERNAL_ERROR) {
        resources_free();
        trace_print(lsp_trace::close);
        (void)op_pro_destroy(self());
        return;
    }
    (void)op_intrpt_schedule_self(module().now(), NEW_TRANSITION);
}

void MplsLspMgr::idle_exit() {
    LdpShared* s = info_.shared;
    if (s == nullptr) return;
    // The downstream adjacency: the one towards the head of the explicit route.
    HelloAdjacency* next = nullptr;
    if (!info_.explicit_route.routes.empty()) {
        next = s->adjacencies.find(LdpSearchType::MplsC_LDP_Search_By_Address,
                                   info_.explicit_route.routes.front().hop_address);
    }
    if (info_.ldp_request == MPLSC_NON_EGRESS_ROUTER_REQUEST && next == nullptr) {
        // The downstream adjacency timed out. A node that is not the ingress reverses direction
        // and notifies upstream; then the instance self-destructs through `idle`.
        if (info_.from_core_lsr && info_.upstream_iface != kNoOutgoingInterface) {
            notification_send(StatusCode::MplsC_LDP_Label_Request_Aborted);
        }
        transition_ = LDP_INTERNAL_ERROR;
        return;
    }
    if (info_.ldp_request == MPLSC_NON_EGRESS_ROUTER_REQUEST) {
        info_.downstream_iface = next->local_ldp_identifier.label_space_id;
        TlvErHop& hop = info_.explicit_route.routes.front();
        // Each hop pops its own next hop off the explicit route before forwarding the request,
        // which is how the last router receives an empty list and knows it is the egress. The
        // comparison is on the node NAME, not on the address (spec 10.2, 23 item 19).
        if (hop.hop_address == next->remote_ldp_identifier.router_name) {
            info_.explicit_route.routes.erase(info_.explicit_route.routes.begin());
        }
        ldp_request_send();
        return;
    }
    // We are the egress: answer with a label mapping upstream.
    egress_ = true;
    ldp_mapping_send();
}

void MplsLspMgr::response_exit() {
    const auto* in = static_cast<const LspManagerInfo*>(argmem());
    if (in == nullptr) return;
    if (in->command == LdpMgrCommand::MplsC_LDP_Mgr_Label_Mapping) {
        info_.downstream_label = in->downstream_label;
        if (in->downstream_iface != kNoOutgoingInterface) info_.downstream_iface = in->downstream_iface;
        trace_print(lsp_trace::mapping_received);
        // Admission control runs before the mapping is processed.
        if (!resource_reserve()) return;
        ldp_mapping_send();
        transition_ = LDP_MAPPING_TRUE;
        return;
    }
    if (in->command == LdpMgrCommand::MplsC_LDP_Mgr_Ingress_Notification) {
        ingress_notification_process(in->status_code);
    }
}

// `mpls_lsp_mgr.pr.c:406-427`, the `MplsC_LDP_Mgr_Ingress_Notification` arm of the command
// handler, which is reachable from every state that blocks. Two independent decisions:
//
//   * relay the notification ONE HOP FURTHER UPSTREAM unless this node is the ingress LER, which
//     is what walks a No_Route raised at hop k back to the head end rather than stopping it at
//     hop k - 1;
//   * close this manager only when the code is `Label_Request_Aborted`.
//
// Ours did neither: it closed the manager on any notification at all and relayed nothing, so a
// No_Route travelled exactly one hop and the node that raised it lost its own LSP state as well
// (finding M9).
void MplsLspMgr::ingress_notification_process(StatusCode code) {
    if (info_.from_core_lsr) notification_send(code);
    if (code == StatusCode::MplsC_LDP_Label_Request_Aborted) transition_ = LDP_INTERNAL_ERROR;
}

void MplsLspMgr::estab_enter() {
    LdpShared* s = info_.shared;
    if (s == nullptr || s->nd == nullptr) return;
    if (transition_ != LDP_DEFAULT_TRANSITION) {
        // Write the LSP path information and the setup-time statistic.
        if (s->nd->paths != nullptr) {
            if (const PathObject* p = s->nd->paths->by_name(info_.lsp_id.lsp_name)) {
                LspRuntime& rt = s->nd->lsp_rt(p->objid);
                rt.lsp_active = true;
                LspStatHandles* h = s->nd->lsp_stats.find(p->objid);
                // The setup-time sample goes into `LSP.Traffic In (bits/sec)`, not into
                // `LSP.Setup Time (seconds)` (finding M29). `mpls_lsp_mgr_path_info_write`
                // (mpls/mpls_lsp_mgr.pr.c:1239-1243) registers its handle -- the variable is still
                // called `setup_time_lsh` -- under the TRAFFIC statistic's name and writes
                // `op_sim_time () - lsp_setup_start_time` into it, so the series of a CR-LDP LSP
                // carries one sample whose value is a duration in seconds. `LSP.Setup Time` is
                // registered in the whole installation only by RSVP (rsvp.pr.c:4603), which is why
                // `op_stat_valid(h->setup_time)` was false here and a CR-LDP-only run wrote no
                // sample at all. The write is a SINGLE `op_stat_write`, not the value-then-zero
                // pair `stat_write_rate` uses for a real rate sample: the reference writes it once.
                //
                // `rt.establishing` is PROTOCOL state, not statistic state, so it is cleared
                // whether or not the sample is collected. It used to be cleared inside the
                // guard, which meant a node not collecting the series left the LSP
                // `establishing` for ever and measured every later establishment from the first
                // attempt's start time. Unreachable while `op_stat_valid` was unconditionally
                // true; a prerequisite of findings U1/K5, and `proc_mpls_mgr` already had this
                // shape for `rt.failed`. The reference guards the write on nothing but
                // `lsp_node_type == MplsC_LDP_Ingress_LER`; ours keeps `establishing` as well,
                // and `init_enter` sets it on every ingress manager, so the two agree in practice.
                if (h != nullptr && !info_.from_core_lsr && op_stat_valid(h->traffic_in_bits) &&
                    rt.establishing) {
                    (void)op_stat_write(h->traffic_in_bits,
                                        (module().now() - rt.estab_start_time).seconds());
                }
                // And immediately after it, in the same `lsp_node_type == MplsC_LDP_Ingress_LER`
                // block: "Check if this LSP ever failed. In that case fail time of this LSp will
                // be something more then 0.0" -- a re-signalled LSP reaching `estab` with a
                // non-zero fail time writes `LSP.LSP Recovery Time (seconds)`, registered at this
                // write site (`mpls_lsp_mgr.pr.c:1247-1255`). Until finding M30 the only writer in
                // this tree was `proc_mpls_mgr`, on the recovery notification, which is the
                // instant the MAPPINGS were reset rather than the instant the LSP came back up.
                if (!info_.from_core_lsr && rt.failed && rt.fail_time > SimTime{}) {
                    s->nd->lsp_stats.ensure_recovery_time(p->objid, LspStatTable::kp_object_registrar());
                    LspStatHandles* rh = s->nd->lsp_stats.find(p->objid);
                    if (rh != nullptr && op_stat_valid(rh->recovery_time)) {
                        (void)op_stat_write(rh->recovery_time, (module().now() - rt.fail_time).seconds());
                    }
                }
                rt.establishing = false;
            }
        }
    }
    if (!egress_) {
        HelloAdjacency* down = s->adjacencies.find_by_iface(info_.downstream_iface);
        if (down != nullptr) down->upstream_lsps.push_back(info_.lsp_id);
    }
    if (info_.switchover && !info_.old_lsp_name.empty()) {
        // Make before break: the NEW mappings are enabled first, and only then is the old LSP's
        // label released (spec 15.9).
        lsp_mappings_reset(s->nd->spaces, info_.lsp_id.lsp_name, MPLSC_LSP_RECOVERY);
        auto it = s->lsps.find(info_.old_lsp_name);
        if (it != s->lsps.end() && op_pro_valid(it->second.lsp_mgr_prohandle)) {
            LspManagerInfo cmd;
            cmd.shared = s;
            cmd.command = LdpMgrCommand::MplsC_LDP_Mgr_Start_Label_Release;
            (void)op_pro_invoke(it->second.lsp_mgr_prohandle, &cmd);
        }
    }
    // "Schedule a call to end this lsp if end time is specified" (`mpls_lsp_mgr.pr.c:1781-1786`):
    // the ingress LER schedules its own Label Release at the LSP's configured end time, so an LSP
    // with a finite End Time tears itself down from the head. The reference schedules a CALL to
    // `mpls_lsp_mgr_ldp_release_send` -- no FSM activation, no transition, and the manager is
    // still there afterwards. Ours scheduled a SELF interrupt, which `estab_exit` consumed and
    // turned into LDP_RELEASE_TRUE, so the head end's manager destroyed itself at the End Time
    // (finding M26). The handle guard is this kernel's, not the reference's: a manager that has
    // already closed for another reason must not be reached through a captured `this`, and
    // `op_pro_valid` answers false once the slot's generation has been retired.
    if (!info_.from_core_lsr && info_.end_time >= module().now().seconds()) {
        const process::ProHandle me = self();
        (void)op_intrpt_schedule_call(SimTime::from_seconds(info_.end_time), 0,
                                      [this, me](void*) {
                                          if (op_pro_valid(me)) ldp_release_send();
                                      },
                                      nullptr);
    }
    (void)op_pro_tag_set(self(), info_.lsp_id.lsp_name);
}

void MplsLspMgr::estab_exit() {
    // The two commands that release a label: the manager relaying a Label Release from downstream,
    // and the new LSP of a switchover telling this one to let go (make before break, spec 15.9).
    // The ingress's own end-time release used to arrive here as a self interrupt and leave with
    // LDP_RELEASE_TRUE; it is now a scheduled call that activates no state at all (finding M26).
    const auto* cmd = static_cast<const LspManagerInfo*>(argmem());
    if (cmd == nullptr) return;
    if (cmd->command == LdpMgrCommand::MplsC_LDP_Mgr_Start_Label_Release) {
        ldp_release_send();
        transition_ = LDP_RELEASE_TRUE;
        return;
    }
    // The reference's command handler is ONE function reached from every blocking state, so an
    // Ingress Notification is handled in `estab` exactly as it is in `response`: that is the arm
    // that carries a No_Route raised downstream back towards the head end once the LSP is already
    // up, which is the usual case (finding M9).
    if (cmd->command == LdpMgrCommand::MplsC_LDP_Mgr_Ingress_Notification) {
        ingress_notification_process(cmd->status_code);
        return;
    }
    if (cmd->command == LdpMgrCommand::MplsC_LDP_Mgr_Label_Release) {
        // A Label Release relayed in by the LDP manager. The reference's arm
        // (mpls/mpls_lsp_mgr.pr.c:370-399 -- this entry cited `:1370-1393`, which is a thousand
        // lines off and lands in the trace printer) branches on `last_operational_node`:
        //
        //   * false -- the LSP is still up beyond this node -- switch the session to the
        //     downstream neighbour, free the resources the label held, and send a FURTHER Label
        //     Release downstream unless this node is the egress LER, then leave with
        //     LDP_RELEASE_TRUE;
        //   * true -- the downstream node is down -- close the manager with LDP_INTERNAL_ERROR
        //     and send nothing.
        //
        // Ours set the transition and sent nothing in either case, so tearing an n-hop CR-LSP from
        // the head put ONE Label Release on the wire instead of n-1, and every hop past the second
        // kept its label, its ILM entry and its reserved bandwidth for the rest of the run.
        if (cmd->last_operational_node) {
            transition_ = LDP_INTERNAL_ERROR;
            return;
        }
        if (!egress_) ldp_release_send();
        transition_ = LDP_RELEASE_TRUE;
    }
}

bool MplsLspMgr::cond_ldp_mapping() { return transition_ == LDP_MAPPING_TRUE && !cond_error(); }
bool MplsLspMgr::cond_error() { return transition_ == LDP_INTERNAL_ERROR; }
bool MplsLspMgr::cond_ldp_request_1() {
    return info_.ldp_request == MPLSC_NON_EGRESS_ROUTER_REQUEST && !cond_error();
}
bool MplsLspMgr::cond_ldp_request_2() {
    return info_.ldp_request == MPLSC_EGRESS_ROUTER_REQUEST && !cond_error();
}
bool MplsLspMgr::cond_label_release() { return transition_ == LDP_RELEASE_TRUE || cond_error(); }
bool MplsLspMgr::cond_never() { return false; }
void MplsLspMgr::act_default() { transition_ = LDP_DEFAULT_TRANSITION; }

void MplsLspMgr::ldp_request_send() {
    LdpShared* s = info_.shared;
    if (s == nullptr || s->pdu_fmt == nullptr || s->nd == nullptr) return;
    HelloAdjacency* next = s->adjacencies.find_by_iface(info_.downstream_iface);
    if (next == nullptr) return;
    const std::int32_t out_iface = next->local_ldp_identifier.label_space_id;
    // MPLS must be enabled on the outgoing interface, else no request is sent at all.
    if (!s->nd->mpls_enabled_on(out_iface)) return;
    packet::Packet pk = ldp_packet_create(module().network().packet_ids(module().partition()), module().now(),
                                          s->pdu_fmt, LdpMessageType::MplsC_Ldp_Label_Request,
                                          MPLSC_LDP_TYPE_CR_LDP, &next->local_ldp_identifier,
                                          s->next_message_id());
    LdpPdu pdu;
    pdu.lsp_id = info_.lsp_id;
    pdu.fec = TlvFec{info_.advertised_fecs};
    pdu.er = info_.explicit_route;
    (void)ldp_pdu_set(pk, pdu, LdpMessageType::MplsC_Ldp_Label_Request, true);
    s->count_sent(LdpMessageType::MplsC_Ldp_Label_Request);
    trace_print(lsp_trace::request_sent);
    (void)send_pdu(*s, out_iface, std::move(pk));
}

void MplsLspMgr::ldp_mapping_send() {
    LdpShared* s = info_.shared;
    if (s == nullptr || s->nd == nullptr) return;
    NodeData& nd = *s->nd;

    // The interface the label is allocated on: the one the request arrived on.
    const std::int32_t in_iface = info_.upstream_iface;
    LabelSpace& ls = nd.spaces.handle_get(in_iface >= 0 ? in_iface : 0);
    const std::string& fec = info_.advertised_fecs.empty() ? std::string{} : info_.advertised_fecs.front();

    if (egress_) {
        // The egress advertises label 3 upstream and allocates nothing: that single line is the
        // whole penultimate-hop-popping mechanism (spec 10.4).
        incoming_label_ = MPLSC_NULL_LABEL;
    } else if (info_.from_core_lsr) {
        // A transit LSR: allocate a label, build the NHLFE and the ILM entry.
        incoming_label_ = ls.allocate_new_label();
        const bool php = info_.downstream_label == MPLSC_NULL_LABEL;
        Nhlfe nhlfe;
        nhlfe.outgoing_label = info_.downstream_label;
        nhlfe.outgoing_interface = info_.downstream_iface;
        nhlfe.label_operation =
            php ? LabelOperation::Label_Operation_Pop : LabelOperation::Label_Operation_Swap;
        nhlfe.lsp_name = info_.lsp_id.lsp_name;
        nhlfe.lsp_objid = info_.lsp_id.lsp_objid;
        nhlfe.lsp_type = MplsC_Lsp_Type_Dyn_Elsp;  // CR-LDP never produces a dynamic L-LSP
        nhlfe.bw = info_.bandwidth;
        nhlfe.next_hop_address = info_.lsp_id.next_hop_addr;
        const std::int32_t index = ls.nhlfe_add(nhlfe);
        // The six object statistics a DYNAMIC NHLFE carries are registered when it is
        // created, which is what `mpls_support_nhlfe_create` does when the LSP objid is
        // valid (`mpls/mpls_lib_support.ex.c:915-931`). Until finding M3 nothing in `src/`
        // called this at all, so `LSP.Utilization` had no handle and no write site.
        if (info_.lsp_id.lsp_objid != process::kInvalidObjId) {
            nd.lsp_stats.ensure(info_.lsp_id.lsp_objid, LspStatTable::kp_object_registrar());
        }
        NhlfeInfo binding;
        binding.nhlfe_index = index;
        binding.weight = info_.weight;
        binding.original_weight = info_.weight;
        binding.lsp_name = info_.lsp_id.lsp_name;
        binding.lsp_objid = info_.lsp_id.lsp_objid;
        // The penultimate hop binds NO FEC, because the packet leaves the domain there.
        std::vector<std::string> fecs;
        if (!php && !fec.empty()) fecs.push_back(fec);
        ls.bind_nhlfe_to_label(incoming_label_, binding, fecs);
    } else {
        // The ingress LER: build the push NHLFE and the FTN entries, and send nothing upstream.
        Nhlfe nhlfe;
        nhlfe.outgoing_label = info_.downstream_label;
        nhlfe.outgoing_interface = info_.downstream_iface;
        nhlfe.label_operation = info_.downstream_label == MPLSC_NULL_LABEL
                                    ? LabelOperation::Label_Operation_Pop
                                    : LabelOperation::Label_Operation_Push;
        nhlfe.lsp_name = info_.lsp_id.lsp_name;
        nhlfe.lsp_objid = info_.lsp_id.lsp_objid;
        nhlfe.lsp_type = MplsC_Lsp_Type_Dyn_Elsp;
        nhlfe.bw = info_.bandwidth;
        if (HelloAdjacency* down = s->adjacencies.find_by_iface(info_.downstream_iface)) {
            if (const LdpLink* l = s->link_of_iface(down->iface_index)) nhlfe.next_hop_address = l->peer_addr;
        }
        LabelSpace& out_ls = nd.spaces.handle_get(0);
        const std::int32_t index = out_ls.nhlfe_add(nhlfe);
        // The six object statistics a DYNAMIC NHLFE carries are registered when it is
        // created, which is what `mpls_support_nhlfe_create` does when the LSP objid is
        // valid (`mpls/mpls_lib_support.ex.c:915-931`). Until finding M3 nothing in `src/`
        // called this at all, so `LSP.Utilization` had no handle and no write site.
        if (info_.lsp_id.lsp_objid != process::kInvalidObjId) {
            nd.lsp_stats.ensure(info_.lsp_id.lsp_objid, LspStatTable::kp_object_registrar());
        }
        if (nd.paths != nullptr) {
            if (const PathObject* p = nd.paths->by_name(info_.lsp_id.lsp_name)) {
                // The trunk the binding names; see finding M14.
                const TrafficTrunk* trunk = nd.bound_trunk(p->binding);
                ftn_build(nd.spaces, p->binding, index, nd.lsp_weight(p->objid, p->attrs.weight), p->objid,
                          p->lsp_name, trunk != nullptr ? std::optional<TrafficTrunk>(*trunk) : std::nullopt,
                          module().now());
            }
        }
        return;
    }

    // Send the mapping to the upstream neighbour.
    HelloAdjacency* up = s->adjacencies.find_by_iface(in_iface);
    if (up == nullptr || s->pdu_fmt == nullptr) return;
    packet::Packet pk = ldp_packet_create(module().network().packet_ids(module().partition()), module().now(),
                                          s->pdu_fmt, LdpMessageType::MplsC_Ldp_Label_Mapping,
                                          MPLSC_LDP_TYPE_CR_LDP, &up->local_ldp_identifier,
                                          s->next_message_id());
    LdpPdu pdu;
    pdu.fec = TlvFec{info_.advertised_fecs};
    pdu.label = incoming_label_;
    LspIdentifier opt = info_.lsp_id;
    // The upstream hop learns the next hop from the mapping's optional parameters.
    if (const LdpLink* l = s->link_of_iface(in_iface)) opt.next_hop_addr = l->local_addr;
    pdu.opt_lsp_id = opt;
    (void)ldp_pdu_set(pk, pdu, LdpMessageType::MplsC_Ldp_Label_Mapping, true);
    s->count_sent(LdpMessageType::MplsC_Ldp_Label_Mapping);
    trace_print(lsp_trace::mapping_sent);
    (void)send_pdu(*s, in_iface, std::move(pk));
}

void MplsLspMgr::ldp_release_send() {
    LdpShared* s = info_.shared;
    if (s == nullptr || s->pdu_fmt == nullptr) return;
    HelloAdjacency* down = s->adjacencies.find_by_iface(info_.downstream_iface);
    if (down == nullptr) return;
    packet::Packet pk = ldp_packet_create(module().network().packet_ids(module().partition()), module().now(),
                                          s->pdu_fmt, LdpMessageType::MplsC_Ldp_Label_Release,
                                          MPLSC_LDP_TYPE_CR_LDP, &down->local_ldp_identifier,
                                          s->next_message_id());
    LdpPdu pdu;
    pdu.fec = TlvFec{info_.advertised_fecs};
    pdu.released_label = info_.downstream_label;
    pdu.opt_lsp_id = info_.lsp_id;
    (void)ldp_pdu_set(pk, pdu, LdpMessageType::MplsC_Ldp_Label_Release, true);
    s->count_sent(LdpMessageType::MplsC_Ldp_Label_Release);
    trace_print(lsp_trace::release_sent);
    (void)send_pdu(*s, info_.downstream_iface, std::move(pk));
}

void MplsLspMgr::notification_send(StatusCode code) {
    LdpShared* s = info_.shared;
    if (s == nullptr || s->pdu_fmt == nullptr) return;
    HelloAdjacency* up = s->adjacencies.find_by_iface(info_.upstream_iface);
    if (up == nullptr) return;
    packet::Packet pk = ldp_packet_create(module().network().packet_ids(module().partition()), module().now(),
                                          s->pdu_fmt, LdpMessageType::MplsC_Ldp_Notification,
                                          MPLSC_LDP_TYPE_CR_LDP, &up->local_ldp_identifier,
                                          s->next_message_id());
    LdpPdu pdu;
    TlvStatus status;
    status.U = 0;
    status.Status_Data = code;
    if (status_code_is_forwarded(code)) {
        status.F = 1;
        status.Error_Bit = 1;
        status.Message_Id = 0;
        status.Message_Type = 0;
        pdu.opt_lsp_id = info_.lsp_id;
    }
    pdu.status = status;
    (void)ldp_pdu_set(pk, pdu, LdpMessageType::MplsC_Ldp_Notification, true);
    s->count_sent(LdpMessageType::MplsC_Ldp_Notification);
    (void)send_pdu(*s, info_.upstream_iface, std::move(pk));
}

bool MplsLspMgr::resource_reserve() {
    LdpShared* s = info_.shared;
    if (s == nullptr || s->nd == nullptr) return true;
    if (info_.bandwidth <= 0.0) return true;  // no reservation at all
    if (!s->nd->te.reserve(info_.downstream_iface, info_.bandwidth)) {
        notification_send(StatusCode::MplsC_LDP_Label_Request_Aborted);
        transition_ = LDP_INTERNAL_ERROR;
        return false;
    }
    reserved_ = true;
    return true;
}

void MplsLspMgr::resources_free() {
    LdpShared* s = info_.shared;
    if (s == nullptr || s->nd == nullptr) return;
    if (incoming_label_ != MPLSC_Label_Invalid && incoming_label_ > MPLSC_MAX_RESERVED_LABEL) {
        LabelSpace& ls = s->nd->spaces.handle_get(info_.upstream_iface >= 0 ? info_.upstream_iface : 0);
        ls.label_free(incoming_label_);
        trace_print(lsp_trace::label_released);
    }
    if (reserved_ && info_.bandwidth > 0.0) {
        s->nd->te.free(info_.downstream_iface, info_.bandwidth);
        reserved_ = false;
    }
}

void MplsLspMgr::trace_print(std::string_view what) {
    if (!op_prg_odb_ltrace_active(trace::mpls_lsp)) return;
    (void)op_prg_odb_print_minor(std::format("{} {}", info_.lsp_id.lsp_name, what));
}

// ==============================================================================================
// mpls_ldp_topo
// ==============================================================================================
const process::FsmDef& MplsLdpTopo::fsm() const {
    static const process::FsmDef def = [] {
        process::FsmDef d;
        d.model = std::string(model::mpls_ldp_topo);
        d.initial = "Init";
        d.states = {
            {"Init", true, "Init", "", "subscribe to IP route redistribution"},
            {"idle", false, "", "idle", "the three events"},
        };
        // There is NO default arc out of `idle`: an event that matches none of the three is a
        // modelling error in the reference FSM semantics, and our engine reproduces that.
        d.transitions = {
            {"Init", "idle", "default", "", "tr_0"},
            {"idle", "idle", "MESSAGE_RCVD", "packet_process", "tr_1"},
            {"idle", "idle", "REDISTRIBUTION", "label_refresh", "tr_2"},
            {"idle", "idle", "ADJACENCY_UP", "queued_send", "tr_3"},
        };
        d.doc = "Plain LDP for labels derived from the routing table.";
        return d;
    }();
    return def;
}

void MplsLdpTopo::bind(process::Binder& b) {
    b.exec("Init", &MplsLdpTopo::init_enter);
    b.exec("idle", &MplsLdpTopo::idle_exit);
    b.cond("MESSAGE_RCVD", &MplsLdpTopo::cond_message_rcvd);
    b.cond("REDISTRIBUTION", &MplsLdpTopo::cond_redistribution);
    b.cond("ADJACENCY_UP", &MplsLdpTopo::cond_adjacency_up);
    b.exec("packet_process", &MplsLdpTopo::act_packet_process);
    b.exec("label_refresh", &MplsLdpTopo::act_label_refresh);
    b.exec("queued_send", &MplsLdpTopo::act_queued_send);
}

void MplsLdpTopo::init_enter() {
    if (const auto* info = static_cast<const LdpTopoInfo*>(argmem())) info_ = *info;
    const std::int32_t limit = info_.shared != nullptr && info_.shared->setup != nullptr
                                   ? info_.shared->setup->mpls_ldp_log_limit
                                   : 0;
    config_log_.open(kMplsConfigLog, limit);
    signaling_log_.open(kMplsSignalingLog, limit);
    // Subscribe to IP route redistribution: every change of the forwarding table is what tells
    // topology LDP about a FEC, which is why it needs no Label Withdraw (spec 11.8).
    ip::RouteApi api = ip::RouteApi::attach(module().node());
    if (api.attached()) {
        (void)api.register_routing_process(
            ip::RouteProto::Ldp, 0,
            {ip::RouteProto::DirectlyConnected, ip::RouteProto::Static, ip::RouteProto::Ospf,
             ip::RouteProto::Rip, ip::RouteProto::Bgp, ip::RouteProto::Isis, ip::RouteProto::Eigrp});
    }
}

void MplsLdpTopo::idle_exit() {
    // How the process was invoked decides where the event comes from. Our engine's
    // InvokeMode::Direct is op_pro_invoke, i.e. the reference model's "indirect/invoke" case, in
    // which the event is the parent's argument block rather than an interrupt of our own.
    indirect_ = invoke_mode() == process::InvokeMode::Direct;
    ev_ = LdpTopoEventArg{};
    if (indirect_) {
        if (const auto* arg = static_cast<const LdpTopoEventArg*>(argmem())) ev_ = *arg;
    }
}

bool MplsLdpTopo::cond_message_rcvd() {
    return indirect_ && ev_.ev_type != LdpTopoEvent::MplsC_LDP_Topo_Ev_None &&
           ev_.ev_type != LdpTopoEvent::MplsC_LDP_Topo_Ev_Adjacency_Up;
}

bool MplsLdpTopo::cond_redistribution() {
    const process::Interrupt& in = intrpt();
    return in.type == process::IntrptType::Process && in.code == ip::kCodeRedistribute;
}

bool MplsLdpTopo::cond_adjacency_up() {
    return indirect_ && ev_.ev_type == LdpTopoEvent::MplsC_LDP_Topo_Ev_Adjacency_Up;
}

void MplsLdpTopo::act_packet_process() {
    if (ev_.incoming_packet == nullptr || !ev_.incoming_packet->valid() || ev_.local_adj == nullptr) return;
    auto type = ldp_message_type(*ev_.incoming_packet);
    if (!type) return;
    switch (*type) {
        case LdpMessageType::MplsC_Ldp_Label_Request:
            label_request_packet_process(*ev_.incoming_packet, *ev_.local_adj);
            break;
        case LdpMessageType::MplsC_Ldp_Label_Mapping:
            label_mapping_packet_process(*ev_.incoming_packet, *ev_.local_adj);
            break;
        default:
            // Label Withdraw and the other messages are deliberately not modelled: the
            // redistribution interrupt already tells LDP about every change, so the model's LDP
            // converges faster than real LDP (spec 11.8, 23 item 12).
            break;
    }
}

void MplsLdpTopo::act_label_refresh() {
    LdpShared* s = info_.shared;
    if (s == nullptr || s->nd == nullptr) return;
    NodeData& nd = *s->nd;
    ip::RedistInfo* info = ip::RouteApi::redist_info_of_current_interrupt();
    if (info == nullptr) return;
    // Topology-driven LDP only works with a global label space; a per-interface one produces a
    // log message and no bindings at all (spec 11.4, 23 item 16).
    if (!nd.spaces.global()) {
        if (config_log_.would_write()) (void)per_iface_label_space_not_supported_log_write(config_log_);
        ip::Fib::redist_info_destroy(info);
        return;
    }
    LabelSpace& ls = nd.spaces.handle_get(0);
    const netaddr::Ipv4Address dest = info->rte_table_entry.prefix.network();
    const std::string fec = fec_from_ip_dest(dest);
    ip::RouteApi api = ip::RouteApi::attach(module().node());
    const bool local_network = api.attached() && api.interfaces().containing(dest) != ip::kIfaceInvalid;

    switch (info->redist_type) {
        case ip::RedistAction::Withdraw: {
            // Release what the binding owned: the FEC's own label goes back on the free list and
            // every NHLFE record it held is marked reusable. Clearing the binding list alone left
            // the record and its label behind, so one prefix flapping N times left N dead NHLFEs
            // in the node's label space for the rest of the run (spec 11.8).
            (void)ls.ftn_entry_release(fec);
            if (api.attached()) (void)api.fib().ldp_bind_clear(info->rte_table_entry.prefix, fec);
            break;
        }
        case ip::RedistAction::Add:
            // A node's own local networks get no label binding, so a label request for a local
            // prefix is answered with the null label and the upstream hop pops. (The reference
            // does not return here: it sets `vpn_flm_entry_needed` and takes
            // `mpls_ldp_redist_dest_add`'s VPN arm, which installs an FLM entry bound to one
            // null-label NHLFE so that a VPN over a one-hop MPLS domain still finds the next hop
            // and the outgoing interface -- `mpls/mpls_ldp_topo.pr.c:976-992`, :508-560. There is
            // no VPN in this tree, so the arm has no caller and is not ported.)
            if (local_network) break;
            redist_dest_add(ls, fec, info->rte_table_entry);
            break;
        case ip::RedistAction::Update:
            if (local_network) break;
            redist_dest_update(ls, fec, info->rte_table_entry);
            break;
        case ip::RedistAction::UpdateDirect:
            // No FEC for a directly connected route.
            break;
    }
    ip::Fib::redist_info_destroy(info);
}

// Adapted from the reference's `mpls_ldp_redist_dest_add`, the ordinary (non-VPN) arm,
// `mpls/mpls_ldp_topo.pr.c:562-586`. The FEC is new to this label space by construction -- a
// destination being ADDED cannot already have an active FEC-to-label mapping, and a withdrawal
// clears the one it had -- so there is no "already there" test.
void MplsLdpTopo::redist_dest_add(LabelSpace& ls, const std::string& fec, const ip::RouteEntry& route) {
    // Get a new label to use in the FLM; as a side effect a new ILM entry is created. This is the
    // step whose absence was finding M4: ours sent the Label Requests and allocated nothing, so a
    // plain-LDP transit LSR had an empty ILM for every IGP prefix and a labelled packet for an
    // LDP-learned FEC found no incoming-label mapping at all.
    const std::int32_t in_label = ls.allocate_new_label();
    // Bind the FEC to the label. The reference's `mpls_new_fec_allocate` (:506) then
    // `mpls_label_to_fec_bind` (:574) write the two halves separately; our FLM entry is created
    // by the first bind that names the FEC, and both `bind_nhlfe_to_fec` and
    // `bind_nhlfe_to_label` below carry the other half's key, so the pair is established as each
    // NHLFE goes in. An entry with no next hop at all still has to exist and still has to carry
    // the label, because that is what a Label Request for this FEC is answered from.
    LabelInfo& entry = ls.ftn()[fec];
    entry.label = in_label;
    entry.fec = fec;
    if (LabelInfo* ilm = ls.ilm_entry(in_label)) ilm->fec = fec;
    nhlfes_for_next_hops_create(ls, fec, in_label, route);
}

// `mpls_ldp_redist_dest_update`, `mpls/mpls_ldp_topo.pr.c:592-724`. Every NHLFE the FEC held is
// thrown away and one is built per next hop of the route as it now stands, under the SAME
// incoming label: the label belongs to the FEC and an update does not change the FEC. A FEC the
// node does not have is not created here -- the reference's `else` arm is a comment and no code
// (:715-721) -- because an update is by definition about a route that was already redistributed.
void MplsLdpTopo::redist_dest_update(LabelSpace& ls, const std::string& fec, const ip::RouteEntry& route) {
    LabelInfo* entry = ls.ftn_entry(fec);
    if (entry == nullptr) return;
    const std::int32_t in_label = entry->label;
    // Cancel the queued Label Requests of the NHLFEs being thrown away: there is no point asking
    // a neighbour for a label on behalf of a stale NHLFE (`mpls_ldp_queued_request_remove`,
    // :693). A new request is formed below for every hop that survives, on a possibly different
    // interface.
    LdpShared* s = info_.shared;
    if (s != nullptr) {
        for (auto& [key, queue] : s->pending_requests) {
            std::erase_if(queue, [&fec](const PendingRequest& r) {
                return r.fecs.size() == 1 && r.fecs.front() == fec;
            });
        }
    }
    // The NHLFE records go and so does the ILM entry's binding list, but the FEC's own incoming
    // label does NOT go back on the free list: the reference frees the binding's NHLFE LIST
    // (`:708`) but keeps the binding itself and rebuilds under `fec_binding_ptr->label`
    // (`:712-713`), and recycling it would hand
    // the same label to the next FEC that asks while this FEC is still using it.
    (void)ls.ftn_entry_release(fec, /*recycle_label=*/false);
    LabelInfo& fresh = ls.ftn()[fec];
    fresh.label = in_label;
    fresh.fec = fec;
    nhlfes_for_next_hops_create(ls, fec, in_label, route);
}

// `mpls_ldp_nhlfes_for_next_hops_create`, `mpls/mpls_ldp_topo.pr.c:442-477`: one NHLFE per equal-
// cost next hop, in the route's own hop order.
void MplsLdpTopo::nhlfes_for_next_hops_create(LabelSpace& ls, const std::string& fec, std::int32_t in_label,
                                              const ip::RouteEntry& route) {
    for (const ip::NextHop& h : route.hops) one_nhlfe_per_next_hop_create(ls, fec, in_label, h);
}

// `mpls_ldp_one_nhlfe_per_next_hop_create`, `mpls/mpls_ldp_topo.pr.c:219-440`.
void MplsLdpTopo::one_nhlfe_per_next_hop_create(LabelSpace& ls, const std::string& fec, std::int32_t in_label,
                                                const ip::NextHop& hop) {
    LdpShared* s = info_.shared;
    if (s == nullptr || s->nd == nullptr) return;
    // The outgoing interface is the next hop's own. `ldp_bound_iface` is where our FIB parks the
    // real index once this very path has marked the hop (`ip::kIfaceLdpBind`), so a refresh of an
    // already-bound prefix finds its interface again instead of skipping the hop.
    //
    // The reference's first guard -- skip a next hop whose interface index is
    // `IPC_INTF_TBL_INDEX_LSP`, i.e. one that is already an IGP shortcut over a user-defined LSP,
    // so that LDP does not over-ride it with an LSP of its own (:245-264) -- has nothing to test
    // here: our interface table has no LSP pseudo-index, because an LSP next hop is not installed
    // into the FIB at all in this tree. Recorded rather than faked.
    const std::int32_t out_iface = hop.port.iface >= 0 ? hop.port.iface : hop.ldp_bound_iface;
    if (out_iface < 0) return;
    // No label is issued to a next hop that is not on one of our own networks (:266-288). The
    // reference's trace message says "destination is local", which is the message of the arm it
    // is NOT in; the test is `ip_rte_dest_local_network(next hop) == FALSE`, and its comment --
    // "we do not want to issue labels for remote next hops" -- is what the code does.
    ip::RouteApi api = ip::RouteApi::attach(module().node());
    if (api.attached() && api.interfaces().containing(hop.addr) == ip::kIfaceInvalid) return;
    // And none on an interface with LDP switched off (:290-305).
    if (!s->nd->ldp_enabled_on(out_iface)) return;

    Nhlfe n;
    n.next_hop_address = hop.addr;
    n.outgoing_interface = out_iface;
    // Swap, always. Which operation actually happens is decided per packet by whether the NHLFE
    // was reached from a FEC (ingress) or from an incoming label (transit), and for topology LDP
    // one NHLFE plays both roles; the reference's own comment calls the field a CR-LDP legacy
    // (:316-325).
    n.label_operation = LabelOperation::Label_Operation_Swap;
    n.lsp_objid = process::kInvalidObjId;
    // Until the downstream node answers, an ILM lookup on the local label yields the null label,
    // which forces the labelled packet out of the MPLS plane (:327-337).
    n.outgoing_label = MPLSC_NULL_LABEL;
    n.lsp_dest_address = netaddr::Ipv4Address::parse(fec).value_or(netaddr::Ipv4Address{});
    n.lsp_status = true;
    n.ref_count = 0;
    n.lsp_type = MplsC_Lsp_Type_Dyn_Elsp;
    const std::int32_t index = ls.nhlfe_add(n);

    NhlfeInfo binding;
    binding.nhlfe_index = index;
    binding.weight = 1.0;
    binding.original_weight = 1.0;
    // Into BOTH tables: the ILM, so a labelled packet arriving with our own incoming label finds
    // it (:371), and the FLM, so an unlabelled packet for the FEC finds it (:374).
    ls.bind_nhlfe_to_label(in_label, binding, {fec});
    ls.bind_nhlfe_to_fec(fec, binding, in_label);

    // Only now is the Label Request sent, or queued until the adjacency comes up (:376-436).
    HelloAdjacency* adj = s->adjacencies.find_by_iface(out_iface);
    if (adj != nullptr && adj->session_up) {
        label_request_send(*adj, out_iface, {fec});
        return;
    }
    // The queue key is the one `act_queued_send` looks the queue up by when the adjacency comes
    // up: the DOWNSTREAM NODE's name and the interface, which is the reference's own
    // "<next hop tpal name>-<iface index>" (:388-391). With no adjacency yet there is no remote
    // LDP identifier to read it from, so it comes from the link the interface faces.
    std::string peer;
    if (adj != nullptr) {
        peer = adj->remote_ldp_identifier.router_name;
    } else if (const LdpLink* l = s->link_of_iface(out_iface)) {
        peer = l->peer_name;
    }
    const std::string key = AdjacencyTable::node_and_iface_key(peer, out_iface);
    s->pending_requests[key].push_back(PendingRequest{0, {fec}});
}

void MplsLdpTopo::act_queued_send() {
    LdpShared* s = info_.shared;
    if (s == nullptr || ev_.local_adj == nullptr) return;
    const std::string key = AdjacencyTable::node_and_iface_key(ev_.local_adj->remote_ldp_identifier.router_name,
                                                               ev_.local_adj->iface_index);
    auto it = s->pending_requests.find(key);
    if (it == s->pending_requests.end()) return;
    // The queue is drained from the TAIL, i.e. last in first out, because that order decides the
    // order of the label requests on the wire (spec 11.5).
    while (!it->second.empty()) {
        const PendingRequest req = it->second.back();
        it->second.pop_back();
        label_request_send(*ev_.local_adj, ev_.local_adj->iface_index, req.fecs);
    }
    s->pending_requests.erase(it);
}

void MplsLdpTopo::label_request_send(HelloAdjacency& adj, std::int32_t out_iface,
                                     const std::vector<std::string>& fecs) {
    LdpShared* s = info_.shared;
    if (s == nullptr || s->nd == nullptr || s->pdu_fmt == nullptr) return;
    if (!s->nd->mpls_enabled_on(out_iface)) return;
    packet::Packet pk = ldp_packet_create(module().network().packet_ids(module().partition()), module().now(),
                                          s->pdu_fmt, LdpMessageType::MplsC_Ldp_Label_Request, MPLSC_LDP_TYPE_LDP,
                                          &adj.local_ldp_identifier, s->next_message_id());
    LdpPdu pdu;
    pdu.fec = TlvFec{fecs};
    // No optional parameters: a Hop Count TLV would go here if loop avoidance were implemented.
    (void)ldp_pdu_set(pk, pdu, LdpMessageType::MplsC_Ldp_Label_Request, false);
    s->count_sent(LdpMessageType::MplsC_Ldp_Label_Request);
    (void)send_pdu(*s, out_iface, std::move(pk));
}

void MplsLdpTopo::label_request_packet_process(packet::Packet& pk, HelloAdjacency& adj) {
    LdpShared* s = info_.shared;
    if (s == nullptr || s->nd == nullptr || s->pdu_fmt == nullptr) return;
    // LDP disabled on the arrival interface: drop, no answer at all.
    if (!s->nd->ldp_enabled_on(adj.iface_index)) return;
    const LdpPdu pdu = ldp_pdu_get(pk);
    if (!pdu.fec || pdu.fec->fecs.empty()) return;
    const std::string& fec = pdu.fec->fecs.front();
    LabelSpace& ls = s->nd->spaces.handle_get(adj.local_ldp_identifier.label_space_id);
    // The default answer is label 3: a request for an unknown FEC is answered with it, not with
    // a No-Route notification, and a FEC is never created because a neighbour asked about it.
    std::int32_t reply_label = MPLSC_NULL_LABEL;
    if (const LabelInfo* binding = ls.ftn_entry(fec)) {
        if (!binding->nhlfes.empty()) reply_label = binding->label;
    }
    packet::Packet reply = ldp_packet_create(module().network().packet_ids(module().partition()), module().now(),
                                             s->pdu_fmt, LdpMessageType::MplsC_Ldp_Label_Mapping,
                                             MPLSC_LDP_TYPE_LDP, &adj.local_ldp_identifier,
                                             s->next_message_id());
    LdpPdu out;
    out.fec = TlvFec{{fec}};
    out.label = reply_label;
    (void)ldp_pdu_set(reply, out, LdpMessageType::MplsC_Ldp_Label_Mapping, false);
    s->count_sent(LdpMessageType::MplsC_Ldp_Label_Mapping);
    (void)send_pdu(*s, adj.iface_index, std::move(reply));
}

void MplsLdpTopo::label_mapping_packet_process(packet::Packet& pk, HelloAdjacency& adj) {
    LdpShared* s = info_.shared;
    if (s == nullptr || s->nd == nullptr) return;
    const LdpPdu pdu = ldp_pdu_get(pk);
    if (!pdu.fec || pdu.fec->fecs.empty() || !pdu.label) return;
    const std::string& fec = pdu.fec->fecs.front();
    const std::int32_t new_label = *pdu.label;
    LabelSpace& ls = s->nd->spaces.handle_get(adj.local_ldp_identifier.label_space_id);
    // Among the FEC's NHLFEs, the one whose outgoing interface is the one this mapping arrived
    // on, and NULL when there is none (`mpls_nhlfe_from_intf_fec_find`,
    // `mpls/mpls_lib_support.ex.c:450-495`, called at `mpls/mpls_ldp_topo.pr.c:1398`). Finding
    // M20: ours took `nhlfes.back()` whatever interface it faced, so with two equal-cost next
    // hops for one prefix both downstream labels landed in the last-added record and one LSP
    // carried the other's outgoing label.
    Nhlfe* nhlfe = ls.nhlfe_from_intf_fec_find(adj.iface_index, fec);
    // No NHLFE is created in response to a mapping. The reference's handler assigns the outgoing
    // label inside `if (nhlfe_ptr != OPC_NIL)` and has no `else` anywhere in the function
    // (`:1402-1405`): the only channel through which a FEC is created on a node is a
    // redistribution interrupt from the forwarding table. Ours built a fresh NHLFE and FTN
    // binding here, so an unsolicited or late mapping for an unknown FEC silently materialised an
    // FTN entry -- with `bind_nhlfe_to_fec`'s default label of -1 in it, which is finding M5's
    // -1 on the wire.
    if (nhlfe != nullptr) nhlfe->outgoing_label = new_label;
    if (new_label == MPLSC_NULL_LABEL) {
        // **Our guard, deliberately not the reference's.** At `:1407-1412` the reference assigns
        // `nhlfe_ptr->label_operation` OUTSIDE the nil guard above it, so a mapping carrying the
        // null label for a FEC with no NHLFE on the arrival interface dereferences nil. That is a
        // defect in the reference and must not be ported: here the reference is the authority on
        // intent and not on code (register entry M20).
        if (nhlfe != nullptr) nhlfe->label_operation = LabelOperation::Label_Operation_Pop;
        // The marking is NOT done when the label is null, so a penultimate-hop FEC keeps plain
        // IP forwarding (spec 11.7).
        return;
    }
    if (nhlfe != nullptr) nhlfe->label_operation = LabelOperation::Label_Operation_Push;
    // What follows is reached whether or not an NHLFE was found: the reference's `else` arm
    // (`:1413-1465`) never dereferences `nhlfe_ptr`, and marking the IP next hop is the only
    // thing in it.
    // The hand-off to the data plane: mark the IP next hop that leaves through this interface and
    // park the FEC name beside it, which is how IP later knows to invoke MPLS.
    ip::RouteApi api = ip::RouteApi::attach(module().node());
    if (!api.attached()) return;
    auto prefix = netaddr::Ipv4Prefix::make(netaddr::Ipv4Address::parse(fec).value_or(netaddr::Ipv4Address{}), 32);
    if (!prefix) return;
    // The FEC's address is looked up in the real forwarding table, which means the table's own
    // longest-prefix match. Walking `routes()` and stopping at the first prefix that CONTAINS the
    // address picks the least specific one, because that list is in (network, length) order: an
    // aggregate would swallow the LSP of a more specific prefix, or -- when the aggregate leaves
    // by another interface -- the bind would silently fail and the right prefix never be tried
    // (spec 11.7).
    const ip::RouteEntry* e = api.fib().match(prefix->network());
    if (e == nullptr) {
        if (signaling_log_.would_write()) {
            (void)no_route_found(signaling_log_, s->nd->node_name, fec, "");
        }
        return;
    }
    if (!api.fib().ldp_bind_set(e->prefix, adj.iface_index, fec)) {
        // The matched route has no hop leaving by the interface the mapping came back on, so
        // there is nothing to mark and the FEC stays on plain IP forwarding.
        if (signaling_log_.would_write()) {
            (void)no_route_found(signaling_log_, s->nd->node_name, fec, "");
        }
    }
}

}  // namespace netlab::mpls
