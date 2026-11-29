dreamcomp_add_port(msr
  TITLE "Metropolis Street Racer"
  OUTPUT_NAME msr-recomp
  SOURCES ${PROJECT_SOURCE_DIR}/src/msr.cpp)

if(MSVC AND TARGET msr_boot)
  get_target_property(_msr_sources msr_boot SOURCES)
  foreach(_source IN LISTS _msr_sources)
    if(_source MATCHES "/gen/.*\\.cpp$")
      set_source_files_properties(${_source} PROPERTIES COMPILE_OPTIONS "/O1;/wd4702;/bigobj")
    endif()
  endforeach()
endif()
