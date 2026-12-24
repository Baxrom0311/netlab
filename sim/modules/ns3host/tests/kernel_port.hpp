#pragma once
// A test EventPort: one kernel module runs a world's events as its own, the way a process model
// that owns a world does (sim/modules/ns3dev). Before the run (building the model) the calls are
// held and flushed by one event at the present time, as a world that is its own module does it.
#include <cstdint>
#include <utility>
#include <vector>

#include "netlab/kernel/simulation.hpp"
#include "netlab/ns3host/world.hpp"

namespace ns3host_test {

class KernelPort final : public netlab::ns3host::EventPort {
public:
    explicit KernelPort(netlab::kernel::Simulation& sim, netlab::kernel::PartitionId part = 0) : sim_(sim) {
        auto id = sim.add_module(part, [this](netlab::kernel::Context& c, const netlab::kernel::Message& m) { handle(c, m); });
        mod_ = id ? *id : 0;
    }
    void attach(netlab::ns3host::World* w) { w_ = w; }

    netlab::SimTime now() const override { return ctx_ != nullptr ? ctx_->now() : sim_.now(); }
    void schedule(std::uint32_t slot, netlab::SimTime at) override {
        if (slot >= h_.size()) h_.resize(slot + 1);
        if (ctx_ != nullptr) {
            auto h = ctx_->schedule_self(at - ctx_->now(), netlab::kernel::Message{mod_, kFire, slot, 0, nullptr});
            if (h) h_[slot] = *h;
            return;
        }
        held_.emplace_back(slot, at);
        if (!flush_) {
            flush_ = static_cast<bool>(sim_.post(mod_, sim_.now(), netlab::kernel::Message{mod_, kFlush, 0, 0, nullptr}, -1));
        }
    }
    bool cancel(std::uint32_t slot) override {
        for (auto i = held_.begin(); i != held_.end(); ++i)
            if (i->first == slot) {
                held_.erase(i);
                return true;
            }
        return ctx_ != nullptr && slot < h_.size() && ctx_->cancel(h_[slot]);
    }

private:
    static constexpr std::uint32_t kFire = 1, kFlush = 2;
    void handle(netlab::kernel::Context& c, const netlab::kernel::Message& m) {
        ctx_ = &c;
        if (m.kind == kFire) {
            w_->fire(static_cast<std::uint32_t>(m.a));
        } else {
            flush_ = false;
            std::vector<std::pair<std::uint32_t, netlab::SimTime>> todo;
            todo.swap(held_);
            for (const auto& [slot, at] : todo) schedule(slot, at);
        }
        ctx_ = nullptr;
    }
    netlab::kernel::Simulation& sim_;
    netlab::kernel::ModuleId mod_ = 0;
    netlab::kernel::Context* ctx_ = nullptr;
    netlab::ns3host::World* w_ = nullptr;
    std::vector<netlab::kernel::EventHandle> h_;
    std::vector<std::pair<std::uint32_t, netlab::SimTime>> held_;
    bool flush_ = false;
};

}  // namespace ns3host_test
