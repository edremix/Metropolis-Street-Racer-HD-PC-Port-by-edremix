dreamcomp_add_port(msr
  TITLE "Metropolis Street Racer"
  OUTPUT_NAME msr-recomp
  SOURCES ${PROJECT_SOURCE_DIR}/src/msr.cpp)

option(MSR_BUILD_ACHIEVEMENT_TOOLS "Build offline PAL achievement compatibility tools" ON)
if(MSR_BUILD_ACHIEVEMENT_TOOLS)
  set(_ach "${PROJECT_SOURCE_DIR}/third_party/recomp-achievements/sdk")
  set(RL_ACH_RETROACHIEVEMENTS ON CACHE BOOL "Build RetroAchievements SDK support" FORCE)
  add_subdirectory(${_ach} achievements-sdk)
  add_library(msr_achievement_support STATIC
    ${PROJECT_SOURCE_DIR}/src/achievements/disc_fingerprint.cpp
    ${PROJECT_SOURCE_DIR}/src/achievements/rule_probe.cpp)
  target_include_directories(msr_achievement_support PUBLIC
    ${PROJECT_SOURCE_DIR}/src/achievements
    ${_ach}/third_party/rcheevos/include
    ${_ach}/third_party/cjson)
  target_compile_definitions(msr_achievement_support PRIVATE RC_HASH_NO_ENCRYPTED RC_HASH_NO_ZIP)
  target_compile_features(msr_achievement_support PUBLIC cxx_std_20)
  target_link_libraries(msr_achievement_support PUBLIC dream_runtime rl_achievements)
  add_executable(msr-achievement-check ${PROJECT_SOURCE_DIR}/src/achievements/check_main.cpp)
  target_link_libraries(msr-achievement-check PRIVATE msr_achievement_support)
  add_executable(msr-achievement-tests ${PROJECT_SOURCE_DIR}/src/achievements/tests.cpp)
  target_link_libraries(msr-achievement-tests PRIVATE msr_achievement_support)
  if(TARGET msr_boot)
    target_sources(msr_boot PRIVATE ${PROJECT_SOURCE_DIR}/src/achievements/compat_extension.cpp)
    target_link_libraries(msr_boot PRIVATE msr_achievement_support)
  endif()
endif()

if(MSVC AND TARGET msr_boot)
  get_target_property(_msr_sources msr_boot SOURCES)
  foreach(_source IN LISTS _msr_sources)
    if(_source MATCHES "/gen/.*\\.cpp$")
      set_source_files_properties(${_source} PROPERTIES COMPILE_OPTIONS "/O1;/wd4702;/bigobj")
    endif()
  endforeach()
endif()
