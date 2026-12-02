#include "dream/runtime/system.h"
#include "dream/runtime/maple/maple.h"
#include "dream/runtime/holly/g2dma.h"
#include "dream/runtime/sh4/dmac.h"
#include "dream/runtime/aica/rtc.h"
#include "dream/runtime/hle/bios.h"
#include "dream/runtime/checkpoint.h"
#include "dream/runtime/rewind_history.h"
#include "dream/runtime/rewind_recorder.h"
#include <future>
#include "doctest.h"

using namespace dream;

namespace {
struct MachineRig {
    System sys;
    pvr::Core video{sys.sched,sys.holly,sys.spg,sys.memory};
    aica::Aica sound{sys.sched,sys.holly,sys.memory};
    aica::Rtc clock{100};
    hle::Bios bios{sys};
    maple::Bus input{sys.sched,sys.holly,sys.memory};
    sh4::Dmac dma{sys.memory};
    holly::SysBlock bus{dma,sys.holly,sys.memory,video};
    holly::G2Dma sound_dma{sys.sched,sys.holly,sys.memory};
    mem::RegisterFile registers{0x005F7400,64};
    CheckpointMachine machine{sys,video,sound,clock,bios,input,dma,bus,sound_dma,{&registers}};
};
}

TEST_CASE("rewind: combined machine transaction restores all modeled device adapters") {
    MachineRig r;
    r.sys.memory.write32(0x8C000100,123);
    r.registers.write(0x005F7404,456,4);
    r.dma.write(sh4::Dmac::kBase,0x0C100000,4);
    const auto saved=r.machine.capture();
    r.sys.memory.write32(0x8C000100,999);
    r.registers.write(0x005F7404,999,4);
    r.clock.tick();r.dma.reset();
    r.sys.ctx.cycles=500000;r.sys.sched.advance_to(r.sys.ctx.cycles);
    r.machine.restore(saved);
    CHECK(r.sys.ctx.cycles==0);
    CHECK(r.sys.sched.now()==0);
    CHECK(r.sys.memory.read32(0x8C000100)==123);
    CHECK(r.registers.read(0x005F7404,4)==456);
    CHECK(r.dma.sar(0)==0x0C100000);
    CHECK(r.clock.seconds()==100);
    r.sys.ctx.cycles=500000;r.sys.sched.advance_to(r.sys.ctx.cycles);
    CHECK(r.sound.mixer.active_channels()==0);
}

TEST_CASE("rewind: combined restore cannot roll RAM back across a VMU write") {
    MachineRig r;
    auto card=std::make_unique<maple::MemoryCard>();card->format();
    auto* storage=card.get();r.input.attach_expansion(0,0,std::move(card));
    r.sys.memory.write32(0x8C000100,123);
    const auto saved=r.machine.capture();
    r.sys.memory.write32(0x8C000100,999);
    maple::Payload ignored;std::uint32_t args[]={maple::kStorage,0,0x12345678};
    storage->handle(maple::kBlockWrite,args,3,ignored);
    CHECK_THROWS_AS(r.machine.restore(saved),std::invalid_argument);
    CHECK(r.sys.memory.read32(0x8C000100)==999);
    CHECK(storage->image()[0]==0x78);
}

TEST_CASE("rewind: immutable memory compression preserves full machine restoration") {
    MachineRig r;
    r.sys.memory.write32(0x8C000100,123);
    r.sys.memory.write32(0x00800100,456);
    const auto raw=r.machine.capture();
    // The worker borrows only an immutable checkpoint, never the running machine.
    auto work=std::async(std::launch::async,[raw]{return raw.compressed(1);});
    r.sys.memory.write32(0x8C000100,999);
    const auto packed=work.get();
    CHECK(packed.is_compressed());
    CHECK_FALSE(raw.is_compressed());
    CHECK(packed.retained_bytes()<raw.retained_bytes()/4);
    CHECK(packed.compressed().retained_bytes()==packed.retained_bytes());
    r.machine.restore(packed);
    CHECK(r.sys.memory.read32(0x8C000100)==123);
    CHECK(r.sys.memory.read32(0x00800100)==456);
    CHECK_THROWS_AS(raw.compressed(0),std::invalid_argument);
    CHECK_THROWS_AS(MachineCheckpoint{}.compressed(),std::invalid_argument);
}

