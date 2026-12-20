#include "netlab/ip/qos.hpp"

#include <algorithm>
#include <cmath>

namespace netlab::ip {

bool MatchRule::matches(const PacketInfo& p) const {
    switch (kind) {
        case MatchKind::Any: return true;
        case MatchKind::Tos: return static_cast<std::int64_t>(p.tos) == value;
        case MatchKind::Precedence: return static_cast<std::int64_t>(p.precedence()) == value;
        case MatchKind::Dscp: return static_cast<std::int64_t>(p.tos) == value;
        case MatchKind::Protocol: return static_cast<std::int64_t>(p.protocol) == value;
        case MatchKind::SourcePrefix: return prefix.contains(p.src);
        case MatchKind::DestPrefix: return prefix.contains(p.dest);
        case MatchKind::SourcePort: return static_cast<std::int64_t>(p.src_port) == value;
        case MatchKind::DestPort: return static_cast<std::int64_t>(p.dest_port) == value;
        case MatchKind::AnyPort:
            return static_cast<std::int64_t>(p.src_port) == value || static_cast<std::int64_t>(p.dest_port) == value;
        case MatchKind::PacketSizeAtLeast: return static_cast<std::int64_t>(p.size_bytes) >= value;
        case MatchKind::IncomingIface: return static_cast<std::int64_t>(p.incoming_iface) == value;
    }
    return false;
}

std::uint32_t apply_dscp(std::uint32_t tos, std::int32_t dscp) {
    if (dscp < 0) return tos;
    return static_cast<std::uint32_t>(dscp) & 0xFFu;
}

std::uint32_t apply_precedence(std::uint32_t tos, std::int32_t precedence) {
    if (precedence < 0) return tos;
    return (tos & 0x1Fu) | ((static_cast<std::uint32_t>(precedence) & 0x7u) << 5);
}

// ---- default profiles (spec 14.8) ------------------------------------------------------------

QueueProfile default_profile_tos_based(QueueScheme scheme) {
    QueueProfile p;
    p.name = "ToS Based";
    p.scheme = scheme;
    p.default_queue = 0;
    p.aggregate_limit = 500;
    for (std::int32_t i = 0; i < 8; ++i) {
        QueueConfig q;
        q.label = i;
        q.weight = 10.0 * static_cast<double>(i + 1);
        q.byte_count = 2000u * static_cast<std::uint64_t>(i + 1);
        q.queue_limit = 500;
        q.priority = i;
        // The RAW queue index, not the ToS constant for that precedence. The reference's
        // generated default profile passes `(OmsT_Qm_Tos) queue`
        // (`ip/ip_qos_attr_def_support.ex.c:131`), i.e. 0..7, where the real ToS constants are
        // 0/32/64/96/128/160/192/224 (`include/oms_qm.h:151-162`), and the classifier compares
        // that value against the datagram's whole ToS byte
        // (`ip/ip_qos_support.ex.c:6699-6700`, `:7084`). So the shipped "ToS Based" profile does
        // NOT sort real ToS values into queues; only a datagram whose ToS byte happens to be 0..7
        // matches, and everything else falls to the default queue. Finding V2.
        q.match = {MatchRule{MatchKind::Tos, i, {}}};
        p.queues.push_back(q);
    }
    return p;
}

QueueProfile default_profile_protocol_based(QueueScheme scheme) {
    QueueProfile p;
    p.name = "Protocol Based";
    p.scheme = scheme;
    p.default_queue = 0;
    p.aggregate_limit = 500;
    const struct {
        std::int32_t protocol;
        double weight;
    } rows[] = {{proto::igrp, 10}, {proto::ospf, 10}, {proto::udp, 50}, {proto::tcp, 100}};
    std::int32_t i = 0;
    for (const auto& r : rows) {
        QueueConfig q;
        q.label = i;
        q.weight = r.weight;
        q.byte_count = 5000;
        q.queue_limit = 500;
        q.priority = i;
        q.match = {MatchRule{MatchKind::Protocol, r.protocol, {}}};
        p.queues.push_back(q);
        ++i;
    }
    return p;
}

QueueProfile default_profile_port_based(QueueScheme scheme) {
    QueueProfile p;
    p.name = "Port Based";
    p.scheme = scheme;
    p.default_queue = 0;
    p.aggregate_limit = 500;
    const std::int32_t ports[] = {23, 20, 25, 80, 102, 105, 101, 100, 104};
    std::int32_t i = 0;
    for (std::int32_t port : ports) {
        QueueConfig q;
        q.label = i;
        q.weight = 1;
        q.byte_count = 5000;
        q.queue_limit = 500;
        q.priority = i;
        q.match = {MatchRule{MatchKind::AnyPort, port, {}}};
        p.queues.push_back(q);
        ++i;
    }
    return p;
}

QueueProfile default_profile_fifo() {
    QueueProfile p;
    p.name = "FIFO Profile";
    p.scheme = QueueScheme::Fifo;
    p.default_queue = 0;
    p.aggregate_limit = 500;
    QueueConfig q;
    q.label = 0;
    q.weight = 1;
    q.byte_count = 5000;
    q.queue_limit = 100;
    p.queues.push_back(q);
    return p;
}

std::optional<QueueProfile> builtin_profile(std::string_view name, QueueScheme scheme) {
    if (name == "ToS Based") return default_profile_tos_based(scheme);
    if (name == "Protocol Based") return default_profile_protocol_based(scheme);
    if (name == "Port Based") return default_profile_port_based(scheme);
    if (name == "FIFO Profile") return default_profile_fifo();
    return std::nullopt;
}

// ---- queue manager ---------------------------------------------------------------------------

void QueueManager::configure(QueueProfile profile, double service_rate_bps, std::uint64_t max_buffer_bytes,
                             std::uint32_t mtu, BufferPool* pool) {
    pool_ = pool != nullptr ? pool : &own_pool_;
    profile_ = std::move(profile);
    service_rate_ = service_rate_bps > 0 ? service_rate_bps : 1e6;
    max_buffer_bytes_ = max_buffer_bytes;
    mtu_ = mtu;
    queues_.clear();
    if (profile_.scheme == QueueScheme::Fifo && profile_.queues.empty()) {
        QueueConfig q;
        q.weight = 1;
        profile_.queues.push_back(q);
    }
    total_weight_ = 0;
    for (const QueueConfig& c : profile_.queues) {
        Queue q;
        q.cfg = c;
        // A RED queue ALWAYS has a Best-Effort class, configured or synthesised.
        //
        // Adapted from the reference's RED profile reader (ip/ip_qos_support.ex.c:4666-4677): it
        // tracks whether any configured row matched `OmsC_Qm_Best_Effort` (= 0,
        // include/oms_qm.h:154) and appends a default class when none did or when the profile had
        // no rows at all -- "We will create a default Best Effort class if one does not exist"
        // (:4631). That class comes from `ip_qos_red_class_params_mem_alloc`
        // (ip_qos_support.ex.c:1581-1584), which is where the 32 / 64 / 10 come from: match value
        // Best Effort, minimum threshold 32, maximum 64, mark probability denominator 10.
        //
        // Ours dropped nothing at all when the profile had no matching row, so a RED profile with
        // no rows behaved as "never drop" here and as RED there. Finding I8 in
        // docs/reference-findings.md.
        if (q.cfg.red != RedMode::None) {
            const auto& rows = q.cfg.red_params.rows;
            const bool best_effort_defined =
                std::any_of(rows.begin(), rows.end(), [](const RedParams::Row& r) { return r.match_value == 0; });
            if (!best_effort_defined) q.cfg.red_params.rows.push_back(RedParams::Row{0, 32, 64, 10});
        }
        // The LLQ policer's rate, in bytes per second, from the weight AS CONFIGURED -- before the
        // scheduler normalisation below rewrites it.
        //
        // Adapted from the reference's `ip_qos_llq_parameters_finalize`
        // (ip/ip_qos_support.ex.c:3716-3768), which is the authority on these three conversions and
        // on the burst default. Its own comments name the units: "Weight stores the value as a
        // percentage of interface bandwidth. The parameter total_bandwidth is in bps, and we need
        // bytes/sec"; "Weight stores the value in bps, and we need bytes/sec"; "No limit-- permit
        // the LLQ to use all of the interface bandwidth"; "Set 200 ms of data at the line rate as
        // the default."
        //
        // `Remaining` is deliberately absent, and that is not an omission of ours. The reference's
        // switch has exactly three cases -- Relative, Absolute, Not_Used -- and
        // `IpC_QoS_Remaining_Bandwidth` (= 2, ip_qos_support.h:196) matches none of them, so a
        // Remaining LLQ class keeps its configured number and the policer then reads that number as
        // a byte rate. It looks like a defect there; reproducing it is what 1:1 means, and finding
        // I1 in docs/reference-findings.md records it.
        switch (c.bandwidth_type) {
            case BandwidthType::Relative:
                q.llq_rate_bytes = c.weight * service_rate_ / 800.0;
                break;
            case BandwidthType::Absolute:
                q.llq_rate_bytes = c.weight / 8.0;
                break;
            case BandwidthType::NotUsed:
                q.llq_rate_bytes = service_rate_ / 8.0;
                break;
            case BandwidthType::Remaining:
                q.llq_rate_bytes = c.weight;  // unconverted, as above
                break;
        }
        // `Burst Size` of 0 means unset, and an unset bucket admits nothing. 200 ms at the rate.
        // The reference's sentinel is -1 (ip_qos_support.ex.c:1433) and its test is `<= 0`
        // (ip_qos_support.ex.c:3763), so 0 and -1 are both unset; ours reads the attribute with a
        // default of 0, which lands in the same branch.
        q.llq_burst_bytes = c.burst_size > 0 ? c.burst_size
                                             : static_cast<std::uint64_t>(0.2 * q.llq_rate_bytes);
        // The bucket starts FULL. The reference fills it when the per-queue scheduler variables are
        // created -- `pq_vars->num_tokens = <burst size>` with `last_update_time = 0.0`
        // (utilities/oms/oms_qm.ex.c:1401-1409). Ours started at 0, so a conforming class had its
        // first packets dropped while the bucket filled, and a class whose packets are larger than
        // one refill interval was dropped indefinitely. Found by the test that closed finding I1;
        // it is a second defect in the same policer and is recorded with it.
        q.tokens = q.llq_burst_bytes;

        // "Absolute" weights become a percentage of the interface rate (spec 14.4).
        if (c.bandwidth_type == BandwidthType::Absolute && service_rate_ > 0) {
            q.cfg.weight = c.weight * 100.0 / service_rate_;
        }
        total_weight_ += q.cfg.weight;
        // MDRR/DWRR turn a percentage weight into a byte quantum (spec 14.4, 18).
        q.quantum = static_cast<double>(mtu_) + 512.0 * q.cfg.weight;
        queues_.push_back(std::move(q));
    }
    // "Remaining" queues share what the others leave. The 1 percent floor is a floor on the POOL,
    // applied before the pool is divided, not a floor on each queue's share.
    //
    // Adapted from the reference's `ip_qos_queuing_weights_recalculate`
    // (ip/ip_qos_support.ex.c:3830-3839): it computes the pool as `100 - total_weight`, calls the
    // clamp a "Sanity check" and raises the POOL to 1.0 when it is not positive, and only then
    // divides by the number of sharing queues -- "Split the remaining bandwidth accross all the
    // sharing queues equally". Ours clamped the per-queue share instead, which differs whenever the
    // pool is under one percent per queue: with two sharing queues and 99.5 percent configured
    // elsewhere the reference gives each 0.25 and ours gave each 1.0, and `total_weight` and with it
    // every WFQ finish time and DWRR quantum moved with it. Finding I11 in
    // docs/reference-findings.md.
    double remaining_total = 0;
    std::size_t remaining_count = 0;
    for (const Queue& q : queues_) {
        if (q.cfg.bandwidth_type == BandwidthType::Remaining) ++remaining_count;
        else remaining_total += q.cfg.weight;
    }
    if (remaining_count > 0) {
        double remaining_pool = 100.0 - remaining_total;
        if (remaining_pool <= 0.0) remaining_pool = 1.0;
        const double share = remaining_pool / static_cast<double>(remaining_count);
        total_weight_ = remaining_total;
        for (Queue& q : queues_) {
            if (q.cfg.bandwidth_type == BandwidthType::Remaining) {
                q.cfg.weight = share;
                q.quantum = static_cast<double>(mtu_) + 512.0 * share;
                total_weight_ += share;
            }
        }
    }
    if (total_weight_ <= 0) total_weight_ = static_cast<double>(queues_.size());
    priority_order_.clear();
    for (std::size_t k = 0; k < queues_.size(); ++k) priority_order_.push_back(static_cast<std::int32_t>(k));
    // Equal priorities break to the HIGHEST index, which is finding I16's fourth part.
    // `ip_qos_pq_priority_mapping_obtain` (ip/ip_qos_support.ex.c:2174-2213) inverts the queue ->
    // priority array by repeatedly taking the maximum with `priority_label[j] >= max` (`:2196`) --
    // a `>=`, scanning j upwards, so the LAST index of an equal group wins each round -- and fills
    // `priority_mapping` from the high-priority end down (`:2189`, `:2204`).
    // `Oms_Qm_Next_Pq_Queue_Select` (utilities/oms/oms_qm.ex.c:1443-1455) then walks that mapping
    // from the top. The result for a group of equal priorities is descending index order; ours was
    // a plain `stable_sort` on descending priority, which kept the LOWEST index of each group
    // first. (The reference also writes -1 into a consumed slot and resets `max` to -1, so a queue
    // configured with a priority below zero interacts with its own sentinel; our `Queue Priority`
    // never goes below the attribute's 0, so that corner is not reproduced.)
    std::stable_sort(priority_order_.begin(), priority_order_.end(), [this](std::int32_t a, std::int32_t b) {
        const std::int32_t pa = queues_[static_cast<std::size_t>(a)].cfg.priority;
        const std::int32_t pb = queues_[static_cast<std::size_t>(b)].cfg.priority;
        if (pa != pb) return pa > pb;
        return a > b;
    });
    resolve_default_queue();
    reset_scheduler();
}

// Finding I16. `Default Queue` is NOT an array index: the reference resolves it against a
// per-queue attribute and stores the matching queue's array index, and only two of the six readers
// resolve it at all.
//
//  * Custom queuing: `ip_qos_cq_profile_get` reads the profile's `Default Queue` into
//    `default_queue_id` (ip/ip_qos_support.ex.c:5063) and, for each row j, reads that row's
//    `Queue Number` and does `if (queue_id == default_queue_id) qm_attr_ptr->default_queue = j`
//    (`:5106-5113`). The loop does not break, so the LAST matching row wins.
//  * Priority queuing: `ip_qos_pq_profile_get` does the same against `Queue Priority`
//    (`:6403`, `:6448-6456`), having set `default_queue = 0` first (`:6422`).
//  * Every other scheme: the attribute is never consulted. `ip_qos_wfq_profile_get` sets
//    `default_queue = queue_index` for "the first regular queue" (`:5544-5548`) and
//    `ip_qos_xxrr_profile_get` sets `reg_queue_index` for the first non-LLQ queue
//    (`:6136-6140`) -- and in BOTH the LLQ class is excluded from the regular pool and the index
//    counts only regular queues, so that first index is 0 every time; the CB-WFQ branch writes a
//    literal 0 (`:5720`) and so does the FIFO creator (`:4881`). The register's wording for this
//    part ("those readers never assign `default_queue`") was wrong in mechanism and right in
//    effect, and is corrected in the entry.
//
// Ours read the attribute as an array index under every scheme.
void QueueManager::resolve_default_queue() {
    default_queue_index_ = 0;
    if (queues_.empty()) return;
    const std::int32_t configured = profile_.default_queue;
    for (std::size_t k = 0; k < queues_.size(); ++k) {
        const QueueConfig& c = queues_[k].cfg;
        const bool match = profile_.scheme == QueueScheme::CustomQueuing   ? c.label == configured
                           : profile_.scheme == QueueScheme::PriorityQueuing ? c.priority == configured
                                                                             : false;
        if (match) default_queue_index_ = static_cast<std::int32_t>(k);  // the last match wins
    }
}

void QueueManager::reset_scheduler() {
    virtual_time_ = 0;
    active_weight_ = 0;
    in_service_ = -1;
    last_event_ = SimTime{};
    current_ = 0;
    for (Queue& q : queues_) {
        q.previous_finish = 0;
        q.finish = -1;
        q.bytes_served = 0;
        q.counter = q.cfg.weight;
        // MDRR/DWRR count in bytes (the quantum), MWRR/WRR in their raw weight (spec 14.4).
        q.deficit = (profile_.scheme == QueueScheme::Mdrr || profile_.scheme == QueueScheme::Dwrr) ? q.quantum
                                                                                                   : q.cfg.weight;
    }
}

std::int32_t QueueManager::classify(const PacketInfo& p) const {
    if (profile_.scheme == QueueScheme::Fifo) return 0;
    // The classification list is scanned from the LAST entry to the first (spec 14.2).
    for (std::size_t k = queues_.size(); k-- > 0;) {
        const Queue& q = queues_[k];
        for (const MatchRule& r : q.cfg.match) {
            if (r.matches(p)) return static_cast<std::int32_t>(k);
        }
    }
    // `default_queue_index_` is already an array index and already in range (finding I16).
    return default_queue_index_;
}

std::size_t QueueManager::packets_in(std::int32_t q) const {
    if (q < 0 || static_cast<std::size_t>(q) >= queues_.size()) return 0;
    return queues_[static_cast<std::size_t>(q)].pk.size();
}

std::uint64_t QueueManager::bytes_in(std::int32_t q) const {
    if (q < 0 || static_cast<std::size_t>(q) >= queues_.size()) return 0;
    std::uint64_t total = 0;
    for (const QueuedPacket& p : queues_[static_cast<std::size_t>(q)].pk) total += p.info.size_bytes;
    return total;
}

double QueueManager::red_average(std::int32_t q) const {
    if (q < 0 || static_cast<std::size_t>(q) >= queues_.size()) return 0;
    return queues_[static_cast<std::size_t>(q)].red_average;
}

const QueueManager::Counters& QueueManager::counters(std::int32_t q) const {
    if (q < 0 || static_cast<std::size_t>(q) >= queues_.size()) return zero_;
    return queues_[static_cast<std::size_t>(q)].cnt;
}

void QueueManager::red_update(Queue& q, SimTime now) {
    const double w = std::pow(2.0, -static_cast<double>(q.cfg.red_params.exponential_weight));
    const double size = static_cast<double>(q.pk.size());
    if (q.pk.empty()) {
        // Idle decay over whole 1 ms steps (the model's assumed small-packet transmission time).
        // Raised by repeated multiplication, never with std::pow and a fractional exponent:
        // pow is not correctly rounded and need not agree between libm builds, and this value
        // decides whether a packet is dropped, which CONTRACT.md requires to be reproducible.
        auto steps = static_cast<std::uint64_t>((now - q.idle_start).ps() / 1'000'000'000LL);
        double decay = 1.0;
        double base = 1.0 - w;
        for (; steps != 0; steps >>= 1, base *= base) {
            if ((steps & 1U) != 0) decay *= base;
        }
        q.red_average = decay * q.red_average;
    } else {
        q.red_average = (1.0 - w) * q.red_average + w * size;
    }
}

bool QueueManager::red_drop(const Queue& q, const PacketInfo& p, const std::function<double()>& u) const {
    const RedParams& rp = q.cfg.red_params;
    std::int64_t key = 0;
    switch (rp.match_property) {
        case MatchKind::Dscp: key = static_cast<std::int64_t>(p.tos); break;
        case MatchKind::Precedence: key = static_cast<std::int64_t>(p.precedence()); break;
        default: key = static_cast<std::int64_t>(p.discard_class()); break;
    }
    const RedParams::Row* row = nullptr;
    for (const RedParams::Row& r : rp.rows) {
        if (r.match_value == key) {
            row = &r;
            break;
        }
    }
    if (row == nullptr) {
        // No match: fall back to the Best-Effort class (match value 0) if present, else never drop.
        for (const RedParams::Row& r : rp.rows) {
            if (r.match_value == 0) {
                row = &r;
                break;
            }
        }
        if (row == nullptr) return false;
    }
    double mn = row->min_threshold;
    const double mx = row->max_threshold;
    if (q.cfg.red == RedMode::Wred) {
        // Legacy WRED shifts the minimum up by (max-min)*prec/7, in integer arithmetic.
        const auto imin = static_cast<std::int64_t>(mn);
        const auto imax = static_cast<std::int64_t>(mx);
        const auto prec = static_cast<std::int64_t>(p.precedence());
        mn = static_cast<double>(imin + (imax - imin) * prec / 7);
    }
    const double avg = q.red_average;
    if (avg >= mx) return true;
    if (avg < mn) return false;
    const double denom = row->mark_probability_denominator > 0 ? row->mark_probability_denominator : 1.0;
    const double prob = (avg - mn) / (mx - mn) / denom;
    const double draw = u ? u() : 1.0;
    return draw <= prob;
}

bool QueueManager::llq_under_limit(Queue& q, const PacketInfo& p, SimTime now) {
    // Token bucket at the policer's own byte rate, with its own depth. Until 2026-12-18 this read
    // `cfg.weight` -- a percentage -- as a byte rate, and `cfg.burst_size`, which defaults to 0. A
    // depth of 0 admits nothing, so every packet of a low-latency class was dropped from the moment
    // the interface passed the congestion threshold, which is exactly when the class matters. See
    // finding I1 in docs/reference-findings.md and the derivation in configure().
    const double rate = q.llq_rate_bytes;
    const double dt = (now - q.token_update).seconds();
    double tokens = static_cast<double>(q.tokens) + rate * dt;
    tokens = std::min(tokens, static_cast<double>(q.llq_burst_bytes));
    q.token_update = now;
    if (tokens > static_cast<double>(p.size_bytes)) {
        q.tokens = static_cast<std::uint64_t>(tokens - static_cast<double>(p.size_bytes));
        return true;
    }
    q.tokens = static_cast<std::uint64_t>(std::max(0.0, tokens));
    return false;
}

EnqueueVerdict QueueManager::enqueue(packet::Packet pk, const PacketInfo& info, SimTime now, bool busy,
                                     const std::function<double()>& u) {
    const std::int32_t qi = classify(info);
    if (qi < 0 || static_cast<std::size_t>(qi) >= queues_.size()) return EnqueueVerdict::Drop;
    Queue& q = queues_[static_cast<std::size_t>(qi)];
    q.cnt.received_packets += 1;
    q.cnt.received_bits += info.size_bytes * 8;

    // RED's average queue size is updated on every arrival, before the test (spec 14.3).
    if (q.cfg.red != RedMode::None) red_update(q, now);

    EnqueueVerdict verdict = EnqueueVerdict::Accept;
    // CHECK 1: the NODE's buffer pool against this interface's `Buffer Size`. The pool is shared
    // by the forwarding CPU and every interface's queues (correction 20.36).
    if (info.size_bytes + pool_->bytes > max_buffer_bytes_) {
        verdict = EnqueueVerdict::Drop;
    } else if (proto::is_routing_protocol(info.protocol)) {
        // CHECK 2: routing control packets skip every further test.
        verdict = EnqueueVerdict::Accept;
    } else if (profile_.llq_pool && q.cfg.weight > 0 &&
               (profile_.scheme == QueueScheme::Wfq || profile_.scheme == QueueScheme::Dwrr ||
                profile_.scheme == QueueScheme::Mdrr)) {
        // CHECK 3: an LLQ class is policed only while the interface is congested.
        const bool congested = static_cast<double>(pool_->bytes) >
                               kInterfaceCongestionThreshold * static_cast<double>(max_buffer_bytes_);
        if (congested && !llq_under_limit(q, info, now)) verdict = EnqueueVerdict::Drop;
    } else {
        // CHECK 5: the per-queue packet limit only bites once the aggregate limit is reached.
        const bool aggregate_full = static_cast<std::int64_t>(pool_->packets) >= profile_.aggregate_limit;
        const bool queue_full = static_cast<std::int64_t>(q.pk.size()) >= q.cfg.queue_limit;
        if (aggregate_full && queue_full) {
            verdict = EnqueueVerdict::Drop;
        } else if (q.cfg.red != RedMode::None && red_drop(q, info, u)) {
            if (q.cfg.red_params.ce_marking) {
                // With CE marking on, a selected packet is never dropped; an ECT packet is
                // marked, a non-ECT packet is enqueued untouched (spec 14.3, correction 20.22).
                verdict = info.ect ? EnqueueVerdict::AcceptMarkCe : EnqueueVerdict::Accept;
            } else {
                verdict = EnqueueVerdict::Drop;
            }
        }
    }

    if (verdict == EnqueueVerdict::Drop) {
        q.cnt.dropped_packets += 1;
        q.cnt.dropped_bits += info.size_bytes * 8;
        return verdict;
    }

    QueuedPacket entry;
    entry.pk = std::move(pk);
    entry.info = info;
    if (verdict == EnqueueVerdict::AcceptMarkCe) entry.info.ce = true;
    entry.arrival = now;
    entry.queue = qi;
    // WFQ: advance the virtual clock while the server is busy and stamp the virtual arrival.
    // 0 = no weight change, 1 = the queue joins unless it is the one in service, 2 = it joins.
    int joins_active = 0;
    if (profile_.scheme == QueueScheme::Wfq) {
        if (!busy && packets_ == 0) {
            // Idle server: the clock and the per-queue state start over.
            reset_scheduler();
            last_event_ = now;
            entry.virtual_arrival = 0;
            joins_active = 2;
        } else {
            // The advance uses the active weight BEFORE this arrival is accounted for.
            if (active_weight_ > 0) {
                virtual_time_ += (now - last_event_).seconds() * total_weight_ / active_weight_;
            }
            last_event_ = now;
            entry.virtual_arrival = virtual_time_;
            joins_active = 1;
        }
    }
    q.pk.push_back(std::move(entry));
    q.finish = -1;
    ++packets_;
    bytes_ += info.size_bytes;
    pool_->bytes += info.size_bytes;
    ++pool_->packets;
    if (joins_active == 2 || (joins_active == 1 && q.pk.size() == 1 && qi != in_service_)) {
        active_weight_ += q.cfg.weight;
    }
    return verdict;
}

double QueueManager::finish_time(const Queue& q) const {
    const QueuedPacket& head = q.pk.front();
    const double weight = q.cfg.weight / total_weight_;
    double arrival = head.virtual_arrival;
    if (q.previous_finish > arrival) arrival = q.previous_finish;
    const double bits = static_cast<double>(head.pk.size_bits());
    const double w = weight > 0 ? weight : 1.0;
    return arrival + bits / service_rate_ / w;
}

std::int32_t QueueManager::select_queue() {
    const auto n = static_cast<std::int32_t>(queues_.size());
    if (n == 0) return -1;
    auto nonempty = [this](std::int32_t k) { return !queues_[static_cast<std::size_t>(k)].pk.empty(); };
    switch (profile_.scheme) {
        case QueueScheme::None:
        case QueueScheme::Fifo:
            return nonempty(0) ? 0 : -1;
        case QueueScheme::PriorityQueuing: {
            // The LLQ pool is the same structure: strict priority, highest first.
            for (std::int32_t k : priority_order_) {
                if (nonempty(k)) return k;
            }
            return -1;
        }
        case QueueScheme::CustomQueuing: {
            Queue& cur = queues_[static_cast<std::size_t>(current_)];
            if (!cur.pk.empty() && cur.bytes_served < cur.cfg.byte_count) return current_;
            cur.bytes_served = 0;  // its turn is over
            for (std::int32_t step = 1; step <= n; ++step) {
                const std::int32_t k = (current_ + step) % n;
                if (nonempty(k)) {
                    queues_[static_cast<std::size_t>(k)].bytes_served = 0;
                    current_ = k;
                    return k;
                }
            }
            return -1;
        }
        case QueueScheme::Wfq: {
            std::int32_t best = -1;
            double best_f = 0;
            for (std::int32_t k = 0; k < n; ++k) {
                Queue& q = queues_[static_cast<std::size_t>(k)];
                if (q.pk.empty()) continue;
                if (q.finish < 0) q.finish = finish_time(q);
                if (best < 0 || q.finish < best_f) {
                    best = k;
                    best_f = q.finish;
                }
            }
            return best;
        }
        case QueueScheme::Rr: {
            for (std::int32_t step = 1; step <= n; ++step) {
                const std::int32_t k = (current_ + step) % n;
                if (nonempty(k)) {
                    current_ = k;
                    return k;
                }
            }
            return -1;
        }
        case QueueScheme::Wrr: {
            for (int pass = 0; pass < 2; ++pass) {
                for (std::int32_t step = 1; step <= n; ++step) {
                    const std::int32_t k = (current_ + step) % n;
                    Queue& q = queues_[static_cast<std::size_t>(k)];
                    if (!q.pk.empty() && q.counter > 0) {
                        current_ = k;
                        return k;
                    }
                }
                // Every non-empty queue is out of credit: reset all counters to the weights.
                for (Queue& q : queues_) q.counter = q.cfg.weight;
            }
            return -1;
        }
        case QueueScheme::Mwrr:
        case QueueScheme::Mdrr:
        case QueueScheme::Dwrr: {
            // Adapted from the reference's `Oms_Qm_XXRR_Queue_Select`
            // (utilities/oms/oms_qm.ex.c:2553-2705). The shape that matters is that the round-robin
            // walk RE-TESTS the deficit of each queue it lands on, after topping it up, and keeps
            // walking while the test fails -- "Select the next non-empty queue which is not in
            // deficit, in a round-robin fashion". Ours topped up the first non-empty queue it found
            // and served it whatever its deficit then was, so a packet larger than one quantum went
            // out in the round it arrived in instead of waiting for the deficit to reach its size.
            // Finding I6 in docs/reference-findings.md.
            //
            // The head packet's size is divided by 8 in integer arithmetic here
            // (oms_qm.ex.c:2609, :2683); the rounding UP is in the decrement, not in this test.
            auto head_bytes = [](const Queue& q) {
                return static_cast<double>(q.pk.front().pk.size_bits() / 8);
            };
            Queue& cur = queues_[static_cast<std::size_t>(current_)];
            if (!cur.pk.empty()) {
                const bool stay =
                    profile_.scheme == QueueScheme::Dwrr ? cur.deficit >= head_bytes(cur) : cur.deficit > 0;
                if (stay) return current_;
            } else {
                // An emptied queue starts its next turn with a full quantum (oms_qm.ex.c:2630-2633).
                cur.deficit = profile_.scheme == QueueScheme::Mwrr ? cur.cfg.weight : cur.quantum;
            }
            std::int32_t k = current_;
            std::int32_t visited = 0;
            bool progress = false;
            for (;;) {
                k = (k + 1) % n;
                Queue& q = queues_[static_cast<std::size_t>(k)];
                bool ok = true;
                if (profile_.scheme == QueueScheme::Dwrr) {
                    // DWRR tops up on every visit and then compares against the head packet
                    // (oms_qm.ex.c:2674-2693). Note the asymmetry with the stay-put test above:
                    // there a deficit EQUAL to the packet serves it, here it does not.
                    if (q.pk.empty()) {
                        ok = false;
                    } else {
                        q.deficit += q.quantum;
                        if (q.quantum > 0) progress = true;
                        if (q.deficit <= head_bytes(q)) ok = false;
                    }
                } else {
                    // MWRR and MDRR top up only a queue that is actually in deficit
                    // (oms_qm.ex.c:2656-2672), emptiness notwithstanding: the emptiness test is in
                    // the loop condition, not in the arithmetic.
                    const double add = profile_.scheme == QueueScheme::Mwrr ? q.cfg.weight : q.quantum;
                    if (q.deficit <= 0) {
                        q.deficit += add;
                        if (add > 0) progress = true;
                        if (q.deficit <= 0) ok = false;
                    }
                }
                if (ok && !q.pk.empty()) {
                    current_ = k;
                    return k;
                }
                if (++visited % n == 0) {
                    // The reference's do-while has no bound: a configuration whose top-up cannot
                    // move any deficit forward spins there forever. A full pass that moved nothing
                    // cannot be followed by a different one, so it ends here instead.
                    if (!progress) return -1;
                    progress = false;
                }
            }
        }
    }
    return -1;
}

std::optional<QueuedPacket> QueueManager::dequeue(SimTime now) {
    if (packets_ == 0) return std::nullopt;
    const std::int32_t k = select_queue();
    if (k < 0) return std::nullopt;
    Queue& q = queues_[static_cast<std::size_t>(k)];
    if (q.pk.empty()) return std::nullopt;
    QueuedPacket out = std::move(q.pk.front());
    q.pk.pop_front();
    --packets_;
    const std::uint64_t bits = out.pk.size_bits();
    const std::uint64_t bytes = bits / 8;
    // What a deficit scheme charges the counter: the byte count rounded UP (oms_qm.ex.c:2519).
    const std::uint64_t charged_bytes = (bits + 7) / 8;
    bytes_ = bytes_ >= out.info.size_bytes ? bytes_ - out.info.size_bytes : 0;
    pool_->bytes = pool_->bytes >= out.info.size_bytes ? pool_->bytes - out.info.size_bytes : 0;
    if (pool_->packets > 0) --pool_->packets;
    in_service_ = k;
    q.cnt.sent_packets += 1;
    q.cnt.sent_bits += bits;
    q.cnt.last_delay = (now - out.arrival).seconds();

    switch (profile_.scheme) {
        case QueueScheme::CustomQueuing: q.bytes_served += bytes; break;
        case QueueScheme::Wrr: q.counter -= 1; break;
        // Adapted from the reference's `Oms_Qm_XXRR_Vars_Update_Deq` (oms_qm.ex.c:2519-2537). What
        // the deficit is charged is `ceil(bits / 8.0)`, not the truncated byte count the admission
        // test above uses; MWRR divides that by 53 in integer arithmetic; and DWRR charges the
        // packet only when the deficit covers it, so a packet served by some other path never
        // drives the counter negative. Finding I6 in docs/reference-findings.md.
        case QueueScheme::Mwrr: q.deficit -= static_cast<double>(charged_bytes / 53); break;
        case QueueScheme::Mdrr: q.deficit -= static_cast<double>(charged_bytes); break;
        case QueueScheme::Dwrr:
            if (q.deficit >= static_cast<double>(charged_bytes)) q.deficit -= static_cast<double>(charged_bytes);
            break;
        case QueueScheme::Wfq:
            // Only the per-queue state moves here; the pool's virtual clock is raised on the
            // SERVICE COMPLETION of this packet, in service_complete() (spec 14.4).
            q.previous_finish = q.finish >= 0 ? q.finish : q.previous_finish;
            q.finish = -1;
            break;
        default: break;
    }
    if (q.pk.empty()) {
        // No RED idle stamp here. The reference keeps `start_idle_time` per queue
        // (`oms_qm.h:528-530`) but only ever writes it through `oms_qm_initialize_all_pools`
        // (`oms_qm.ex.c:3858-3860` -> `oms_qm_red_variables_update`, `oms_qm.ex.c:3333-3334`),
        // and the dequeue path calls that only once every queue is empty and the processor is
        // marked idle (`oms_qm.ex.c:1211-1227`). A queue that empties while the interface stays
        // busy therefore keeps the old stamp, so its idle decay is measured from the last time
        // the WHOLE interface went idle (finding I7).
        // An emptied queue's deficit is reset to its weight / quantum (spec 14.4).
        q.deficit = profile_.scheme == QueueScheme::Mwrr ? q.cfg.weight : q.quantum;
        q.bytes_served = 0;
    }
    return out;
}

void QueueManager::service_complete() {
    if (in_service_ < 0 || static_cast<std::size_t>(in_service_) >= queues_.size()) return;
    Queue& q = queues_[static_cast<std::size_t>(in_service_)];
    if (profile_.scheme == QueueScheme::Wfq) {
        // The clock is the finish time computed for the packet that has just been served.
        if (q.previous_finish > virtual_time_) virtual_time_ = q.previous_finish;
        // A queue counts as active while its packet is in service; only now, with nothing left
        // in it, does its weight leave the sum.
        if (q.pk.empty()) {
            active_weight_ -= q.cfg.weight;
            if (active_weight_ < 0) active_weight_ = 0;
        }
    }
    in_service_ = -1;
}

SimTime QueueManager::service_time(std::uint64_t bits) const {
    return SimTime::from_seconds(static_cast<double>(bits) / service_rate_);
}

void QueueManager::server_idle(SimTime now) {
    // Every queue of the pool is stamped, not only the empty ones: this is the one site that
    // writes RED's idle base, and it stands for `oms_qm_initialize_all_pools` (finding I7).
    for (Queue& q : queues_) q.idle_start = now;
    if (packets_ == 0) reset_scheduler();
}

// ---- CAR -------------------------------------------------------------------------------------

// The two built-in profiles. The real model registers them with an uninitialised class of
// service (it writes the numbers into a by-value copy of the structure), so these values are its
// evident intent rather than observable behaviour; using them is a deliberate deviation (20.37).
// The numbers themselves are bits and bits/s, the units CAR meters in.
CarProfile builtin_car_all_traffic() {
    CarProfile p;
    p.name = "All Traffic Limit";
    CarClass c;
    c.match = {MatchRule{MatchKind::Any, 0, {}}};
    c.average_rate = 2000000;
    c.conform_burst = 1000000;
    c.excess_burst = 2000000;
    c.conform_action = CarAction::Transmit;
    c.exceed_action = CarAction::Drop;
    p.classes.push_back(c);
    return p;
}

CarProfile builtin_car_http() {
    CarProfile p;
    p.name = "HTTP Traffic Limit";
    CarClass c;
    c.match = {MatchRule{MatchKind::AnyPort, 80, {}}};
    c.average_rate = 1000000;
    c.conform_burst = 1000000;
    c.excess_burst = 2000000;
    c.conform_action = CarAction::Transmit;
    c.conform_set_precedence = 3;  // Excellent Effort
    c.exceed_action = CarAction::Drop;
    p.classes.push_back(c);
    return p;
}

void CarPolicer::configure(CarProfile profile) {
    profile_ = std::move(profile);
    // `Excess Burst Size` below zero means "the same as the conform burst", normalised where the
    // attributes are read.
    for (CarClass& c : profile_.classes) {
        if (c.excess_burst < 0) c.excess_burst = c.conform_burst;
    }
    state_.assign(profile_.classes.size(), State{});
}

CarVerdict CarPolicer::apply(PacketInfo& p, SimTime now) {
    for (std::size_t k = 0; k < profile_.classes.size(); ++k) {
        const CarClass& c = profile_.classes[k];
        bool hit = false;
        for (const MatchRule& r : c.match) {
            if (r.matches(p)) {
                hit = true;
                break;
            }
        }
        if (!hit) continue;
        // A negative `Average Rate` means the class is not configured: the policer gives up on
        // the whole profile rather than skipping to the next class.
        if (c.average_rate < 0) break;
        State& s = state_[k];
        const double dt = (now - s.last_update).seconds();
        s.tokens += c.average_rate * dt;
        s.last_update = now;
        if (s.actual_debt > 0) {
            if (s.tokens >= s.actual_debt) {
                s.tokens -= s.actual_debt;
                s.actual_debt = 0;
            } else {
                s.actual_debt -= s.tokens;
                s.tokens = 0;
            }
        }
        s.tokens = std::min(s.tokens, c.conform_burst);
        // CAR meters in bits: the packet size the policer is handed is a bit count.
        const double bits = static_cast<double>(p.size_bytes) * 8.0;
        bool conform = false;
        if (bits < s.tokens) {
            conform = true;
            s.tokens -= bits;
        } else {
            const double extended = c.excess_burst - c.conform_burst;
            const double actual = s.actual_debt + bits - s.tokens;
            const double compounded = s.compounded_debt + actual;
            if (actual > extended || compounded > extended) {
                conform = false;
                s.compounded_debt = 0;
            } else {
                conform = true;
                s.tokens = 0;
                s.actual_debt = actual;
                s.compounded_debt += actual;
            }
        }
        const CarAction action = conform ? c.conform_action : c.exceed_action;
        const std::int32_t set_dscp = conform ? c.conform_set_dscp : c.exceed_set_dscp;
        const std::int32_t set_prec = conform ? c.conform_set_precedence : c.exceed_set_precedence;
        if (set_dscp >= 0) p.tos = apply_dscp(p.tos, set_dscp);
        if (set_prec >= 0) p.tos = apply_precedence(p.tos, set_prec);
        if (action == CarAction::Drop) return CarVerdict::Drop;
        if (action == CarAction::Transmit) return CarVerdict::Keep;
        // Continue: try the next class.
    }
    return CarVerdict::Keep;
}

}  // namespace netlab::ip
