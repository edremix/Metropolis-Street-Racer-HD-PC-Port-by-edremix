// Bounded snapshot history policy adapted from Hollycast's RewindBuffer
// (Hollycast Authors, GPL-2.0-or-later). Device metadata remains typed; backing
// memory is compressed independently so host/device bindings are never serialized.
#pragma once
#include <deque>
#include <optional>
#include "dream/runtime/checkpoint.h"

namespace dream {
class RewindHistory {
    struct Entry {MachineCheckpoint state;std::size_t charge;};
    std::deque<Entry> states_;
    std::size_t max_bytes_=0,max_states_=0,bytes_=0;
    void evict_front() noexcept;
public:
    void configure(std::size_t bytes,std::size_t count);
    bool push(MachineCheckpoint state);
    std::optional<MachineCheckpoint> previous(std::uint64_t cycles) const;
    // Call only AFTER a successful restore; abandon that state and its future.
    void discard_from(std::uint64_t cycles) noexcept;
    void discard_older_than(std::uint64_t cycles) noexcept;
    void clear() noexcept;
    std::size_t size() const noexcept {return states_.size();}
    std::size_t memory_used() const noexcept {return bytes_;}
};
}
