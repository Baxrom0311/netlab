#pragma once
// Basic kernel vocabulary: ids, the total event-ordering key, handles, errors, messages.
#include <compare>
#include <cstdint>
#include <functional>
#include <memory>
#include <string_view>

#include "netlab/core/time.hpp"
#include "netlab/kernel/function.hpp"

namespace netlab::kernel {

using ModuleId = std::uint32_t;     // dense, assigned by Simulation::add_module (0,1,2,...)
using PartitionId = std::uint32_t;  // 0..partitions-1
using SourceId = std::uint32_t;     // the module that scheduled an event (ordering tie-break)
using Priority = std::int32_t;      // lower value runs first among events at the same time

inline constexpr SourceId kExternalSource = 0xFFFFFFFFu;  // events posted from outside the simulation

// Total order over all events in a simulation. (source, seq) is unique because every
// source draws seq from its own counter, owned by exactly one partition.
struct EventKey {
    SimTime time{};
    Priority priority = 0;
    SourceId source = 0;
    std::uint64_t seq = 0;
    constexpr auto operator<=>(const EventKey&) const = default;
};

// Which rule orders events of one time and priority (scheduler.hpp says what each is).
enum class EventOrder : std::uint8_t { Source, Bounded, Lineage };
inline constexpr EventOrder kDefaultEventOrder = EventOrder::Lineage;
// The order a Scheduler or a Config starts with: the reference's, since 2026-12-23 (finding K72).
// Until then this read the environment variable NETLAB_EVENT_ORDER, the switch one build ran
// every suite under each rule with; it went when the rule landed. The other two remain values of
// Config::order for the kernel's own tests and benchmark, and nothing above the kernel sets them.
constexpr EventOrder default_event_order() { return kDefaultEventOrder; }

// An event's place among those of its time and priority, under EventOrder::Bounded or ::Lineage.
// Bounded: a = the instant it was scheduled at (ps), b = its round within that instant.
// Lineage: a = the rank of its scheduling event, or kOrdRef | a record of it while the rank is
// not known yet; b = the index of the scheduling call within that event.
struct EventOrd {
    std::uint64_t a = 0;
    std::uint32_t b = 0;
};
inline constexpr std::uint64_t kOrdRef = 1ull << 63;
// EventOrd::a of an event posted from outside the simulation (Simulation::post): above every rank
// and every instant, below kOrdRef.
inline constexpr std::uint64_t kOrdExternal = 1ull << 62;

// Set in EventHandle::owner for a handle to a cross-partition event. Such a handle is owned by
// the *sending* partition (owner & ~kRemoteHandleBit) and refers to its remote-event record, not
// to a queue slot; Scheduler::cancel/pending ignore it, Context/Simulation::cancel resolve it.
inline constexpr std::uint32_t kRemoteHandleBit = 0x80000000u;
// EventHandle::owner of a handed-over event its destination is still holding (EventOrder::Lineage);
// never a partition id, which is below kRemoteHandleBit - 1.
inline constexpr std::uint32_t kHeldOwner = 0x7FFFFFFFu;

// Handle to a scheduled event. Value-type; becomes stale once the event ran or was cancelled.
struct EventHandle {
    std::uint32_t slot = 0;
    std::uint32_t gen = 0;  // 0 == invalid
    std::uint32_t owner = 0;  // partition (queue) that owns the event; foreign handles are ignored
    constexpr bool valid() const { return gen != 0; }
    constexpr bool remote() const { return (owner & kRemoteHandleBit) != 0; }
    constexpr std::uint32_t owner_partition() const { return owner & ~kRemoteHandleBit; }
    constexpr bool operator==(const EventHandle&) const = default;
};

enum class Error {
    PastTime,            // event time earlier than the current simulation time
    NegativeDelay,
    InvalidModule,
    InvalidPartition,
    NegativeLookahead,
    ZeroLookahead,       // cross-partition link without lookahead (must share a partition)
    NoLink,              // cross-partition send without a declared link
    LookaheadViolation,  // cross-partition delay smaller than the link lookahead
    Running,             // structural change attempted while running
    TraceIo,             // event-trace file could not be created/written/read
    TraceFormat,         // event-trace file is not a valid trace (magic/version/size/crc)
};

std::string_view to_string(Error e);

// Kernel callbacks are move-only type-erased functions (see function.hpp): captures may be
// move-only (unique_ptr, moved Messages). Any std::function or lambda converts implicitly.
using Callable = Function<void()>;

// Payload of a delivered event. `from` is filled in by the kernel.
struct Message {
    ModuleId from = 0;
    std::uint32_t kind = 0;
    std::uint64_t a = 0;
    std::uint64_t b = 0;
    std::shared_ptr<const void> payload;  // optional, immutable once sent
};

}  // namespace netlab::kernel
