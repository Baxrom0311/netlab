// spec-bgp.md 9.7-9.11, 12.4 and 14: the speaker-side route processing.
#include <algorithm>

#include "netlab/bgp/pipeline.hpp"

namespace netlab::bgp {

namespace {

bool next_hop_resolvable(const LocalSystemInfo& local, const PathAttrs& attrs) {
    const Addr& nh = attrs.next_hop;
    // 9.9: the gate does not apply to a VPNv4 route, to an unset next hop, to 0.0.0.0 (a
    // locally originated route) or to an IPv4-mapped address, which is the 6PE case.
    if (!nh.is_valid || nh.is_unspecified() || nh.is_v4_mapped()) return true;
    if (!local.next_hop_reachable) return true;  // no FIB installed: a unit test without one
    return local.next_hop_reachable(nh);
}

}  // namespace

RouteSelectResult route_select(LocalSystemInfo& local, const RteEntryPtr& rte) {
    RouteSelectResult out;
    if (!rte || !rte->path_attrs) return out;
    // 9.9: rejected outright, before any comparison, when the NEXT_HOP is not resolvable. This
    // is what "synchronisation is always on" means in this model.
    if (rte->dest_prefix.family != AddrFamily::Vpnv4 && !next_hop_resolvable(local, *rte->path_attrs)) {
        return out;
    }
    std::size_t pos = 0;
    RteEntryPtr old = local.loc_rib.find(rte->dest_prefix, &pos);
    out.old_rte = old;
    out.old_pos = pos;
    if (old == nullptr) {
        out.selected = true;
        return out;
    }
    // 9.10: an incumbent from the SAME peer is replaced without running the decision process at
    // all -- so a peer can make the local best route worse by re-advertising.
    if (old->local_adv_receive_peer_id == rte->local_adv_receive_peer_id) {
        out.selected = true;
        return out;
    }
    ++local.decision_calls;
    // ARGUMENT ORDER MATTERS. The comparator's last line returns "the first one" on a complete
    // tie, so it is not antisymmetric: the incumbent has to be the FIRST argument and the
    // newcomer wins only on an explicit `Better::B`. With the arguments the other way round a
    // tie would evict the incumbent, churning the route and emitting a convergence event the
    // reference never emits.
    out.selected = best_rte_find(*old, *rte, local.as_number, local.igp, local.deviations) == Better::B;
    return out;
}

bool reachable_rte_process(LocalSystemInfo& local, const RteEntryPtr& rte) {
    const RouteSelectResult sel = route_select(local, rte);
    if (!sel.selected) return false;
    // So it gets propagated onward.
    local.new_rte_list.push_back(rte);

    LocalSystemInfo::IpUpdate up;
    up.old_rte = sel.old_rte;
    up.new_rte = rte;
    if (sel.old_rte == nullptr) {
        up.add = true;
    } else if (sel.old_rte->admin != rte->admin ||
               !(sel.old_rte->attrs().next_hop == rte->attrs().next_hop)) {
        // IP cannot be edited in place, so the route is deleted and added again.
        up.add = true;
        up.del = true;
    } else {
        up.update = true;
    }
    // IP is updated BEFORE the BGP table (9.7).
    if (local.install_into_ip) local.install_into_ip(up);
    if (sel.old_rte == nullptr) {
        local.loc_rib.ith_place_insert(sel.old_pos, rte);
    } else {
        local.loc_rib.ith_entry_replace(sel.old_pos, rte);
    }
    return true;
}

RteEntryPtr replacement_route_find(LocalSystemInfo& local, const RteEntry& old_rte) {
    RteEntryPtr best;
    // Connection-list order, which is the configuration order and must stay fixed (19.6).
    for (const ConnInfoPtr& conn : local.conn_list) {
        RteEntryPtr candidate = conn->adj_rib_in.find(old_rte.dest_prefix);
        if (candidate == nullptr || !candidate->path_attrs) continue;
        // The withdrawing peer's own Adj-RIB-In no longer holds the prefix -- its child removed
        // it before reporting (9.6) -- so this skip can never fire; it states the invariant.
        if (candidate->local_adv_receive_peer_id == old_rte.local_adv_receive_peer_id) continue;
        // NO next-hop reachability gate here, deliberately: the reference picks the best
        // candidate whether or not its next hop resolves, and this path does not run
        // `route_select`, so §9.9's gate never gets a say. An unresolvable replacement is
        // installed, exactly as the reference installs it.
        if (!best) {
            best = candidate;
            continue;
        }
        ++local.decision_calls;
        // The incumbent best is the first argument here too, so a tie keeps the candidate found
        // on the earlier connection.
        if (best_rte_find(*best, *candidate, local.as_number, local.igp, local.deviations) == Better::B) {
            best = candidate;
        }
    }
    if (!best) return nullptr;
    // The Loc-RIB entry is a copy, as it is on the import hand-off path (9.6).
    RteEntryPtr copy = rte_entry_copy(*best);
    copy->admin = best->advertising_rtr_as_number == local.as_number ? local.ibgp_admin_distance
                                                                     : local.admin_distance;
    return copy;
}

std::size_t unfeasible_routes_process(LocalSystemInfo& local, std::vector<MpPrefix>& withdrawn,
                                      int withdrawing_peer_id) {
    std::size_t replaced = 0;
    for (const MpPrefix& prefix : withdrawn) {
        std::size_t pos = 0;
        RteEntryPtr old = local.loc_rib.find(prefix, &pos);
        if (old == nullptr) continue;
        // Only the peer that owned the best route can withdraw it.
        if (old->local_adv_receive_peer_id != withdrawing_peer_id) continue;
        RteEntryPtr replacement = replacement_route_find(local, *old);
        // The three cases, as the reference picks them: no replacement is a plain delete; a
        // replacement with the SAME admin distance is an in-place update, which leaves IP's entry
        // alone except for its next hop; a replacement with a different one has to be removed and
        // re-added, because IP keys its entry by protocol id and the two distances belong to two
        // different route protocols (BGP and iBGP).
        LocalSystemInfo::IpUpdate up;
        up.old_rte = old;
        up.new_rte = replacement;
        if (replacement == nullptr) {
            up.del = true;
        } else if (replacement->admin == old->admin) {
            up.update = true;
        } else {
            up.del = true;
            up.add = true;
        }
        if (local.install_into_ip) local.install_into_ip(up);
        // The same three flags drive the Loc-RIB, in the reference's order: delete, then update,
        // then insert at the position the deleted entry had.
        if (up.del) (void)local.loc_rib.ith_entry_delete(pos);
        if (up.update) local.loc_rib.ith_entry_replace(pos, replacement);
        if (up.add) local.loc_rib.ith_place_insert(pos, replacement);
        if (replacement) {
            local.new_rte_list.push_back(replacement);
            ++replaced;
        }
    }
    // The list is deliberately NOT pruned. `bgp_unfeasible_routes_process` (bgp.pr.c:2567-2678)
    // only ever reads it -- `op_prg_list_size` and `op_prg_list_access`, never a remove -- and
    // the reference states twice why. At bgp.pr.c:2930-2934, where the per-connection MRAI purge
    // is run: "We want to use the whole list of withdrawn routes, rather than the purged version
    // of it constructed below." And at bgp_support.ex.c:1536-1540, on the difference between
    // resetting and cancelling: cancelling a pending MRAI timer "should happen for all withdrawn
    // routes, even if they did not make it to the local RIB (but made it into the MRAI delayed
    // hash for this connection)".
    //
    // `new_routes_propagate` below already implements that correctly and says so in its own
    // comment -- it purges with the whole list and prunes per connection afterwards. Pruning here
    // was what starved it: a prefix this peer advertised but that never became the Loc-RIB best
    // left the list before the purge could see it, so a pending delayed advertisement of that
    // prefix to another peer was never cancelled. Finding B1.
    //
    // A stale comment in the reference at bgp.pr.c:2592-2594 claims the route "will be removed
    // from the list and added on only if the route existed in the local table"; no code in that
    // function does it, and this implementation read as though someone had implemented the
    // comment instead of the code.
    return replaced;
}

std::size_t absorb_new_routes(LocalSystemInfo& local, ConnInfo& conn) {
    const std::size_t n = conn.adj_rib_in.num_new_routes;
    if (n == 0) return 0;
    std::vector<RteEntryPtr>& list = conn.adj_rib_in.new_routes();
    std::size_t accepted = 0;
    // The reference's loop indexes with an increasing counter while removing, which visits every
    // other element of a longer list; walking the list by index is the same for a list whose size
    // equals the counter, and the whole list is cleared below either way (9.7).
    for (std::size_t i = 0; i < n && i < list.size(); ++i) {
        const RteEntryPtr& e = list[i];
        e->admin = conn.bgp_connection_type == ConnType::Ebgp ? local.admin_distance : local.ibgp_admin_distance;
        if (reachable_rte_process(local, e)) ++accepted;
    }
    list.clear();
    conn.adj_rib_in.num_new_routes = 0;
    return accepted;
}

std::size_t unreachable_routes_list_prune(ConnInfo& conn, std::vector<MpPrefix>& withdrawn,
                                          int withdrawing_peer_id) {
    std::vector<MpPrefix> kept;
    const SimTime now = conn.local_info != nullptr ? conn.local_info->now() : SimTime{};
    for (const MpPrefix& prefix : withdrawn) {
        const RteEntryPtr out = conn.adj_rib_out.find(prefix);
        if (out == nullptr || out->local_adv_receive_peer_id != withdrawing_peer_id) continue;
        kept.push_back(prefix);
        // A prefix that really is being withdrawn from this peer has its MRAI deadline reset, so
        // the next advertisement of it is held for a full interval. The jitter is drawn only when
        // the store has an entry, which is the reference's draw order.
        ConnAddrFamilyInfo* af = conn.af(prefix.family);
        if (af == nullptr || !af->mrai.has(prefix)) continue;
        double jitter = 0;
        if (conn.local_info != nullptr && conn.local_info->uniform) {
            jitter = conn.local_info->uniform(BGPC_MRAI_TIMER_JITTER);
        }
        af->mrai.reset_deadline(prefix, now + SimTime::from_seconds(af->mrai_timer_value + jitter));
    }
    withdrawn = std::move(kept);
    return withdrawn.size();
}

std::size_t new_routes_propagate(LocalSystemInfo& local, const std::vector<MpPrefix>* withdrawn, std::size_t n,
                                 int source_peer_id) {
    std::size_t touched = 0;
    // Connection-list order (19.6). EVERY established connection is visited, the source one
    // included: the skip below is per route, not per connection.
    for (const ConnInfoPtr& conn : local.conn_list) {
        if (conn->bgp_connection_state != ConnState::Established) continue;
        for (std::size_t i = 0; i < n && i < local.new_rte_list.size(); ++i) {
            const RteEntryPtr& rte = local.new_rte_list[i];
            // A route is not sent back to the peer that advertised it -- but another peer's
            // route in the same batch is, which is how a replacement reaches the peer whose own
            // route went away.
            if (conn->peer_id == rte->local_adv_receive_peer_id) continue;
            const SendPreprocessResult r = route_send_preprocess(local, *conn, rte);
            if (!r.route) continue;
            conn->adj_rib_out.new_routes().push_back(r.route);
            ++conn->adj_rib_out.num_new_routes;
        }
        if (withdrawn != nullptr && conn->peer_id != source_peer_id) {
            // The MRAI store is purged with the WHOLE list first, so a withdrawal is never
            // queued behind a delayed advertisement of the same prefix (5.5) -- and a prefix with
            // no entry in the store gets one, so its first later advertisement to this peer is
            // delayed. A prefix whose family this connection does not carry is skipped.
            for (const MpPrefix& prefix : *withdrawn) {
                ConnAddrFamilyInfo* af = conn->af(prefix.family);
                if (af == nullptr) continue;
                MraiStore::Env env;
                env.now = local.now();
                env.mrai_seconds = af->mrai_timer_value;
                if (local.uniform) {
                    env.jitter = [&local] { return local.uniform(BGPC_MRAI_TIMER_JITTER); };
                }
                (void)af->mrai.purge_one(prefix, env);
            }
            // ... and the list this peer actually gets is pruned to the prefixes its own
            // Adj-RIB-Out holds from the withdrawing peer (9.11).
            std::vector<MpPrefix> list = *withdrawn;
            (void)unreachable_routes_list_prune(*conn, list, source_peer_id);
            if (!list.empty()) {
                (void)conn->adj_rib_out.unreachable_routes_withdraw(list);
                conn->unreachable_rte_list = std::move(list);
                conn->unreachable_rte_exists = true;
            } else {
                conn->unreachable_rte_list.reset();
            }
        }
        if (conn->unreachable_rte_exists || conn->adj_rib_out.num_new_routes > 0) ++touched;
    }
    return touched;
}

// ---- 14.1 network statements -------------------------------------------------------------------

std::size_t external_networks_read(LocalSystemInfo& local, const BgpConfig& cfg) {
    std::size_t added = 0;
    // The IPv4 address family first, then the IPv6 one, as the reference reads them.
    for (AddrFamily family : {AddrFamily::Ipv4, AddrFamily::Ipv6}) {
        const AddrFamilyConfig* af = cfg.family_of(family);
        if (af == nullptr) continue;
        for (const NetworkStatement& n : af->network_statements) {
            const netaddr::Ipv4Prefix prefix = network_statement_prefix(n);
            MpPrefix mp = MpPrefix::of(prefix);
            auto attrs = std::make_shared<PathAttrs>(default_path_attrs_create(PathOrigin::Igp));
            // The MED of a `network` route is the IGP metric of the matching IP route, when one
            // exists, and the default MED (0) otherwise.
            const IgpMetricQuery::Entry e = local.igp.at(prefix.network());
            if (e.found) attrs->multi_exit_disc = static_cast<std::int64_t>(e.least_cost);
            auto rte = rte_entry_create(mp, std::move(attrs), BGPC_NETWORK_REACHABILITY_PEER_ID, 0);
            // Inserted UNCONDITIONALLY, so a `network` statement always wins over a
            // redistributed route for the same prefix. `network` routes never reach IP.
            std::size_t pos = 0;
            if (local.loc_rib.find(mp, &pos) != nullptr) {
                local.loc_rib.ith_entry_replace(pos, rte);
            } else {
                local.loc_rib.ith_place_insert(pos, rte);
            }
            if (std::find(local.nlri_routes.begin(), local.nlri_routes.end(), mp) == local.nlri_routes.end()) {
                local.nlri_routes.push_back(mp);
            }
            ++added;
        }
    }
    return added;
}

// ---- 14.2.3 redistribution ---------------------------------------------------------------------

namespace {

// `bgp_support_rte_entry_create` plus `bgp_redist_get_best_route` (bgp.pr.c:3880-3906): build the
// candidate entry and run it through the redistribution route map. Both halves of
// `bgp_ext_rte_ind_handle` share this; the reference does it ONCE, before the
// `BgpC_State_Init_Too` branch at :3910, so the pre-start path and the running path agree about
// what a route looks like and about whether it passed the filters. A null return is the
// reference's `route_passed_filters == OPC_FALSE`, which a withdraw also produces
// (`bgp_redist_get_best_route` returns false for `IPC_REDIST_TYPE_WITHDRAW` at :3366-3376).
RteEntryPtr redist_rte_entry_build(LocalSystemInfo& local, const RedistRoute& r) {
    if (r.action == RedistAction::Withdraw) return nullptr;
    std::shared_ptr<PathAttrs> attrs;
    if (r.vrf) {
        // The VRF branch builds the attributes by hand: ORIGIN Igp, LOCAL_PREF 100, MED 0.
        attrs = std::make_shared<PathAttrs>(default_path_attrs_create(PathOrigin::Igp));
        attrs->local_pref = BGPC_DEFAULT_LOCAL_PREF;
        attrs->multi_exit_disc = BGPC_DEFAULT_MULTI_EXIT_DISC;
        attrs->originator_id = netaddr::Ipv4Address{};
    } else {
        // The ordinary case: ORIGIN Incomplete, which matters for decision step 5.
        attrs = std::make_shared<PathAttrs>(default_path_attrs_create(PathOrigin::Incomplete));
        attrs->multi_exit_disc = static_cast<std::int64_t>(r.metric);
    }
    // A redistributed route gets the iBGP administrative distance, not the eBGP one.
    auto rte = rte_entry_create(r.prefix, std::move(attrs), BGPC_REDIST_ROUTE_PEER_ID, local.ibgp_admin_distance);
    if (!r.route_map.empty() && local.policy_engine != nullptr) {
        FilterSpec spec;
        spec.route_map = r.route_map;
        bool edited = false;
        if (!rte_filter_policy_apply(rte, spec, /*rte_received=*/true, &edited, ConnType::None,
                                     local.policy_context())) {
            if (local.stats != nullptr) local.stats->policy_discard();
            return nullptr;
        }
    }
    return rte;
}

}  // namespace

bool ext_rte_ind_handle(LocalSystemInfo& local, const RedistRoute& r,
                        std::vector<MpPrefix>* withdrawn) {
    // WHO TOUCHES IP ON THIS PATH, branch by branch. `bgp_ext_rte_ind_handle`
    // (bgp.pr.c:3702-4405) has eight live branches and exactly one of them hands a route to
    // `bgp_update_ip_tables` -- the withdrawal-with-replacement branch at :4233 -- and what it
    // installs there is the REPLACEMENT, which came out of a peer's Adj-RIB-In, not the
    // redistributed route. The one other IP action is a bare delete at :4160, of the BGP-owned
    // entry that a redistributed route displaces. The rule behind both: a redistributed route
    // arrived FROM IP and is never pushed back into it; BGP's IP entries are only ever routes it
    // learnt from a peer. See the register's B4. (Adapted from the reference, provenance marked
    // per CONTRACT.md.)
    if (r.action == RedistAction::Withdraw) {
        std::size_t pos = 0;
        RteEntryPtr old = local.loc_rib.find(r.prefix, &pos);
        if (old == nullptr || old->local_adv_receive_peer_id != BGPC_REDIST_ROUTE_PEER_ID) return false;
        // Before the Loc-RIB row goes, look for a replacement in every peer's Adj-RIB-In
        // (bgp.pr.c:4211). This is the same call `unfeasible_routes_process` makes; it was
        // missing here entirely, which is the register's B3.
        RteEntryPtr replacement = replacement_route_find(local, *old);
        if (replacement != nullptr) {
            // The reference's four actions, in its order (bgp.pr.c:4212-4244).
            // 1: swap the Loc-RIB row for the replacement.
            local.loc_rib.ith_entry_replace(pos, replacement);
            // 3: the replacement goes onto the new-route list, so it is propagated onward.
            local.new_rte_list.push_back(replacement);
            // 4: and into IP -- a plain ADD, with no old route and nothing to delete, because
            // the redistributed route it replaces was never in IP as a BGP route.
            LocalSystemInfo::IpUpdate up;
            up.new_rte = replacement;
            up.add = true;
            if (local.install_into_ip) local.install_into_ip(up);
        } else {
            // No replacement anywhere: the row is deleted and IP is left alone
            // (bgp.pr.c:4245-4260 touches neither `bgp_update_ip_tables` nor
            // `Inet_Cmn_Rte_Table_Route_Delete`). We used to push a delete here, which is B4 on
            // the withdrawal side: there was nothing of ours in IP to delete.
            (void)local.loc_rib.ith_entry_delete(pos);
        }
        // 2, and the no-replacement case alike: either way the prefix is marked withdrawn and
        // the withdrawal is propagated (`route_withdraw` at bgp.pr.c:4221 and :4259, consumed by
        // `bgp_new_routes_propagate` at :4370-4372).
        if (withdrawn != nullptr) withdrawn->push_back(r.prefix);
        return true;
    }
<<<<<<< HEAD
    RteEntryPtr rte = redist_rte_entry_build(local, r);
    if (rte == nullptr) return false;
    // A `network` statement for the same prefix wins, because it was inserted unconditionally
    // and carries peer id -1 (14.1).
    std::size_t pos = 0;
    RteEntryPtr old = local.loc_rib.find(r.prefix, &pos);
    if (old != nullptr && old->local_adv_receive_peer_id == BGPC_NETWORK_REACHABILITY_PEER_ID) return false;

=======
    std::shared_ptr<PathAttrs> attrs;
    if (r.vrf) {
        // The VRF branch builds the attributes by hand: ORIGIN Igp, LOCAL_PREF 100, MED 0.
        attrs = std::make_shared<PathAttrs>(default_path_attrs_create(PathOrigin::Igp));
        attrs->local_pref = BGPC_DEFAULT_LOCAL_PREF;
        attrs->multi_exit_disc = BGPC_DEFAULT_MULTI_EXIT_DISC;
        attrs->originator_id = netaddr::Ipv4Address{};
    } else {
        // The ordinary case: ORIGIN Incomplete, which matters for decision step 5.
        attrs = std::make_shared<PathAttrs>(default_path_attrs_create(PathOrigin::Incomplete));
        attrs->multi_exit_disc = static_cast<std::int64_t>(r.metric);
    }
    // A redistributed route gets the iBGP administrative distance, not the eBGP one.
    auto rte = rte_entry_create(r.prefix, std::move(attrs), BGPC_REDIST_ROUTE_PEER_ID, local.ibgp_admin_distance);
    if (!r.route_map.empty() && local.policy_engine != nullptr) {
        FilterSpec spec;
        spec.route_map = r.route_map;
        bool edited = false;
        if (!rte_filter_policy_apply(rte, spec, /*rte_received=*/true, &edited, ConnType::None,
                                     local.policy_context())) {
            if (local.stats != nullptr) local.stats->policy_discard();
            return false;
        }
    }
    // A `network` incumbent (peer id -1) is NOT refused here. The reference's test at
    // bgp.pr.c:4112 is an equality between the incumbent's peer id and the new route's, and the
    // new route on this path always carries -2 (:3881-3883), so -1 against -2 FAILS and the
    // handler falls into the else at :4130, which runs the comparator at :4138. The refusal that
    // stood here agreed with the comparator's verdict in the ordinary case -- a `network` route
    // has ORIGIN Igp and a non-VRF redistributed one ORIGIN Incomplete, so decision step 5
    // decides for the incumbent -- but not once a redistribution route map has set the new
    // route's WEIGHT or LOCAL_PREF, which steps 0 and 2 read first, or its ORIGIN, which ties
    // step 5 and moves the contest to the MED at step 6. B5.
    //
>>>>>>> worktree-agent-adbe5bd60de50e317
    // NOT `reachable_rte_process`. The selection half is the same -- find the incumbent, replace
    // one from the same peer without comparing, otherwise run the comparator (bgp.pr.c:4092,
    // :4112, :4137, and the no-incumbent case at :4285) -- but the IP half is not. B4.
    const RouteSelectResult sel = route_select(local, rte);
    if (!sel.selected) return false;
    local.new_rte_list.push_back(rte);
    if (sel.old_rte != nullptr && sel.old_rte->local_adv_receive_peer_id != BGPC_REDIST_ROUTE_PEER_ID) {
        // The incumbent is not itself a redistributed route and a redistributed one has just
        // beaten it. Any IP entry BGP owns for this prefix has to go, and nothing takes its
        // place: IP already holds the redistributing protocol's own row for this prefix. A bare
        // delete, keyed by the OLD route's administrative distance (bgp.pr.c:4152-4163). The
        // reference issues it for ANY non-redistributed incumbent, a `network` one included; for
        // a `network` incumbent (admin 0) it is a no-op at the FIB, because a `network` route
        // never entered IP, and the admin distance still selects the eBGP protocol id.
        LocalSystemInfo::IpUpdate up;
        up.old_rte = sel.old_rte;
        up.del = true;
        if (local.install_into_ip) local.install_into_ip(up);
    }
    // Then the Loc-RIB, in the reference's order: IP first, table second.
    if (sel.old_rte == nullptr) {
        local.loc_rib.ith_place_insert(sel.old_pos, rte);
    } else {
        local.loc_rib.ith_entry_replace(sel.old_pos, rte);
    }
    return true;
}

bool ext_rte_ind_init_too_handle(LocalSystemInfo& local, const RedistRoute& r) {
    // The pre-start half of `bgp_ext_rte_ind_handle`: the block the reference guards with
    // `BgpC_State_Init_Too == state` (bgp.pr.c:3910-4078), reached from the Init_too self
    // transition tr_584 (:6398, action `EXT_ROUTE_IND_INIT`, defined at :92). It returns at :4078
    // before any of the running-state code, so nothing here goes near the Loc-RIB, IP, the
    // new-route list or propagation -- the reference says so in as many words at :4070-4071, "The
    // BGP process has not yet started. This new route will not be propagated until BGP is
    // started." Register B2. (Adapted from the reference, provenance marked per CONTRACT.md.)
    RteEntryPtr rte = redist_rte_entry_build(local, r);
    const bool passed_filters = rte != nullptr;

    // The list is a plain list, scanned linearly by prefix, not the sorted RIB array
    // (bgp.pr.c:3923-3933).
    auto it = std::find_if(local.unported_rte_list.begin(), local.unported_rte_list.end(),
                           [&r](const RteEntryPtr& e) { return e->dest_prefix == r.prefix; });

    if (it == local.unported_rte_list.end()) {
        // Nothing parked for this prefix (bgp.pr.c:4038-4065): park it if it passed, otherwise
        // there is nothing to withdraw and the route is simply dropped.
        if (!passed_filters) return false;
        local.unported_rte_list.push_back(std::move(rte));
        return true;
    }

    if (!passed_filters) {
        // Nothing passes the filters any more -- a withdraw, or a route map that now rejects the
        // route. The parked entry is removed (bgp.pr.c:4007-4029). The reference guards this with
        // "is the parked entry from the same source", which on this list is always true: every
        // entry on it was created at :3880-3882 with `BGPC_REDIST_ROUTE_PEER_ID`, so the
        // "not a redistributed route, nothing to withdraw" arm at :4030-4037 is unreachable. The
        // test is written out anyway, because it is the reference's and costs nothing.
        if ((*it)->local_adv_receive_peer_id != BGPC_REDIST_ROUTE_PEER_ID) return false;
        local.unported_rte_list.erase(it);
        return true;
    }

    if ((*it)->local_adv_receive_peer_id == rte->local_adv_receive_peer_id) {
        // Same source: the parked entry is replaced without comparing, so the newest metric wins
        // (bgp.pr.c:3941-3968). The reference removes the old entry and appends the new one at
        // the TAIL, which reorders the list; the order is not observable, because the drain
        // inserts each entry at its sorted Loc-RIB position, but it is kept for faithfulness.
        local.unported_rte_list.erase(it);
        local.unported_rte_list.push_back(std::move(rte));
        return true;
    }
    // Different source: the comparator decides (bgp.pr.c:3977-4005). Unreachable for the same
    // reason as the branch above; kept because the reference has it.
    if (best_rte_find(**it, *rte, local.as_number, local.igp, local.deviations) != Better::B) return false;
    local.unported_rte_list.erase(it);
    local.unported_rte_list.push_back(std::move(rte));
    return true;
}

std::size_t unported_routes_port(LocalSystemInfo& local) {
    // bgp.pr.c:5885-5897. Every parked route is handed to `bgp_support_rte_entry_insert` and the
    // list is then freed -- after this the speaker is running and the live path handles the next
    // indication. Nothing is written to IP, and the reference states why at :5883-5884: "All the
    // entries in the unported route list are redistributed routes. So there is no need to add
    // these to the IP common route table." That is B4's rule, on this path.
    const std::size_t n = local.unported_rte_list.size();
    for (RteEntryPtr& e : local.unported_rte_list) {
        (void)local.loc_rib.rte_entry_insert(std::move(e));
    }
    local.unported_rte_list.clear();
    return n;
}

// ---- 14.3 route files ---------------------------------------------------------------------------

std::vector<RouteFileEntry> route_file_parse(LocalSystemInfo& local, std::span<const std::string> lines) {
    std::vector<RouteFileEntry> out;
    for (const std::string& line : lines) {
        std::string_view s = line;
        while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
        if (s.empty() || s.front() == '#') continue;
        const std::size_t sep = s.find_first_of(" \t");
        const std::string_view prefix_text = s.substr(0, sep);
        const auto prefix = netaddr::Ipv4Prefix::parse(prefix_text);
        if (!prefix) {
            local.log(LogKind::InvalidLineInRouteFile, line);
            continue;
        }
        RouteFileEntry e;
        e.dest_prefix = MpPrefix::of(*prefix);
        e.path_attrs = default_path_attrs_create(PathOrigin::Igp);
        if (sep != std::string_view::npos) {
            std::string_view rest = s.substr(sep + 1);
            if (!as_path_parse(rest, e.path_attrs)) {
                local.log(LogKind::InvalidLineInRouteFile, line);
                continue;
            }
        }
        out.push_back(std::move(e));
    }
    return out;
}

// ---- 12.4 the periodic scan ---------------------------------------------------------------------

ScanResult periodic_scan(LocalSystemInfo& local, bool fib_changed_recently, bool node_in_failure) {
    ScanResult out;
    // The whole body is guarded by "the FIB's last update is within one scan period", so a quiet
    // network costs one comparison per period.
    if (!fib_changed_recently) return out;
    // The metric part comes FIRST: collect the `network`-statement routes whose IGP metric
    // changed onto the speaker's hand-off list, so the caller propagates them to every
    // established neighbour with the REDISTRIBUTED peer id (12.4).
    for (const MpPrefix& prefix : local.nlri_routes) {
        RteEntryPtr rte = local.loc_rib.find(prefix);
        if (rte == nullptr || !rte->path_attrs) continue;
        const netaddr::Ipv4Address addr = prefix.family == AddrFamily::Ipv6 ? netaddr::Ipv4Address{} : prefix.v4;
        const IgpMetricQuery::Entry e = local.igp.at(addr);
        if (!e.found) continue;
        const auto metric = static_cast<std::int64_t>(e.least_cost);
        if (rte->attrs().multi_exit_disc == metric) continue;
        rte->attrs().multi_exit_disc = metric;
        out.nlri_metric_changes.push_back(prefix);
        local.new_rte_list.push_back(rte);
        // The fourth convergence trigger site: it names the Loc-RIB handle directly, with no
        // table-type guard (9.8).
        if (local.convergence_hook) local.convergence_hook();
    }
    // Then the neighbour part, under THREE guards: the session is Idle, the neighbour address is
    // in the IP route table, and this node is not in "Node Failure" -- the recovery interrupt
    // does not by itself put the speaker back into Active. And a reachable neighbour is
    // re-connected only from the INITIATING side (12.4).
    if (node_in_failure) return out;
    for (const ConnInfoPtr& conn : local.conn_list) {
        if (conn->bgp_connection_state != ConnState::Idle) continue;
        if (!local.next_hop_reachable || !local.next_hop_reachable(conn->neighbor_ip_address)) continue;
        if (!conn->locally_initiated) continue;
        out.peers_up_again.push_back(conn->peer_id);
    }
    return out;
}

}  // namespace netlab::bgp