TEST_CASE("rewind: bounded typed history evicts, branches and enforces byte limits") {
    MachineRig r;
    std::vector<MachineCheckpoint> states;
    for(unsigned i=1;i<=5;++i) {
        r.sys.ctx.cycles=i*100;
        r.sys.memory.write32(0x8C000100,i);
        states.push_back(r.machine.capture().compressed());
    }
    RewindHistory history;
    history.configure(16*1024*1024,3);
    for(const auto& state:states) CHECK(history.push(state));
    CHECK(history.size()==3);
    CHECK_FALSE(history.previous(300));
    CHECK_FALSE(history.push(states.back()));
    auto previous=history.previous(500);
    REQUIRE(previous.has_value());
    CHECK(previous->cycles()==400);
    r.machine.restore(*previous);
    CHECK(r.sys.memory.read32(0x8C000100)==4);
    history.discard_from(previous->cycles());
    CHECK(history.size()==1);
    CHECK(history.previous(500)->cycles()==300);
    history.discard_older_than(400);
    CHECK(history.size()==0);
    CHECK(history.memory_used()==0);
    history.configure(states[0].retained_bytes()*2,20);
    for(const auto& state:states) CHECK(history.push(state));
    CHECK(history.size()==1);
    CHECK(history.memory_used()<=states[0].retained_bytes()*2);
    const auto before=history.memory_used();
    history.configure(1,20);
    CHECK_FALSE(history.push(states[0]));
    CHECK(history.memory_used()==0);
    CHECK(before>0);
}

TEST_CASE("rewind: async recorder rejects abandoned jobs and storage epochs") {
    MachineRig r;
    RewindRecorder recorder(r.machine,16*1024*1024,10,100,1000);
    r.sys.ctx.cycles=100;
    recorder.record(100); recorder.drain();
    REQUIRE(recorder.size()==1);
    r.sys.ctx.cycles=200; recorder.record(200);
    recorder.begin_rewind(); recorder.drain();
    CHECK(recorder.size()==1);
    auto old=recorder.previous(200); REQUIRE(old);
    r.machine.restore(*old); recorder.restored(old->cycles());
    CHECK(recorder.size()==0);
    r.sys.ctx.cycles=300; recorder.record(300);
    // A replacement device invalidates both retained and pending states.
    r.input.attach(0,std::make_unique<maple::Controller>());
    recorder.drain();
    CHECK(recorder.size()==0);
    r.sys.ctx.cycles=400; recorder.record(400); recorder.drain();
    CHECK(recorder.size()==1);
    r.sys.ctx.cycles=2000; recorder.record(2000); recorder.drain();
    CHECK(recorder.size()==1);
    CHECK_FALSE(recorder.previous(2000));
}

TEST_CASE("rewind: queued controller response restores while current host input remains current") {
    System sys;
    maple::Bus bus(sys.sched,sys.holly,sys.memory);
    auto pad=std::make_unique<maple::Controller>();
    auto* input=pad.get();
    input->state.buttons=static_cast<std::uint16_t>(~maple::kA);
    bus.attach(0,std::move(pad));
    auto& m=sys.memory;
    m.write32(0x8C100000,0x80000001);
    m.write32(0x8C100004,0x8C100100);
    m.write32(0x8C100008,maple::kGetCondition|(0x20u<<8)|(1u<<24));
    m.write32(0x8C10000C,maple::kInput);
    bus.write(maple::Bus::kBase+4,0x8C100000,4);
    bus.write(maple::Bus::kBase+0x14,1,4);
    bus.write(maple::Bus::kBase+0x18,1,4);
    const auto core=sys.checkpoint_core();
    const auto queued=bus.checkpoint();
    input->state.buttons=0xFFFF;
    sys.ctx.cycles=400000; sys.sched.advance_to(sys.ctx.cycles);
    REQUIRE((m.read16(0x8C100108)&maple::kA)==0);
    const auto expected=m.read32(0x8C100108);
    bus.reset();
    auto prepared=bus.prepare_checkpoint(queued);
    sys.restore_core_checkpoint(core); bus.apply_checkpoint(std::move(prepared));
    CHECK(input->state.buttons==0xFFFF);
    CHECK(m.read32(0x8C100100)==0);
    sys.ctx.cycles=400000; sys.sched.advance_to(sys.ctx.cycles);
    CHECK(m.read32(0x8C100108)==expected);
    CHECK(sys.holly.raised(holly::Irq::MapleDma));
}

