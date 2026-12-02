// In-process snapshot of the modeled Dreamcast devices. Host presentation/audio
// queues and title-specific extensions must be synchronized by the launcher.
#pragma once
#include <memory>
#include <vector>
#include "dream/runtime/system.h"
#include "dream/runtime/aica/aica.h"
#include "dream/runtime/aica/rtc.h"
#include "dream/runtime/pvr/core.h"
#include "dream/runtime/maple/maple.h"
#include "dream/runtime/hle/bios.h"
#include "dream/runtime/holly/g2dma.h"
#include "dream/runtime/holly/sysblock.h"

namespace dream {
class MachineCheckpoint {
    struct Data;
    std::shared_ptr<const Data> data_;
    friend class CheckpointMachine;
public:
    struct Epoch {
        std::uint64_t storage,topology,media;
        friend bool operator==(const Epoch&,const Epoch&) = default;
    };
    MachineCheckpoint() = default;
    MachineCheckpoint compressed(int level=1) const;
    bool is_compressed() const noexcept;
    std::size_t retained_bytes() const noexcept;
    std::uint64_t cycles() const noexcept;
    std::uint64_t frame() const noexcept;
};

class CheckpointMachine {
    System& sys_;
    pvr::Core& pvr_;
    aica::Aica& aica_;
    aica::Rtc& rtc_;
    hle::Bios& bios_;
    maple::Bus& maple_;
    sh4::Dmac& dmac_;
    holly::SysBlock& bus_;
    holly::G2Dma& g2_;
    std::vector<mem::RegisterFile*> registers_;
    std::shared_ptr<const int> identity_=std::make_shared<const int>(0);
public:
    using Epoch=MachineCheckpoint::Epoch;
    CheckpointMachine(System& sys,pvr::Core& pvr,aica::Aica& aica,aica::Rtc& rtc,
        hle::Bios& bios,maple::Bus& maple,sh4::Dmac& dmac,holly::SysBlock& bus,
        holly::G2Dma& g2,std::vector<mem::RegisterFile*> registers);
    MachineCheckpoint capture() const;
    Epoch epoch() const noexcept { return {maple_.storage_epoch(),maple_.topology_epoch(),bios_.media_epoch()}; }
    // Validate identity, VMU/media epochs and stage allocations before mutation.
    // The caller must checkpoint_return after restoring a running guest's CPU.
    void restore(const MachineCheckpoint& state);
};
}
