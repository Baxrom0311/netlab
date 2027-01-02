#include "netlab/process/module.hpp"

#include <algorithm>
#include <utility>

#include "envelope.hpp"

namespace netlab::process {

namespace detail {
ProcessorModule*& current_module() {
    thread_local ProcessorModule* cur = nullptr;
    return cur;
}
}  // namespace detail

// Sets the current module / kernel context / interrupt for the duration of a scope and restores
// the previous values afterwards (nested invocations form a stack).
struct ProcessorModule::ScopedContext {
    ProcessorModule* mod;
    ProcessorModule* prev_mod;
    kernel::Context* prev_ctx;
    const Interrupt* prev_in;
    Process* prev_proc;

    ScopedContext(ProcessorModule* m, kernel::Context* ctx, const Interrupt* in)
        : mod(m), prev_mod(detail::current_module()), prev_ctx(m->kctx_), prev_in(m->cur_intrpt_), prev_proc(m->cur_proc_) {
        detail::current_module() = m;
        m->kctx_ = ctx;
        m->cur_intrpt_ = in;
        m->cur_proc_ = nullptr;
    }
    ~ScopedContext() {
        mod->cur_proc_ = prev_proc;
        mod->cur_intrpt_ = prev_in;
        mod->kctx_ = prev_ctx;
        detail::current_module() = prev_mod;
    }
    ScopedContext(const ScopedContext&) = delete;
    ScopedContext& operator=(const ScopedContext&) = delete;
};

ProcessorModule::ProcessorModule(Network& net, ObjId self, ObjId node, ModuleKind kind, ModuleAttrs attrs,
                                 InterruptSettings intr)
    : net_(&net), self_(self), node_(node), kind_(kind), attrs_(std::move(attrs)), intrpts_(intr) {}

ProcessorModule::~ProcessorModule() = default;

kernel::Priority ProcessorModule::kernel_priority(IntrptType type, int code) const {
    // 9 bits of node priority, 11 of module priority, 10 of interrupt priority, most significant
    // first, each biased so that 0 is the middle of its field; the kernel runs the LOWER number
    // first, so the packed value is negated. Everything at its default gives 0, as before.
    std::int32_t intr = 0;
    if (type == IntrptType::Self && !self_intrpt_priority_.empty())
        if (auto it = self_intrpt_priority_.find(code); it != self_intrpt_priority_.end()) intr = it->second;
    const auto clamp = [](std::int32_t v, std::int32_t lim) { return std::clamp(v, -lim, lim); };
    const std::int32_t packed = clamp(node_priority_, kNodePriorityLimit) * (1 << 21) +
                                clamp(intrpts_.priority, kModulePriorityLimit) * (1 << 10) +
                                clamp(intr, kIntrptPriorityLimit);
    kernel::Priority p = -packed;
    if (intrpts_.super_priority) p -= (1 << 30);
    return p;
}

KpStatus ProcessorModule::set_intrpt_priority(IntrptType type, int code, std::int32_t priority) {
    // REFUSED BY NAME for every type but SELF. A self interrupt is scheduled by the module it is
    // delivered to, so its priority is read by the thread that wrote it. A stream or remote
    // interrupt is scheduled by ANOTHER module, which would read this table from another
    // partition's thread while this one writes it: a race, and an order that depends on the
    // partitioning. Only the SELF case was measured on the reference in any event.
    if (type != IntrptType::Self) {
        net_->report(RunError{RunError::Kind::Kp, self_,
                              hname_ + ": op_intrpt_priority_set is implemented for self interrupts only; for another "
                                       "type the scheduling module would read this module's table across partitions "
                                       "(finding K72)",
                              now()});
        return kp_fail(KpError::Unimplemented);
    }
    if (priority < -kIntrptPriorityLimit || priority > kIntrptPriorityLimit) {
        net_->report(RunError{RunError::Kind::Kp, self_,
                              hname_ + ": op_intrpt_priority_set: priority " + std::to_string(priority) +
                                  " is outside the +-" + std::to_string(kIntrptPriorityLimit) + " this kernel packs",
                              now()});
        return kp_fail(KpError::InvalidArgument);
    }
    self_intrpt_priority_[code] = priority;
    return {};
}

SimTime ProcessorModule::now() const {
    if (now_ovr_) return *now_ovr_;
    return kctx_ ? kctx_->now() : net_->now();
}

// ---- processes -------------------------------------------------------------------------------

KpStatus ProcessorModule::init_root() {
    auto r = create_process(attrs_.process_model, nullptr, ProHandle{});
    if (!r) {
        disabled_ = true;
        return kp_fail(r.error());
    }
    root_ = *r;
    return {};
}

KpResult<ProHandle> ProcessorModule::create_process(std::string_view model, void* parmem, ProHandle parent) {
    const ProcessFactory* f = net_->models().find(model);
    if (!f) {
        net_->report(
            RunError{RunError::Kind::Kp, self_, hname_ + ": unknown process model '" + std::string(model) + "'", now()});
        return kp_fail(KpError::NotFound);
    }
    std::unique_ptr<Process> proc = (*f)();
    if (!proc) return kp_fail(KpError::InvalidArgument);
    std::size_t slot = slots_.size();
    for (std::size_t i = 0; i < slots_.size(); ++i)
        if (!slots_[i].alive && !slots_[i].proc) {
            slot = i;
            break;
        }
    if (slot == slots_.size()) slots_.emplace_back();
    Slot& s = slots_[slot];
    s.proc = std::move(proc);
    s.alive = true;
    Process& p = *s.proc;
    p.module_ = this;
    p.self_ = ProHandle{self_, static_cast<std::uint32_t>(slot), s.gen};
    p.parent_ = parent;
    p.parmem_ = parmem;
    // The stream is the seed's, the module's NAME's and the count of processes this module has
    // created: nothing in it depends on the order the network was built in, on the partitioning
    // or on the thread count (rng.md, "A stream is keyed by a name"). Until 2026-12-31 the second
    // coordinate was the node's and the module's object ids, which any object created earlier
    // shifted.
    p.rng_ = rng::Rng(net_->config().seed, stream_key_, pro_counter_++);
    p.binder_ = std::make_unique<Binder>(&p);
    p.bind(*p.binder_);
    auto eng = FsmEngine::compile(p.fsm(), *p.binder_);
    if (!eng) {
        net_->report(RunError{RunError::Kind::Fsm, self_, hname_ + ": " + eng.error().message, now()});
        s.proc.reset();
        s.alive = false;
        ++s.gen;
        return kp_fail(KpError::FsmError);
    }
    p.engine_ = std::move(*eng);
    // A model that runs a whole invocation in one frame takes the sequencing within it back; the
    // engine checks it rather than driving it. Only a ported reference .pr.c answers this.
    if (auto runner = p.chain_runner()) p.engine_.set_chain_runner(std::move(runner));
    return p.self_;
}

Process* ProcessorModule::process(ProHandle h) {
    if (!h.valid() || h.module != self_ || h.slot >= slots_.size()) return nullptr;
    Slot& s = slots_[h.slot];
    if (!s.alive || s.gen != h.gen) return nullptr;
    return s.proc.get();
}

const Process* ProcessorModule::process(ProHandle h) const {
    if (!h.valid() || h.module != self_ || h.slot >= slots_.size()) return nullptr;
    const Slot& s = slots_[h.slot];
    if (!s.alive || s.gen != h.gen) return nullptr;
    return s.proc.get();
}

bool ProcessorModule::valid(ProHandle h) const { return process(h) != nullptr; }

std::size_t ProcessorModule::live_processes() const {
    return static_cast<std::size_t>(std::count_if(slots_.begin(), slots_.end(), [](const Slot& s) { return s.alive; }));
}

void ProcessorModule::report_fsm_error(const Process& p, const FsmError& e) {
    net_->report(RunError{RunError::Kind::Fsm, self_, hname_ + " [" + p.fsm().model + "]: " + e.message, now()});
}

KpStatus ProcessorModule::run_process(Process& p, InvokeMode mode, ProHandle invoker, void* argmem) {
    if (p.engine_.failed()) return kp_fail(KpError::FsmError);
    // An FSM has one current state, so a process that is already on the invocation stack cannot
    // be entered again (op_pro_invoke of itself or of an ancestor, a forced send or an access
    // interrupt that loops back into a running module). Refuse and report instead of corrupting
    // the state machine.
    if (p.active_ != 0) {
        net_->report(RunError{RunError::Kind::Kp, self_,
                              hname_ + " [" + p.fsm().model + "]: nested invocation of a process that is already running",
                              now()});
        return kp_fail(KpError::Reentrant);
    }
    Process* prev = cur_proc_;
    const InvokeMode prev_mode = p.mode_;
    const ProHandle prev_inv = p.invoker_;
    void* prev_arg = p.argmem_;
    cur_proc_ = &p;
    p.mode_ = mode;
    p.invoker_ = invoker;
    p.argmem_ = argmem;
    ++p.active_;
    // A temporary variable does not survive an invocation; a state variable does. On an authored
    // model each block is a base of the generated class, and this assigns the temporaries' base a
    // fresh value - which is the whole of the distinction the model file draws between the two.
    // Every model compiled into this build inherits the default, which does nothing.
    p.reset_temporaries();
    auto r = p.engine_.invoke();
    --p.active_;
    p.argmem_ = prev_arg;
    p.invoker_ = prev_inv;
    p.mode_ = prev_mode;
    cur_proc_ = prev;
    if (!r) {
        report_fsm_error(p, r.error());
        return kp_fail(KpError::FsmError);
    }
    return {};
}

KpStatus ProcessorModule::dispatch(const Interrupt& in, ProHandle target) {
    if (!target.valid()) target = route_for(in);
    if (!target.valid()) target = root_;
    Process* p = process(target);
    if (!p) {
        net_->log(hname_ + ": " + std::string(to_string(in.type)) + " interrupt for a destroyed process dropped",
                  self_, in.time);
        return kp_fail(KpError::InvalidProcess);
    }
    return run_process(*p, InvokeMode::Indirect, ProHandle{}, nullptr);
}

KpStatus ProcessorModule::invoke(ProHandle h, void* argmem) {
    if (!kctx_ || !cur_intrpt_) return kp_fail(KpError::NoContext);
    const ProHandle invoker = cur_proc_ ? cur_proc_->self() : ProHandle{};
    if (h.module == self_) {
        Process* p = process(h);
        if (!p) return kp_fail(KpError::InvalidProcess);
        return run_process(*p, InvokeMode::Direct, invoker, argmem);
    }
    ProcessorModule* dest = net_->module(h.module);
    if (!dest) return kp_fail(KpError::InvalidProcess);
    if (dest->part_ != part_) return kp_fail(KpError::CrossPartition);
    Process* p = dest->process(h);
    if (!p) return kp_fail(KpError::InvalidProcess);
    auto ctx2 = kctx_->rebind(dest->kid_);
    if (!ctx2) return kp_fail(KpError::CrossPartition);
    Interrupt copy = *cur_intrpt_;
    ScopedContext sc(dest, &*ctx2, &copy);
    ++dest->nesting_;
    auto r = dest->run_process(*p, InvokeMode::Direct, invoker, argmem);
    if (--dest->nesting_ == 0) dest->reap();
    return r;
}

KpStatus ProcessorModule::destroy_process(ProHandle h) {
    if (h.module != self_) {
        ProcessorModule* dest = net_->module(h.module);
        if (!dest) return kp_fail(KpError::InvalidProcess);
        if (dest->part_ != part_) return kp_fail(KpError::CrossPartition);
        return dest->destroy_process(h);
    }
    Process* p = process(h);
    if (!p) return kp_fail(KpError::InvalidProcess);
    if (h == root_) return kp_fail(KpError::InvalidProcess);  // the root lives as long as the module
    Slot& s = slots_[h.slot];
    s.alive = false;
    net_->registry().unregister(h);
    if (p->active_ == 0) {
        // not on the invocation stack: destroy at once (the handle's generation is retired)
        s.proc.reset();
        ++s.gen;
    } else {
        dead_.push_back(h.slot);  // destroying itself (or an ancestor on the stack): defer
    }
    return {};
}

// ---- the blocks the module calls, not the machine ---------------------------------------------
// Both run with this module current (so the KP layer resolves) and with no interrupt of their
// own: they are not invocations, the FSM does not advance, and a KP that needs an interrupt
// answers KpError::NoContext rather than reading a stale one. Logging, statistics and scalars
// work, which is what a diagnostic and an end-of-run obligation are made of.

void ProcessorModule::run_read_only(const std::function<void()>& fn) {
    ScopedContext sc(this, nullptr, nullptr);
    fn();
}

KpStatus ProcessorModule::run_diagnostic(ProHandle h) {
    Process* p = process(h);
    if (!p) return kp_fail(KpError::InvalidProcess);
    ScopedContext sc(this, kctx_, cur_intrpt_);
    cur_proc_ = p;
    p->diagnostic();
    return {};
}

KpStatus ProcessorModule::diagnose() {
    // Slot order, which is creation order and is the same for every thread count.
    KpStatus st;
    for (std::size_t i = 0; i < slots_.size(); ++i) {
        if (!slots_[i].alive || !slots_[i].proc) continue;
        if (auto r = run_diagnostic(slots_[i].proc->self()); !r) st = r;
    }
    return st;
}

void ProcessorModule::run_terminations() {
    for (std::size_t i = 0; i < slots_.size(); ++i) {
        if (!slots_[i].alive || !slots_[i].proc) continue;
        Process* p = slots_[i].proc.get();
        ScopedContext sc(this, kctx_, cur_intrpt_);
        cur_proc_ = p;
        p->terminate();
    }
}

void ProcessorModule::reap() {
    for (std::uint32_t slot : dead_) {
        Slot& s = slots_[slot];
        if (s.proc && s.proc->active_ != 0) continue;  // still on the stack: keep for the next reap
        s.proc.reset();
        ++s.gen;
    }
    std::erase_if(dead_, [this](std::uint32_t slot) { return !slots_[slot].proc; });
}

// ---- scheduling ------------------------------------------------------------------------------

std::shared_ptr<ProcessorModule::Envelope> ProcessorModule::make_envelope(IntrptType type, int code, int index,
                                                                         ProHandle target) const {
    auto env = std::make_shared<Envelope>();
    env->type = type;
    env->code = code;
    env->index = index;
    env->source = self_;
    env->target = target;
    env->ici = installed_ici_;
    env->state = installed_state_;
    return env;
}

KpResult<Evhandle> ProcessorModule::post(ProcessorModule& dest, SimTime at, std::shared_ptr<Envelope> env) {
    if (!kctx_) return kp_fail(KpError::NoContext);
    const SimTime now = kctx_->now();
    if (at < now) {
        net_->report(RunError{RunError::Kind::Kp, self_, hname_ + ": interrupt scheduled in the past", now});
        return kp_fail(KpError::Kernel);
    }
    env->ev_owner = self_;
    env->ev_id = ++ev_ids_;
    // An ICI that is an OBJECT (finding K58) is shared with whoever created it, and that is only
    // sound inside one partition. Leaving for another, the event's copy -- and the copy a packet
    // on it holds -- takes a record of its own here, on the sender's thread, before the kernel
    // has the message. The receiver then reads what was sent and can see that it is not the
    // sender's object (packet::Ici::Identity::Severed). Only the packet itself is looked at, not
    // packets nested in its fields or its payload.
    if (dest.part_ != part_) {
        if (env->ici) env->ici->sever(at.ps());
        if (env->pk.valid() && env->pk.ici() && env->pk.ici()->identity() == packet::Ici::Identity::Object)
            env->pk.ici_mut()->sever(at.ps());
    }
    kernel::Message msg;
    msg.kind = static_cast<std::uint32_t>(env->type);
    msg.a = static_cast<std::uint64_t>(static_cast<std::uint32_t>(env->code));
    msg.b = env->ev_id;
    const IntrptType type = env->type;
    const int code = env->code;
    const ProHandle target = env->target;
    std::shared_ptr<const Envelope> kept = env;
    msg.payload = std::move(env);
    auto r = kctx_->send(dest.kid_, at - now, std::move(msg), dest.kernel_priority(type, code));
    if (!r) {
        net_->report(RunError{RunError::Kind::Kernel, self_,
                              hname_ + ": kernel refused to schedule: " + std::string(kernel::to_string(r.error())),
                              now});
        return kp_fail(KpError::Kernel);
    }
    Evhandle h;
    h.handle = *r;
    h.time = at;
    h.code = code;
    h.type = type;
    h.module = self_;
    h.id = ev_ids_;
    // A cross-partition event lives in the kernel's remote-handle table (the sending partition
    // owns it); its pending/cancel state is answered by the kernel, so it is not tracked here.
    h.cross_partition = r->remote();
    if (!h.cross_partition) pending_[h.id] = Pending{h.handle, type, target, std::move(kept)};
    return h;
}

KpResult<Evhandle> ProcessorModule::schedule_self(SimTime at, int code) {
    const ProHandle target = cur_proc_ ? cur_proc_->self() : root_;
    return post(*this, at, make_envelope(IntrptType::Self, code, -1, target));
}

KpResult<Evhandle> ProcessorModule::schedule_remote(SimTime at, int code, ObjId module) {
    ProcessorModule* dest = net_->module(module);
    if (!dest) return kp_fail(KpError::InvalidObject);
    return post(*dest, at, make_envelope(IntrptType::Remote, code, -1, ProHandle{}));
}

KpResult<Evhandle> ProcessorModule::schedule_process(ProHandle h, SimTime at, int code) {
    ProcessorModule* dest = net_->module(h.module);
    if (!dest) return kp_fail(KpError::InvalidProcess);
    if (dest->part_ == part_ && !dest->valid(h)) return kp_fail(KpError::InvalidProcess);
    return post(*dest, at, make_envelope(IntrptType::Process, code, -1, h));
}

KpResult<Evhandle> ProcessorModule::schedule_call(SimTime at, int code, std::function<void(void*)> fn, void* arg) {
    if (!fn) return kp_fail(KpError::InvalidArgument);
    // The reference runs a procedure interrupt AS the process that scheduled it. Its callbacks
    // take no state pointer -- `tcp/tcp_conn_v3.pr.c:2487` declares both parameters
    // `PRG_ARG_UNUSED` and `:2413` schedules it with `OPC_NIL` -- and the body still resolves
    // `op_sv_ptr` through the `#define tcb_ptr op_sv_ptr->tcb_ptr` family at `:646-655`. Only
    // "the scheduling process is current" explains that. Record it here; `handle` makes it
    // current. Finding K8.
    auto env = make_envelope(IntrptType::Procedure, code, -1, cur_proc_ ? cur_proc_->self() : root_);
    env->fn = std::move(fn);
    env->arg = arg;
    return post(*this, at, std::move(env));
}

KpStatus ProcessorModule::schedule_call_at_end(int code, std::function<void(void*)> fn, void* arg) {
    if (!fn) return kp_fail(KpError::InvalidArgument);
    // Once the run has finished nothing will ever deliver it; saying so is better than keeping it.
    if (net_->finished()) return kp_fail(KpError::SimEnded);
    if (net_->delivering_endsim()) {
        // The reference kernel's own words, and its behaviour: a recoverable error, the procedure
        // never runs, the run goes on (measured; Network::run_until has the provenance).
        net_->report(RunError{RunError::Kind::Kp, self_,
                              "Cannot schedule endsim procedure call during delivery of ENDSIM interrupts", now()});
        return kp_fail(KpError::SimEnded);
    }
    end_calls_.push_back(EndCall{code, std::move(fn), arg, cur_proc_ ? cur_proc_->self() : root_, now()});
    return {};
}

KpStatus ProcessorModule::force_remote(int code, ObjId module) {
    ProcessorModule* dest = net_->module(module);
    if (!dest) return kp_fail(KpError::InvalidObject);
    Interrupt in;
    in.type = IntrptType::Remote;
    in.code = code;
    in.source = self_;
    in.ici = installed_ici_;
    in.state = installed_state_;
    return deliver_now(*dest, std::move(in), nullptr, ProHandle{});
}

// A cross-partition event is pending exactly while the kernel can still revoke it, i.e. while
// `now + D(sender partition, destination partition) <= event time`: a cancellation travels under
// the same lookahead as the event. Later the answer is `false` (deterministically, for any thread
// count) even though the event has not fired yet, and Network::late_cancels() counts the refusal.
bool ProcessorModule::ev_pending(const Evhandle& h) const {
    if (!h.valid()) return false;
    if (h.cross_partition) return kctx_ && kctx_->pending(h.handle);
    const ProcessorModule* owner = h.module == self_ ? this : net_->module(h.module);
    return owner && owner->pending_.contains(h.id);
}

const ProcessorModule::Envelope* ProcessorModule::ev_envelope(const Evhandle& h) const {
    if (!h.valid() || h.cross_partition) return nullptr;
    const ProcessorModule* owner = h.module == self_ ? this : net_->module(h.module);
    if (!owner) return nullptr;
    auto it = owner->pending_.find(h.id);
    return it == owner->pending_.end() ? nullptr : it->second.env.get();
}

KpStatus ProcessorModule::ev_cancel(const Evhandle& h) {
    if (!kctx_) return kp_fail(KpError::NoContext);
    if (!h.valid()) return kp_fail(KpError::InvalidHandle);
    // Cross-partition events are cancellable too (the kernel sends an anti-message); the handle is
    // owned by the scheduling partition, so only a module of that partition can revoke it.
    if (!kctx_->cancel(h.handle)) return kp_fail(KpError::Kernel);  // delivered, cancelled or too late
    if (!h.cross_partition) {
        ProcessorModule* owner = h.module == self_ ? this : net_->module(h.module);
        if (owner && owner->part_ == part_) owner->mark_delivered(h.id);
    }
    return {};
}

std::size_t ProcessorModule::clear_self_intrpts(ProHandle p) {
    if (!kctx_) return 0;
    std::vector<std::uint64_t> hit;
    for (const auto& [id, ev] : pending_)
        if (ev.type == IntrptType::Self && (!p.valid() || ev.target == p)) hit.push_back(id);
    std::size_t n = 0;
    for (std::uint64_t id : hit) {
        auto it = pending_.find(id);
        if (it == pending_.end()) continue;
        if (kctx_->cancel(it->second.handle)) ++n;
        pending_.erase(it);
    }
    return n;
}

int ProcessorModule::max_in_stream() const {
    for (std::size_t i = in_.size(); i > 0; --i)
        if (in_[i - 1].stream != kInvalidObjId) return static_cast<int>(i - 1);
    return -1;
}

int ProcessorModule::max_out_stream() const {
    for (std::size_t i = out_.size(); i > 0; --i)
        if (out_[i - 1].stream != kInvalidObjId) return static_cast<int>(i - 1);
    return -1;
}

Evhandle ProcessorModule::current_evhandle() const {
    Evhandle h;
    if (!cur_intrpt_) return h;
    h.handle = cur_intrpt_->kernel_handle;
    h.time = cur_intrpt_->time;
    h.code = cur_intrpt_->code;
    h.type = cur_intrpt_->type;
    h.module = cur_intrpt_->ev_owner;
    h.id = cur_intrpt_->ev_id;
    return h;
}

KpStatus ProcessorModule::port_register(PortType t, int index, ProHandle p) {
    if (index < 0) return kp_fail(KpError::InvalidArgument);
    if (!valid(p)) return kp_fail(KpError::InvalidProcess);
    port_routes_[{static_cast<int>(t), index}] = p;
    return {};
}

KpStatus ProcessorModule::port_deregister(PortType t, int index) {
    if (index < 0) return kp_fail(KpError::InvalidArgument);
    return port_routes_.erase({static_cast<int>(t), index}) == 0 ? kp_fail(KpError::NotFound) : KpStatus{};
}

KpStatus ProcessorModule::type_register(IntrptType t, ProHandle p) {
    if (t == IntrptType::Invalid) return kp_fail(KpError::InvalidArgument);
    if (!valid(p)) return kp_fail(KpError::InvalidProcess);
    type_routes_[t] = p;
    return {};
}

ProHandle ProcessorModule::route_for(const Interrupt& in) const {
    if ((in.type == IntrptType::Stream || in.type == IntrptType::Access) && in.strm >= 0) {
        auto it = port_routes_.find({static_cast<int>(PortType::Stream), in.strm});
        if (it != port_routes_.end() && valid(it->second)) return it->second;
    }
    auto it = type_routes_.find(in.type);
    if (it != type_routes_.end() && valid(it->second)) return it->second;
    return ProHandle{};
}

void ProcessorModule::set_intrpt_enabled(IntrptType t, int index, bool on) {
    const auto key = std::pair<int, int>{static_cast<int>(t), index};
    if (on) {
        disabled_intrpts_.erase(key);
    } else {
        disabled_intrpts_.insert(key);
    }
}

bool ProcessorModule::intrpt_enabled(IntrptType t, int index) const {
    if (disabled_intrpts_.empty()) return true;
    return !disabled_intrpts_.contains({static_cast<int>(t), index}) &&
           !disabled_intrpts_.contains({static_cast<int>(t), -1});
}

// A statistic interrupt that is disabled: nothing is invoked. For a module whose root process
// runs the reference's own code the wire's level is still written, because that code polls wires
// it has masked (Process::polls_masked_stat_wires, finding K89); for every other module the level
// stays what the last DELIVERED interrupt left, as it always has here.
void ProcessorModule::note_masked_stat(int index, double value, std::uint64_t seq) {
    if (index < 0 || static_cast<std::size_t>(index) >= instat_.size()) return;
    const Process* p = process(root_);
    if (!p || !p->polls_masked_stat_wires()) return;
    take_level(index, value, seq);
}

void ProcessorModule::take_level(int index, double value, std::uint64_t seq) {
    if (index < 0 || static_cast<std::size_t>(index) >= instat_.size()) return;
    InStatwire& w = instat_[static_cast<std::size_t>(index)];
    if (seq != 0 && seq < w.seq) return;
    w.value = value;
    w.written = true;
    if (seq != 0) w.seq = seq;
}

namespace {
// Restores a module's failing_node_ when the delivery or event that set it is over.
class FailingScope {
public:
    explicit FailingScope(ObjId& slot) : slot_(slot), saved_(slot) {}
    FailingScope(const FailingScope&) = delete;
    FailingScope& operator=(const FailingScope&) = delete;
    ~FailingScope() { slot_ = saved_; }

private:
    ObjId& slot_;
    ObjId saved_;
};
}  // namespace

bool ProcessorModule::node_withholds(IntrptType t, ObjId source, SimTime now) const {
    if (!node_may_fail_) return false;
    if (t == IntrptType::EndSim || t == IntrptType::Procedure) return false;
    if (t == IntrptType::Fail && source == node_) return false;
    return net_->node_down_at(node_, now);
}

ProcessorModule::CondWrite* ProcessorModule::cond_step(ObjId obj, SimTime at) {
    std::erase_if(cond_written_, [at](const CondWrite& w) { return w.at < at; });
    for (CondWrite& w : cond_written_)
        if (w.obj == obj && w.at == at) return &w;
    return nullptr;
}

void ProcessorModule::note_condition_write(ObjId obj, SimTime at) {
    if (CondWrite* w = cond_step(obj, at)) {
        // Inside the change's own interrupt, or after it: the interrupt has come already, so
        // there is nothing left to drop (K190 (1): the reference would have run it in the write).
        if (w->step != CondStep::Written) w->dropped = true;
        w->step = CondStep::Written;
        return;
    }
    cond_written_.push_back(CondWrite{obj, at, CondStep::Written, false});
}

bool ProcessorModule::take_condition_write(ObjId obj, SimTime at) {
    if (cond_written_.empty()) return false;
    CondWrite* w = cond_step(obj, at);
    if (w == nullptr || w->step != CondStep::Written || w->dropped) return false;
    w->dropped = true;
    return true;
}

bool ProcessorModule::condition_seen(ObjId obj, SimTime t) const {
    const bool timeline = net_->condition_at(obj, t);
    if (!net_->condition_changes_at(obj, t)) return timeline;
    for (const CondWrite& w : cond_written_) {
        if (w.obj != obj || w.at != t) continue;
        if (w.step == CondStep::Inside) return true;  // before the disable, after the enable
        return timeline;                              // it wrote the change, or it took its interrupt
    }
    // A module the change's interrupt is still to come to reads the value before the change.
    // `timeline` is the value after it, so the change is a recovery when it reads enabled.
    if (net_->takes_condition_change(*this, obj, timeline)) return !timeline;
    return timeline;
}

void ProcessorModule::schedule_regular() {
    if (intrpts_.interval <= SimTime{} || !kctx_) return;
    (void)post(*this, kctx_->now() + intrpts_.interval, make_envelope(IntrptType::Regular, 0, -1, ProHandle{}));
}

// ---- delivery ---------------------------------------------------------------------------------

KpStatus ProcessorModule::deliver_now(ProcessorModule& dest, Interrupt in, packet::Packet* pk, ProHandle target) {
    if (!kctx_) return kp_fail(KpError::NoContext);
    if (dest.part_ != part_) return kp_fail(KpError::CrossPartition);
    if (net_->after_end(kctx_->now())) return kp_fail(KpError::SimEnded);
    if (dest.disabled_) return kp_fail(KpError::Disabled);
    if (failing_node_ != dest.node_ && dest.node_withholds(in.type, in.source, kctx_->now())) {
        // Its node is disabled (finding K154): no interrupt. A packet still goes into its input
        // stream, where it waits, as the reference leaves one; the caller is not told. Not from
        // inside the node's own failure interrupt, which the reference runs before it disables
        // the node (finding K190; failing_node_).
        if (pk) {
            if (in.strm < 0 || static_cast<std::size_t>(in.strm) >= dest.in_.size()) return kp_fail(KpError::InvalidStream);
            dest.in_[static_cast<std::size_t>(in.strm)].queue.push_back(std::move(*pk));
        } else if (in.type == IntrptType::Stat) {
            dest.note_masked_stat(in.stat, in.stat_value);
        }
        return {};
    }
    auto ctx2 = kctx_->rebind(dest.kid_);
    if (!ctx2) return kp_fail(KpError::CrossPartition);
    in.time = kctx_->now();
    // Every synchronous delivery runs while this module is suspended inside the call, so the
    // ICI it installed is still live and the receiver may answer through it (op_intrpt_ici_mut).
    if (installed_ici_) in.ici_owner = self_;
    const int index = in.type == IntrptType::Stat ? in.stat : in.strm;
    // A disabled interrupt is not delivered, but a packet still belongs in the input stream (the
    // destination reads it later with op_pk_get); anything else loses it.
    const bool enabled = dest.intrpt_enabled(in.type, index);
    if (!enabled && !pk) {
        if (in.type == IntrptType::Stat) dest.note_masked_stat(in.stat, in.stat_value);
        return {};
    }
    if (pk) {
        if (in.strm < 0 || static_cast<std::size_t>(in.strm) >= dest.in_.size()) return kp_fail(KpError::InvalidStream);
    }
    {  // refuse before the packet is handed over, so the caller still owns it
        const ProHandle t = target.valid() ? target : dest.root_;
        const Process* p = dest.process(t);
        if (p && p->active_ != 0) {
            net_->report(RunError{RunError::Kind::Kp, self_,
                                  hname_ + ": nested " + std::string(to_string(in.type)) + " delivery to " +
                                      dest.hname_ + " whose process is already running",
                                  in.time});
            return kp_fail(KpError::Reentrant);
        }
    }
    ScopedContext sc(&dest, &*ctx2, &in);
    ++dest.nesting_;
    ++dest.handled_;
    if (pk) dest.in_[static_cast<std::size_t>(in.strm)].queue.push_back(std::move(*pk));
    KpStatus r;
    if (!enabled) {
        if (--dest.nesting_ == 0) dest.reap();
        return {};
    }
    if (in.type == IntrptType::Stat && in.stat >= 0 && static_cast<std::size_t>(in.stat) < dest.instat_.size()) {
        dest.instat_[static_cast<std::size_t>(in.stat)].value = in.stat_value;
        dest.instat_[static_cast<std::size_t>(in.stat)].written = true;
    }
    {
        // The receiver runs inside this delivery, so inside the same failure interrupt, if any.
        FailingScope fs(dest.failing_node_);
        dest.failing_node_ = failing_node_;
        r = dest.dispatch(in, target);
    }
    if (--dest.nesting_ == 0) dest.reap();
    return r;
}

void ProcessorModule::handle(kernel::Context& ctx, const kernel::Message& msg) {
    const auto* env = static_cast<const Envelope*>(msg.payload.get());
    if (!env) return;
    // A level a wire moved without an interrupt (K89 (c)): not an event of this module's, so it is
    // neither counted nor delivered, and a disabled module's level moves as anyone's does.
    if (env->level_only) {
        take_level(env->index, env->stat_value, env->stat_seq);
        return;
    }
    // Scheduled for exactly the end of the run: never executed, not counted, and still pending as
    // far as its handle can tell (finding K60; Network::run_until has the measurement).
    if (env->type != IntrptType::EndSim && !env->at_end && net_->end_phase()) return;
    ++handled_;
    if (env->ev_id != 0 && env->ev_owner != kInvalidObjId) {
        ProcessorModule* owner = env->ev_owner == self_ ? this : net_->module(env->ev_owner);
        if (owner && owner->part_ == part_) owner->mark_delivered(env->ev_id);
    }
    if (disabled_) return;
    if (env->type != IntrptType::EndSim && !env->at_end && net_->after_end(ctx.now())) return;
    if (env->type == IntrptType::Fail || env->type == IntrptType::Recover) {
        // However it ends below -- withheld, disabled or dropped -- this module is past the
        // change's interrupt once this event is over (condition_seen); marked here and moved to
        // Inside if it is delivered.
        if (CondWrite* w = cond_step(env->source, ctx.now())) {
            if (w->step != CondStep::Written) w->step = CondStep::Taken;
        } else {
            cond_written_.push_back(CondWrite{env->source, ctx.now(), CondStep::Taken, false});
        }
    }
    if (node_withholds(env->type, env->source, ctx.now())) {
        // Its node is disabled (finding K154, measured in the reference): the interrupt is
        // consumed and not deferred. A packet waits in its input stream with no interrupt; a
        // statistic wire's level is kept as a masked one's is; the regular sequence goes on.
        if (env->type == IntrptType::Stream) {
            if (env->index >= 0 && static_cast<std::size_t>(env->index) < in_.size())
                in_[static_cast<std::size_t>(env->index)].queue.push_back(std::move(env->pk));
        } else if (env->type == IntrptType::Stat) {
            note_masked_stat(env->index, env->stat_value, env->stat_seq);
        } else if (env->type == IntrptType::Regular || env->type == IntrptType::BeginSim) {
            // A withheld begsim still starts the regular sequence it would have started: the
            // sequence is the kernel's, as above (not measured, ours).
            ScopedContext sc(this, &ctx, nullptr);
            schedule_regular();
        }
        return;
    }
    // A disabled interrupt is dropped, but a packet is still deposited in its input stream.
    const bool enabled = intrpt_enabled(env->type, env->index);
    if (!enabled && env->type != IntrptType::Stream) {
        if (env->type == IntrptType::Stat) note_masked_stat(env->index, env->stat_value, env->stat_seq);
        return;
    }
    if ((env->type == IntrptType::Fail || env->type == IntrptType::Recover) &&
        take_condition_write(env->source, ctx.now())) {
        // This module wrote the `condition` this interrupt reports (note_condition_write). The
        // reference tries to run it inside that write and cannot: MEASURED, run.txt :362-372 of the
        // node-link-fail probe, "Unable to execute intrpt at process (3) / Process is already
        // within an invocation" at the write's time, KP op_ima_obj_attr_set (finding K190 (2)).
        net_->report(RunError{RunError::Kind::Kp, self_,
                              hname_ + ": " + std::string(to_string(env->type)) +
                                  " interrupt not executed: the process is already within an invocation "
                                  "(its own write of the condition)",
                              ctx.now()});
        return;
    }

    Interrupt in;
    in.type = env->type;
    in.code = env->code;
    in.source = env->source;
    in.ici = env->ici;
    in.time = ctx.now();
    in.state = env->state;
    in.ev_owner = env->ev_owner;
    in.ev_id = env->ev_id;
    in.stat_value = env->stat_value;
    // An endsim interrupt after op_sim_end is reported at the time the simulation ended, not at
    // the horizon the kernel was still running towards.
    if ((env->type == IntrptType::EndSim || env->at_end) && net_->sim_ended()) {
        in.time = net_->end_time();
        now_ovr_ = in.time;
    }
    if (env->type == IntrptType::Stream || env->type == IntrptType::Access) in.strm = env->index;
    if (env->type == IntrptType::Stat) in.stat = env->index;

    ScopedContext sc(this, &ctx, &in);
    // Inside a failure or recovery interrupt the object reads enabled, and after it its new value
    // (condition_seen, finding K190 (3)).
    const bool change = env->type == IntrptType::Fail || env->type == IntrptType::Recover;
    if (change) {
        if (CondWrite* w = cond_step(env->source, ctx.now())) w->step = CondStep::Inside;
    }
    // Inside its node's own failure interrupt the node still takes what its modules deliver to
    // each other (finding K190: the reference interrupts before it disables).
    FailingScope fs(failing_node_);
    failing_node_ = env->type == IntrptType::Fail && env->source == node_ ? node_ : kInvalidObjId;
    ++nesting_;
    switch (env->type) {
        case IntrptType::Stream: {
            if (env->index < 0 || static_cast<std::size_t>(env->index) >= in_.size()) {
                net_->report(RunError{RunError::Kind::Kp, self_, hname_ + ": packet for an unknown input stream", in.time});
                break;
            }
            in_[static_cast<std::size_t>(env->index)].queue.push_back(std::move(env->pk));
            if (!env->quiet && enabled) (void)dispatch(in, ProHandle{});
            break;
        }
        case IntrptType::Procedure: {
            // Current process, but NOT an invocation: the reference calls a C function, it does
            // not drive the state machine, so no transition runs and the FSM does not advance.
            // ScopedContext restores the previous value on the way out. A process destroyed
            // between the schedule and the firing leaves `process()` null and the callback then
            // runs exactly as it did before. Finding K8.
            if (Process* p = process(env->target)) cur_proc_ = p;
            const bool outer = in_end_call_;
            in_end_call_ = env->at_end;
            if (env->fn) env->fn(env->arg);
            in_end_call_ = outer;
            break;
        }
        case IntrptType::Stat: {
            take_level(env->index, env->stat_value, env->stat_seq);
            (void)dispatch(in, ProHandle{});
            break;
        }
        case IntrptType::Self:
        case IntrptType::Process:
            (void)dispatch(in, env->target);
            break;
        case IntrptType::BeginSim:
            (void)dispatch(in, ProHandle{});
            schedule_regular();
            break;
        case IntrptType::Regular:
            (void)dispatch(in, ProHandle{});
            schedule_regular();
            break;
        default:
            (void)dispatch(in, ProHandle{});
            break;
    }
    if (change) {
        // Looked up again: what the process did inside may have added entries.
        if (CondWrite* w = cond_step(env->source, ctx.now()); w && w->step == CondStep::Inside) w->step = CondStep::Taken;
    }
    if (--nesting_ == 0) reap();
    now_ovr_.reset();
}

// ---- streams -----------------------------------------------------------------------------------

KpStatus ProcessorModule::add_in_stream(int index, ObjId stream, ObjId src_module, int src_index) {
    if (index < 0 || index > 4096) return kp_fail(KpError::InvalidStream);
    if (static_cast<std::size_t>(index) >= in_.size()) in_.resize(static_cast<std::size_t>(index) + 1);
    InStream& s = in_[static_cast<std::size_t>(index)];
    if (s.stream != kInvalidObjId) return kp_fail(KpError::Duplicate);
    s.stream = stream;
    s.src_module = src_module;
    s.src_index = src_index;
    return {};
}

KpStatus ProcessorModule::add_out_stream(int index, ObjId stream, ObjId dest_module, int dest_index, SimTime delay,
                                         IntrptMethod m) {
    if (index < 0 || index > 4096) return kp_fail(KpError::InvalidStream);
    if (static_cast<std::size_t>(index) >= out_.size()) out_.resize(static_cast<std::size_t>(index) + 1);
    OutStream& s = out_[static_cast<std::size_t>(index)];
    if (s.stream != kInvalidObjId) return kp_fail(KpError::Duplicate);
    s.stream = stream;
    s.dest_module = dest_module;
    s.dest_index = dest_index;
    s.delay = delay;
    s.method = m;
    return {};
}

KpStatus ProcessorModule::pk_send(packet::Packet pk, int outstrm, SimTime extra_delay, bool quiet, bool forced) {
    if (!kctx_) return kp_fail(KpError::NoContext);
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    if (outstrm < 0 || static_cast<std::size_t>(outstrm) >= out_.size()) return kp_fail(KpError::InvalidStream);
    OutStream& o = out_[static_cast<std::size_t>(outstrm)];
    if (o.dest_module == kInvalidObjId) return kp_fail(KpError::InvalidStream);
    ProcessorModule* dest = net_->module(o.dest_module);
    if (!dest) return kp_fail(KpError::InvalidStream);
    if (o.link_may_fail) {
        // A link's carrier, and the link has a failure timeline: the link's state at the SEND
        // decides (Network::fail, finding K150, measured in the reference): up now, the packet is
        // delivered, even if the link fails while it is on it; down now, it is lost here, and the
        // send still succeeds -- the sender of a packet onto a failed link is not told. The
        // timeline is fixed before the run, so this is a function of time alone.
        const bool now_forced = forced || o.method == IntrptMethod::Forced;
        if (extra_delay < SimTime{} && !now_forced) return kp_fail(KpError::InvalidArgument);
        if (!net_->link_up(o.link, kctx_->now())) {
            ++o.link_drops;
            return {};
        }
    }
    if (forced || o.method == IntrptMethod::Forced) {
        Interrupt in;
        in.type = IntrptType::Stream;
        in.strm = o.dest_index;
        in.source = self_;
        in.ici = installed_ici_;
        in.state = installed_state_;
        return deliver_now(*dest, std::move(in), &pk, ProHandle{});
    }
    if (extra_delay < SimTime{}) return kp_fail(KpError::InvalidArgument);
    if (quiet && o.delay + extra_delay == SimTime{} && dest->part_ == part_) {
        // zero-delay quiet send: the packet is in the destination's stream when this call returns
        // (the pull idiom: op_strm_access at the destination, then op_pk_get)
        if (o.dest_index < 0 || static_cast<std::size_t>(o.dest_index) >= dest->in_.size()) return kp_fail(KpError::InvalidStream);
        dest->in_[static_cast<std::size_t>(o.dest_index)].queue.push_back(std::move(pk));
        return {};
    }
    auto env = make_envelope(IntrptType::Stream, 0, o.dest_index, ProHandle{});
    env->pk = std::move(pk);
    env->quiet = quiet;
    auto r = post(*dest, kctx_->now() + o.delay + extra_delay, std::move(env));
    if (!r) return kp_fail(r.error());
    return {};
}

KpStatus ProcessorModule::pk_deliver(packet::Packet pk, ObjId dest_module, int instrm, SimTime delay, bool quiet,
                                     bool forced) {
    if (!kctx_) return kp_fail(KpError::NoContext);
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    ProcessorModule* dest = net_->module(dest_module);
    if (!dest) return kp_fail(KpError::InvalidObject);
    if (instrm < 0 || instrm > 4096) return kp_fail(KpError::InvalidStream);
    if (forced) {
        if (dest->part_ != part_) return kp_fail(KpError::CrossPartition);
        if (static_cast<std::size_t>(instrm) >= dest->in_.size()) dest->in_.resize(static_cast<std::size_t>(instrm) + 1);
        Interrupt in;
        in.type = IntrptType::Stream;
        in.strm = instrm;
        in.source = self_;
        in.ici = installed_ici_;
        in.state = installed_state_;
        return deliver_now(*dest, std::move(in), &pk, ProHandle{});
    }
    if (delay < SimTime{}) return kp_fail(KpError::InvalidArgument);
    auto env = make_envelope(IntrptType::Stream, 0, instrm, ProHandle{});
    env->pk = std::move(pk);
    env->quiet = quiet;
    auto r = post(*dest, kctx_->now() + delay, std::move(env));
    if (!r) return kp_fail(r.error());
    return {};
}

KpResult<packet::Packet> ProcessorModule::pk_get(int instrm) {
    if (instrm < 0 || static_cast<std::size_t>(instrm) >= in_.size()) return kp_fail(KpError::InvalidStream);
    auto& q = in_[static_cast<std::size_t>(instrm)].queue;
    if (q.empty()) return kp_fail(KpError::EmptyStream);
    packet::Packet pk = std::move(q.front());
    q.pop_front();
    return pk;
}

KpResult<bool> ProcessorModule::strm_empty(int instrm) const {
    if (instrm < 0 || static_cast<std::size_t>(instrm) >= in_.size()) return kp_fail(KpError::InvalidStream);
    return in_[static_cast<std::size_t>(instrm)].queue.empty();
}

KpStatus ProcessorModule::strm_flush(int instrm) {
    if (instrm < 0 || static_cast<std::size_t>(instrm) >= in_.size()) return kp_fail(KpError::InvalidStream);
    in_[static_cast<std::size_t>(instrm)].queue.clear();
    return {};
}

KpStatus ProcessorModule::strm_access(int instrm) {
    if (instrm < 0 || static_cast<std::size_t>(instrm) >= in_.size()) return kp_fail(KpError::InvalidStream);
    const InStream& s = in_[static_cast<std::size_t>(instrm)];
    if (s.src_module == kInvalidObjId) return kp_fail(KpError::InvalidStream);
    ProcessorModule* src = net_->module(s.src_module);
    if (!src) return kp_fail(KpError::InvalidStream);
    Interrupt in;
    in.type = IntrptType::Access;
    in.strm = s.src_index;
    in.source = self_;
    in.ici = installed_ici_;
    in.state = installed_state_;
    return deliver_now(*src, std::move(in), nullptr, ProHandle{});
}

// ---- statistics --------------------------------------------------------------------------------

results::SeriesBounds series_bounds_for(StatScope scope) {
    return scope == StatScope::Global ? results::SeriesBounds::global() : results::SeriesBounds::attached_undefined();
}

// The four things two registrations must share to be the same statistic, as one string: the
// fixed-width part first, so a name cannot be mistaken for part of it.
std::string ProcessorModule::stat_key(ObjId owner, std::string_view name, int index, StatScope scope) {
    std::string k;
    k.reserve(name.size() + 40);
    k += std::to_string(static_cast<std::uint64_t>(owner));
    k += '/';
    k += std::to_string(static_cast<int>(scope));
    k += '/';
    k += std::to_string(index);
    k += '/';
    k += name;
    return k;
}

std::optional<std::uint32_t> ProcessorModule::stat_lookup(ObjId owner, std::string_view name, int index,
                                                          StatScope scope) const {
    const auto it = stat_index_.find(stat_key(owner, name, index, scope));
    if (it == stat_index_.end()) return std::nullopt;
    return it->second;
}

KpResult<Stathandle> ProcessorModule::stat_obj_reg(ObjId obj, std::string_view name, int index, StatScope scope) {
    if (name.empty()) return kp_fail(KpError::InvalidArgument);
    if (!net_->valid(obj)) return kp_fail(KpError::InvalidObject);
    // Same gate as `stat_reg`, keyed on the OBJECT -- an object statistic belongs to the object it
    // names, not to the module that registered it, and that is the owner a selection matches and
    // the owner the results file prints. Findings U1 and K5.
    if (!net_->statistic_collected(obj, name, scope)) return Stathandle{};
    std::string key = stat_key(obj, name, index, scope);
    if (const auto it = stat_index_.find(key); it != stat_index_.end()) return Stathandle{self_, it->second, 1};
    StatRec rec;
    rec.name = std::string(name);
    rec.scope = scope;
    rec.dim_index = index;
    rec.owner = obj;
    rec.bounds = series_bounds_for(scope);
    stats_.push_back(std::move(rec));
    const auto idx = static_cast<std::uint32_t>(stats_.size() - 1);
    stat_index_.emplace(std::move(key), idx);
    return Stathandle{self_, idx, 1};
}

const ProcessorModule::StatRec* ProcessorModule::find_obj_stat(ObjId obj, std::string_view name, int index,
                                                               StatScope scope) const {
    const auto i = stat_lookup(obj, name, index, scope);
    return i ? &stats_[*i] : nullptr;
}

KpResult<Stathandle> ProcessorModule::stat_reg(std::string_view name, int index, StatScope scope) {
    if (name.empty()) return kp_fail(KpError::InvalidArgument);
    // A statistic this run does not collect gets the nil handle, not an error -- the reference
    // registers and hands back a handle that fails `op_stat_valid`
    // (`oms_dim_stat_support.ex.c:395-400` frees and nulls it, "This statistic is not being
    // probed"), and a model is expected to test it, not to treat it as a failure. Nothing is
    // pushed onto `stats_`, so the statistic does not appear in the results either. Additive by
    // default, so this returns early only under the scenario switch or an explicit suppression.
    // Findings U1 and K5.
    if (net_ != nullptr && !net_->statistic_collected(self_, name, scope)) return Stathandle{};
    std::string key = stat_key(kInvalidObjId, name, index, scope);
    if (const auto it = stat_index_.find(key); it != stat_index_.end()) return Stathandle{self_, it->second, 1};
    StatRec rec;
    rec.name = std::string(name);
    rec.scope = scope;
    rec.dim_index = index;
    rec.bounds = series_bounds_for(scope);
    stats_.push_back(std::move(rec));
    const auto idx = static_cast<std::uint32_t>(stats_.size() - 1);
    stat_index_.emplace(std::move(key), idx);
    for (auto& w : wires_out_)
        if (w.stat_index == kStatIndexNone && w.src_stat == name &&
            (w.src_index == kStatIndexNone || w.src_index == index))
            w.stat_index = static_cast<int>(idx);
    return Stathandle{self_, idx, 1};
}

// ---- the kernel's own queue statistics (finding W51) --------------------------------------------

void ProcessorModule::queue_stats_register() {
    if (queue_stats_registered_) return;
    queue_stats_registered_ = true;
    if (kind_ != ModuleKind::Queue || subq_.empty()) return;
    if (auto h = stat_reg("queue.queue size (packets)", kStatIndexNone, StatScope::Local); h && stat_valid(*h)) {
        queue_size_stat_ = *h;
        // A queue has a size before anything has happened to it: the reference opens this series
        // with the number 0 where a statistic a model writes opens with `Undefined`.
        if (!stats_[h->index].written) stats_[h->index].bounds = results::SeriesBounds::attached_value(0.0);
    }
    if (auto h = stat_reg("queue.queuing delay (sec)", kStatIndexNone, StatScope::Local); h && stat_valid(*h))
        queue_delay_stat_ = *h;
}

double ProcessorModule::queue_packets() const {
    std::size_t n = 0;
    for (const Subqueue& q : subq_) n += q.size();
    return static_cast<double>(n);
}

void ProcessorModule::queue_stat_inserted(SimTime now) {
    queue_stats_register();
    if (queue_size_stat_.valid()) (void)stat_write(queue_size_stat_, queue_packets(), now);
}

void ProcessorModule::queue_stat_removed(SimTime now, double queued_seconds) {
    queue_stats_register();
    // The size first, then the delay: both rows carry the removal's instant and they are two
    // series, so the order is visible only to a statistic wire.
    if (queue_size_stat_.valid()) (void)stat_write(queue_size_stat_, queue_packets(), now);
    if (queue_delay_stat_.valid()) (void)stat_write(queue_delay_stat_, queued_seconds, now);
}

void ProcessorModule::queue_stat_flushed(SimTime now) {
    queue_stats_register();
    if (queue_size_stat_.valid()) (void)stat_write(queue_size_stat_, queue_packets(), now);
}

bool ProcessorModule::stat_valid(const Stathandle& h) const {
    return h.valid() && h.module == self_ && h.index < stats_.size();
}

KpStatus ProcessorModule::stat_write(const Stathandle& h, double v, SimTime t) {
    if (!stat_valid(h)) return kp_fail(KpError::InvalidStat);
    StatRec& rec = stats_[h.index];
    const double old = rec.last;
    rec.samples.push_back(Sample{t, v});
    rec.last = v;
    rec.written = true;
    if (!wires_out_.empty() && kctx_) stat_wires_evaluate(static_cast<int>(h.index), old, v);
    return {};
}

KpStatus ProcessorModule::stat_annotate(const Stathandle& h, std::string_view text) {
    if (!stat_valid(h)) return kp_fail(KpError::InvalidStat);
    stats_[h.index].annotation = std::string(text);
    return {};
}

KpStatus ProcessorModule::stat_rename(const Stathandle& h, std::string_view display_name) {
    if (!stat_valid(h)) return kp_fail(KpError::InvalidStat);
    if (display_name.empty()) return kp_fail(KpError::InvalidArgument);
    stats_[h.index].display_name = std::string(display_name);
    return {};
}

const ProcessorModule::StatRec* ProcessorModule::find_stat(std::string_view name, int index, StatScope scope) const {
    const auto i = stat_lookup(kInvalidObjId, name, index, scope);
    return i ? &stats_[*i] : nullptr;
}

KpResult<double> ProcessorModule::instat(int index) const {
    if (index < 0 || static_cast<std::size_t>(index) >= instat_.size()) return kp_fail(KpError::InvalidStat);
    const InStatwire& w = instat_[static_cast<std::size_t>(index)];
    if (!w.written) {
        const Process* p = process(root_);
        if (p && p->unwritten_instat_reads_zero()) return 0.0;
        return kp_fail(KpError::NotFound);
    }
    return w.value;
}

KpStatus ProcessorModule::add_out_statwire(ObjId wire, std::string_view src_stat, ObjId dest_module, int dest_index,
                                           SimTime delay, IntrptMethod m, StatwireTriggers t, int src_index) {
    if (src_stat.empty() || dest_index < 0) return kp_fail(KpError::InvalidArgument);
    OutStatwire w;
    w.wire = wire;
    w.src_stat = std::string(src_stat);
    w.dest_module = dest_module;
    w.dest_index = dest_index;
    w.delay = delay;
    w.method = m;
    w.trig = t;
    w.src_index = src_index;
    for (std::size_t i = 0; i < stats_.size(); ++i)
        if (stats_[i].name == src_stat && (src_index == kStatIndexNone || stats_[i].dim_index == src_index)) {
            w.stat_index = static_cast<int>(i);
            break;
        }
    wires_out_.push_back(std::move(w));
    return {};
}

KpStatus ProcessorModule::add_in_statwire(int index, ObjId wire, ObjId src_module) {
    if (index < 0 || index > 4096) return kp_fail(KpError::InvalidArgument);
    if (static_cast<std::size_t>(index) >= instat_.size()) instat_.resize(static_cast<std::size_t>(index) + 1);
    InStatwire& w = instat_[static_cast<std::size_t>(index)];
    if (w.wire != kInvalidObjId) return kp_fail(KpError::Duplicate);
    w.wire = wire;
    w.src_module = src_module;
    return {};
}

// A write the wire's triggers fire on interrupts the destination, which takes the level with it.
// A write none of them fires on still moves the level the destination reads (finding K89 (c),
// measured on the reference: `stat_0`, rising edge trigger off, takes a 1 written at 1.0 s and
// reads 1 at 1.5 s with no interrupt): at once on a wire without delay, after the delay otherwise.
// Each level carries the wire's count of changes, so one that went straight in is not undone by
// an older one still being delivered. A wire whose every change fires -- both edges, the default
// and every wire this product's own builders make -- never takes the second path.
void ProcessorModule::stat_wires_evaluate(int stat_index, double old_v, double new_v) {
    for (OutStatwire& w : wires_out_) {
        if (w.stat_index != stat_index) continue;
        const StatwireTriggers& t = w.trig;
        const bool fire = (t.rising && new_v > old_v) || (t.falling && new_v < old_v) ||
                          (t.repeated && new_v == old_v) ||
                          (t.zero_crossing && ((old_v < 0 && new_v >= 0) || (old_v > 0 && new_v <= 0))) ||
                          (t.low_enabled() && old_v > t.low && new_v <= t.low) ||
                          (t.high_enabled() && old_v < t.high && new_v >= t.high);
        if (!fire && new_v == old_v) continue;  // nothing fires and the level stands
        ProcessorModule* dest = net_->module(w.dest_module);
        if (!dest) continue;
        const std::uint64_t seq = ++w.seq;
        if (!fire) {
            if (w.method == IntrptMethod::Forced || w.delay == SimTime{}) {
                dest->take_level(w.dest_index, new_v, seq);
            } else {
                auto env = make_envelope(IntrptType::Stat, 0, w.dest_index, ProHandle{});
                env->stat_value = new_v;
                env->stat_seq = seq;
                env->level_only = true;
                // As below: a write in a read-only run (run_read_only, no kernel context) posts nothing.
                if (kctx_ != nullptr) (void)post(*dest, kctx_->now() + w.delay, std::move(env));
            }
            continue;
        }
        if (w.method == IntrptMethod::Forced) {
            // Delivered now, so it is the newest level the wire has given.
            if (w.dest_index >= 0 && static_cast<std::size_t>(w.dest_index) < dest->instat_.size())
                dest->instat_[static_cast<std::size_t>(w.dest_index)].seq = seq;
            Interrupt in;
            in.type = IntrptType::Stat;
            in.stat = w.dest_index;
            in.stat_value = new_v;
            in.source = self_;
            in.ici = installed_ici_;
            in.state = installed_state_;
            (void)deliver_now(*dest, std::move(in), nullptr, ProHandle{});
        } else {
            auto env = make_envelope(IntrptType::Stat, 0, w.dest_index, ProHandle{});
            env->stat_value = new_v;
            env->stat_seq = seq;
            if (kctx_ != nullptr) (void)post(*dest, kctx_->now() + w.delay, std::move(env));
        }
    }
}

void ProcessorModule::scalar_write(std::string_view name, double v) {
    scalars_.push_back(ScalarRecord{hname_, std::string(name), v});
}

// ---- declared statistic dimensions (finding U5) -------------------------------------------------

void ProcessorModule::declare_statistic(StatDef d) { stat_decls_.push_back(std::move(d)); }

std::optional<int> ProcessorModule::declared_stat_dim(std::string_view full_name, StatScope scope) const {
    // The module's own declarations first: a ceiling given to this module overrides what its
    // process model states, which is the node model's statistic promotion.
    for (const StatDef& d : stat_decls_)
        if (d.scope == scope && d.full_name() == full_name) return d.dimension;
    // Then the models running in it, in slot order. A module usually runs one model; a model with
    // children declares the statistics its children write, the way `ip_dispatch` declares the ones
    // `ip_rte_support` writes on its behalf.
    for (const Slot& sl : slots_) {
        if (!sl.alive || !sl.proc) continue;
        for (const StatDef& d : sl.proc->fsm().statistics)
            if (d.scope == scope && d.full_name() == full_name) return d.dimension;
    }
    return std::nullopt;
}

}  // namespace netlab::process
