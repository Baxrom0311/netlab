#include "netlab/ip/fib.hpp"

#include <algorithm>
#include <utility>
#include <vector>

namespace netlab::ip {

namespace {
// Equal admin distance from the SAME protocol means multipath; from a different protocol the
// loser becomes a backup (spec 13.2, 20.13).
bool same_owner(const RouteEntry& e, RouteProto p, std::int64_t src) {
    return e.proto == p && e.source_id == src;
}
}  // namespace

void Fib::register_install_hook(RouteProto p, std::int64_t source_id, InstallHook h) {
    hooks_[{p, source_id}] = std::move(h);
}

void Fib::register_routing_process(RouteProto p, std::int64_t source_id, process::ProHandle handle,
                                   std::vector<RouteProto> redist_sources) {
    // Sorted and deduplicated, so the stored filter is a pure function of the configuration and
    // not of the order the configuration was read in.
    std::sort(redist_sources.begin(), redist_sources.end());
    redist_sources.erase(std::unique(redist_sources.begin(), redist_sources.end()), redist_sources.end());
    const auto key = std::pair<RouteProto, std::int64_t>{p, source_id};
    for (RoutingProcess& r : procs_) {
        if (std::pair<RouteProto, std::int64_t>{r.proto, r.source_id} == key) {
            r.handle = handle;
            r.redist_sources = std::move(redist_sources);
            return;
        }
    }
    // Inserted at the first position whose key is greater, so the walk order is a pure function
    // of the identities, never of the registration order (spec-ip-routing-core.md 3.4).
    const auto at = std::find_if(procs_.begin(), procs_.end(), [&key](const RoutingProcess& r) {
        return std::pair<RouteProto, std::int64_t>{r.proto, r.source_id} > key;
    });
    procs_.insert(at, RoutingProcess{p, source_id, handle, std::move(redist_sources)});
}

void Fib::unregister_routing_process(RouteProto p, std::int64_t source_id) {
    const auto key = std::pair<RouteProto, std::int64_t>{p, source_id};
    procs_.erase(std::remove_if(procs_.begin(), procs_.end(),
                                [&key](const RoutingProcess& r) {
                                    return std::pair<RouteProto, std::int64_t>{r.proto, r.source_id} == key;
                                }),
                 procs_.end());
}

void Fib::touch() {
    const SimTime t = now();
    // The FIRST update writes a sample too. `ip_cmn_rte_table_last_update_time_set`
    // (ip/ip_cmn_rte_table.ex.c:3996-3998) writes `current_time - last_update_time`
    // unconditionally, and `last_update_time` is seeded with `op_sim_time()` when the table is
    // created (:410) rather than left unset -- so the first sample is the interval from the
    // table's creation to its first change, not a suppressed one. Ours skipped it. `last_update_`
    // starts at zero here, which is that creation time for a table built at initialisation, as
    // every standard node's is. Finding I17 in docs/reference-findings.md.
    stat(FibStat::TimeBetweenUpdates, (t - last_update_).seconds());
    last_update_ = t;
    // The per-flow hop cache is NOT cleared here (finding I9). The reference keeps its dest-src
    // entries across a table change and re-validates each one lazily on use
    // (`ip_cmn_rte_table.ex.c:4129-4162`): it re-looks-up only when the table moved since the
    // entry was stamped, and re-picks only when the entry the lookup now matches is a different
    // one. An unrelated routing update therefore leaves every live flow on the path it had.
}

bool Fib::resolvable_without_default(netaddr::Ipv4Address a) const {
    if (resolve_port_ && resolve_port_(a).is_real()) return true;
    return tree_.lookup(a).has_value();
}

AddResult Fib::add(const netaddr::Ipv4Prefix& prefix, const NextHop& hop, RouteProto proto,
                   std::uint32_t admin_distance, std::int64_t source_id, AddOptions opt) {
    const CallScope scope(*this);
    AddResult res;
    if (prefix.network().is_multicast()) return res;

    NextHop h = hop;
    h.insert_time = now();
    // Port-info verification: unless the next hop is explicitly indirect, it must sit on a local
    // network, and the port info is corrected to the interface that contains it (spec 13.2).
    if (!opt.indirect_next_hop && !h.port.is_real() && resolve_port_ && !h.addr.is_unspecified()) {
        const PortInfo p = resolve_port_(h.addr);
        if (p.is_real()) h.port = p;
    }
    if (!opt.indirect_next_hop && !h.port.defined() && !h.addr.is_unspecified()) {
        // Keep it for later: a static route whose next hop is not yet resolvable (spec 13.4).
        // Static routes are the only kind the reference holds back: `ip_cmn_rte_static_route_add`
        // keeps its own resolved / unresolved lists (`ip_cmn_rte_table.ex.c:2346-2406`).
        if (proto == RouteProto::Static) {
            // Finding I22: the lookup happens AT ADD TIME. `ip_cmn_rte_static_route_add`
            // (`ip_cmn_rte_table.ex.c:2308-2420`) decides resolved-or-not before it files the
            // route anywhere: `:2367-2369` is
            // `if ((OPC_COMPCODE_FAILURE == inet_cmn_rte_table_lookup (route_table, next_hop, ...,
            // &route_to_next_hop)) || (ip_cmn_rte_table_entry_is_default (route_to_next_hop)))`,
            // whose true arm sets `add_route = OPC_FALSE` and only then parks the entry on
            // `unresolved_static_route_lists` (`:2403`); the false arm adds it immediately and
            // flags the resolving route (`:2399`). Ours parked unconditionally, so a static route
            // offered AFTER the route that resolves its next hop stayed unresolved until some
            // unrelated insert happened to trigger `queue_recheck`. The resolving route's port
            // info is still not copied in -- that is finding I15 and the reason for
            // `indirect_next_hop`.
            if (const auto m = tree_.lookup(h.addr); m.has_value()) {
                if (RouteEntry* via = tree_.find(m->prefix); via != nullptr) via->resolves_static = true;
                AddOptions o = opt;
                o.indirect_next_hop = true;
                return add(prefix, hop, proto, admin_distance, source_id, o);
            }
            unresolved_.emplace(hop.addr.value(),
                                Unresolved{prefix, hop, proto, admin_distance, source_id, opt});
            return res;
        }
        // Finding I2. Every other protocol's route goes in with the port info it came with.
        // `ip_cmn_rte_table_port_info_verify` (`ip_cmn_rte_table.ex.c:469-575`) writes a log
        // entry and, when the next hop turns out to be directly connected after all, corrects
        // the port info -- but it returns void and has no refusal path, and its one caller
        // (`:658-664`) ignores it and inserts the route. The ordinary BGP case, a next hop
        // reached through the IGP, is exactly this; `inet_cmn_rte_table_recursive_lookup_cache`
        // (`:4521-4560`) resolves it per packet, which `lookup()` below already does.
    }

    // The call observer sees the route here, once it is going into the table now: after the port
    // is resolved, and after a static route that is held back has been parked above. That one is
    // seen when it is offered again on resolution, through the nested add() of the recheck or of
    // the branch above, so each static route reaches the observer once, when it goes in.
    if (observer_) observe({FibCallKind::Add, prefix, h, proto, admin_distance, source_id, opt});

    if (prefix.is_default()) return add_default(prefix, h, proto, admin_distance, source_id);

    RouteEntry* existing = tree_.find(prefix);
    if (existing == nullptr) {
        RouteEntry e;
        e.prefix = prefix;
        e.proto = proto;
        e.source_id = source_id;
        e.admin_distance = admin_distance;
        e.insert_time = now();
        e.hops.push_back(h);
        e.hidden = proto == RouteProto::Local;
        tree_.insert(prefix, e);
        // The entry count always grows; only the statistic writes are suppressed for a hidden
        // `Local` route (spec 13.8, correction 20.34).
        ++entries_;
        // A backup promotion writes nothing at all, and that is the reference's own arrangement
        // rather than an omission of ours: its delete path never removes the ptree entry when a
        // backup exists -- the deletion statistics at ip/ip_cmn_rte_table.ex.c:3557-3559 sit in
        // the `else` branch opened at :3503, "There is no protocol with an entry in the backup
        // list for this destination" -- it only poisons the dying entry's distance to
        // `OPC_INT_INFINITY` (:3309) and calls the backup protocol's install proc. That install
        // re-enters Entry_Add, which now takes the better-distance branch, not the creation
        // branch, so no `Entry_Add`, no `Any_Update` and no `Size` is written either. Ours erases
        // and re-creates, which is an implementation choice, so the statistics have to be
        // suppressed explicitly. Finding I13 in docs/reference-findings.md.
        if (!e.hidden && !promoting_) {
            stat(FibStat::RouteAdditions, 1.0);
            stat(FibStat::TotalUpdates, 1.0);
            stat(FibStat::Size, static_cast<double>(entries_));
        }
        touch();
        announce(RedistAction::Add, *tree_.find(prefix));
        res.outcome = AddOutcome::Created;
        res.changed_forwarding = true;
        queue_recheck(prefix);
        return res;
    }

    if (opt.only_if_absent) {
        res.outcome = AddOutcome::Backed;
        return res;
    }

    if (same_owner(*existing, proto, source_id) && existing->admin_distance == admin_distance) {
        auto it = std::find(existing->hops.begin(), existing->hops.end(), h);
        if (it != existing->hops.end()) {
            // Finding I17, the half that is reachable without splitting this function. Matching an
            // existing hop and writing its metric is not `Entry_Add` case 2 at all -- that case
            // appends -- it is `ip_cmn_rte_next_hop_update` (ip_cmn_rte_table.ex.c:5983-6043),
            // which the reference reaches only through `Inet_Cmn_Rte_Table_Entry_Update`. It
            // always sets the metric and the insertion time (`:6032`, `:6038`) and returns
            // `changed`, and `Inet_Cmn_Rte_Table_Entry_Update:3908-3913` writes
            // `IpC_Rte_Table_Next_Hop_Update` and `IpC_Rte_Table_Any_Update` on a non-zero
            // `changed` -- which a matched hop always gives, the counter being incremented
            // unconditionally at `:6039`.
            it->metric = h.metric;
            it->insert_time = h.insert_time;
            stat(FibStat::NextHopUpdates, 1.0);
            stat(FibStat::TotalUpdates, 1.0);
        } else {
            existing->hops.push_back(h);
        }
        // No `Total Number of Updates` sample for the APPEND: the reference's case 2 -- the owning protocol
        // offering another next hop for the same prefix -- adds the hop and sets the last-update
        // time, and writes no statistic (ip/ip_cmn_rte_table.ex.c:755-786; the only
        // `IpC_Rte_Table_Any_Update` write in `Inet_Cmn_Rte_Table_Entry_Add_Options` is at :1021,
        // in the branch that creates an entry). Finding I13.
        touch();
        announce(RedistAction::Update, *existing);
        res.outcome = AddOutcome::HopAdded;
        res.changed_forwarding = true;
        return res;
    }

    if (admin_distance < existing->admin_distance) {
        Backup b{existing->proto, existing->admin_distance, existing->source_id};
        RouteEntry e;
        e.prefix = prefix;
        e.proto = proto;
        e.source_id = source_id;
        e.admin_distance = admin_distance;
        e.insert_time = now();
        e.hops.push_back(h);
        e.hidden = proto == RouteProto::Local;
        e.backups = existing->backups;
        e.backups.insert(e.backups.begin(), b);
        e.resolves_default = existing->resolves_default;
        e.resolves_static = existing->resolves_static;
        tree_.insert(prefix, e);
        // Nor here: the reference's case 3 hands the prefix to the better protocol through
        // `ip_cmn_rte_entry_replace` (:859, defined at :5848) and sets the last-update time
        // (:873, :877). That function writes no statistic -- there is no `op_stat_write` anywhere
        // between :3997 and :8066 in the file. Finding I13.
        touch();
        announce(RedistAction::Update, *tree_.find(prefix));
        res.outcome = AddOutcome::Replaced;
        res.changed_forwarding = true;
        queue_recheck(prefix);
        return res;
    }

    // Equal (different protocol) or worse: the new route is only a backup.
    //
    // Adapted from the reference's `ip_cmn_rte_enter_backup`
    // (ip/ip_cmn_rte_table.ex.c:5672-5754), which decides two things this used to get wrong.
    //
    // A protocol that already holds a slot is refused outright (`:5734-5738` returns false), so a
    // second offer from it does NOT restate the distance the list has stored. Ours overwrote it,
    // which could reorder the list behind the protocol's back.
    //
    // The insert position counts only the entries whose distance is STRICTLY LOWER
    // (`:5742-5745`), so a new entry whose distance equals an incumbent's is placed BEFORE that
    // incumbent -- and `:5753` then reports it as the new best backup. Ours appended and sorted
    // stably, which kept the incumbent in front. Note that the register recorded this the other
    // way round ("ours overwrites on equal distance; the reference keeps the incumbent"); it is
    // the reference that promotes the newcomer. Finding I3 in docs/reference-findings.md.
    // Directly-connected and custom protocols are refused a backup slot outright
    // (ip/ip_cmn_rte_table.ex.c:5689-5697: `proto_type >= IPC_INITIAL_CUSTOM_RTE_PROTOCOL_ID`, which
    // is 100 at include/ip_cmn_rte_table.h:154, or `== IpC_Dyn_Rte_Directly_Connected`, which is 0 at
    // :58). Ours accepted both. `Local` is deliberately NOT in this test: the reference's
    // `IpC_Dyn_Rte_Local` is 18 (`:76`), the same number our own enum gives it, and 18 satisfies
    // neither half of that condition. Finding I17.
    if (proto == RouteProto::DirectlyConnected || proto == RouteProto::Custom) {
        res.outcome = AddOutcome::Backed;
        return res;
    }
    const Backup b{proto, admin_distance, source_id};
    const auto it = std::find_if(existing->backups.begin(), existing->backups.end(),
                                 [&](const Backup& x) { return x.proto == proto && x.source_id == source_id; });
    if (it == existing->backups.end()) {
        std::ptrdiff_t at = 0;
        for (const Backup& x : existing->backups) {
            if (x.admin_distance < admin_distance) ++at;
        }
        existing->backups.insert(existing->backups.begin() + at, b);
    }
    if (is_connected_proto(existing->proto)) announce(RedistAction::Update, *existing);
    res.outcome = AddOutcome::Backed;
    return res;
}

AddResult Fib::add_default(const netaddr::Ipv4Prefix& prefix, const NextHop& hop, RouteProto proto,
                           std::uint32_t admin_distance, std::int64_t source_id) {
    AddResult res;
    res.outcome = AddOutcome::DefaultStored;
    auto it = std::find_if(defaults_.begin(), defaults_.end(), [&](const DefaultCandidate& c) {
        return c.prefix == prefix && c.proto == proto && c.source_id == source_id;
    });
    if (it == defaults_.end()) {
        DefaultCandidate c;
        c.prefix = prefix;
        c.proto = proto;
        c.source_id = source_id;
        c.admin_distance = admin_distance;
        c.hops.push_back(hop);
        defaults_.push_back(c);
        // A default route is NOT a table entry: it writes `Total Number of Updates` and nothing
        // else. `ip_cmn_rte_default_route_add` (ip/ip_cmn_rte_table.ex.c:1216) writes
        // `IpC_Rte_Table_Any_Update` alone -- no `Entry_Add`, no `Size` -- and the table's
        // `num_entries` is touched in exactly two places in the whole file, the creation of a
        // real entry (:987) and its deletion (:3535), neither of which a /0 route reaches. Ours
        // counted the candidate and wrote both other statistics, which offset
        // `Route Table.Size (number of entries)` by the number of default routes for the rest of
        // the run. Finding I12 in docs/reference-findings.md.
        stat(FibStat::TotalUpdates, 1.0);
    } else {
        // The owner announced another gateway for the same prefix: an equal-cost default route,
        // exactly as a second next hop of any other prefix (multipath, spec 13.2/13.5).
        it->admin_distance = admin_distance;
        auto h = std::find(it->hops.begin(), it->hops.end(), hop);
        if (h != it->hops.end()) {
            h->metric = hop.metric;
        } else {
            it->hops.push_back(hop);
        }
        stat(FibStat::TotalUpdates, 1.0);
    }
    touch();
    recompute_gateway();
    res.changed_forwarding = true;
    queue_recheck(std::nullopt);
    return res;
}

bool Fib::delete_default(const netaddr::Ipv4Prefix& prefix, RouteProto proto, std::int64_t source_id,
                         const netaddr::Ipv4Address* next_hop) {
    auto it = std::find_if(defaults_.begin(), defaults_.end(), [&](const DefaultCandidate& c) {
        return c.prefix == prefix && c.proto == proto && c.source_id == source_id;
    });
    if (it == defaults_.end()) return false;
    if (next_hop != nullptr) {
        auto h = std::find_if(it->hops.begin(), it->hops.end(),
                              [&](const NextHop& x) { return x.addr == *next_hop; });
        if (h == it->hops.end()) return false;
        it->hops.erase(h);
        stat(FibStat::NextHopUpdates, 1.0);
        stat(FibStat::TotalUpdates, 1.0);
        if (!it->hops.empty()) {
            touch();
            recompute_gateway();
            return true;
        }
    }
    defaults_.erase(it);
    // The mirror of the addition above: `ip_cmn_rte_default_route_delete`
    // (ip/ip_cmn_rte_table.ex.c:1324) writes `Any_Update` alone, and the entry count stays where
    // it was because the candidate was never in it (finding I12).
    stat(FibStat::TotalUpdates, 1.0);
    touch();
    recompute_gateway();
    return true;
}

void Fib::recompute_gateway() {
    // Resolution: a candidate is usable when at least one of its next hops is directly reachable
    // or resolvable through a non-default route (spec 13.5).
    const DefaultCandidate* best = nullptr;
    for (DefaultCandidate& c : defaults_) {
        c.resolved = std::any_of(c.hops.begin(), c.hops.end(), [this](const NextHop& h) {
            return h.port.is_real() || resolvable_without_default(h.addr);
        });
        if (!c.resolved) continue;
        if (best == nullptr) {
            best = &c;
            continue;
        }
        // (1) lower administrative distance wins; (5) two equal 0/0 routes are equivalent, so
        // the first one installed keeps the gateway. Rules (2) to (4) of spec 13.5 concern
        // classful "default networks", which this model does not keep (deviation 20.33).
        if (c.admin_distance < best->admin_distance) best = &c;
    }
    gateway_hops_.clear();
    if (best == nullptr) {
        gateway_.reset();
        return;
    }
    for (const NextHop& h : best->hops) {
        if (h.port.is_real() || resolvable_without_default(h.addr)) gateway_hops_.push_back(h);
    }
    if (gateway_hops_.empty()) {
        gateway_.reset();
        return;
    }
    gateway_ = gateway_hops_.front();
}

void Fib::queue_recheck(std::optional<netaddr::Ipv4Prefix> trigger) {
    if (unresolved_.empty() && recheck_queue_.empty()) return;
    recheck_queue_.push_back(trigger);
    if (rechecking_) return;  // the running loop picks it up; the stack does not grow
    run_recheck();
}

void Fib::run_recheck() {
    rechecking_ = true;
    while (!recheck_queue_.empty()) {
        const std::optional<netaddr::Ipv4Prefix> trigger = recheck_queue_.front();
        recheck_queue_.pop_front();
        if (unresolved_.empty()) continue;
        // Only the pending routes whose next hop falls inside the prefix that was just inserted
        // can have become resolvable; nullopt means "re-check everything".
        auto first = unresolved_.begin();
        auto last = unresolved_.end();
        if (trigger.has_value()) {
            first = unresolved_.lower_bound(trigger->network().value());
            last = unresolved_.upper_bound(trigger->broadcast().value());
        }
        std::vector<Unresolved> ready;
        for (auto it = first; it != last;) {
            const Unresolved& un = it->second;
            PortInfo p = un.hop.port;
            if (!p.is_real() && resolve_port_) p = resolve_port_(un.hop.addr);
            bool ok = p.is_real();
            if (!ok) {
                // A static route's next hop must be resolvable by a non-default route (13.4).
                const auto m = tree_.lookup(un.hop.addr);
                if (m) {
                    ok = true;
                    // Finding I15: the resolving route's port info is NOT copied into the static
                    // entry. `ip_cmn_rte_static_route_add` (`ip_cmn_rte_table.ex.c:2346-2406`)
                    // uses the lookup only to decide resolved-or-not, then hands
                    // `Inet_Cmn_Rte_Table_Entry_Add` the port_info the configuration came with
                    // and flags the resolving route (`ip_cmn_rte_table_entry_static_flag_set`).
                    // The hop is re-resolved per packet by the recursive lookup, so the static
                    // route follows the underlying route instead of freezing its first hop.
                    p = PortInfo{};
                    if (RouteEntry* e = tree_.find(m->prefix)) e->resolves_static = true;
                }
            }
            if (!ok) {
                ++it;
                continue;
            }
            Unresolved resolved = un;
            resolved.hop.port = p;
            ready.push_back(resolved);
            it = unresolved_.erase(it);
        }
        for (const Unresolved& un : ready) {
            AddOptions o = un.opt;
            o.indirect_next_hop = true;
            // A nested add() only appends to `recheck_queue_`, so this loop stays flat.
            (void)add(un.prefix, un.hop, un.proto, un.admin_distance, un.source_id, o);
        }
    }
    rechecking_ = false;
}

bool Fib::route_delete(const netaddr::Ipv4Prefix& prefix, RouteProto proto, std::int64_t source_id) {
    const CallScope scope(*this);
    if (observer_) observe({FibCallKind::RouteDelete, prefix, NextHop{}, proto, 0, source_id, AddOptions{}});
    if (prefix.is_default()) return delete_default(prefix, proto, source_id, nullptr);
    RouteEntry* e = tree_.find(prefix);
    if (e == nullptr) {
        // Also drop any pending unresolved static route for this prefix.
        const std::size_t before = unresolved_.size();
        for (auto it = unresolved_.begin(); it != unresolved_.end();) {
            const Unresolved& u = it->second;
            if (u.prefix == prefix && u.proto == proto && u.source_id == source_id) {
                it = unresolved_.erase(it);
            } else {
                ++it;
            }
        }
        return unresolved_.size() != before;
    }
    if (!same_owner(*e, proto, source_id)) {
        // A non-owner's withdrawal only removes it from the backup list.
        const std::size_t before = e->backups.size();
        e->backups.erase(std::remove_if(e->backups.begin(), e->backups.end(),
                                        [&](const Backup& b) { return b.proto == proto && b.source_id == source_id; }),
                         e->backups.end());
        return e->backups.size() != before;
    }
    remove_entry(prefix);
    return true;
}

bool Fib::entry_delete(const netaddr::Ipv4Prefix& prefix, netaddr::Ipv4Address next_hop, RouteProto proto,
                       std::int64_t source_id) {
    const CallScope scope(*this);
    if (observer_) {
        NextHop named;
        named.addr = next_hop;
        observe({FibCallKind::EntryDelete, prefix, named, proto, 0, source_id, AddOptions{}});
    }
    if (prefix.is_default()) return delete_default(prefix, proto, source_id, &next_hop);
    RouteEntry* e = tree_.find(prefix);
    if (e == nullptr) return false;
    if (!same_owner(*e, proto, source_id)) return true;  // silent success (spec 13.2)
    auto it = std::find_if(e->hops.begin(), e->hops.end(), [&](const NextHop& h) { return h.addr == next_hop; });
    if (it == e->hops.end()) return false;
    e->hops.erase(it);
    stat(FibStat::NextHopUpdates, 1.0);
    stat(FibStat::TotalUpdates, 1.0);
    touch();
    if (!e->hops.empty()) {
        announce(RedistAction::Update, *e);
        return true;
    }
    remove_entry(prefix);
    return true;
}

void Fib::remove_entry(const netaddr::Ipv4Prefix& prefix) {
    RouteEntry* e = tree_.find(prefix);
    if (e == nullptr) return;
    const RouteEntry copy = *e;
    // Poison the distance so a re-add through the hook does not see the dying entry as better.
    std::vector<Backup> backups = copy.backups;
    tree_.erase(prefix);
    if (entries_ > 0) --entries_;

    if (!backups.empty() && !promoting_) {
        const Backup b = backups.front();
        backups.erase(backups.begin());
        auto hook = hooks_.find({b.proto, b.source_id});
        if (hook != hooks_.end() && hook->second) {
            promoting_ = true;
            const bool installed = hook->second(prefix);
            promoting_ = false;
            if (installed) {
                // Carry the remaining backups over to the promoted entry.
                if (RouteEntry* fresh = tree_.find(prefix)) {
                    for (const Backup& rest : backups) fresh->backups.push_back(rest);
                }
                return;
            }
        }
    }
    // A deletion always writes, hidden `Local` routes included (correction 20.34).
    stat(FibStat::RouteDeletions, 1.0);
    stat(FibStat::TotalUpdates, 1.0);
    stat(FibStat::Size, static_cast<double>(entries_));
    touch();
    announce(RedistAction::Withdraw, copy);
    recompute_gateway();
}

const RouteEntry* Fib::match(netaddr::Ipv4Address dest) const {
    auto m = tree_.lookup(dest);
    if (!m) return nullptr;
    return m->value;
}

const RouteEntry* Fib::find(const netaddr::Ipv4Prefix& prefix) const { return tree_.find(prefix); }

bool Fib::ldp_bind_set(const netaddr::Ipv4Prefix& prefix, std::int32_t iface, std::string fec_name) {
    RouteEntry* e = tree_.find(prefix);
    if (e == nullptr) return false;
    for (NextHop& h : e->hops) {
        // `effective_iface` so that marking a hop twice is idempotent and so that the physical
        // interface, not the marker, decides which hop is meant.
        if (h.effective_iface() != iface) continue;
        if (!h.is_ldp_bound()) {
            h.ldp_bound_iface = iface;
            h.port.iface = kIfaceLdpBind;
        }
        h.ldp_fec_name = std::move(fec_name);
        return true;
    }
    return false;
}

bool Fib::ldp_bind_clear(const netaddr::Ipv4Prefix& prefix, std::string_view fec_name) {
    RouteEntry* e = tree_.find(prefix);
    if (e == nullptr) return false;
    bool cleared = false;
    for (NextHop& h : e->hops) {
        if (!h.is_ldp_bound() || h.ldp_fec_name != fec_name) continue;
        h.port.iface = h.ldp_bound_iface;
        h.ldp_bound_iface = kIfaceInvalid;
        h.ldp_fec_name.clear();
        cleared = true;
    }
    return cleared;
}

void Fib::choose_hop(const std::vector<NextHop>& hops, const Uniform01& u, NextHop& out) const {
    const std::size_t limit = threshold_ < 0
                                  ? hops.size()
                                  : std::min(hops.size(), static_cast<std::size_t>(threshold_));
    if (limit == 0) return;
    if (limit == 1) {
        out = hops.front();
        return;
    }
    // Weight 1/metric; a zero metric counts as 1 so equal-cost hops spread uniformly.
    double total = 0;
    for (std::size_t k = 0; k < limit; ++k) {
        const double m = hops[k].metric > 0 ? hops[k].metric : 1.0;
        total += 1.0 / m;
    }
    const double draw = (u ? u() : 0.0) * total;
    double acc = 0;
    for (std::size_t k = 0; k < limit; ++k) {
        const double m = hops[k].metric > 0 ? hops[k].metric : 1.0;
        acc += 1.0 / m;
        if (draw < acc) {
            out = hops[k];
            return;
        }
    }
    out = hops[limit - 1];
}

LookupResult Fib::lookup(netaddr::Ipv4Address dest, const Uniform01& u, bool ignore_defaults,
                         netaddr::Ipv4Address src) const {
    LookupResult r;
    const bool cacheable = load_type_ == 1 && !ignore_defaults;
    const auto key = std::pair<std::uint32_t, std::uint32_t>{src.value(), dest.value()};
    netaddr::Ipv4Address target = dest;
    std::vector<netaddr::Ipv4Address> seen;
    for (std::uint32_t step = 0; step < static_cast<std::uint32_t>(kRecursiveLookupLimit); ++step) {
        const RouteEntry* e = match(target);
        NextHop hop;
        bool used_default = false;
        if (e == nullptr) {
            if (ignore_defaults || !gateway_.has_value()) {
                r.found = false;
                r.steps = step;
                return r;
            }
            choose_hop(gateway_hops_, u, hop);
            used_default = true;
            r.via_default = true;
            r.matched = netaddr::Ipv4Prefix::default_route();
            r.proto = RouteProto::Default;
        } else {
            // Destination-based balancing reuses the hop this flow already took, as long as the
            // table has not changed since.
            bool from_cache = false;
            if (cacheable && step == 0 && e->hops.size() > 1) {
                const auto it = hop_cache_.find(key);
                // Two validations, and they are the reference's two: the entry the lookup
                // matches now must be the same one the hop was chosen out of, and that entry
                // must still have the hop (the reference gets the second from the per-next-hop
                // key purge at `ip_cmn_rte_table.ex.c:4435-4457`).
                if (it != hop_cache_.end() && it->second.matched == e->prefix) {
                    const auto found = std::find(e->hops.begin(), e->hops.end(), it->second.hop);
                    if (found != e->hops.end()) {
                        hop = *found;
                        from_cache = true;
                    }
                }
            }
            if (!from_cache) {
                choose_hop(e->hops, u, hop);
                if (cacheable && step == 0 && e->hops.size() > 1) {
                    if (hop_cache_.size() >= kHopCacheLimit) hop_cache_.clear();
                    hop_cache_[key] = CachedHop{hop, e->prefix};
                }
            }
            // A Null0 route is a terminal decision, not an unresolved next hop.
            if (hop.addr.is_unspecified() && !hop.port.is_real() && hop.port.iface != kIfaceNull0) {  // NOLINT
                r.found = false;
                r.steps = step + 1;
                return r;
            }
            if (step == 0) {
                r.matched = e->prefix;
                r.proto = e->proto;
            }
        }
        r.steps = step + 1;
        if (hop.port.is_real() || hop.port.iface == kIfaceNull0) {
            r.found = true;
            r.next_hop = hop.addr.is_unspecified() ? target : hop.addr;
            r.port = hop.port;
            if (used_default && e == nullptr && step == 0) r.proto = RouteProto::Default;
            return r;
        }
        // Recursive resolution: resolve the next hop itself.
        if (std::find(seen.begin(), seen.end(), hop.addr) != seen.end()) {
            r.found = false;
            r.loop = true;
            return r;
        }
        seen.push_back(target);
        if (hop.addr == target) {
            r.found = false;
            r.loop = true;
            return r;
        }
        target = hop.addr;
    }
    r.found = false;
    r.loop = true;
    return r;
}

std::vector<RouteEntry> Fib::entries() const {
    std::vector<RouteEntry> out;
    out.reserve(tree_.size());
    for (const auto& e : tree_) out.push_back(e.value);
    return out;
}

}  // namespace netlab::ip
