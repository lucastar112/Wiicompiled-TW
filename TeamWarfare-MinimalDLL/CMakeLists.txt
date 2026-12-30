cmake_minimum_required(VERSION 3.20)
project(TeamWarfareTestModule LANGUAGES CXX)

if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "TeamWarfareTestModule must be built for 64-bit Windows.")
endif()

set(WII_COMPILED_ROOT "" CACHE PATH "Path to the WiiCompiled repository root")
if(WII_COMPILED_ROOT)
    set(TW_ABI_INCLUDE "${WII_COMPILED_ROOT}/runtime/include")
else()
    set(TW_ABI_INCLUDE "${CMAKE_CURRENT_SOURCE_DIR}/include")
endif()

add_library(TeamWarfare MODULE TeamWarfareTestModule.cpp)
target_compile_features(TeamWarfare PRIVATE cxx_std_17)
target_include_directories(TeamWarfare PRIVATE "${TW_ABI_INCLUDE}")
set_target_properties(TeamWarfare PROPERTIES
    PREFIX ""
    OUTPUT_NAME "TeamWarfare"
    SUFFIX ".dll"
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN YES
)

# Put the test module at the exact location expected by WiiCompiled.
if(DEFINED WII_COMPILED_ROOT AND NOT WII_COMPILED_ROOT STREQUAL "")
    set(TW_RUNTIME_OUTPUT_DIR "${WII_COMPILED_ROOT}/mods/team-warfare")
    set_target_properties(TeamWarfare PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${TW_RUNTIME_OUTPUT_DIR}"
        LIBRARY_OUTPUT_DIRECTORY "${TW_RUNTIME_OUTPUT_DIR}"
        RUNTIME_OUTPUT_DIRECTORY_RELEASE "${TW_RUNTIME_OUTPUT_DIR}"
        LIBRARY_OUTPUT_DIRECTORY_RELEASE "${TW_RUNTIME_OUTPUT_DIR}"
    )
endif()
