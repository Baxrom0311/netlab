// `rsvp`, the RSVP-TE process (spec-mpls.md sections 13, 15 and 16).
//
// Three states; all the work happens on self-loops out of `idle`, and LSP setup is driven by
// scheduled calls rather than by an FSM arc, exactly as the reference model drives it.
#include <algorithm>
#include <format>

#include "netlab/ip/routing_api.hpp"
#include "netlab/mpls/attributes.hpp"
#include "netlab/mpls/log.hpp"
#include "netlab/mpls/processes.hpp"

namespace netlab::mpls {

std::vector<std::pair<std::string, double>> decode_dynamic_lsps(std::string_view encoded);

using namespace netlab::process::kp;
namespace r = netlab::mpls::rsvp;

const process::FsmDef& Rsvp::fsm() const {
    static const process::FsmDef def = [] {
        process::FsmDef d;
        d.model = std::string(model::rsvp);
        d.initial = "init1";
        // Spec 18.5 `RSVP Protocol Parameters`, plus this port's own `rsvp jitter` and
        // `rsvp sim efficiency`.
        d.attributes = attr::rsvp_attribute_defs();
        d.states = {
            {"init1", true, "init1", "", "state variables and the registry record"},
            {"init2", false, "", "init2_exit", "wait for the IP or MPLS notification"},
            {"idle", false, "", "idle", "every event is a self-loop out of here"},
        };
        // The nine `idle` conditions are evaluated in exactly this order and there is no default
        // arc, so an event matching none of them is an engine-level error (spec 13.1).
        d.transitions = {
            {"init1", "init2", "default", "", "tr_0"},
            {"init2", "idle", "IP_OR_MPLS_NOTIF", "", "tr_1"},
            {"init2", "init2", "default", "", "tr_2"},
            {"idle", "idle", "PATH", "process_path_msg", "tr_3"},
            {"idle", "idle", "RESV", "process_resv_msg", "tr_4"},
            {"idle", "idle", "WAIT", "", "tr_5"},
            {"idle", "idle", "SEND_LABEL", "send_label", "tr_6"},
            {"idle", "idle", "FAIL_REC", "lsp_fail_rec", "tr_7"},
            {"idle", "idle", "REFRESH", "send_refresh_msg", "tr_8"},
            {"idle", "idle", "ERR_CONFIRM", "process_err_con_msg", "tr_9"},
            {"idle", "idle", "SENDER", "sender_start_session", "tr_10"},
            {"idle", "idle", "TEAR", "process_tear_msg", "tr_11"},
        };
        d.intrpts.begsim = true;
        d.intrpts.failure = process::FailMode::NetworkWide;
        d.intrpts.recovery = process::FailMode::NetworkWide;
        d.doc = "RSVP and RSVP-TE: path and resv state, admission control, refresh and LSP setup.";
        return d;
    }();
    return def;
}

void Rsvp::bind(process::Binder& b) {
    b.exec("init1", &Rsvp::init1_enter);
    b.exec("init2_exit", &Rsvp::init2_exit);
    b.exec("idle", &Rsvp::idle_exit);
    b.cond("IP_OR_MPLS_NOTIF", &Rsvp::cond_ip_or_mpls_notif);
    b.cond("PATH", &Rsvp::cond_path);
    b.cond("RESV", &Rsvp::cond_resv);
    b.cond("WAIT", &Rsvp::cond_wait);
    b.cond("SEND_LABEL", &Rsvp::cond_send_label);
    b.cond("FAIL_REC", &Rsvp::cond_fail_rec);
    b.cond("REFRESH", &Rsvp::cond_refresh);
    b.cond("ERR_CONFIRM", &Rsvp::cond_err_confirm);
    b.cond("SENDER", &Rsvp::cond_sender);
    b.cond("TEAR", &Rsvp::cond_tear);
    b.exec("process_path_msg", &Rsvp::act_process_path_msg);
    b.exec("process_resv_msg", &Rsvp::act_process_resv_msg);
    b.exec("send_label", &Rsvp::act_send_label);
    b.exec("lsp_fail_rec", &Rsvp::act_lsp_fail_rec);
    b.exec("send_refresh_msg", &Rsvp::act_send_refresh_msg);
    b.exec("process_err_con_msg", &Rsvp::act_process_err_con_msg);
    b.exec("sender_start_session", &Rsvp::act_sender_start_session);
    b.exec("process_tear_msg", &Rsvp::act_process_tear_msg);
}

// ---- 13.5 initialisation ---------------------------------------------------------------------
void Rsvp::init1_enter() {
    setup_ = setup_of(module().objid());
    // Spec 18: this module's own attribute interface, read over its own copy of the setup.
    if (setup_ != nullptr) attr::apply_attribute_overrides(module().objid(), *setup_);
    if (setup_ != nullptr) nd_ = setup_->data;
    rsvp_status_ = false;
    fmt_ = module().network().formats().find(r::kRsvpFormat);
    (void)process::oms::oms_pr_process_register(module().node(), module().objid(), self(), "rsvp");
    (void)process::oms::oms_pr_attr_set(self(), "protocol", std::string("rsvp"));
    (void)process::oms::oms_pr_attr_set(self(), "module id", static_cast<std::int64_t>(module().objid()));
    (void)process::oms::oms_pr_attr_set(self(), "RSVP Status", static_cast<std::int64_t>(0));
}

void Rsvp::sv_init() {
    rsvp_status_ = true;
    if (setup_ == nullptr) return;
    lifetime_multiplier_ = setup_->rsvp_lifetime_multiplier;
    blockade_multiplier_ = setup_->rsvp_blockade_multiplier;
    waiting_time_ = setup_->rsvp_waiting_time;
    refresh_timer_ = setup_->rsvp_refresh_interval;
    // One uniform(0,1) per node at initialisation, drawn at a fixed point in the initialisation
    // order, so every node's refresh phase is decorrelated but constant for the run (RFC 2205
    // section 3.7 jitter, spec 13.5 and 24.5 item 2).
    if (setup_->rsvp_jitter) refresh_timer_ = (0.5 + rng().uniform01()) * setup_->rsvp_refresh_interval;

    for (std::string_view name : stat::rsvp_local_statistics) {
        auto h = op_stat_reg(name, OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
        if (h) stats_[std::string(name)] = *h;
    }
    for (std::string_view name : stat::rsvp_global_statistics) {
        auto h = op_stat_reg(name, OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
        if (h) stats_[std::string(name)] = *h;
    }
    // Only the path-state and resv-state counters are written to 0 at initialisation; the
    // blockade counter is not, so its first sample appears at the first refresh (spec 19.3).
    auto write = [this](std::string_view name, double v) {
        auto it = stats_.find(name);
        if (it != stats_.end()) (void)op_stat_write(it->second, v);
    };
    write(stat::rsvp_path_states, 0);
    write(stat::rsvp_resv_states, 0);

    // One handle for the whole run, so the configured message limit is actually reached.
    signaling_log_.open(kMplsSignalingLog, setup_ != nullptr ? setup_->mpls_ldp_log_limit : 0);

    lsps_exist_ = setup_->lsp_signaling_protocol == MPLSC_LSP_SIGNALING_PROTOCOL_RSVP && nd_ != nullptr &&
                  nd_->paths != nullptr && nd_->paths->any_dynamic();
    ingress_ler_ = false;
}

void Rsvp::refresh_schedule() {
    // The refresh self interrupt is only scheduled when the simulation-efficiency mode is off.
    if (setup_ != nullptr && setup_->rsvp_sim_efficiency) return;
    (void)op_intrpt_schedule_self(module().now() + SimTime::from_seconds(refresh_timer_),
                                  static_cast<int>(r::IntrptCode::RsvpC_State_Refresh));
}

void Rsvp::init2_exit() {
    if (!cond_ip_or_mpls_notif()) return;
    if (rsvp_status_) return;
    // 1..6: register with IP, take the table pointers, finish the state variables and the logs.
    sv_init();
    // 7. Schedule the first refresh.
    refresh_schedule();
}

// ---- 13.2 the transition conditions ----------------------------------------------------------
bool Rsvp::cond_ip_or_mpls_notif() {
    const process::Interrupt& in = intrpt();
    return in.type == process::IntrptType::Remote &&
           (in.code == static_cast<int>(r::IntrptCode::RsvpC_Ip_Notif) ||
            in.code == static_cast<int>(r::IntrptCode::RsvpC_Mpls_Notif));
}

bool Rsvp::cond_path() {
    return intrpt().type == process::IntrptType::Stream && message_type_ == r::MessageType::RsvpC_Path;
}

bool Rsvp::cond_resv() {
    return intrpt().type == process::IntrptType::Stream && message_type_ == r::MessageType::RsvpC_Resv;
}

bool Rsvp::cond_wait() {
    return event_code_ == static_cast<int>(r::IntrptCode::RsvpC_Wait);
}

bool Rsvp::cond_send_label() {
    const process::Interrupt& in = intrpt();
    return in.type == process::IntrptType::Self && in.code == static_cast<int>(r::IntrptCode::RsvpC_Send_Label);
}

bool Rsvp::cond_fail_rec() {
    const process::Interrupt& in = intrpt();
    return in.type == process::IntrptType::Fail || in.type == process::IntrptType::Recover;
}

bool Rsvp::cond_refresh() {
    const process::Interrupt& in = intrpt();
    return in.type == process::IntrptType::Self && in.code == static_cast<int>(r::IntrptCode::RsvpC_State_Refresh);
}

bool Rsvp::cond_err_confirm() {
    if (intrpt().type != process::IntrptType::Stream) return false;
    return message_type_ == r::MessageType::RsvpC_Resv_Error || message_type_ == r::MessageType::RsvpC_Resv_Conf;
}

bool Rsvp::cond_sender() {
    const process::Interrupt& in = intrpt();
    // Suppressed on a node that is an ingress LER, so a node signalling LSPs ignores classical
    // application sender requests.
    return in.type == process::IntrptType::Remote &&
           in.code == static_cast<int>(r::IntrptCode::RsvpC_Sender) && !ingress_ler_;
}

bool Rsvp::cond_tear() {
    if (intrpt().type == process::IntrptType::Stream) {
        return message_type_ == r::MessageType::RsvpC_Path_Tear ||
               message_type_ == r::MessageType::RsvpC_Resv_Tear;
    }
    const int code = intrpt().code;
    return intrpt().type == process::IntrptType::Remote &&
           (code == static_cast<int>(r::IntrptCode::RsvpC_Path_Release) ||
            code == static_cast<int>(r::IntrptCode::RsvpC_Resv_Release));
}

// ---- 13.6 event classification ---------------------------------------------------------------
void Rsvp::idle_exit() {
    message_type_.reset();
    fields_ = r::MessageFields{};
    in_interface_ = kNoOutgoingInterface;
    const process::Interrupt& in = intrpt();
    event_code_ = in.code;
    switch (in.type) {
        case process::IntrptType::Remote: {
            if (in.code == static_cast<int>(r::IntrptCode::RsvpC_Mpls_Ingress_Ler_Notif)) {
                // The MPLS manager says this node is an ingress LER and hands over its LSPs.
                ingress_ler_ = true;
                if (in.ici.has_value()) {
                    if (auto encoded = op_ici_attr_get_str(*in.ici, "dynamic_lsps")) {
                        for (const auto& [name, weight] : decode_dynamic_lsps(*encoded)) {
                            // The weight is kept in this node's own runtime record. Writing it
                            // back into the path object would be a write into configuration that
                            // every node of the scenario shares (see `LspRuntime`).
                            if (nd_ == nullptr || nd_->paths == nullptr) continue;
                            if (const PathObject* p = nd_->paths->by_name(name)) {
                                LspRuntime& rt = nd_->lsp_rt(p->objid);
                                rt.weight = weight;
                                rt.has_weight = true;
                            }
                        }
                    }
                }
                lsps_sort_and_schedule();
                message_type_ = r::MessageType::RsvpC_Set_LSP;
                // Rewritten so the WAIT arc absorbs this event.
                event_code_ = static_cast<int>(r::IntrptCode::RsvpC_Wait);
                return;
            }
            if (in.code == static_cast<int>(r::IntrptCode::RsvpC_Ip_Notif) ||
                in.code == static_cast<int>(r::IntrptCode::RsvpC_Mpls_Notif)) {
                // A late notification is absorbed without re-initialising.
                event_code_ = static_cast<int>(r::IntrptCode::RsvpC_Wait);
            }
            return;
        }
        case process::IntrptType::Stream: {
            auto pk = op_pk_get(in.strm);
            if (!pk) return;
            message_type_ = r::message_type(*pk);
            fields_ = r::fields_get(*pk);
            if (setup_ != nullptr) {
                for (const LdpLink& l : setup_->ldp_links) {
                    if (l.in_strm == in.strm) in_interface_ = l.iface;
                }
            }
            (void)op_pk_destroy(*pk);
            auto bump = [this](std::string_view name) {
                auto it = stats_.find(name);
                if (it != stats_.end()) stat_write_rate(it->second, 1.0);
            };
            bump(stat::rsvp_total_received);
            bump(stat::rsvp_control_received);
            if (message_type_ == r::MessageType::RsvpC_Path) bump(stat::rsvp_path_received);
            if (message_type_ == r::MessageType::RsvpC_Resv) bump(stat::rsvp_resv_received);
            return;
        }
        default:
            return;
    }
}

// ---- 15.1 the ingress ------------------------------------------------------------------------
void Rsvp::lsps_sort_and_schedule() {
    if (nd_ == nullptr || nd_->paths == nullptr) return;
    for (PathObject& p : nd_->paths->all()) {
        if (!p.starts_at(nd_->node_name)) continue;
        if (!MPLS_IS_DYNAMIC_LSP(p.attrs.lsp_type)) continue;
        // A bypass tunnel is signalled only when a primary LSP asks for it.
        if (p.attrs.tunnel_type == TunnelType::MplsC_Bypass_Tunnel) continue;
        const process::ObjId objid = p.objid;
        (void)op_intrpt_schedule_call(SimTime::from_seconds(p.attrs.start_time),
                                      static_cast<int>(r::IntrptCode::RsvpC_Setup_Lsp),
                                      [this, objid](void*) {
                                          send_label_request(objid, r::IntrptCode::RsvpC_Setup_Lsp);
                                      },
                                      nullptr);
        if (p.attrs.end_time >= 0.0) {
            (void)op_intrpt_schedule_call(SimTime::from_seconds(p.attrs.end_time),
                                          static_cast<int>(r::IntrptCode::RsvpC_Lsp_End),
                                          [this, objid](void*) {
                                              // The LSP's own end time: the head end tears it
                                              // down, which releases the bandwidth and the labels
                                              // on every hop it reached (spec 15.8, 15.9).
                                              if (nd_ == nullptr || nd_->paths == nullptr) return;
                                              if (nd_->paths->by_objid(objid) != nullptr) lsp_teardown(objid);
                                          },
                                          nullptr);
        }
    }
}

bool Rsvp::path_state_build(PathState& ps, const PathObject& lsp) {
    ps.session.dest_address = lsp.attrs.dest_address;
    ps.session.dest_port = 0;
    ps.session.protocol_id = 0;
    ps.session.lsp_id = r::LspIdentifier{lsp.lsp_name, lsp.objid};
    r::fast_reroute_flags_in_session_set(ps.session, nd_ != nullptr ? nd_->node_frr_status : FRR_STATUS_DISABLED,
                                         lsp.attrs);
    ps.sender.sender_addr = lsp.attrs.source_address;
    ps.sender.lsp_id = ps.session.lsp_id;
    ps.tspec.bucket_rate = lsp.attrs.constraints.bandwidth;
    ps.tspec.bucket_size = lsp.attrs.constraints.bandwidth;
    ps.label_request = r::LabelRequest{0, 0x0800};
    ps.lsp_name = lsp.lsp_name;
    ps.lsp_objid = lsp.objid;
    // The explicit route: the highest-priority configured route whose hops are all valid, with
    // this node's own hops dropped. A strict hop is taken as given and never run through CSPF.
    const std::vector<StaticHopInfo>* hops = nullptr;
    if (!lsp.routes.empty()) {
        // `rsvp_mpls_get_valid_route_for_lsp (lsp_info_ptr->routes_lptr,
        // &(lsp_attrs_ptr->next_attempt_rte))` (rsvp.pr.c:3868): one call that both picks the
        // route and advances the index for the next attempt. `PathList::add` holds the routes in
        // priority order, so the index IS the priority walk and no scan for the best priority is
        // needed. Until finding M27's second third landed, the pick here clamped the index and
        // the advance happened at FAILURE instead, in `start_lsp_switchover`.
        const RouteInfo* route = nd_ != nullptr ? get_valid_route(lsp, nd_->lsp_rt(lsp.objid)) : nullptr;
        if (route == nullptr) {
            // "We have looped through all the routes, but in each route we have found at least
            // one bad hop. This LSP cannot be routed per configuration": the reference writes
            // the no-route log and returns, with NO further attempt scheduled (rsvp.pr.c:3870-3876).
            no_valid_route_ = true;
            return false;
        }
        hops = &route->path_details;
    } else {
        hops = &lsp.hops;
    }
    // The reference's own loop (rsvp.pr.c:3900-4050), hop by hop. A STRICT hop is taken as given
    // and never run through CSPF -- it is directly connected by definition. A LOOSE hop is the
    // destination of a constrained shortest-path computation from the hop reached so far, and
    // every node that computation returns becomes an ERO entry. The source of the next
    // computation is the hop just reached, so the route is chained.
    //
    // Until 2026-12-18 this emitted one entry per configured hop and never called CSPF at all
    // (finding M1), so an LSP with a loose hop that was not a direct neighbour produced a
    // one-entry ERO, found no link for it and switched over -- and the bandwidth, delay and
    // resource-class constraints influenced nothing.
    std::string chain_src = nd_ != nullptr ? nd_->node_name : std::string{};
    for (const StaticHopInfo& h : *hops) {
        if (nd_ != nullptr && h.node_name == nd_->node_name) continue;  // our own address

        if (h.hop_type != MPLSC_Node_Specification_Loose) {
            r::RouteHop hop;
            // The L bit is LOOSE on every entry the reference builds, including one derived from a
            // strict configured hop. The strict arm (rsvp.pr.c:3929-3945) does not call CSPF -- it
            // builds a one-element path vector holding the configured address -- but it then falls
            // into the SAME insertion loop as the CSPF arms, and that loop ends in an
            // unconditional `next_er_hop->L = LOOSE_HOP` (:4034), "so that subsequent hops look up
            // the routing table in order to determine the outgoing interface, even if the next hop
            // address is known" (:4031-4033). The only other writer of `L` from a hop type,
            // `rsvp_next_igp_hop_get`, sits inside `#if 0` (:4336-:4470) and is dead. Finding M18.
            hop.L = r::LOOSE_HOP;
            hop.hop_address = h.hop_ip_address;
            hop.node_name = h.node_name;
            ps.explicit_route.hops.push_back(hop);
            chain_src = h.node_name;
            continue;
        }

        // A node with no TE graph cannot compute a constrained route: that is the reference's
        // `cspf_graph_ptr == OPC_NIL` arm, which leaves num_hops at 0 and breaks out below. Here
        // the hop is taken as configured instead, which is what this module did for every hop
        // before CSPF was wired in and is what every existing scenario relies on.
        if (nd_ == nullptr || nd_->cspf_graph.empty()) {
            r::RouteHop hop;
            hop.L = r::LOOSE_HOP;
            hop.hop_address = h.hop_ip_address;
            hop.node_name = h.node_name;
            ps.explicit_route.hops.push_back(hop);
            chain_src = h.node_name;
            continue;
        }

        const std::vector<std::string> via =
            nd_->cspf_graph.compute(chain_src, h.node_name, lsp.attrs.constraints);
        // `if (num_hops <= 0) break;` -- a hop that cannot be reached under the constraints ends
        // the walk, and the caller then treats a partial route as no route.
        if (via.empty()) {
            ps.explicit_route.hops.clear();
            return false;
        }
        for (const std::string& name : via) {
            r::RouteHop hop;
            hop.L = r::LOOSE_HOP;
            hop.node_name = name;
            if (auto addr = nd_->cspf_graph.address_of(name)) hop.hop_address = *addr;
            // The configured hop's own address wins for the configured hop itself: it is what the
            // user asked for, and the reference likewise prefers "the hop address specified in the
            // path, instead of the loopback" (rsvp.pr.c:4011-4013).
            if (name == h.node_name && h.hop_ip_address != netaddr::Ipv4Address{}) {
                hop.hop_address = h.hop_ip_address;
            }
            ps.explicit_route.hops.push_back(hop);
        }
        chain_src = h.node_name;
    }
    return !ps.explicit_route.hops.empty();
}

void Rsvp::send_label_request(process::ObjId lsp_objid, r::IntrptCode code) {
    if (nd_ == nullptr || nd_->paths == nullptr) return;
    PathObject* lsp = nd_->paths->by_objid(lsp_objid);
    if (lsp == nullptr) return;
    if (code == r::IntrptCode::RsvpC_Wait) return;  // the start time has not arrived yet
    if (!mpls_initialized_) mpls_initialized_ = true;
    ++setup_attempts_;

    PathState ps;
    const PathAttrs& attrs = lsp->attrs;
    LspRuntime& rt = nd_->lsp_rt(lsp_objid);
    rt.lsp_active = false;
    if (!rt.establishing) {
        rt.fail_time = SimTime{};
        rt.failed = false;
    }
    rt.estab_start_time = module().now();
    rt.establishing = true;
    // `LSP.Setup Time (seconds)` is registered only by the RSVP process (spec-mpls.md 19.1), and
    // here, where this node begins the setup it will later time. Registering it with the other six
    // would put it on every node including a CR-LDP-only one, which the reference never does.
    nd_->lsp_stats.ensure_setup_time(lsp_objid, LspStatTable::kp_object_registrar());
    const bool have_route = path_state_build(ps, *lsp);
    // While the LSP is being set up the state's expiry is ONE refresh interval, not
    // refresh * lifetime_multiplier (spec 15.2).
    ps.exp_time = module().now() + SimTime::from_seconds(refresh_timer_);
    if (code == r::IntrptCode::RsvpC_Setup_Bypass_Tunnel) ps.mpls_tunnel_type = TunnelType::MplsC_Bypass_Tunnel;
    if (attrs.tunnel_type == TunnelType::MplsC_VPN_Tunnel) ps.mpls_tunnel_type = TunnelType::MplsC_VPN_Tunnel;

    if (no_valid_route_) {
        // The configuration itself cannot be routed: the reference logs and gives up here, and
        // does not come back through the retry walk (finding M27).
        no_valid_route_ = false;
        if (signaling_log_.would_write()) {
            (void)no_route_found(signaling_log_, attrs.source_address.to_string(),
                                 attrs.dest_address.to_string(), lsp->lsp_name);
        }
        return;
    }
    if (!have_route) {
        start_lsp_switchover(lsp_objid, r::RSVPC_LSP_RETRY_BEFORE_TIMER_EXPIRY);
        return;
    }
    const r::RouteHop& hop = ps.explicit_route.hops.front();
    const LdpLink* link = nullptr;
    if (setup_ != nullptr) {
        for (const LdpLink& l : setup_->ldp_links) {
            if (l.peer_name == hop.node_name || l.peer_addr == hop.hop_address) link = &l;
        }
    }
    if (link != nullptr) ps.out_intf_list = {{link->iface, link->peer_addr}};
    // The state goes in at the HEAD of the list, and it goes in whether or not a route was
    // found: a failed first-hop query leaves the state behind until the next refresh tick
    // deletes it, which is what the refresh pass then counts and reports (spec 15.2).
    path_states_.insert(path_states_.begin(), ps);
    if (link == nullptr) {
        if (signaling_log_.would_write()) {
            (void)rsvp_log_route_not_found(signaling_log_, hop.hop_address.to_string(), "");
        }
        return;
    }

    // The resource-class check is applied to EVERY first hop, strict or loose.
    std::uint32_t iface_rc = 0;
    if (nd_ != nullptr) {
        auto it = nd_->ifaces.find(link->iface);
        if (it != nd_->ifaces.end()) iface_rc = it->second.supported_resource_classes;
    }
    if (!rc_constraint_conformance_check(iface_rc, attrs.constraints.include_rc_bit_stream,
                                         attrs.constraints.exclude_rc_bit_stream)) {
        if (signaling_log_.would_write()) {
            (void)rsvp_log_route_not_found(signaling_log_, hop.hop_address.to_string(),
                                           "the outgoing interface's resource class does not match the LSP's");
        }
        // The state stays: nothing removes it here, and the one-refresh expiry set above is what
        // cleans it up.
        return;
    }

    r::MessageFields f;
    f.session = ps.session;
    f.hop = link->local_addr;
    f.time_values = refresh_timer_;
    f.explicit_route = ps.explicit_route;
    f.label_request = ps.label_request;
    r::SenderDescr d;
    d.traff_spec = ps.tspec;
    d.senders = {ps.sender};
    d.record_route = r::RecordRoute{};
    f.sender_descrs = {d};
    f.sender_nd_objid = module().node();
    msg_send(r::MessageType::RsvpC_Path, f, link->iface, link->peer_addr);

    // The setup timer: if no Resv has come back one retry timer from now, the attempt is
    // abandoned and the retry walk takes over. The Resv cancels it (see `act_process_resv_msg`).
    auto ev = op_intrpt_schedule_call(module().now() + SimTime::from_seconds(attrs.retry_timer),
                                      r::RSVPC_LSP_RETRY_ON_TIMER_EXPIRY,
                                      [this, lsp_objid](void*) {
                                          retry_events_.erase(lsp_objid);
                                          start_lsp_switchover(lsp_objid, r::RSVPC_LSP_RETRY_ON_TIMER_EXPIRY);
                                      },
                                      nullptr);
    if (ev) retry_events_[lsp_objid] = *ev;
}

void Rsvp::retry_timer_cancel(process::ObjId lsp_objid) {
    auto it = retry_events_.find(lsp_objid);
    if (it == retry_events_.end()) return;
    if (op_ev_valid(it->second)) {
        const auto pending = op_ev_pending(it->second);
        if (pending && *pending) (void)op_ev_cancel(it->second);
    }
    retry_events_.erase(it);
}

// ---- 15.8 the release path --------------------------------------------------------------------
void Rsvp::path_tear_send(const PathState& ps) {
    if (ps.local_only_flag) return;  // a non-forwarding state has nothing downstream
    r::MessageFields f;
    f.session = ps.session;
    r::SenderDescr d;
    d.traff_spec = ps.tspec;
    d.senders = {ps.sender};
    f.sender_descrs = {d};
    f.sender_nd_objid = module().node();
    for (const auto& [iface, next_hop] : ps.out_intf_list) {
        // The hop object names the sender on the interface the message leaves by (section 15.7).
        const LdpLink* out = link_of_iface(iface);
        f.hop = out != nullptr ? out->local_addr : ps.previous_hop;
        msg_send(r::MessageType::RsvpC_Path_Tear, f, iface, next_hop);
    }
}

void Rsvp::resv_tear_send(const ResvState& rs, std::int32_t iface, netaddr::Ipv4Address next_hop) {
    r::MessageFields f;
    f.session = rs.session;
    const LdpLink* out = link_of_iface(iface);
    f.hop = out != nullptr ? out->local_addr : next_hop;
    f.style = rs.style;
    r::SenderDescr d;
    d.traff_spec = rs.flowspec;
    d.senders = {rs.sender};
    f.sender_descrs = {d};
    f.sender_nd_objid = module().node();
    msg_send(r::MessageType::RsvpC_Resv_Tear, f, iface, next_hop);
}

// `rsvp_retry_lsp_setup` (rsvp/rsvp.pr.c:11174-11256). Stamp the failure time, then either deal
// with the failure here -- when this node is the one that originated the LSP -- or send a ResvTear
// UPSTREAM carrying the LSP identifier, so the head end learns at once instead of waiting out a
// retry timer. Nothing of this existed here (finding M10).
void Rsvp::retry_lsp_setup(const PathState& ps) {
    if (nd_ == nullptr) return;
    // `lsp_attrs_ptr->fail_time = op_sim_time ()` (:11192), before the branch, so it is stamped
    // whichever way the failure is handled. Without it `LSP.LSP Recovery Time (seconds)` has no
    // baseline and is never produced after a bandwidth rejection.
    LspRuntime& rt = nd_->lsp_rt(ps.lsp_objid);
    rt.fail_time = module().now();
    rt.failed = true;
    // `rsvp_ucast_dest_addr_is_local (ip_module_data_ptr, path_state_ptr->sender_ptr->sender_addr)`
    // (:11200): is this node the LSP's own head end?
    if (addr_is_local(ps.sender.sender_addr)) {
        start_lsp_switchover(ps.lsp_objid, r::RSVPC_LSP_RETRY_BEFORE_TIMER_EXPIRY);
        return;
    }
    if (ps.previous_hop.is_unspecified()) return;
    // The tear goes back to the previous hop on the interface the Path arrived on (:11252-11253),
    // and it carries the session with this LSP's identifier so that the head end can recognise it.
    r::MessageFields f;
    f.session = ps.session;
    r::SenderDescr d;
    d.senders = {ps.sender};
    d.traff_spec = ps.tspec;
    f.sender_descrs = {d};
    f.sender_nd_objid = module().node();
    const LdpLink* in = link_of_iface(ps.in_intf);
    f.hop = in != nullptr ? in->local_addr : ps.previous_hop;
    msg_send(r::MessageType::RsvpC_Resv_Tear, f, ps.in_intf, ps.previous_hop);
}

void Rsvp::release_reservation(const ResvState& rs) {
    if (nd_ == nullptr) return;
    // 1. The bandwidth, on the interface the Resv arrived on -- which is where it was taken.
    if (rs.reserved && rs.flowspec.bucket_rate > 0) nd_->te.free(rs.resv_interface, rs.flowspec.bucket_rate);
    // 2. The label this node handed the upstream hop, and its ILM binding -- only if this node
    //    allocated it. The head end's state carries the label its DOWNSTREAM hop handed it, out
    //    of that node's label space, and the egress allocates nothing at all.
    const auto label = static_cast<std::int32_t>(rs.lsp_label);
    if (rs.owns_label && label > MPLSC_MAX_RESERVED_LABEL) {
        LabelSpace& ls = nd_->spaces.handle_get(rs.label_iface >= 0 ? rs.label_iface : 0);
        if (LabelInfo* ilm = ls.ilm_entry(label)) {
            for (const NhlfeInfo& b : ilm->nhlfes) {
                if (Nhlfe* n = ls.nhlfe(b.nhlfe_index)) n->lsp_status = false;
            }
        }
        ls.label_free(label);
    }
}

std::size_t Rsvp::resv_states_release(std::string_view lsp_name) {
    std::size_t gone = 0;
    for (auto it = resv_states_.begin(); it != resv_states_.end();) {
        if (it->lsp_name != lsp_name) {
            ++it;
            continue;
        }
        release_reservation(*it);
        it = resv_states_.erase(it);
        ++gone;
    }
    return gone;
}

void Rsvp::lsp_teardown(process::ObjId lsp_objid) {
    if (nd_ == nullptr) return;
    // The LSP's forwarding state goes down with it: every mapping of this LSP is failed, so the
    // weighted selector stops choosing it and falls to a backup. Without this the head end's FTN
    // entry kept pushing packets into an LSP that no longer exists.
    const PathObject* lsp = nd_->paths != nullptr ? nd_->paths->by_objid(lsp_objid) : nullptr;
    if (lsp != nullptr) lsp_mappings_reset(nd_->spaces, lsp->lsp_name, MPLSC_LSP_FAILURE);
    for (const PathState& ps : path_states_) {
        if (ps.lsp_objid == lsp_objid) path_tear_send(ps);
    }
    std::erase_if(path_states_, [&](const PathState& ps) { return ps.lsp_objid == lsp_objid; });
    for (auto it = resv_states_.begin(); it != resv_states_.end();) {
        if (it->lsp_objid != lsp_objid) {
            ++it;
            continue;
        }
        release_reservation(*it);
        it = resv_states_.erase(it);
    }
    nd_->lsp_rt(lsp_objid).lsp_active = false;
}

void Rsvp::tcstate_update_on_expiry(const ResvState& rs) {
    // An LSP reservation's traffic-control state does not exist, so the update that the reference
    // model runs before deleting an expired resv state returns immediately and frees nothing. A
    // transit node's LSP resv state cannot expire anyway: the refresh pass resets its lifetime
    // for as long as the matching path state carries a label request.
    (void)rs;
}

// ---- 15.9 make before break, retry and reroute ------------------------------------------------
void Rsvp::start_lsp_switchover(process::ObjId lsp_objid, int reason) {
    if (nd_ == nullptr || nd_->paths == nullptr) return;
    const PathObject* lsp = nd_->paths->by_objid(lsp_objid);
    if (lsp == nullptr) return;
    const PathAttrs& attrs = lsp->attrs;
    // The retry walk is this node's own state, seeded from the configuration at the first
    // failure: the path object is shared by every node of the scenario and stays read-only.
    LspRuntime& rt = nd_->lsp_rt(lsp_objid);
    if (!rt.retry_state_set) {
        rt.next_attempt_rte = attrs.next_attempt_rte;
        rt.attempts_left = attrs.max_attempts;
        rt.retry_state_set = true;
    }
    // Remove the local state of the FAILED LSP, tear it downstream and give back the bandwidth:
    // without this the LSP's share of every hop it reached stays consumed for the whole run and
    // admission control eventually rejects every further request on those interfaces.
    lsp_teardown(lsp_objid);

    // The time in the notification is the FAILED attempt's, not the next one's. The reference
    // writes the message before it recomputes `lsp_attrs_ptr->start_time`, so the value that goes
    // in is the instant the attempt that just failed was begun at (rsvp.pr.c:4871-4872 against the
    // recomputation at :4885-4903). The attempts-left figure is likewise the one before the
    // decrement, which ours already was. Ours computed the NEXT attempt's time first and passed
    // that, and `spec-mpls.md` 15.9 and section 20 described it the same wrong way (finding M38).
    const double failed_attempt = rt.estab_start_time.seconds();
    if (signaling_log_.would_write()) {
        (void)lsp_setup_failed(signaling_log_, nd_->node_name, lsp->lsp_name, failed_attempt, rt.attempts_left);
    }
    switchover_log_.push_back(std::format("{}@{:.6g}", lsp->lsp_name, module().now().seconds()));

    if (rt.attempts_left <= 0) return;
    // `RSVP_LSP_RETRY_AT_TOP_OF_ROUTE_LIST(_lsp_attrs_ptr)` is `next_attempt_rte == 0`
    // (rsvp.pr.c:160), read at `:4888` and `:4902` and NOT advanced here: the advance belongs to
    // the route selection, `rsvp_mpls_get_valid_route_for_lsp` (finding M27). Ours advanced the
    // index at this site, one step per failure, which agrees with the reference for as long as
    // every attempt selects a route and then fails -- and differs the moment a route is skipped
    // or an attempt succeeds, because the reference's index has moved on either way.
    rt.next_attempt_time = rt.next_attempt_rte != 0 || reason == r::RSVPC_LSP_RETRY_ON_TIMER_EXPIRY
                               ? module().now()
                               : module().now() + SimTime::from_seconds(attrs.retry_timer);
    (void)op_intrpt_schedule_call(rt.next_attempt_time, static_cast<int>(r::IntrptCode::RsvpC_Reroute_LSP),
                                  [this, lsp_objid](void*) {
                                      send_label_request(lsp_objid, r::IntrptCode::RsvpC_Reroute_LSP);
                                  },
                                  nullptr);
    if (rt.next_attempt_rte == 0) --rt.attempts_left;
}

const LdpLink* Rsvp::link_of_iface(std::int32_t iface) const {
    if (setup_ == nullptr) return nullptr;
    for (const LdpLink& l : setup_->ldp_links) {
        if (l.iface == iface) return &l;
    }
    return nullptr;
}

// `rsvp_ucast_dest_addr_is_local` (rsvp/rsvp.pr.c:7955): the reference asks IP whether the address
// belongs to one of this node's own interfaces. Ours has no interface table of its own, so the
// node's primary address and every configured link's near-side address stand in for it.
bool Rsvp::addr_is_local(netaddr::Ipv4Address a) const {
    if (a.is_unspecified()) return false;
    if (nd_ != nullptr && nd_->my_ip_address == a) return true;
    if (setup_ != nullptr) {
        for (const LdpLink& l : setup_->ldp_links) {
            if (l.local_addr == a) return true;
        }
    }
    return false;
}

const r::RouteHop* Rsvp::explicit_route_next_hop(const r::ExplicitRoute& er) const {
    // The reference's own loop (rsvp/rsvp.pr.c:9832-9849): walk the WHOLE list, and on the first
    // entry that both names this node and is not the last one, take the entry after it. Nothing is
    // erased, and an entry naming this node in last position yields no next hop -- the two
    // conditions are tested together there, in that order.
    //
    // The reference compares addresses, because `RsvpT_Route_Hop` carries nothing else. Ours also
    // carries the node's name, and most configured routes in this tree name a hop without giving
    // it an address, so either match identifies the entry; they cannot disagree, because a named
    // hop that also has an address has this node's own address exactly when it has this node's
    // own name.
    for (std::size_t i = 0; i + 1 < er.hops.size(); ++i) {
        const r::RouteHop& h = er.hops[i];
        const bool is_me = (nd_ != nullptr && !h.node_name.empty() && h.node_name == nd_->node_name) ||
                           addr_is_local(h.hop_address);
        if (is_me) return &er.hops[i + 1];
    }
    return nullptr;
}

void Rsvp::msg_send(r::MessageType type, const r::MessageFields& f, std::int32_t iface,
                    netaddr::Ipv4Address next_hop) {
    (void)next_hop;
    if (fmt_ == nullptr || setup_ == nullptr) return;
    const LdpLink* link = nullptr;
    for (const LdpLink& l : setup_->ldp_links) {
        if (l.iface == iface) link = &l;
    }
    if (link == nullptr || link->out_strm < 0) return;
    packet::Packet pk =
        r::msg_packet_create(module().network().packet_ids(module().partition()), module().now(), fmt_, type, f);
    if (!op_pk_send(std::move(pk), link->out_strm)) return;
    // Each of these is a rate handle, so each write is the value then a zero (finding M2).
    auto bump = [this](std::string_view name, double v) {
        auto it = stats_.find(name);
        if (it != stats_.end()) stat_write_rate(it->second, v);
    };
    bump(stat::rsvp_total_sent, 1.0);
    bump(stat::rsvp_control_sent, 1.0);
    switch (type) {
        case r::MessageType::RsvpC_Path:
            ++path_sent_;
            bump(stat::rsvp_path_sent, 1.0);
            break;
        case r::MessageType::RsvpC_Resv:
            ++resv_sent_;
            bump(stat::rsvp_resv_sent, 1.0);
            break;
        case r::MessageType::RsvpC_Resv_Error:
            ++resv_err_sent_;
            break;
        case r::MessageType::RsvpC_Resv_Conf:
            bump(stat::rsvp_resv_conf_sent, 1.0);
            break;
        case r::MessageType::RsvpC_Path_Tear:
            ++path_tear_sent_;
            break;
        case r::MessageType::RsvpC_Resv_Tear:
            ++resv_tear_sent_;
            break;
        default:
            break;
    }
}

// ---- 15.3 / the transit and egress path handling ----------------------------------------------
// The three state counters are sampled at every site that changes a list, not only at the refresh
// tick (finding M23). `rsvp_process_path_msg` ends in a Number of Path States sample
// (`rsvp/rsvp.pr.c:8105`), so a state created and deleted inside one refresh interval is visible
// there and was invisible here.
void Rsvp::act_process_path_msg() {
    process_path_msg_body();
    write_path_state_count();
}

void Rsvp::process_path_msg_body() {
    if (!fields_.session) return;
    // Only RSVP-TE sessions are modelled: a session without an LSP identifier would be a plain
    // RSVP reservation driven by an application, and nothing in this module can start one (the
    // application interface of spec 13.4 is not implemented, see sim/docs/mpls.md). Such a Path
    // is dropped at the entry rather than mis-handled: every state here is keyed by the session
    // and its LSP name, and the Resv and tear handlers below have no path for it.
    if (!fields_.session->lsp_id) {
        ++non_te_sessions_ignored_;
        return;
    }
    PathState ps;
    ps.session = *fields_.session;
    if (!fields_.sender_descrs.empty()) {
        if (!fields_.sender_descrs[0].senders.empty()) ps.sender = fields_.sender_descrs[0].senders[0];
        if (fields_.sender_descrs[0].traff_spec) ps.tspec = *fields_.sender_descrs[0].traff_spec;
        if (fields_.sender_descrs[0].record_route) ps.record_route = fields_.sender_descrs[0].record_route;
    }
    ps.previous_hop = fields_.hop;
    ps.in_intf = in_interface_;
    ps.label_request = fields_.label_request;
    if (fields_.explicit_route) ps.explicit_route = *fields_.explicit_route;
    if (ps.session.lsp_id) {
        ps.lsp_name = ps.session.lsp_id->lsp_name;
        ps.lsp_objid = ps.session.lsp_id->lsp_objid;
    }
    // A path state created from a received Path lives for time_values * lifetime_multiplier.
    ps.exp_time = module().now() + SimTime::from_seconds(fields_.time_values * lifetime_multiplier_);

    // Whether the Path has reached its destination is decided HERE, before anything is done with
    // the explicit route, and it is decided on the session's own destination address:
    // `local_dest_flag = rsvp_ucast_dest_addr_is_local (ip_module_data_ptr,
    // packet_fields_ptr->session_ptr->dest_address)` (rsvp/rsvp.pr.c:7954-7956). The explicit
    // route plays no part in it. Ours treated an EMPTY explicit route as the egress condition,
    // which is a different test, and it was only ever equivalent because each hop also erased
    // itself from the route on the way through (finding M18).
    const bool local_dest = addr_is_local(ps.session.dest_address);
    // A Path for a session this node already has state for REFRESHES that state; only a new one
    // is forwarded on at once, because the node's own refresh pass is what re-sends it
    // afterwards (spec 15.7). Without that rule a chain would multiply every refresh.
    auto existing = std::find_if(path_states_.begin(), path_states_.end(), [&](const PathState& old) {
        return same_session(old.session, ps.session) && old.lsp_name == ps.lsp_name;
    });
    if (existing != path_states_.end()) {
        ps.out_intf_list = existing->out_intf_list;
        *existing = ps;
        return;
    }

    // This hop goes into the record-route object, and only here: the reference appends it inside
    // the branch that runs when no matching path state was found
    // (`rsvp_process_matching_path_state_not_found`, rsvp.pr.c:9636-9642), so a refresh for an
    // existing state adds nothing. Ours appended on every Path, so an RRO grew one duplicate
    // entry per refresh interval per hop.
    //
    // The address recorded is THIS node's, not the address the Path came from: the reference
    // passes its own `my_ip_address` (:9641). Ours wrote `fields_.hop`, so every RRO entry paired
    // this node's name with the PREVIOUS node's address -- one hop off for anything that reads
    // the list, which in the reference is the egress's next hop at `record_routes[size-2]` and the
    // local-protection walk (finding M19).
    if (ps.record_route) {
        r::RouteHop me;
        me.node_name = nd_ != nullptr ? nd_->node_name : std::string{};
        me.hop_address = nd_ != nullptr ? nd_->my_ip_address : netaddr::Ipv4Address{};
        if (me.hop_address.is_unspecified()) {
            if (const LdpLink* in = link_of_iface(ps.in_intf)) me.hop_address = in->local_addr;
        }
        ps.record_route->hops.push_back(me);
    }

    path_states_.insert(path_states_.begin(), ps);

    if (local_dest) {
        // We are the egress: answer with a label on the next event.
        (void)op_intrpt_schedule_self(module().now(), static_cast<int>(r::IntrptCode::RsvpC_Send_Label));
        return;
    }
    // A transit LSR forwards the Path towards the entry of the explicit route that FOLLOWS the
    // one naming this node. The reference scans the whole list for that entry and reads the one
    // after it (rsvp/rsvp.pr.c:9832-9849); it never removes anything, so the object on the wire is
    // full length at every hop. Ours erased the front entry, so the route shrank by one per hop
    // and a comparison of the Path's contents against the reference would differ at every hop but
    // the first (finding M18).
    const r::RouteHop* next = explicit_route_next_hop(ps.explicit_route);
    const LdpLink* link = nullptr;
    if (next != nullptr && setup_ != nullptr) {
        for (const LdpLink& l : setup_->ldp_links) {
            if (l.peer_name == next->node_name || l.peer_addr == next->hop_address) link = &l;
        }
    }
    if (link == nullptr) {
        // No usable next hop. When the scan found no entry after this node's own, the reference
        // leaves `next_dest_address` at IPC_ADDR_INVALID (:9809) and hands that to
        // `rsvp_unicast_route_query`, which fails -- so an explicit route that ENDS at a node that
        // is not the session's destination dies there instead of making that node the egress.
        if (signaling_log_.would_write()) {
            (void)rsvp_log_route_not_found(
                signaling_log_, next != nullptr ? next->hop_address.to_string() : std::string{}, "");
        }
        // The state this Path just created goes away again. Spec 15.2 is right that a LOCALLY
        // originated setup leaves its state behind when the route query fails -- that is the
        // branch 300 lines above -- but the received-Path path is the opposite: a freshly created
        // state is removed from the list and deallocated, and only a state that already existed
        // survives (rsvp.pr.c:8085-8092, guarded on the reference's own `new_path_flag`).
        // Reaching here means the state is fresh, because a Path matching an existing state
        // returned above. Ours used the leave-behind rule in both places, so a transit LSR that
        // could not resolve the next ERO hop carried a dead path state -- counted in
        // `RSVP.Number of Path States` -- for the whole run, since the refresh pass extends any
        // state holding a label request rather than letting it expire (finding M28).
        path_states_.erase(path_states_.begin());
        return;
    }
    path_states_.front().out_intf_list = {{link->iface, link->peer_addr}};
    r::MessageFields f = fields_;
    f.hop = link->local_addr;
    f.time_values = refresh_timer_;
    f.explicit_route = ps.explicit_route;
    if (!f.sender_descrs.empty() && ps.record_route) f.sender_descrs[0].record_route = ps.record_route;
    msg_send(r::MessageType::RsvpC_Path, f, link->iface, link->peer_addr);
}

// ---- 15.4 the egress answer ------------------------------------------------------------------
void Rsvp::act_send_label() {
    if (path_states_.empty()) return;
    // The state the Path message just created is at the TAIL of the list in the reference model's
    // ordering; ours inserts at the head, so the newest state is the head.
    PathState& ps = path_states_.front();
    // The egress answers a session once; a refreshed Path only extends the state.
    for (ResvState& rs : resv_states_) {
        if (rs.lsp_name != ps.lsp_name) continue;
        rs.exp_time = module().now() + SimTime::from_seconds(refresh_timer_ * lifetime_multiplier_);
        return;
    }
    ResvState rs;
    rs.session = ps.session;
    rs.sender = ps.sender;
    rs.next_hop = ps.previous_hop;
    rs.resv_interface = ps.in_intf;
    rs.lsp_name = ps.lsp_name;
    rs.lsp_objid = ps.lsp_objid;
    // The egress builds NO ILM entry: label 3 tells the penultimate hop to pop. It reserves no
    // bandwidth either, because no Resv ever arrives here.
    rs.lsp_label = static_cast<std::uint32_t>(MPLSC_NULL_LABEL);
    rs.reserved = false;
    rs.flowspec = ps.tspec;
    rs.flowspec.lsp_label = rs.lsp_label;
    // The egress names itself -- the session's destination -- as the node a reservation
    // confirmation would go to, and every Resv built from this state carries the object
    // (rsvp.pr.c:4223 and :4295). It is what makes a one-sender Resv 100 bytes rather than 92:
    // the RESV_CONFIRM object is 8 of them (rsvp_msg_support.ex.c:493). Ours set it nowhere, so
    // every Resv in this tree was 8 bytes short (finding M12).
    rs.nd_to_confirm = ps.session.dest_address;
    rs.style = r::Style::RsvpC_Style_Undef;
    // The egress's reservation state never expires: the reference gives it OPC_DBL_INFINITY
    // because the state goes away only when the connection is torn down (rsvp.pr.c:4183-4186).
    // Ours gave it one lifetime like any other, so if Path refreshes stopped -- a failed upstream
    // hop, a head end that gave up -- the egress swept its own state while the reference keeps it
    // until a tear arrives (finding M24).
    rs.exp_time = SimTime::max();
    resv_states_.insert(resv_states_.begin(), rs);

    r::MessageFields f;
    f.session = ps.session;
    f.hop = ps.previous_hop;
    f.time_values = refresh_timer_;
    // The reservation style on the wire is RsvpC_Style_Undef (0), not Fixed Filter: the Resv
    // builder stamps it unconditionally (rsvp.pr.c:4289). The reference's own path-expiry branch
    // switches on this field to pick the wildcard against the fixed-filter update path, so the
    // value is load-bearing there and not only a wire byte (finding M24).
    f.style = r::Style::RsvpC_Style_Undef;
    f.nd_to_confirm = *rs.nd_to_confirm;
    f.nd_to_confirm_valid = true;
    r::SenderDescr d;
    d.traff_spec = rs.flowspec;
    d.senders = {ps.sender};
    if (ps.record_route) d.record_route = ps.record_route;
    f.sender_descrs = {d};
    f.downstream_nd_objid = module().node();
    f.route_data = ps.route_data;
    msg_send(r::MessageType::RsvpC_Resv, f, ps.in_intf, ps.previous_hop);
}

// ---- 15.5 / 15.6 the transit and ingress label handling ---------------------------------------
// `rsvp_process_resv_msg` ends in a Number of Resv States AND a Number of Blockade States sample
// (`rsvp/rsvp.pr.c:8367-8368`), and no Path States one.
void Rsvp::act_process_resv_msg() {
    process_resv_msg_body();
    write_resv_state_count();
    write_blockade_state_count();
}

void Rsvp::process_resv_msg_body() {
    if (!fields_.session || fields_.sender_descrs.empty()) return;
    const r::SenderDescr& d = fields_.sender_descrs.front();
    const std::uint32_t outgoing_label = d.traff_spec ? d.traff_spec->lsp_label : 0;
    // The path state of this session.
    auto it = std::find_if(path_states_.begin(), path_states_.end(), [&](const PathState& ps) {
        return same_session(ps.session, *fields_.session);
    });
    if (it == path_states_.end()) return;
    PathState& ps = *it;
    const std::int32_t out_iface = in_interface_;  // the interface the Resv arrived on
    if (nd_ == nullptr) return;

    // A repeated Resv for a session this node already holds a reservation state for is a
    // REFRESH, and it must be absorbed BEFORE admission control runs: otherwise every
    // re-signalling event (a retransmitted Resv, a make-before-break reroute back over the same
    // interface, a peer that re-sends after its own state expired) would take the bandwidth a
    // second time and count a second success, until the node rejected its own established LSP.
    // The reference model reserves only when no matching state is found (spec 15.6).
    auto existing = std::find_if(resv_states_.begin(), resv_states_.end(), [&](const ResvState& rs) {
        return same_session(rs.session, *fields_.session) && rs.resv_interface == out_iface;
    });
    if (existing != resv_states_.end()) {
        // The lifetime comes from the SENDER's advertised refresh period, carried in the
        // message, not from this node's own jittered one (finding M13). Every site that
        // sets a state's expiry from a RECEIVED Resv uses `packet_fields_ptr->time_values`
        // times the lifetime multiplier (`rsvp/rsvp.pr.c:3175`, `:3200`, `:3264`, `:10590`);
        // only the refresh pass and a locally originated setup use `refresh_timer`.
        existing->exp_time = module().now() + SimTime::from_seconds(fields_.time_values * lifetime_multiplier_);
        if (ps.previous_hop.is_unspecified()) retry_timer_cancel(ps.lsp_objid);
        // A transit node re-sends the label it already handed upstream; the head end has nothing
        // to forward on.
        if (!ps.previous_hop.is_unspecified()) {
            r::MessageFields f = fields_;
            f.hop = ps.previous_hop;
            f.time_values = refresh_timer_;
            if (!f.sender_descrs.empty() && f.sender_descrs[0].traff_spec) {
                f.sender_descrs[0].traff_spec->lsp_label = existing->lsp_label;
            }
            msg_send(r::MessageType::RsvpC_Resv, f, ps.in_intf, ps.previous_hop);
        }
        return;
    }

    // Admission control: a single scalar bandwidth check per interface.
    const double bandwidth = ps.tspec.bucket_rate;
    auto bump = [this](std::string_view name, double v) {
        auto st = stats_.find(name);
        if (st != stats_.end()) (void)op_stat_write(st->second, v);
    };
    bool reserved = false;
    if (bandwidth > 0) {
        if (!nd_->te.reserve(out_iface, bandwidth)) {
            ++number_reject_resv_;
            bump(stat::rsvp_rejected, static_cast<double>(number_reject_resv_));
            // The reference's reservation-failure arm (rsvp/rsvp.pr.c:10488-10515) does three
            // things, in this order: it calls `rsvp_retry_lsp_setup`, it sends
            // `rsvp_mpls_error_msg_send (packet_fields_ptr, my_ip_address,
            // RsvpC_Err_LSP_Res_Not_Avail)`, and it writes the reject counter. We had the counter
            // and a ResvErr that differed from the reference's in four fields, and nothing at all
            // for the retry (finding M10).
            r::MessageFields err = fields_;
            r::ErrorSpec spec;
            // `error_spec_ptr->node_address = nd_detected_err_addr` (:4529), and the caller passes
            // `my_ip_address` -- the node that DETECTED the error, which is this one. Ours named
            // the previous hop.
            spec.node_address = nd_ != nullptr ? nd_->my_ip_address : netaddr::Ipv4Address{};
            if (spec.node_address.is_unspecified()) {
                if (const LdpLink* in = link_of_iface(ps.in_intf)) spec.node_address = in->local_addr;
            }
            // Code 7, not code 1. `RsvpC_Err_Admis_Cntrl_Fail` is 1 and
            // `RsvpC_Err_LSP_Res_Not_Avail` is 7 (include/rsvp.h:265, :270); the LSP arm sends the
            // latter.
            spec.error_code = r::ErrorCode::RsvpC_Err_LSP_Res_Not_Avail;
            // `error_spec_ptr->in_place_flag = 0` (:4530), unconditionally. Ours set it true.
            spec.in_place_flag = false;
            err.error_spec = spec;
            // For this error code the outgoing hop object is the SESSION'S DESTINATION
            // (:4503-4506), and the route query that picks the outgoing interface is run on that
            // address (:4532-4533) -- so the ResvErr travels downstream, towards the destination,
            // not back the way the Resv came. Ours left `hop` as the address the Resv arrived
            // from. The interface was already the downstream one: `msg_send` ignores its next-hop
            // argument and resolves the link from the interface index, so this entry's claim that
            // ours sends the ResvErr "to the previous hop" was wrong -- only the hop OBJECT named
            // the previous hop.
            err.hop = ps.session.dest_address;
            msg_send(r::MessageType::RsvpC_Resv_Error, err, out_iface, ps.session.dest_address);
            retry_lsp_setup(ps);
            return;
        }
        reserved = true;
    }
    ++number_success_resv_;
    bump(stat::rsvp_successful, static_cast<double>(number_success_resv_));

    const bool ingress = ps.previous_hop.is_unspecified();
    PathObject* lsp = nd_->paths != nullptr ? nd_->paths->by_name(ps.lsp_name) : nullptr;
    // The LSP is up, so the setup timer that would abandon this attempt has done its job.
    if (ingress) retry_timer_cancel(ps.lsp_objid);

    if (ingress) {
        // The head end: build the push NHLFE and the FTN entries. The outgoing interface is the
        // one the Resv arrived on, which is the same physical interface the Path left by.
        Nhlfe nhlfe;
        nhlfe.outgoing_label = static_cast<std::int32_t>(outgoing_label);
        nhlfe.outgoing_interface = out_iface;
        nhlfe.label_operation = LabelOperation::Label_Operation_Push;
        nhlfe.lsp_name = ps.lsp_name;
        nhlfe.lsp_objid = ps.lsp_objid;
        nhlfe.lsp_type = MplsC_Lsp_Type_Dyn_Elsp;
        nhlfe.bw = bandwidth;
        if (!ps.out_intf_list.empty()) nhlfe.next_hop_address = ps.out_intf_list.front().second;
        LabelSpace& ls = nd_->spaces.handle_get(0);
        const std::int32_t index = ls.nhlfe_add(nhlfe);
        // The six object statistics a DYNAMIC NHLFE carries are registered when it is
        // created, which is what `mpls_support_nhlfe_create` does when the LSP objid is
        // valid (`mpls/mpls_lib_support.ex.c:915-931`). Until finding M3 nothing in `src/`
        // called this at all, so `LSP.Utilization` had no handle and no write site.
        if (ps.lsp_objid != process::kInvalidObjId) {
            nd_->lsp_stats.ensure(ps.lsp_objid, LspStatTable::kp_object_registrar());
        }
        if (lsp != nullptr) {
            // The trunk each binding names, resolved out of the node's trunk table; see finding
            // M14 and the note at the static call site.
            for (std::size_t i = 0; i < lsp->state.bindings.size(); ++i) {
                const double weight = i < lsp->state.weights.size() ? lsp->state.weights[i] : 1.0;
                const TrafficTrunk* trunk = nd_->bound_trunk(lsp->state.bindings[i]);
                ftn_build(nd_->spaces, lsp->state.bindings[i], index, weight, lsp->objid, lsp->lsp_name,
                          trunk != nullptr ? std::optional<TrafficTrunk>(*trunk) : std::nullopt, module().now());
            }
            if (lsp->state.bindings.empty()) {
                const TrafficTrunk* trunk = nd_->bound_trunk(lsp->binding);
                ftn_build(nd_->spaces, lsp->binding, index, nd_->lsp_weight(lsp->objid, lsp->attrs.weight),
                          lsp->objid, lsp->lsp_name,
                          trunk != nullptr ? std::optional<TrafficTrunk>(*trunk) : std::nullopt, module().now());
            }
            LspRuntime& rt = nd_->lsp_rt(lsp->objid);
            rt.lsp_active = true;
            LspStatHandles* h = nd_->lsp_stats.find(lsp->objid);
            if (h != nullptr && op_stat_valid(h->setup_time) && rt.establishing)
                (void)op_stat_write(h->setup_time, (module().now() - rt.estab_start_time).seconds());
            // `if (lsp_attrs_ptr->fail_time > 0.0)` (rsvp/rsvp.pr.c:10934-10941), directly after
            // the setup-time write and registered at this site: an LSP that is coming back up
            // writes its recovery time here, not where the mappings were reset. Finding M30 moved
            // it off `proc_mpls_mgr`, and RSVP needs the site as much as CR-LDP does.
            if (rt.failed && rt.fail_time > SimTime{}) {
                nd_->lsp_stats.ensure_recovery_time(lsp->objid, LspStatTable::kp_object_registrar());
                LspStatHandles* rh = nd_->lsp_stats.find(lsp->objid);
                if (rh != nullptr && op_stat_valid(rh->recovery_time)) {
                    (void)op_stat_write(rh->recovery_time, (module().now() - rt.fail_time).seconds());
                }
            }
            // The LSP is established, so it is no longer establishing -- protocol state, cleared
            // whether or not the setup time was written or is even collected. `establishing` is set
            // at `:423` and this is the only site that can clear it for an RSVP-TE LSP: the other
            // write site, `proc_lsp.cpp`, needs an `LspStatHandles` that only RSVP creates and runs
            // on the LDP manager's path, so it never ran for an LSP whose flag had been set. Left
            // set, `:418` never clears `fail_time`/`failed` on a later setup attempt, and the
            // recovery-time write a few lines above reads exactly that stale `fail_time`. (Until
            // finding M30 that write lived in `proc_mpls_mgr`, and the hazard was the same one.)
            rt.establishing = false;
        }
        ResvState rs;
        rs.session = ps.session;
        rs.sender = ps.sender;
        rs.flowspec = ps.tspec;
        rs.lsp_label = outgoing_label;
        rs.resv_interface = out_iface;
        rs.reserved = reserved;
        if (fields_.nd_to_confirm_valid) rs.nd_to_confirm = fields_.nd_to_confirm;
        // The style the Resv arrived with. The reference's resv states carry it
        // (rsvp.pr.c:3212) and its ResvTear match compares it (:3471).
        rs.style = fields_.style;
        rs.lsp_name = ps.lsp_name;
        rs.lsp_objid = ps.lsp_objid;
        // The lifetime comes from the SENDER's advertised refresh period, carried in the
        // message, not from this node's own jittered one (finding M13). Every site that
        // sets a state's expiry from a RECEIVED Resv uses `packet_fields_ptr->time_values`
        // times the lifetime multiplier (`rsvp/rsvp.pr.c:3175`, `:3200`, `:3264`, `:10590`);
        // only the refresh pass and a locally originated setup use `refresh_timer`.
        rs.exp_time = module().now() + SimTime::from_seconds(fields_.time_values * lifetime_multiplier_);
        resv_states_.insert(resv_states_.begin(), rs);
        // The head end's PATH state is extended by the same amount, because a Resv has arrived
        // for it (`rsvp_process_resv_msg_for_lsp_at_dest`, `rsvp.pr.c:10961`). Ours never
        // extended it, so an established LSP's ingress path state expired a refresh interval
        // after the last Path went out rather than after the last Resv came back.
        ps.exp_time = module().now() + SimTime::from_seconds(fields_.time_values * lifetime_multiplier_);
        return;
    }

    // A transit LSR: allocate the label the upstream hop will use, build the NHLFE and the ILM.
    // A duplicate Resv never reaches this point; it was absorbed above, before the reservation.
    const std::int32_t in_iface = ps.in_intf;
    LabelSpace& ls = nd_->spaces.handle_get(in_iface >= 0 ? in_iface : 0);
    const auto my_label = static_cast<std::uint32_t>(ls.allocate_new_label());
    {
        Nhlfe nhlfe;
        nhlfe.outgoing_label = static_cast<std::int32_t>(outgoing_label);
        nhlfe.outgoing_interface = out_iface;
        nhlfe.label_operation = outgoing_label == static_cast<std::uint32_t>(MPLSC_NULL_LABEL)
                                    ? LabelOperation::Label_Operation_Pop
                                    : LabelOperation::Label_Operation_Swap;
        nhlfe.lsp_name = ps.lsp_name;
        nhlfe.lsp_objid = ps.lsp_objid;
        nhlfe.lsp_type = MplsC_Lsp_Type_Dyn_Elsp;
        nhlfe.bw = bandwidth;
        if (!ps.out_intf_list.empty()) nhlfe.next_hop_address = ps.out_intf_list.front().second;
        const std::int32_t index = ls.nhlfe_add(nhlfe);
        // The six object statistics a DYNAMIC NHLFE carries are registered when it is
        // created, which is what `mpls_support_nhlfe_create` does when the LSP objid is
        // valid (`mpls/mpls_lib_support.ex.c:915-931`). Until finding M3 nothing in `src/`
        // called this at all, so `LSP.Utilization` had no handle and no write site.
        if (ps.lsp_objid != process::kInvalidObjId) {
            nd_->lsp_stats.ensure(ps.lsp_objid, LspStatTable::kp_object_registrar());
        }
        NhlfeInfo binding;
        binding.nhlfe_index = index;
        binding.weight = 1.0;
        binding.original_weight = 1.0;
        binding.lsp_name = ps.lsp_name;
        binding.lsp_objid = ps.lsp_objid;
        ls.bind_nhlfe_to_label(static_cast<std::int32_t>(my_label), binding);

        ResvState rs;
        rs.session = ps.session;
        rs.sender = ps.sender;
        rs.flowspec = ps.tspec;
        rs.flowspec.lsp_label = my_label;
        rs.lsp_label = my_label;
        rs.owns_label = true;
        rs.next_hop = ps.previous_hop;
        // The interface the Resv arrived on, which is where the bandwidth was taken and
        // therefore where it has to be given back. Not the interface the Path came in on.
        rs.resv_interface = out_iface;
        rs.label_iface = in_iface;
        rs.reserved = reserved;
        // A transit node stores the confirm address the Resv arrived with, so its own refreshes
        // keep carrying it (rsvp.pr.c:3315).
        if (fields_.nd_to_confirm_valid) rs.nd_to_confirm = fields_.nd_to_confirm;
        rs.style = fields_.style;
        rs.lsp_name = ps.lsp_name;
        rs.lsp_objid = ps.lsp_objid;
        // The lifetime comes from the SENDER's advertised refresh period, carried in the
        // message, not from this node's own jittered one (finding M13). Every site that
        // sets a state's expiry from a RECEIVED Resv uses `packet_fields_ptr->time_values`
        // times the lifetime multiplier (`rsvp/rsvp.pr.c:3175`, `:3200`, `:3264`, `:10590`);
        // only the refresh pass and a locally originated setup use `refresh_timer`.
        rs.exp_time = module().now() + SimTime::from_seconds(fields_.time_values * lifetime_multiplier_);
        resv_states_.insert(resv_states_.begin(), rs);
        if (lsp != nullptr) nd_->lsp_rt(lsp->objid).lsp_active = true;
        // The label this node handed upstream, in this node's own runtime record. It is NOT
        // written into the shared hop list: every node of the scenario reads that list, so a
        // write there would race with another node's read in a partitioned run. The consequence
        // is that a point of local repair sees only the label the configuration records for the
        // merge node, which is what a hand-configured bypass supplies (sim/docs/mpls.md).
        if (lsp != nullptr) nd_->lsp_rt(lsp->objid).recorded_in_label = static_cast<std::int32_t>(my_label);
    }

    // Forward the Resv upstream with our own label.
    r::MessageFields f = fields_;
    f.hop = ps.previous_hop;
    f.time_values = refresh_timer_;
    if (!f.sender_descrs.empty() && f.sender_descrs[0].traff_spec) {
        f.sender_descrs[0].traff_spec->lsp_label = my_label;
    }
    msg_send(r::MessageType::RsvpC_Resv, f, in_iface, ps.previous_hop);
}

// ---- 15.7 refresh and cleanup ----------------------------------------------------------------
void Rsvp::act_send_refresh_msg() {
    const SimTime now = module().now();
    const SimTime lifetime = SimTime::from_seconds(refresh_timer_ * lifetime_multiplier_);

    // A. Path states. The expired ones go first, then the survivors are refreshed in place: a
    //    PathState owns four vectors and three strings, so rebuilding the list every refresh
    //    interval on every node reallocated all of them for a single expiry-time assignment.
    std::erase_if(path_states_, [&](const PathState& ps) { return ps.exp_time < now; });
    for (PathState& ps : path_states_) {
        if (ps.local_only_flag) continue;
        if (ps.label_request.has_value()) {
            // A state created to signal an LSP is kept alive by the refresh itself.
            ps.exp_time = now + lifetime;
        }
        if (ps.out_intf_list.empty()) continue;
        const std::int32_t out_iface = ps.out_intf_list.front().first;
        r::MessageFields f;
        f.session = ps.session;
        // The RSVP hop object carries the address of the node that SENDS the message, on the
        // interface it leaves by: that is what the receiver stores as its previous hop and what
        // it sends its Resv back to. Re-sending the state's own previous hop instead told the
        // next node that its upstream neighbour was the node one further back -- and, on a
        // refresh from the head end, that it had no previous hop at all, which made a transit
        // node look like an ingress to the Resv handler (spec 15.7).
        if (const LdpLink* out = link_of_iface(out_iface)) {
            f.hop = out->local_addr;
        } else {
            f.hop = ps.previous_hop;
        }
        f.time_values = refresh_timer_;
        f.explicit_route = ps.explicit_route;
        f.label_request = ps.label_request;
        r::SenderDescr d;
        d.traff_spec = ps.tspec;
        d.senders = {ps.sender};
        f.sender_descrs = {d};
        msg_send(r::MessageType::RsvpC_Path, f, out_iface, ps.out_intf_list.front().second);
    }

    // B. Blockade states.
    std::erase_if(blockade_states_, [&](const BlockadeState& bs) { return bs.exp_time < now; });

    // C. Resv states. A router deletes the expired ones and extends the LSP ones; the Resv
    //    direction of an LSP state is refreshed implicitly by that reset, never by a message
    //    (spec 15.7, 23 item 28).
    for (auto it = resv_states_.begin(); it != resv_states_.end();) {
        if (it->exp_time >= now) {
            ++it;
            continue;
        }
        tcstate_update_on_expiry(*it);
        it = resv_states_.erase(it);
    }
    // Which path states carry a label request, by LSP object id: integer keys and one pass,
    // instead of |resv| * |path| std::string comparisons on every node every interval.
    std::map<process::ObjId, bool> signalling;
    for (const PathState& ps : path_states_) {
        if (ps.label_request.has_value()) signalling[ps.lsp_objid] = true;
    }
    for (ResvState& rs : resv_states_) {
        // An egress state's infinite lifetime is not shortened back to one interval by the
        // refresh pass; see `act_send_label` and finding M24.
        if (rs.exp_time == SimTime::max()) continue;
        if (signalling.find(rs.lsp_objid) != signalling.end()) rs.exp_time = now + lifetime;
    }

    // D. Reschedule and write the three counters.
    refresh_schedule();
    write_state_counters();
}

void Rsvp::write_state_counter(std::string_view name, double v) {
    auto it = stats_.find(name);
    if (it != stats_.end()) (void)op_stat_write(it->second, v);
}

void Rsvp::write_path_state_count() {
    write_state_counter(stat::rsvp_path_states, static_cast<double>(path_states_.size()));
}
void Rsvp::write_resv_state_count() {
    write_state_counter(stat::rsvp_resv_states, static_cast<double>(resv_states_.size()));
}
void Rsvp::write_blockade_state_count() {
    write_state_counter(stat::rsvp_blockade_states, static_cast<double>(blockade_states_.size()));
}

// The refresh pass is the only site that writes all three (`rsvp/rsvp.pr.c:7226-7232`).
void Rsvp::write_state_counters() {
    write_path_state_count();
    write_resv_state_count();
    write_blockade_state_count();
}

// ---- 15.8 tear and error messages -------------------------------------------------------------
// `rsvp_process_resv_error_message` ends in a Number of Blockade States sample
// (`rsvp/rsvp.pr.c:6701`) and nothing else.
void Rsvp::act_process_err_con_msg() {
    process_err_con_msg_body();
    write_blockade_state_count();
}

// `rsvp_process_resv_error_msg` (rsvp/rsvp.pr.c:6540-6700). Three conditions gate the blockade
// state, not one, and a ResvErr that gets past them is forwarded onward (finding M21).
void Rsvp::process_err_con_msg_body() {
    if (!fields_.error_spec || !fields_.session) return;
    last_error_spec_ = fields_.error_spec;
    last_error_hop_ = fields_.hop;

    // 1. A matching path state for the session is required. Without one the reference writes
    //    `rsvp_log_msg_not_path_state_found` and does nothing else (`:6546-6552`); ours did not
    //    look.
    const bool have_path_state = std::any_of(path_states_.begin(), path_states_.end(),
                                             [&](const PathState& ps) {
                                                 return same_session(ps.session, *fields_.session);
                                             });
    if (!have_path_state) return;

    // 2. `local_dest_flag == OPC_FALSE` (`:6566`): the node that is the session's destination
    //    makes NO blockade state -- it gets an application upcall instead -- and it forwards
    //    nothing either (`:6574`). Ours made one everywhere, head end included.
    if (addr_is_local(fields_.session->dest_address)) return;

    r::Sender msg_sender;
    if (!fields_.sender_descrs.empty() && !fields_.sender_descrs[0].senders.empty()) {
        msg_sender = fields_.sender_descrs[0].senders[0];
    }

    // 3. Find OR create, refreshing the expiry of a state that already matches
    //    (`rsvp_bstate_match_rerr_msg_update`, `:6568-6570`). Ours pushed unconditionally, so one
    //    blockade state accumulated per received ResvErr and `RSVP.Number of Blockade States` grew
    //    without bound for the whole blockade lifetime.
    if (fields_.error_spec->error_code == r::ErrorCode::RsvpC_Err_Admis_Cntrl_Fail) {
        const SimTime expiry = module().now() + SimTime::from_seconds(refresh_timer_ * blockade_multiplier_);
        auto it = std::find_if(blockade_states_.begin(), blockade_states_.end(), [&](const BlockadeState& bs) {
            return same_session(bs.session, *fields_.session) && bs.sender.sender_addr == msg_sender.sender_addr;
        });
        if (it != blockade_states_.end()) {
            it->exp_time = expiry;
        } else {
            BlockadeState bs;
            bs.session = *fields_.session;
            bs.sender = msg_sender;
            bs.exp_time = expiry;
            blockade_states_.push_back(bs);
        }
    }

    // 4. Forward the ResvErr to every matching reservation state whose interface is NOT the one
    //    the message arrived on (`rsvp_rstate_match_rerr_msg_find`, `:6577-6583`), carrying the
    //    same error object unchanged, and count each as a ResvErr SENT
    //    (`rsvp_stats_sent_update (RsvpC_Resv_Error, 1.0)`, `:6638`). This entry said "counting
    //    each as a Resv sent"; the reference counts a ResvErr. Ours forwarded nothing, so the
    //    message stopped at the first node.
    //
    //    Not reproduced: `rsvp_msg_rerr_rstate_consider` (`:6598`), which also skips a state when
    //    the failure came from trying to INCREASE an existing reservation -- error code
    //    Admis_Cntrl_Fail with the in_place bit on and a blockade state whose spec exceeds the
    //    state's flowspec. Nothing in this module raises that case: the only in-place ResvErr it
    //    ever sent was the one finding M10 corrected to clear the flag, and a Tspec carries no
    //    separate blockade spec here. Recorded in the register rather than guessed at.
    for (const ResvState& rs : resv_states_) {
        if (!same_session(rs.session, *fields_.session)) continue;
        if (rs.resv_interface == in_interface_) continue;
        if (!msg_sender.sender_addr.is_unspecified() && !rs.sender.sender_addr.is_unspecified() &&
            rs.sender.sender_addr != msg_sender.sender_addr) {
            continue;
        }
        r::MessageFields f = fields_;
        const LdpLink* out = link_of_iface(rs.resv_interface);
        f.hop = out != nullptr ? out->local_addr : rs.next_hop;
        f.style = rs.style;
        msg_send(r::MessageType::RsvpC_Resv_Error, f, rs.resv_interface, rs.next_hop);
    }
}

// A PathTear ends in BOTH a Path States and a Resv States sample
// (`rsvp/rsvp.pr.c:7434-7437`); a ResvTear ends in a Resv States one (`:7820`). Writing both on
// either tear costs one redundant sample of an unchanged path count on a ResvTear, which the
// reference does not take -- recorded rather than papered over.
void Rsvp::act_process_tear_msg() {
    process_tear_msg_body();
    write_path_state_count();
    write_resv_state_count();
}

void Rsvp::process_tear_msg_body() {
    if (!fields_.session || !fields_.session->lsp_id) return;
    const std::string name = fields_.session->lsp_id->lsp_name;
    if (message_type_ == r::MessageType::RsvpC_Path_Tear ||
        event_code_ == static_cast<int>(r::IntrptCode::RsvpC_Path_Release)) {
        // Drop the local path state, pass the PathTear on downstream so the whole LSP unwinds,
        // and release what the matching reservation state holds. Without the forwarding step
        // every node past the first keeps its state and its share of the bandwidth for the rest
        // of the run, and its ILM keeps label-switching packets into a dead LSP.
        // The LSP's own object id is the key every state here carries, so the whole unwind is
        // one call.
        const process::ObjId objid = fields_.session->lsp_id->lsp_objid;
        lsp_teardown(objid);
        // Then the same sweep keyed on the session itself, which catches a state whose object id
        // the sender left unset, so nothing of the LSP is left behind either way. A state already
        // torn above is gone, so nothing is torn or released twice.
        for (const PathState& ps : path_states_) {
            if (same_session(ps.session, *fields_.session)) path_tear_send(ps);
        }
        std::erase_if(path_states_,
                      [&](const PathState& ps) { return same_session(ps.session, *fields_.session); });
        (void)resv_states_release(name);
        retry_timer_cancel(objid);
        return;
    }
    // At the head end a ResvTear that carries an LSP identifier IS the failure notification: the
    // reference calls `rsvp_handle_lsp_failure` on it (rsvp/rsvp.pr.c:7611-7614, guarded on the
    // same `local_dest_flag`), so the ingress switches over the moment the tear arrives rather
    // than when its own retry timer next fires. This is the half of finding M10 that makes the
    // upstream ResvTear observable; without it the tear reaches a head end that has no
    // reservation state yet and nothing happens.
    if (fields_.session->lsp_id != std::nullopt) {
        for (const PathState& ps : path_states_) {
            if (!same_session(ps.session, *fields_.session)) continue;
            if (!ps.previous_hop.is_unspecified()) continue;  // not the head end
            start_lsp_switchover(ps.lsp_objid, r::RSVPC_LSP_RETRY_BEFORE_TIMER_EXPIRY);
            break;
        }
    }
    // A ResvTear travels the other way: release here, then pass it upstream towards the sender.
    for (const ResvState& rs : resv_states_) {
        if (!same_session(rs.session, *fields_.session)) continue;
        const PathState* ps = nullptr;
        for (const PathState& p : path_states_) {
            if (same_session(p.session, rs.session)) ps = &p;
        }
        if (ps != nullptr && !ps->previous_hop.is_unspecified()) {
            resv_tear_send(rs, ps->in_intf, ps->previous_hop);
        }
    }
    (void)resv_states_release(name);
}

// `rsvp_sender_start_session` ends in a Number of Path States sample (`rsvp/rsvp.pr.c:6835`).
void Rsvp::act_sender_start_session() { write_path_state_count(); }

void Rsvp::act_lsp_fail_rec() {
    if (nd_ == nullptr) return;
    const bool recovery = intrpt().type == process::IntrptType::Recover;
    ip::RouteApi api = ip::RouteApi::attach(module().node());
    std::int32_t iface = kNoOutgoingInterface;
    if (api.attached()) iface = api.last_event().iface_index;
    for (PathState& ps : path_states_) {
        if (ps.out_intf_list.empty()) continue;
        if (iface != kNoOutgoingInterface && ps.out_intf_list.front().first != iface) continue;
        if (recovery) continue;
        // At the head end a failure ends in a switchover.
        const process::ObjId objid = ps.lsp_objid;
        (void)op_intrpt_schedule_call(module().now(), r::RSVPC_LSP_RETRY_BEFORE_TIMER_EXPIRY,
                                      [this, objid](void*) {
                                          start_lsp_switchover(objid, r::RSVPC_LSP_RETRY_BEFORE_TIMER_EXPIRY);
                                      },
                                      nullptr);
        break;
    }
}

}  // namespace netlab::mpls