TEST_CASE("rewind: VMU writes invalidate old snapshots without restoring card images") {
    System sys;
    maple::Bus bus(sys.sched,sys.holly,sys.memory);
    auto card=std::make_unique<maple::MemoryCard>();
    card->format();
    auto* storage=card.get();
    bus.attach_expansion(0,0,std::move(card));
    const auto saved=bus.checkpoint();
    const auto epoch=bus.storage_epoch();
    maple::Payload ignored;
    std::uint32_t lcd[]={maple::kLcd,0};
    storage->handle(maple::kBlockWrite,lcd,2,ignored);
    CHECK(bus.storage_epoch()==epoch);
    CHECK_NOTHROW(bus.prepare_checkpoint(saved));
    std::uint32_t write[]={maple::kStorage,0,0x12345678};
    // No disk path exists in this fixture: a failed persistence attempt must
    // invalidate history too, since the in-memory card image has changed.
    storage->handle(maple::kBlockWrite,write,3,ignored);
    CHECK(bus.storage_epoch()>epoch);
    CHECK_THROWS_AS(bus.prepare_checkpoint(saved),std::invalid_argument);
    CHECK(storage->image()[0]==0x78);
    CHECK(storage->image()[1]==0x56);
    auto current=bus.checkpoint();
    bus.attach(1,std::make_unique<maple::Controller>());
    CHECK_THROWS_AS(bus.prepare_checkpoint(current),std::invalid_argument);
    CHECK(storage->image()[0]==0x78);
}

TEST_CASE("rewind: pending sound DMA finishes at the original deadline after restore") {
    System sys;
    holly::G2Dma dma(sys.sched,sys.holly,sys.memory);
    using G=holly::G2Dma;
    for(unsigned i=0;i<64;++i) sys.memory.write32(0x8C100000+4*i,0xA0000000+i);
    auto w=[&](auto off,auto value){dma.write(G::kBase+off,value,4);};
    w(G::kStar,0x0C100000u); w(G::kStag,0x00800400u);
    w(G::kLen,256u|0x80000000u); w(G::kDir,0u); w(G::kEn,1u); w(G::kSt,1u);
    const auto core=sys.checkpoint_core();
    const auto transfer=dma.checkpoint();
    CHECK_FALSE(sys.holly.raised(holly::Irq::AicaDma));
    sys.ctx.cycles=2000; sys.sched.advance_to(2000);
    const auto expected=dma.checkpoint();
    REQUIRE(sys.holly.raised(holly::Irq::AicaDma));
    sys.restore_core_checkpoint(core); dma.apply_checkpoint(transfer);
    CHECK_FALSE(sys.holly.raised(holly::Irq::AicaDma));
    sys.ctx.cycles=2000; sys.sched.advance_to(2000);
    CHECK(dma.checkpoint()==expected);
    CHECK(sys.holly.raised(holly::Irq::AicaDma));
    CHECK(sys.memory.read32(0x008004FC)==0xA000003F);
}

TEST_CASE("rewind: DMA registers, clock write latch and stored register pages survive restore") {
    System sys;
    sh4::Dmac dma(sys.memory);
    dma.write(sh4::Dmac::kBase,0x0C100000,4);
    const auto saved=dma.checkpoint();
    dma.reset(); dma.apply_checkpoint(saved);
    CHECK(dma.sar(0)==0x0C100000);
    aica::Rtc clock(0x12345678);
    clock.write(aica::Rtc::kBase+8,1,4);
    const auto time=clock.checkpoint();
    clock.tick(); clock.write(aica::Rtc::kBase,0,4);
    clock.apply_checkpoint(time);
    CHECK(clock.seconds()==0x12345678);
    CHECK(clock.read(aica::Rtc::kBase+8,4)==1);
    mem::RegisterFile page(0x005F7400,64);
    page.write(0x005F7404,0x12345678,4);
    const auto registers=page.checkpoint();
    page.write(0x005F7404,0,4);
    page.validate_checkpoint(registers); page.apply_checkpoint(registers);
    CHECK(page.read(0x005F7404,4)==0x12345678);
    auto invalid=registers; invalid.registers.pop_back();
    CHECK_THROWS_AS(page.validate_checkpoint(invalid),std::invalid_argument);
    CHECK(page.read(0x005F7404,4)==0x12345678);
}

