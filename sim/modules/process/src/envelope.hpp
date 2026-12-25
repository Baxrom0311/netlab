#pragma once
// Internal: the payload of every kernel Message exchanged between processor modules, and the
// thread-local "current module" that the KP layer operates on.
#include <cstdint>
#include <functional>
#include <optional>

#include "netlab/packet/ici.hpp"
#include "netlab/packet/packet.hpp"
#include "netlab/process/module.hpp"

namespace netlab::process {

struct ProcessorModule::Envelope {
    IntrptType type = IntrptType::Invalid;
    int code = 0;
    int index = -1;                  // stream / statistic index at the destination
    ObjId source = kInvalidObjId;    // module (node for fail/recover) that caused the interrupt
    ObjId ev_owner = kInvalidObjId;  // module whose Evhandle counter issued ev_id
    std::uint64_t ev_id = 0;
    ProHandle target{};              // invalid -> root process of the destination
    bool quiet = false;              // stream: deposit the packet without an interrupt
    mutable packet::Packet pk;       // moved out at delivery (the envelope is uniquely owned)
    std::optional<packet::Ici> ici;
    void* state = nullptr;
    double stat_value = 0;
    std::function<void(void*)> fn;   // Procedure interrupts
    void* arg = nullptr;
    // A procedure scheduled for the end of the simulation (ProcessorModule::schedule_call_at_end).
    // Delivered in the end-of-simulation phase with the endsim interrupts, so the rule that drops
    // an event later than op_sim_end's cutoff does not apply to it.
    bool at_end = false;
    // A statistic wire's level, moved by a write none of the wire's triggers fires on (finding
    // K89 (c)): the destination's input statistic takes `stat_value` and nothing is invoked.
    bool level_only = false;
    std::uint64_t stat_seq = 0;  // the wire's `OutStatwire::seq` for this value; 0: not from a wire
};

namespace detail {
// The module whose process is executing on this thread (nullptr outside an invocation).
ProcessorModule*& current_module();
}  // namespace detail

}  // namespace netlab::process
