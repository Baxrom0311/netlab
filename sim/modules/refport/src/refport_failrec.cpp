// refport_failrec.cpp -- the reference's Failure Recovery schedules, read before the run into
// process::Network::fail / recover.
//
// PROVENANCE: ours.
//
// The reference's `Failure Recovery` utility node runs oms_failrec, which reads a node schedule and
// a link schedule at the start of the run and, at each row's time, writes the named object's
// `condition` (ref/src/oms_failrec.pr.c, ref/src/oms_failrec_support.ex.c). Here a node's or a
// link's `condition` lives on a timeline fixed before the run -- that is what makes a link's
// carriage the same in every partition and thread (finding K150) -- so a network initialisation
// (ProcessModelRegistry::add_network_init, run after every declarer and before any begin-simulation
// interrupt) reads the same schedules by the same procedures and carries them out on paper
// (src/failrec_prerun.c), then puts every change of state on the timeline:
//
//   * a write that leaves the object as it already is (a link failed by its own row while a node at
//     one end has it down, say, or a recovery row for an object that never failed) changes nothing
//     and is not posted. That is our choice PENDING finding K153's probe, not the reference's known
//     behaviour: whether its kernel interrupts again on such a write is K153's open question. It
//     is not refused either, because the reference's own link counters make such writes in the
//     ordinary `Node and attached Links` case;
//   * every other write is Network::fail or recover at its time, which posts the interrupts the
//     reference's kernel would on that write, in the order the reference's process makes them.
//
// The reference's own oms_failrec then runs in the run as it always has, and writes each
// `condition` at its time; src/opnet_c_shim.cpp accepts a write the timeline already agrees with
// and refuses any other by name. So if this translation and the reference's own execution ever
// disagree, the run stops in its own name instead of going on with two answers.
//
// Refused by name, before the run: an object that the schedule changes twice at one instant (the
// timeline's times strictly increase), and an object Network::fail cannot hold (a bus, a tap, a
// mobile or satellite node). Rows of the `Link Failure/Recovery Configuration File` are not read
// here; when one is used, the reference's process reads it in the run and its first write is the
// refusal by name.

#include "refport_failrec.hpp"

#include <cstdint>
#include <format>
#include <string>

#include "failrec_prerun.h"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_state.hpp"
#include "netlab/refport/unimplemented.hpp"

namespace netlab::refport {
namespace {

namespace np = netlab::process;

struct Sink {
    np::Network* net = nullptr;
    std::string refusal;  // the first write the timeline cannot hold, by name
};

void on_write(void* ctx, double time, long long objid, int value) {
    Sink& s = *static_cast<Sink*>(ctx);
    if (!s.refusal.empty()) return;
    const auto obj = static_cast<np::ObjId>(objid);
    const SimTime at = SimTime::from_seconds(time);
    const bool up = value != 0;
    // The state at that instant, changes already posted at it included: a write that agrees with
    // it changes nothing.
    if (s.net->condition_at(obj, at) == up) return;
    if (auto r = up ? s.net->recover(obj, at) : s.net->fail(obj, at); !r)
        s.refusal = std::format(
            "oms_failrec_object_status_update (condition of {} set to {} at {} s: an object changed "
            "twice at one instant, or not a fixed node or a point-to-point link)",
            s.net->hname(obj), value, time);
}

np::KpStatus failrec_schedules_init(np::Network& net) {
    std::vector<np::ProcessorModule*> mods;
    for (np::ProcessorModule* m : net.begsim_order())
        if (m->attrs().process_model == "oms_failrec") mods.push_back(m);
    if (mods.empty()) return {};
    // A second Network while another is alive: oms_failrec refuses itself at its first invocation
    // (src/refport_fsm.cpp), and the reference's statics are not this network's.
    if (!owns_reference_state(net)) return {};
    NetlabFailrecSchedule* sched = netlab_failrec_schedule_create();
    np::ObjId reader = np::kInvalidObjId;
    np::KpStatus status{};
    // In the order their begin-simulation interrupts come, which is the order the reference's
    // processes would fill its one record in.
    for (np::ProcessorModule* m : mods) {
        const np::ObjId module = m->objid();
        int file_used = 0;
        int modeled = 0;
        status = net.read_as(module, [&] {
            modeled = netlab_failrec_schedule_read(sched, static_cast<long long>(module), &file_used);
        });
        if (!status) break;
        if (modeled && reader == np::kInvalidObjId) reader = module;
    }
    Sink sink{&net, {}};
    if (status && reader != np::kInvalidObjId)
        status = net.read_as(reader, [&] { netlab_failrec_schedule_execute(sched, &on_write, &sink); });
    netlab_failrec_schedule_destroy(sched);
    if (!sink.refusal.empty()) {
        static std::string what;
        what = sink.refusal;
        unimplemented(what.c_str());
    }
    return status;
}

}  // namespace

np::KpStatus failrec_register(np::ProcessModelRegistry& reg) {
    if (auto r = reg.add_network_init("refport: Failure Recovery's schedules", &failrec_schedules_init);
        !r && r.error() != np::KpError::Duplicate)
        return r;
    return {};
}

}  // namespace netlab::refport