TEST_CASE("rewind: pending disc read restores its command and sector progress") {
    std::string error;
    auto disc=gdrom::open_disc(DREAM_DCDISC_FIXTURES "/synthetic.chd",error);
    REQUIRE_MESSAGE(disc,error);
    System sys;
    hle::Bios bios(sys);
    bios.attach_disc(disc.get()); bios.install();
    auto& m=sys.memory; auto& c=sys.ctx;
    auto gd=[&](std::uint32_t fn,std::uint32_t a=0,std::uint32_t b=0){
        c.r[6]=0;c.r[7]=fn;c.r[4]=a;c.r[5]=b;bios.sys_gdrom(c,m);return c.r[0];
    };
    gd(3);
    m.write32(0x8C100010,45150);m.write32(0x8C100014,4);
    m.write32(0x8C100018,0x8C200000);m.write32(0x8C10001C,0);
    const auto request=gd(0,0x11,0x8C100010); gd(2);
    REQUIRE(request==1);
    REQUIRE(gd(1,request,0x8C100020)==hle::GDC_BUSY);
    const auto core=sys.checkpoint_core();
    const auto command=bios.checkpoint();
    const auto target=c.cycles+200000;
    c.cycles=target;sys.sched.advance_to(target);
    REQUIRE(gd(1,request,0x8C100020)==hle::GDC_COMPLETE);
    const std::vector<std::uint8_t> expected(m.ram()+0x200000,m.ram()+0x202000);
    CHECK(m.read32(0x8C100028)==8192);
    gd(3);
    bios.validate_checkpoint(command);
    sys.restore_core_checkpoint(core);bios.apply_checkpoint(command);
    CHECK(m.read32(0x8C200000)==0);
    c.cycles=target;sys.sched.advance_to(target);
    CHECK(gd(1,request,0x8C100020)==hle::GDC_COMPLETE);
    CHECK(m.read32(0x8C100028)==8192);
    CHECK(std::vector<std::uint8_t>(m.ram()+0x200000,m.ram()+0x202000)==expected);
    CHECK(sys.holly.raised(holly::Irq::GdromDma));
    bios.attach_disc(disc.get());
    CHECK_THROWS_AS(bios.validate_checkpoint(command),std::invalid_argument);
}

TEST_CASE("rewind: disc streaming restores byte offsets and queued PIO transfers") {
    bool pio=false;
    SUBCASE("DMA mid-sector offset") {}
    SUBCASE("queued PIO transfer") {pio=true;}
    std::string error;
    auto disc=gdrom::open_disc(DREAM_DCDISC_FIXTURES "/synthetic.chd",error);
    REQUIRE_MESSAGE(disc,error);
    System sys;hle::Bios bios(sys);bios.attach_disc(disc.get());bios.install();
    auto& m=sys.memory;auto& c=sys.ctx;
    auto gd=[&](std::uint32_t fn,std::uint32_t a=0,std::uint32_t b=0){
        c.r[6]=0;c.r[7]=fn;c.r[4]=a;c.r[5]=b;bios.sys_gdrom(c,m);return c.r[0];
    };
    gd(3);m.write32(0x8C100010,45150);m.write32(0x8C100014,4);
    const auto request=gd(0,pio?0x27:0x26,0x8C100010);gd(2);
    REQUIRE(gd(1,request,0x8C100020)==hle::GDC_CONTINUE);
    m.write32(0x8C100040,0x8C200000);m.write32(0x8C100044,1234);
    REQUIRE(gd(pio?12:6,request,0x8C100040)==hle::GDC_OK);
    if(pio) gd(2);
    auto request_next=[&] {
        m.write32(0x8C100040,0x8C210000);m.write32(0x8C100044,3333);
        CHECK(gd(pio?12:6,request,0x8C100040)==hle::GDC_OK);
    };
    if(pio) request_next();
    const auto core=sys.checkpoint_core();const auto stream=bios.checkpoint();
    auto future=[&] {if(pio)gd(2);else request_next();gd(pio?13:7,request,0x8C100060);};
    future();
    const std::vector<std::uint8_t> expected(m.ram()+0x210000,m.ram()+0x210000+3333);
    REQUIRE(m.read32(0x8C100060)==8192-1234-3333);
    gd(3);bios.validate_checkpoint(stream);sys.restore_core_checkpoint(core);bios.apply_checkpoint(stream);
    future();
    CHECK(m.read32(0x8C100060)==8192-1234-3333);
    CHECK(std::vector<std::uint8_t>(m.ram()+0x210000,m.ram()+0x210000+3333)==expected);
}
