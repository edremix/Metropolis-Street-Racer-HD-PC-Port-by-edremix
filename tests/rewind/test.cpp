#include "util/rewind_buffer.h"
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
void check(bool value, const char* message) { if (!value) throw std::runtime_error(message); }
int main() { try {
RewindBuffer h; std::vector<std::uint8_t> a(32768,17), b(32768,42), out;
h.configure(1024*1024, 3);
check(!h.pop(out), "empty history");
check(!h.push(nullptr,1), "null input");
check(!h.push(a.data(),0), "empty snapshot");
check(h.push(a.data(),a.size(),100), "push first");
check(h.push(b.data(),b.size(),200), "push second");
check(h.pop(out,200) && out==a, "strictly older state and abandoned future");
check(h.size()==0, "discard future timeline");
for(unsigned i=1;i<=5;i++) check(h.push(a.data(),a.size(),i*100), "bounded push");
check(h.size()==3 && h.memoryUsed()<=1024*1024, "bounded count and bytes");
check(!h.hasSnapshotBefore(300) && h.hasSnapshotBefore(301), "oldest boundary");
h.discardOlderThan(500); check(h.size()==1, "duration eviction");
h.configure(1024*1024,3,9); check(h.size()==0, "settings invalidate history");
check(h.push(a.data(),a.size(),100), "push before corrupt payload");
check(h.pushCompressed({0,1,2,3},a.size(),200), "corrupt payload accepted for decode test");
bool failed=false;try {h.pop(out,300);}catch(const std::runtime_error&){failed=true;}
check(failed && h.size()==2, "failed decode retains history");
h.configure(1,3);check(!h.push(a.data(),a.size(),100) && h.size()==0, "oversize state rejected");
h.configure(1024*1024,3);check(h.push(a.data(),a.size(),200),"monotonic first");check(h.push(b.data(),b.size(),100),"monotonic clamp");
check(!h.hasSnapshotBefore(200),"timestamp cannot regress");
check(h.pop(out,201) && out==b,"latest equal-timestamp payload");
h.clear();check(h.size()==0 && h.memoryUsed()==0,"clear releases budget");
std::cout << "PASS: roundtrip, timeline branching, count/byte/duration limits, settings invalidation, corrupt data, monotonic timestamps\n";
return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;} }
