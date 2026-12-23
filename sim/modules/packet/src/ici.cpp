#include "netlab/packet/ici.hpp"

namespace netlab::packet {

Record& Ici::rec_mut() {
    if (identity_ != Identity::Object && rec_.use_count() > 1) rec_ = std::make_shared<Record>(*rec_);
    return *rec_;
}

void Ici::sever(std::int64_t arrival_ps) {
    if (identity_ != Identity::Object) return;  // a value's shared record is never written in place
    if (flight_ && *flight_ < arrival_ps) *flight_ = arrival_ps;
    flight_.reset();
    rec_ = std::make_shared<Record>(*rec_);
    identity_ = Identity::Severed;
}

}  // namespace netlab::packet
