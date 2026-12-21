#include "netlab/openflow/switch.hpp"

#include <algorithm>
#include <cstdio>
#include <utility>

namespace netlab::openflow {
namespace {

std::string hex64(std::uint64_t v) {
    char buf[32];
    const int n = std::snprintf(buf, sizeof buf, "0x%016llx", static_cast<unsigned long long>(v));
    return n > 0 ? std::string(buf, static_cast<std::size_t>(n)) : std::string("0x?");
}

constexpr std::uint64_t kNsPerSec = 1'000'000'000ULL;

}  // namespace

OfSwitch::OfSwitch(SwitchConfigAttrs cfg) : cfg_(cfg) {
    // "Every flow table must support a table-miss flow entry" (5.4), and a switch has at least
    // table 0 whether or not the controller has put anything in it.
    const std::uint8_t n = cfg_.table_count == 0 ? 1 : cfg_.table_count;
    for (std::uint8_t i = 0; i < n; ++i) tables_.emplace(i, FlowTable{i});
}

void OfSwitch::add_port(std::uint32_t port_no, bool blocked) { ports_[port_no] = blocked; }

void OfSwitch::set_port_blocked(std::uint32_t port_no, bool blocked) {
    if (const auto it = ports_.find(port_no); it != ports_.end()) it->second = blocked;
}

Message OfSwitch::err(const Message& in, ErrType type, std::uint16_t code, std::string why) {
    ErrorMsg e;
    e.type = static_cast<std::uint16_t>(type);
    e.code = code;
    const std::vector<std::byte> hdr = encode(in);
    e.data.assign(hdr.begin(),
                  hdr.begin() + static_cast<std::ptrdiff_t>(std::min<std::size_t>(hdr.size(), 64)));
    for (const char c : why) e.data.push_back(static_cast<std::byte>(c));
    Message m;
    m.type = MsgType::Error;
    m.header.version = kVersion13;
    m.header.type = static_cast<std::uint8_t>(MsgType::Error);
    m.header.xid = in.header.xid;
    m.body = std::move(e);
    ++counters_.errors_sent;
    return m;
}

std::optional<OfSwitch::Unsupported> OfSwitch::unsupported(const std::vector<Instruction>& ins) const {
    // 5.9: "A switch may reject a flow entry if it is unable to execute the instructions
    // associated with the flow entry. In this case, the switch must return an unsupported flow
    // error". Doing it HERE rather than at packet time is the point: a controller that installs an
    // entry this switch cannot run should be told at install time, not discover it when a packet
    // is silently dropped a second later.
    for (const Instruction& in : ins) {
        switch (in.type) {
            case InstructionType::Meter:
                return Unsupported{ErrType::BadInstruction,
                                   static_cast<std::uint16_t>(BadInstructionCode::UnsupInst),
                                   "OFPIT_METER: this switch has no meter table (5.7)"};
            case InstructionType::Experimenter:
                return Unsupported{ErrType::BadInstruction,
                                   static_cast<std::uint16_t>(BadInstructionCode::BadExperimenter),
                                   "OFPIT_EXPERIMENTER"};
            case InstructionType::GotoTable:
                if (tables_.find(in.table_id) == tables_.end())
                    return Unsupported{ErrType::BadInstruction,
                                       static_cast<std::uint16_t>(BadInstructionCode::BadTableId),
                                       "OFPIT_GOTO_TABLE names table " +
                                           std::to_string(static_cast<unsigned>(in.table_id)) +
                                           ", which this switch does not have"};
                break;
            case InstructionType::ApplyActions:
            case InstructionType::WriteActions:
                for (const Action& a : in.actions) {
                    if (a.type == ActionType::Group)
                        return Unsupported{ErrType::BadAction,
                                           static_cast<std::uint16_t>(BadActionCode::BadOutGroup),
                                           "OFPAT_GROUP: this switch has no group table (5.6)"};
                    if (a.type == ActionType::Experimenter)
                        return Unsupported{ErrType::BadAction,
                                           static_cast<std::uint16_t>(BadActionCode::BadExperimenter),
                                           "OFPAT_EXPERIMENTER"};
                    if (a.type == ActionType::Output && a.port == kPortTable)
                        // 4.5: OFPP_TABLE "can only be used in packet-out messages".
                        return Unsupported{ErrType::BadAction,
                                           static_cast<std::uint16_t>(BadActionCode::BadOutPort),
                                           "OFPAT_OUTPUT to OFPP_TABLE is a packet-out port only (4.5)"};
                }
                break;
            case InstructionType::WriteMetadata:
            case InstructionType::ClearActions:
                break;
        }
    }
    return std::nullopt;
}

std::vector<Message> OfSwitch::handle_flow_mod(const Message& m, const FlowMod& fm, TimeNs now,
                                               std::vector<std::string>& log) {
    std::vector<Message> out;
    ++counters_.flow_mods;

    // A.3.4.1 and 6.4's error table, in the order the specification imposes them.
    if (fm.buffer_id != kBufferNone) {
        ++counters_.flow_mods_refused;
        out.push_back(err(m, ErrType::BadRequest,
                          static_cast<std::uint16_t>(BadRequestCode::BufferUnknown),
                          "this switch reports n_buffers = 0 and buffers no packets"));
        log.emplace_back("of_flow_mod: refused, buffer_id " + std::to_string(fm.buffer_id) +
                         " on a switch with no buffers");
        return out;
    }

    const bool all = fm.table_id == kTableAll;
    if (!all && tables_.find(fm.table_id) == tables_.end()) {
        // 6.4: "the switch should send an ofp_error_msg with OFPET_FLOW_MOD_FAILED type and
        // OFPFMFC_BAD_TABLE_ID code".
        ++counters_.flow_mods_refused;
        out.push_back(err(m, ErrType::FlowModFailed,
                          static_cast<std::uint16_t>(FlowModFailedCode::BadTableId),
                          "table " + std::to_string(static_cast<unsigned>(fm.table_id)) +
                              " does not exist on this switch"));
        log.emplace_back("of_flow_mod: refused, no table " +
                         std::to_string(static_cast<unsigned>(fm.table_id)));
        return out;
    }
    // A.3.4.1: OFPTT_ALL is only meaningful for a delete. "OFPTT_ALL [...] for delete commands
    // only" - an add naming every table has no meaning.
    const bool deleting =
        fm.command == FlowModCommand::Delete || fm.command == FlowModCommand::DeleteStrict;
    if (all && !deleting) {
        ++counters_.flow_mods_refused;
        out.push_back(err(m, ErrType::FlowModFailed,
                          static_cast<std::uint16_t>(FlowModFailedCode::BadTableId),
                          "OFPTT_ALL is for delete commands only (A.3.4.1)"));
        return out;
    }

    std::vector<Removal> removed;
    switch (fm.command) {
        case FlowModCommand::Add: {
            if (const auto bad = unsupported(fm.instructions); bad) {
                ++counters_.flow_mods_refused;
                out.push_back(err(m, bad->type, bad->code, bad->why));
                log.emplace_back("of_flow_mod: refused, " + bad->why);
                return out;
            }
            FlowEntry e;
            e.priority = fm.priority;
            e.match = fm.match;
            e.instructions = fm.instructions;
            e.cookie = fm.cookie;
            e.idle_timeout = fm.idle_timeout;
            e.hard_timeout = fm.hard_timeout;
            e.flags = fm.flags;
            const ModResult r = tables_.at(fm.table_id).add(std::move(e), now, &removed);
            if (r == ModResult::Overlap) {
                // 6.4: "OFPET_FLOW_MOD_FAILED type and OFPFMFC_OVERLAP code".
                ++counters_.flow_mods_refused;
                out.push_back(err(m, ErrType::FlowModFailed,
                                  static_cast<std::uint16_t>(FlowModFailedCode::Overlap),
                                  "OFPFF_CHECK_OVERLAP was set and an entry of the same priority "
                                  "overlaps this match"));
                log.emplace_back("of_flow_mod: refused, overlap at priority " +
                                 std::to_string(fm.priority));
                return out;
            }
            if (r == ModResult::Replaced) ++counters_.flows_replaced;
            else ++counters_.flows_added;
            log.emplace_back(std::string("of_flow_mod: ") +
                             (r == ModResult::Replaced ? "replaced" : "added") + " priority " +
                             std::to_string(fm.priority) + " in table " +
                             std::to_string(static_cast<unsigned>(fm.table_id)) + ", cookie " +
                             hex64(fm.cookie) + ", " + std::to_string(fm.instructions.size()) +
                             " instruction(s), table now holds " +
                             std::to_string(tables_.at(fm.table_id).size()));
            break;
        }
        case FlowModCommand::Delete:
        case FlowModCommand::DeleteStrict: {
            std::size_t n = 0;
            for (auto& [id, table] : tables_) {
                if (!all && id != fm.table_id) continue;
                n += fm.command == FlowModCommand::DeleteStrict
                         ? (table.remove_strict(fm.match, fm.priority, &removed) == ModResult::Deleted ? 1U : 0U)
                         : table.remove_loose(fm.match, &removed);
            }
            counters_.flows_deleted += n;
            log.emplace_back("of_flow_mod: deleted " + std::to_string(n) + " entr" +
                             (n == 1 ? "y" : "ies") + (all ? " across every table" : ""));
            break;
        }
        case FlowModCommand::Modify:
        case FlowModCommand::ModifyStrict: {
            // A.3.4.1: modify changes the instructions of matching entries and leaves their
            // counters, timeouts and priority alone. "OFPFC_MODIFY [...] If no flow entry
            // currently residing in the requested table matches the request, no error is recorded,
            // and no flow table modification occurs."
            if (const auto bad = unsupported(fm.instructions); bad) {
                ++counters_.flow_mods_refused;
                out.push_back(err(m, bad->type, bad->code, bad->why));
                return out;
            }
            // Not implemented as a table operation this round: modify needs the table to expose
            // mutation of a matched entry's instructions, and the table exposes add and remove.
            // Refused by name rather than approximated with delete-then-add, which would reset the
            // counters and the duration that A.3.4.1 says a modify preserves.
            ++counters_.flow_mods_refused;
            out.push_back(err(m, ErrType::FlowModFailed,
                              static_cast<std::uint16_t>(FlowModFailedCode::BadCommand),
                              "OFPFC_MODIFY is not implemented in this round; implementing it as "
                              "delete-then-add would reset the counters and duration A.3.4.1 says "
                              "a modify preserves, so it is refused rather than approximated"));
            log.emplace_back("of_flow_mod: refused, OFPFC_MODIFY not implemented");
            return out;
        }
    }

    for (const Removal& r : removed)
        if (std::optional<Message> fr = flow_removed_for(r, now); fr) out.push_back(std::move(*fr));
    return out;
}

std::optional<Message> OfSwitch::flow_removed_for(const Removal& r, TimeNs now) {
    // A.4.3: a flow removal is reported only when the entry asked for it. "OFPFF_SEND_FLOW_REM:
    // Send flow removed message when flow expires or is deleted."
    if (!r.entry.send_flow_rem()) return std::nullopt;
    FlowRemoved fr;
    fr.cookie = r.entry.cookie;
    fr.priority = r.entry.priority;
    fr.reason = static_cast<std::uint8_t>(r.reason);
    fr.table_id = 0;
    const TimeNs lived = now >= r.entry.installed ? now - r.entry.installed : 0;
    fr.duration_sec = static_cast<std::uint32_t>(lived / kNsPerSec);
    fr.duration_nsec = static_cast<std::uint32_t>(lived % kNsPerSec);
    fr.idle_timeout = r.entry.idle_timeout;
    fr.hard_timeout = r.entry.hard_timeout;
    fr.packet_count = r.entry.packet_count;
    fr.byte_count = r.entry.byte_count;
    fr.match = r.entry.match;
    Message m;
    m.type = MsgType::FlowRemoved;
    m.header.version = kVersion13;
    m.header.type = static_cast<std::uint8_t>(MsgType::FlowRemoved);
    // An asynchronous message is not a reply, so it carries the switch's own xid.
    m.header.xid = next_xid_++;
    m.body = std::move(fr);
    ++counters_.flow_removed_sent;
    return m;
}

Message OfSwitch::packet_in_for(const packet::Packet& frame, const PipelineContext& ctx,
                                const PipelineResult& res, std::uint16_t max_len) {
    PacketIn pin;
    pin.buffer_id = kBufferNone;  // n_buffers is 0: see switch.hpp
    pin.total_len = static_cast<std::uint16_t>(std::min<std::uint64_t>(ctx.byte_count, 0xffffU));
    pin.reason = static_cast<std::uint8_t>(res.reason);
    pin.table_id = res.last_table;
    pin.cookie = res.cookie;
    // A.4.1: the packet-in carries the packet's "metadata", and "the in_port field is mandatory".
    // Everything the pipeline could see is put there rather than only in_port, because a
    // controller writing a flow-mod from a packet-in has no other source for the fields.
    for (const auto& [field, value] : ctx.fields) {
        OxmTlv t;
        t.oxm_class = OxmClass::OpenFlowBasic;
        t.field = static_cast<std::uint8_t>(field);
        t.value = value;
        const std::uint32_t key = (static_cast<std::uint32_t>(OxmClass::OpenFlowBasic) << 16) |
                                  (static_cast<std::uint32_t>(t.field) << 1);
        pin.match.fields.emplace(key, std::move(t));
        pin.match.wire_order.push_back(key);
    }
    if (frames_ != nullptr) {
        pin.data = frames_->frame_to_bytes(frame);
        // OFPCML_NO_BUFFER (0xffff) means "send the whole packet"; any other value caps it.
        if (max_len != kControllerMaxLenNoBuffer && pin.data.size() > max_len)
            pin.data.resize(max_len);
    }
    Message m;
    m.type = MsgType::PacketIn;
    m.header.version = kVersion13;
    m.header.type = static_cast<std::uint8_t>(MsgType::PacketIn);
    m.header.xid = next_xid_++;
    m.body = std::move(pin);
    ++counters_.packet_ins;
    return m;
}

SwitchActions OfSwitch::ingress(const packet::Packet& frame, std::uint32_t in_port, TimeNs now) {
    SwitchActions acts;
    ++counters_.packets_in;
    PipelineContext ctx = extract_fields(frame, in_port);
    PipelineConfig pcfg;
    pcfg.miss = cfg_.miss;
    pcfg.miss_max_len = cfg_.miss_send_len;
    pcfg.table_count = cfg_.table_count;
    const PipelineResult res = run_pipeline_on(tables_, ctx, now, pcfg, ports_);
    if (res.ambiguous) ++counters_.ambiguous_lookups;

    if (res.outcome == PipelineOutcome::Refused) {
        ++counters_.packets_refused;
        acts.log.emplace_back("of_pipeline: port " + std::to_string(in_port) + " refused: " +
                              res.refusal);
        return acts;
    }

    for (const OutputTarget& t : res.outputs) {
        if (t.controller()) {
            if (!connected_) {
                // 6.3.2 fail-secure: "packets and messages destined to the controllers are
                // dropped". The packet is not queued for a controller that may never come back.
                ++counters_.ingress_while_failed;
                acts.log.emplace_back("of_pipeline: packet-in dropped, no controller (" +
                                      std::string(to_string(fail_mode_)) + ", 6.3.2)");
                continue;
            }
            acts.to_controller.push_back(packet_in_for(frame, ctx, res, t.max_len));
            acts.log.emplace_back("of_packet_in: port " + std::to_string(in_port) + ", reason " +
                                  std::string(to_string(res.reason)) + ", table " +
                                  std::to_string(static_cast<unsigned>(res.last_table)) +
                                  ", cookie " + hex64(res.cookie) + ", " +
                                  std::to_string(ctx.byte_count) + " bytes");
            continue;
        }
        acts.out.push_back(SwitchActions::Egress{t.port, frame});
    }

    if (acts.out.empty() && acts.to_controller.empty()) {
        ++counters_.packets_dropped;
        acts.log.emplace_back("of_pipeline: port " + std::to_string(in_port) + " dropped" +
                              (res.table_miss ? " (table miss, miss behaviour " +
                                                    std::string(to_string(cfg_.miss)) + ", 5.4)"
                                              : " (the action set named no output, 5.10)"));
    } else if (!acts.out.empty()) {
        ++counters_.packets_forwarded;
    }
    return acts;
}

SwitchActions OfSwitch::sweep(TimeNs now) {
    SwitchActions acts;
    for (auto& [id, table] : tables_) {
        (void)id;
        for (const Removal& r : table.sweep(now)) {
            acts.log.emplace_back("of_flow_expired: cookie " + hex64(r.entry.cookie) +
                                  ", priority " + std::to_string(r.entry.priority) + ", " +
                                  (r.reason == RemovedReason::IdleTimeout ? "idle" : "hard") +
                                  " timeout, " + std::to_string(r.entry.packet_count) +
                                  " packet(s) matched");
            if (!connected_) continue;  // 6.3.2: nothing goes to a controller that is not there
            if (std::optional<Message> fr = flow_removed_for(r, now); fr)
                acts.to_controller.push_back(std::move(*fr));
        }
    }
    return acts;
}

std::vector<Message> OfSwitch::on_controller_message(const Message& m, TimeNs now,
                                                     std::vector<std::string>& log) {
    std::vector<Message> out;
    switch (m.type) {
        case MsgType::FlowMod: {
            const FlowMod* fm = m.get<FlowMod>();
            if (fm == nullptr) break;
            return handle_flow_mod(m, *fm, now, log);
        }
        case MsgType::PacketOut: {
            const PacketOut* po = m.get<PacketOut>();
            if (po == nullptr) break;
            ++counters_.packet_outs;
            if (po->buffer_id != kBufferNone) {
                out.push_back(err(m, ErrType::BadRequest,
                                  static_cast<std::uint16_t>(BadRequestCode::BufferUnknown),
                                  "this switch reports n_buffers = 0 and buffers no packets"));
                log.emplace_back("of_packet_out: refused, buffer_id " + std::to_string(po->buffer_id));
                return out;
            }
            std::optional<packet::Packet> frame;
            if (frames_ != nullptr) frame = frames_->frame_from_bytes(po->data);
            if (!frame) {
                out.push_back(err(m, ErrType::BadRequest,
                                  static_cast<std::uint16_t>(BadRequestCode::BadPacket),
                                  "the packet-out's data is not a frame this simulator can "
                                  "materialise"));
                log.emplace_back("of_packet_out: refused, " + std::to_string(po->data.size()) +
                                 " bytes of data could not be made into a frame");
                return out;
            }
            // A.4.2: "in_port: Packet's input port or OFPP_CONTROLLER". The actions are an action
            // LIST (5.11), so they are applied in order and not sorted into an action set.
            PipelineContext ctx = extract_fields(*frame, po->in_port);
            PipelineResult res;
            for (const Action& a : po->actions) {
                if (a.type == ActionType::Output && a.port == kPortTable) {
                    // 4.5: OFPP_TABLE "Submit the packet to the first flow table. NB: This
                    // destination port can only be used in packet-out messages." - so here, and
                    // only here, it is legal, and it means run the pipeline.
                    PipelineConfig pcfg;
                    pcfg.miss = cfg_.miss;
                    pcfg.miss_max_len = cfg_.miss_send_len;
                    pcfg.table_count = cfg_.table_count;
                    const PipelineResult sub = run_pipeline_on(tables_, ctx, now, pcfg, ports_);
                    if (sub.outcome == PipelineOutcome::Refused) {
                        out.push_back(err(m, ErrType::BadAction,
                                          static_cast<std::uint16_t>(BadActionCode::BadArgument),
                                          "OFPP_TABLE: " + sub.refusal));
                        return out;
                    }
                    for (const OutputTarget& t : sub.outputs) res.outputs.push_back(t);
                    continue;
                }
                if (a.type != ActionType::Output) {
                    // A.4.2's actions are an action list, and every type the pipeline refuses is
                    // refused here for the same reason: a packet-out whose set-field or push was
                    // ignored emits a frame that is not the one the controller asked to emit, and
                    // nothing downstream can tell. Silently skipping them is what this did until
                    // it was read back on 2026-12-21.
                    out.push_back(err(m, ErrType::BadAction,
                                      static_cast<std::uint16_t>(BadActionCode::BadType),
                                      std::string(to_string(a.type)) +
                                          " in a packet-out: this switch implements OFPAT_OUTPUT "
                                          "there and nothing else"));
                    log.emplace_back("of_packet_out: refused, " + std::string(to_string(a.type)));
                    return out;
                }
                for (const std::uint32_t p : resolve_output(a.port, po->in_port, ports_))
                    res.outputs.push_back(OutputTarget{p, a.max_len});
            }
            std::size_t sent = 0;
            for (const OutputTarget& t : res.outputs) {
                if (t.controller()) continue;  // a packet-out back to the controller is a loop
                if (pending_ != nullptr) pending_->out.push_back(SwitchActions::Egress{t.port, *frame});
                ++sent;
            }
            log.emplace_back("of_packet_out: " + std::to_string(po->actions.size()) +
                             " action(s), " + std::to_string(sent) + " frame(s) out, in_port " +
                             std::to_string(po->in_port));
            return out;
        }
        case MsgType::BarrierRequest: {
            // 6.2: a barrier reply says every message before it has been processed. This datapath
            // processes each message to completion before reading the next, so the barrier is
            // already satisfied when it arrives and the reply is unconditional. That is a property
            // of this implementation, not a shortcut: there is no concurrency inside the datapath
            // for a barrier to order.
            Message r;
            r.type = MsgType::BarrierReply;
            r.header.version = kVersion13;
            r.header.type = static_cast<std::uint8_t>(MsgType::BarrierReply);
            r.header.xid = m.header.xid;
            r.body = Opaque{};
            out.push_back(std::move(r));
            return out;
        }
        case MsgType::GetConfigRequest: {
            openflow::SwitchConfig c;
            c.flags = cfg_.config_flags;
            c.miss_send_len = cfg_.miss_send_len;
            Message r;
            r.type = MsgType::GetConfigReply;
            r.header.version = kVersion13;
            r.header.type = static_cast<std::uint8_t>(MsgType::GetConfigReply);
            r.header.xid = m.header.xid;
            r.body = c;
            out.push_back(std::move(r));
            return out;
        }
        case MsgType::SetConfig: {
            const openflow::SwitchConfig* c = m.get<openflow::SwitchConfig>();
            if (c == nullptr) break;
            cfg_.config_flags = c->flags;
            cfg_.miss_send_len = c->miss_send_len;
            log.emplace_back("of_set_config: flags 0x" + std::to_string(c->flags) +
                             ", miss_send_len " + std::to_string(c->miss_send_len));
            return out;  // A.3.2 has no reply
        }
        case MsgType::MultipartRequest:
            // See switch.hpp: an empty statistics reply is indistinguishable from a switch with no
            // flows, so refusing by name is the only answer that does not mislead a controller.
            out.push_back(err(m, ErrType::BadRequest,
                              static_cast<std::uint16_t>(BadRequestCode::BadMultipart),
                              "this switch implements no multipart statistics in this round; an "
                              "empty reply would be indistinguishable from a switch with no state"));
            return out;
        default: break;
    }
    out.push_back(err(m, ErrType::BadRequest, static_cast<std::uint16_t>(BadRequestCode::BadType),
                      std::string(to_string(m.type)) + " is not implemented by this datapath"));
    log.emplace_back("of_datapath: refused " + std::string(to_string(m.type)));
    return out;
}

}  // namespace netlab::openflow
