// One bounded asynchronous compression job; all live-machine access stays on
// the guest thread. Destroy the recorder before its machine.
#pragma once
#include <chrono>
#include <future>
#include <stdexcept>
#include "dream/runtime/rewind_history.h"

namespace dream {
class RewindRecorder {
    CheckpointMachine& machine_;
    RewindHistory history_;
    CheckpointMachine::Epoch epoch_;
    std::future<MachineCheckpoint> pending_;
    std::uint64_t generation_=0, pending_generation_=0, next_capture_=0;
    std::uint64_t interval_, duration_;
public:
    RewindRecorder(CheckpointMachine& machine,std::size_t bytes,std::size_t count,
                   std::uint64_t interval,std::uint64_t duration)
        : machine_(machine),epoch_(machine.epoch()),interval_(interval),duration_(duration) {
        if(!interval || !duration) throw std::invalid_argument("invalid rewind timing");
        history_.configure(bytes,count);
    }
    // Must run at the same quiescent boundary as capture/restore.
    void synchronize() {
        const auto now=machine_.epoch();
        if(now!=epoch_) {
            epoch_=now; clear();
        }
        if(pending_.valid() && pending_.wait_for(std::chrono::seconds(0))==std::future_status::ready) {
            auto state=pending_.get();
            if(pending_generation_==generation_) history_.push(std::move(state));
        }
    }
    void record(std::uint64_t cycles) {
        synchronize();
        history_.discard_older_than(cycles>duration_?cycles-duration_:0);
        if(pending_.valid() || cycles<next_capture_) return;
        auto state=machine_.capture();
        pending_generation_=generation_;
        pending_=std::async(std::launch::async,[state=std::move(state)]{return state.compressed();});
        next_capture_=cycles+interval_;
    }
    std::optional<MachineCheckpoint> previous(std::uint64_t cycles) {
        synchronize();
        return history_.previous(cycles);
    }
    // Call before holding rewind to prevent a worker's abandoned future from
    // returning to history. Existing older checkpoints remain usable.
    void begin_rewind() { ++generation_; synchronize(); }
    void restored(std::uint64_t cycles) noexcept {
        ++generation_; history_.discard_from(cycles); next_capture_=cycles+interval_;
    }
    void clear() noexcept { ++generation_; history_.clear(); next_capture_=0; }
    std::size_t size() const noexcept {return history_.size();}
    std::size_t memory_used() const noexcept {return history_.memory_used();}
    // Explicit drain for deterministic tests/shutdown; never used in a frame loop.
    void drain() {if(pending_.valid()) pending_.wait(); synchronize();}
};
}
