cmake_minimum_required(VERSION 3.24)
project(msr_rewind_probe LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(MSR_BUILD_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../build" CACHE PATH "Existing MSR build directory")
set(DREAM_DCDISC_FIXTURES_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../framework/engine/tools/dcdisc/tests/fixtures" CACHE PATH "Synthetic disc test fixtures")
set(MINIZ_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../framework/engine/third_party/libchdr/deps/miniz-3.1.2")
add_library(probe_miniz STATIC "${MINIZ_DIR}/miniz.c")
add_executable(rewind_probe test.cpp rewind_buffer.cpp "${MINIZ_DIR}/miniz.c")
target_include_directories(rewind_probe PRIVATE . "${MINIZ_DIR}")
enable_testing()
add_test(NAME rewind.buffer COMMAND rewind_probe)
set(RUNTIME_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../framework/engine/runtime")
add_executable(checkpoint_probe checkpoint_test.cpp io_checkpoint_test.cpp
  "${RUNTIME_DIR}/tests/test_main.cpp"
  "${RUNTIME_DIR}/tests/test_system.cpp"
  "${RUNTIME_DIR}/tests/test_arm7.cpp"
  "${RUNTIME_DIR}/tests/test_mixer.cpp"
  "${RUNTIME_DIR}/tests/test_pvr.cpp"
  "${RUNTIME_DIR}/tests/test_maple.cpp"
  "${RUNTIME_DIR}/tests/test_bios.cpp"
  "${RUNTIME_DIR}/tests/test_g2dma.cpp"
  "${RUNTIME_DIR}/tests/test_sysblock.cpp"
  "${RUNTIME_DIR}/tests/test_rtc.cpp"
  "${RUNTIME_DIR}/src/sh4/dmac.cpp"
  "${RUNTIME_DIR}/src/holly/sysblock.cpp"
  "${RUNTIME_DIR}/src/holly/g2dma.cpp"
  "${RUNTIME_DIR}/src/maple/maple.cpp"
  "${RUNTIME_DIR}/src/hle/flash.cpp"
  "${RUNTIME_DIR}/src/hle/bios.cpp"
  "${RUNTIME_DIR}/src/gdrom/disc.cpp"
  "${RUNTIME_DIR}/src/gdrom/mod_disc.cpp"
  "${RUNTIME_DIR}/src/pvr/core.cpp"
  "${RUNTIME_DIR}/src/aica/arm7.cpp"
  "${RUNTIME_DIR}/src/aica/aica.cpp"
  "${RUNTIME_DIR}/src/aica/mixer.cpp"
  "${RUNTIME_DIR}/src/system.cpp"
  "${RUNTIME_DIR}/src/checkpoint.cpp"
  "${RUNTIME_DIR}/src/rewind_history.cpp"
  "${RUNTIME_DIR}/src/sched/scheduler.cpp"
  "${RUNTIME_DIR}/src/sh4/abi_bare.cpp"
  "${RUNTIME_DIR}/src/sh4/fsca.cpp"
  "${RUNTIME_DIR}/src/fenv.cpp"
  "${RUNTIME_DIR}/src/mem/dc_memory.cpp"
  "${RUNTIME_DIR}/src/sh4/intc.cpp"
  "${RUNTIME_DIR}/src/sh4/tmu.cpp"
  "${RUNTIME_DIR}/src/holly/intc.cpp"
  "${RUNTIME_DIR}/src/pvr/spg.cpp")
target_include_directories(checkpoint_probe PRIVATE
  "${RUNTIME_DIR}/include" "${RUNTIME_DIR}/../third_party/doctest"
  "${MINIZ_DIR}"
  "${RUNTIME_DIR}/../third_party/libchdr/include")
target_compile_definitions(checkpoint_probe PRIVATE
  DREAM_DCDISC_FIXTURES="${DREAM_DCDISC_FIXTURES_DIR}")
set(CHDR_BUILD "${MSR_BUILD_DIR}/dreamcomp/engine/third_party/libchdr")
target_link_libraries(checkpoint_probe PRIVATE
  "${CHDR_BUILD}/Release/chdr-static.lib"
  probe_miniz
  "${CHDR_BUILD}/deps/lzma-26.02/Release/chdr-lzma.lib"
  "${CHDR_BUILD}/deps/zstd-1.5.7/Release/zstd.lib")
add_test(NAME rewind.checkpoint COMMAND checkpoint_probe)
set(TRANSLATOR_DIR "${RUNTIME_DIR}/../translator")
add_executable(emitter_probe "${TRANSLATOR_DIR}/tests/test_main.cpp"
  "${TRANSLATOR_DIR}/tests/test_emit.cpp")
target_include_directories(emitter_probe PRIVATE "${TRANSLATOR_DIR}/include"
  "${RUNTIME_DIR}/../third_party/doctest")
target_link_libraries(emitter_probe PRIVATE
  "${MSR_BUILD_DIR}/dreamcomp/engine/translator/Release/dream_translator.lib"
  "${MSR_BUILD_DIR}/dreamcomp/engine/translator/Release/dream_sh4_decoder.lib")
add_test(NAME rewind.emitter COMMAND emitter_probe)
