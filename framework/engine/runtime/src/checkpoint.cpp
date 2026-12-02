#include "dream/runtime/checkpoint.h"
#include <stdexcept>
#include <utility>
#include <array>
#include <optional>
#include "miniz.h"

namespace dream {
struct MachineCheckpoint::Data {
    std::shared_ptr<const int> identity;
    System::CoreCheckpoint core;
    pvr::Core::Checkpoint video;
    aica::Aica::Checkpoint sound;
    aica::Rtc::Checkpoint clock;
    hle::Bios::Checkpoint disc;
    maple::Bus::Checkpoint maple;
    sh4::Dmac::Checkpoint dmac;
    holly::SysBlock::Checkpoint bus;
    holly::G2Dma::Checkpoint g2;
    std::vector<mem::RegisterFile::Checkpoint> registers;
    std::array<std::vector<std::uint8_t>,6> packed;
    bool compressed=false;

    Data() = default;
    struct MetadataOnly {};
    Data(const Data& s,MetadataOnly)
        :identity(s.identity),video(s.video),sound(s.sound),clock(s.clock),disc(s.disc),
         maple(s.maple),dmac(s.dmac),bus(s.bus),g2(s.g2),registers(s.registers) {
        core.owner=s.core.owner;core.cpu=s.core.cpu;core.scheduler=s.core.scheduler;
        core.cpu_interrupts=s.core.cpu_interrupts;core.timers=s.core.timers;
        core.bus_interrupts=s.core.bus_interrupts;core.video_timing=s.core.video_timing;
        core.memory.store_queues=s.core.memory.store_queues;core.memory.ccn=s.core.memory.ccn;
        core.memory.qacr=s.core.memory.qacr;core.memory.tra=s.core.memory.tra;
        core.memory.expevt=s.core.memory.expevt;core.memory.intevt=s.core.memory.intevt;
    }
};

namespace {
constexpr std::array<std::size_t,6> memory_sizes={mem::DcMemory::kRamSize,
    mem::DcMemory::kVramSize,mem::DcMemory::kAramSize,mem::DcMemory::kBiosSize,
    mem::DcMemory::kFlashSize,mem::DcMemory::kOcramSize};
auto regions(mem::DcMemory::Checkpoint& s) {
    return std::array<std::vector<std::uint8_t>*,6>{&s.ram,&s.vram,&s.aram,&s.bios,&s.flash,&s.ocram};
}
auto regions(const mem::DcMemory::Checkpoint& s) {
    return std::array<const std::vector<std::uint8_t>*,6>{&s.ram,&s.vram,&s.aram,&s.bios,&s.flash,&s.ocram};
}
}

MachineCheckpoint MachineCheckpoint::compressed(int level) const {
    if(!data_ || level<1 || level>9) throw std::invalid_argument("invalid checkpoint compression request");
    if(data_->compressed) return *this;
    auto output=std::make_shared<Data>(*data_,Data::MetadataOnly{});
    const auto source=regions(data_->core.memory);
    for(std::size_t i=0;i<source.size();++i) {
        if(source[i]->size()!=memory_sizes[i]) throw std::invalid_argument("invalid checkpoint memory size");
        mz_ulong size=mz_compressBound(static_cast<mz_ulong>(source[i]->size()));
        std::vector<std::uint8_t> packed(size);
        if(mz_compress2(packed.data(),&size,source[i]->data(),
            static_cast<mz_ulong>(source[i]->size()),level)!=MZ_OK)
            throw std::runtime_error("checkpoint compression failed");
        // Do not retain the raw-sized compression bound as vector capacity.
        output->packed[i]=std::vector<std::uint8_t>(packed.begin(),packed.begin()+size);
    }
    output->compressed=true;
    MachineCheckpoint result;result.data_=std::move(output);return result;
}

bool MachineCheckpoint::is_compressed() const noexcept {return data_ && data_->compressed;}
std::uint64_t MachineCheckpoint::cycles() const noexcept {return data_?data_->core.cpu.cycles:0;}
std::uint64_t MachineCheckpoint::frame() const noexcept {return data_?data_->core.video_timing.frames:0;}

std::size_t MachineCheckpoint::retained_bytes() const noexcept {
    if(!data_) return 0;
    const auto& d=*data_;
    std::size_t bytes=sizeof(Data)+64;
    for(const auto* r:regions(d.core.memory)) bytes+=r->capacity()+32;
    for(const auto& r:d.packed) bytes+=r.capacity()+32;
    bytes+=d.video.retained_bytes()+d.sound.mixer.retained_bytes();
    bytes+=d.disc.retained_bytes()+d.maple.retained_bytes();
    bytes+=d.core.scheduler.deadlines.capacity()*sizeof(std::uint64_t)+32;
    bytes+=d.core.scheduler.names.capacity()*sizeof(std::string)+32;
    for(const auto& name:d.core.scheduler.names) bytes+=name.capacity()+32;
    bytes+=d.registers.capacity()*sizeof(mem::RegisterFile::Checkpoint)+32;
    for(const auto& page:d.registers) bytes+=page.registers.capacity()*4+32;
    return bytes;
}

CheckpointMachine::CheckpointMachine(System& sys,pvr::Core& pvr,aica::Aica& aica,
    aica::Rtc& rtc,hle::Bios& bios,maple::Bus& maple,sh4::Dmac& dmac,
    holly::SysBlock& bus,holly::G2Dma& g2,std::vector<mem::RegisterFile*> registers)
    :sys_(sys),pvr_(pvr),aica_(aica),rtc_(rtc),bios_(bios),maple_(maple),
     dmac_(dmac),bus_(bus),g2_(g2),registers_(std::move(registers)) {
    for(auto* page:registers_) if(!page) throw std::invalid_argument("null checkpoint register page");
}

MachineCheckpoint CheckpointMachine::capture() const {
    auto data=std::make_shared<MachineCheckpoint::Data>();
    data->identity=identity_;
    data->core=sys_.checkpoint_core(); data->video=pvr_.checkpoint();
    data->sound=aica_.checkpoint(); data->clock=rtc_.checkpoint();
    data->disc=bios_.checkpoint(); data->maple=maple_.checkpoint();
    data->dmac=dmac_.checkpoint(); data->bus=bus_.checkpoint(); data->g2=g2_.checkpoint();
    for(auto* page:registers_) data->registers.push_back(page->checkpoint());
    MachineCheckpoint result; result.data_=std::move(data); return result;
}

void CheckpointMachine::restore(const MachineCheckpoint& state) {
    if(!state.data_ || state.data_->identity!=identity_)
        throw std::invalid_argument("machine checkpoint ownership mismatch");
    const auto& s=*state.data_;
    // Every throwing device check/allocation precedes the core's transactional
    // restore. The remaining device applications do not allocate or issue I/O.
    auto video=pvr_.prepare_checkpoint(s.video);
    auto input=maple_.prepare_checkpoint(s.maple);
    aica_.validate_checkpoint(s.sound); bios_.validate_checkpoint(s.disc);
    if(s.registers.size()!=registers_.size())
        throw std::invalid_argument("machine checkpoint register layout mismatch");
    for(std::size_t i=0;i<registers_.size();++i) registers_[i]->validate_checkpoint(s.registers[i]);
    std::optional<System::CoreCheckpoint> unpacked;
    if(s.compressed) {
        unpacked.emplace(s.core); // memory vectors are empty; metadata only
        const auto output=regions(unpacked->memory);
        for(std::size_t i=0;i<output.size();++i) {
            output[i]->resize(memory_sizes[i]);
            mz_ulong size=static_cast<mz_ulong>(memory_sizes[i]);
            if(mz_uncompress(output[i]->data(),&size,s.packed[i].data(),
                static_cast<mz_ulong>(s.packed[i].size()))!=MZ_OK || size!=memory_sizes[i])
                throw std::runtime_error("checkpoint decompression failed");
        }
    }
    sys_.restore_core_checkpoint(unpacked?*unpacked:s.core);
    pvr_.apply_checkpoint(std::move(video)); maple_.apply_checkpoint(std::move(input));
    aica_.apply_checkpoint(s.sound); bios_.apply_checkpoint(s.disc); rtc_.apply_checkpoint(s.clock);
    dmac_.apply_checkpoint(s.dmac); bus_.apply_checkpoint(s.bus); g2_.apply_checkpoint(s.g2);
    for(std::size_t i=0;i<registers_.size();++i) registers_[i]->apply_checkpoint(s.registers[i]);
    sh4::invalidate_function_cache();
}
}
