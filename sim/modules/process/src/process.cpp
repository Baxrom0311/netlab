#include "netlab/process/process.hpp"

#include <algorithm>

#include "netlab/process/module.hpp"

namespace netlab::process {

ProId Process::id() const {
    if (!self_.valid()) return kInvalidProId;
    return (static_cast<ProId>(self_.module) << 20) | static_cast<ProId>(self_.slot);
}

const Interrupt& Process::intrpt() const {
    static const Interrupt none{};
    if (!module_ || !module_->current_interrupt()) return none;
    return *module_->current_interrupt();
}

KpStatus ProcessModelRegistry::add(std::string name, ProcessFactory f) {
    if (name.empty() || !f) return kp_fail(KpError::InvalidArgument);
    if (!m_.emplace(std::move(name), std::move(f)).second) return kp_fail(KpError::Duplicate);
    return {};
}

KpStatus ProcessModelRegistry::add_declarer(std::string model, AttrDeclarer d) {
    if (model.empty() || !d) return kp_fail(KpError::InvalidArgument);
    if (!declarers_.emplace(std::move(model), std::move(d)).second) return kp_fail(KpError::Duplicate);
    return {};
}

KpStatus ProcessModelRegistry::add_network_init(std::string name, NetworkInit fn) {
    if (name.empty() || !fn) return kp_fail(KpError::InvalidArgument);
    for (const auto& [n, f] : inits_)
        if (n == name) return kp_fail(KpError::Duplicate);
    inits_.emplace_back(std::move(name), std::move(fn));
    return {};
}

const ProcessModelRegistry::AttrDeclarer* ProcessModelRegistry::declarer(std::string_view model) const {
    auto it = declarers_.find(model);
    return it == declarers_.end() ? nullptr : &it->second;
}

void ProcessModelRegistry::confine_to_one_partition(std::string model) {
    std::string what = model + " keeps network-wide state in file-scope variables";
    confine_together({std::move(model)}, std::move(what));
}

void ProcessModelRegistry::confine_together(std::vector<std::string> models, std::string what) {
    std::sort(models.begin(), models.end());
    models.erase(std::unique(models.begin(), models.end()), models.end());
    if (models.empty()) return;
    for (const std::string& m : models) confined_models_.insert(m);
    confinements_.insert(Confinement{std::move(models), std::move(what)});
}

const ProcessFactory* ProcessModelRegistry::find(std::string_view name) const {
    auto it = m_.find(name);
    return it == m_.end() ? nullptr : &it->second;
}

std::vector<std::string> ProcessModelRegistry::names() const {
    std::vector<std::string> out;
    out.reserve(m_.size());
    for (const auto& [k, v] : m_) out.push_back(k);
    return out;
}

void ProcessRegistry::register_process(ObjId node, ObjId module_id, ProHandle h, std::string name) {
    std::lock_guard lk(mu_);
    auto& e = entries_[h];
    e.handle = h;
    e.node = node;
    e.module = module_id;
    e.name = std::move(name);
}

bool ProcessRegistry::set_attr(ProHandle h, std::string_view attr, AttrValue v) {
    std::lock_guard lk(mu_);
    auto it = entries_.find(h);
    if (it == entries_.end()) return false;
    if (auto p = it->second.pointers.find(attr); p != it->second.pointers.end()) it->second.pointers.erase(p);
    it->second.attrs[std::string(attr)] = std::move(v);
    return true;
}

bool ProcessRegistry::set_pointer(ProHandle h, std::string_view attr, void* p) {
    std::lock_guard lk(mu_);
    auto it = entries_.find(h);
    if (it == entries_.end()) return false;
    if (auto a = it->second.attrs.find(attr); a != it->second.attrs.end()) it->second.attrs.erase(a);
    it->second.pointers[std::string(attr)] = p;
    return true;
}

std::optional<void*> ProcessRegistry::get_pointer(ProHandle h, std::string_view attr) const {
    std::lock_guard lk(mu_);
    auto it = entries_.find(h);
    if (it == entries_.end()) return std::nullopt;
    auto a = it->second.pointers.find(attr);
    if (a == it->second.pointers.end()) return std::nullopt;
    return a->second;
}

std::optional<AttrValue> ProcessRegistry::get_attr(ProHandle h, std::string_view attr) const {
    std::lock_guard lk(mu_);
    auto it = entries_.find(h);
    if (it == entries_.end()) return std::nullopt;
    auto a = it->second.attrs.find(attr);
    if (a == it->second.attrs.end()) return std::nullopt;
    return a->second;
}

std::vector<ProHandle> ProcessRegistry::discover(ObjId node, std::string_view name,
                                                 const std::vector<std::pair<std::string, AttrValue>>& match) const {
    std::lock_guard lk(mu_);
    std::vector<ProHandle> out;
    for (const auto& [h, e] : entries_) {
        if (node != kInvalidObjId && e.node != node) continue;
        if (!name.empty() && e.name != name) continue;
        bool ok = true;
        for (const auto& [k, v] : match) {
            auto a = e.attrs.find(k);
            if (a == e.attrs.end() || a->second != v) {
                ok = false;
                break;
            }
        }
        if (ok) out.push_back(h);
    }
    return out;  // map order == handle order
}

std::optional<ProcessRegistry::Entry> ProcessRegistry::entry(ProHandle h) const {
    std::lock_guard lk(mu_);
    auto it = entries_.find(h);
    if (it == entries_.end()) return std::nullopt;
    return it->second;
}

std::vector<ProcessRegistry::Entry> ProcessRegistry::entries_of(ObjId node) const {
    std::lock_guard lk(mu_);
    std::vector<Entry> out;
    for (const auto& [h, e] : entries_)
        if (node == kInvalidObjId || e.node == node) out.push_back(e);
    return out;
}

void ProcessRegistry::unregister(ProHandle h) {
    std::lock_guard lk(mu_);
    entries_.erase(h);
}

std::vector<ProcessRegistry::Entry> ProcessRegistry::entries() const {
    std::lock_guard lk(mu_);
    std::vector<Entry> out;
    out.reserve(entries_.size());
    for (const auto& [h, e] : entries_) out.push_back(e);
    return out;
}

std::size_t ProcessRegistry::size() const {
    std::lock_guard lk(mu_);
    return entries_.size();
}

// ---- MacAddressTable ---------------------------------------------------------------------------

KpStatus MacAddressTable::add(Entry e) {
    if (frozen_) return kp_fail(KpError::Running);
    if (e.address < 0) return kp_fail(KpError::InvalidArgument);
    auto it = std::lower_bound(entries_.begin(), entries_.end(), e.address,
                               [](const Entry& x, std::int64_t a) { return x.address < a; });
    if (it != entries_.end() && it->address == e.address) return kp_fail(KpError::InvalidArgument);
    entries_.insert(it, e);
    return {};
}

void MacAddressTable::freeze() { frozen_ = true; }

const std::vector<MacAddressTable::Entry>& MacAddressTable::entries() const {
    static const std::vector<Entry> none;
    return frozen_ ? entries_ : none;
}

std::optional<MacAddressTable::Entry> MacAddressTable::find(std::int64_t address) const {
    if (!frozen_) return std::nullopt;
    auto it = std::lower_bound(entries_.begin(), entries_.end(), address,
                               [](const Entry& x, std::int64_t a) { return x.address < a; });
    if (it == entries_.end() || it->address != address) return std::nullopt;
    return *it;
}

}  // namespace netlab::process
