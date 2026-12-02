#include "dream/runtime/rewind_history.h"
namespace dream {
void RewindHistory::configure(std::size_t bytes,std::size_t count) {
    if(bytes==max_bytes_ && count==max_states_) return;
    clear();max_bytes_=bytes;max_states_=count;
}
void RewindHistory::evict_front() noexcept {bytes_-=states_.front().charge;states_.pop_front();}
void RewindHistory::clear() noexcept {states_.clear();bytes_=0;}
bool RewindHistory::push(MachineCheckpoint state) {
    if(!max_bytes_ || !max_states_ || !state.retained_bytes() ||
       (!states_.empty() && state.cycles()<=states_.back().state.cycles())) return false;
    if(!state.is_compressed()) state=state.compressed();
    const auto charge=state.retained_bytes()+sizeof(Entry)+512;
    if(charge>max_bytes_) return false;
    while(!states_.empty() && (states_.size()>=max_states_ || bytes_>max_bytes_-charge)) evict_front();
    states_.push_back({std::move(state),charge});bytes_+=charge;return true;
}
std::optional<MachineCheckpoint> RewindHistory::previous(std::uint64_t cycles) const {
    for(auto i=states_.rbegin();i!=states_.rend();++i) if(i->state.cycles()<cycles) return i->state;
    return std::nullopt;
}
void RewindHistory::discard_from(std::uint64_t cycles) noexcept {
    while(!states_.empty() && states_.back().state.cycles()>=cycles) {
        bytes_-=states_.back().charge;states_.pop_back();
    }
}
void RewindHistory::discard_older_than(std::uint64_t cycles) noexcept {
    while(!states_.empty() && states_.front().state.cycles()<cycles) evict_front();
}
}
