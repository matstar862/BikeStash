cmake_minimum_required(VERSION 3.21)
project(BikeStash CXX)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "ViceHook plugins are x64 only")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")  # no VC++ redist needed

# The ViceHook SDK, from github.com/0x000NULL/vicehook. Give its folder with -DVICEHOOK_SDK=... It must be the same version as the installed
# ViceHook.dll, or older (now 0.27.0).
set(VICEHOOK_SDK "${CMAKE_SOURCE_DIR}/../sdk/vicehook-0.27.0" CACHE PATH "ViceHook SDK folder (inc/ and lib/)")


# The same mod with another starting number of bags, used when there is no BikeStash.ini. Players get the 2-bags one; the setting changes it to 10.
foreach(BAGS 2 10)
  set(T BikeStash${BAGS})
  add_library(${T} SHARED src/plugin.cpp)
  set_target_properties(${T} PROPERTIES OUTPUT_NAME BikeStash SUFFIX ".asi" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/${BAGS}-bags")
  target_include_directories(${T} PRIVATE "${VICEHOOK_SDK}/inc")
  target_link_libraries(${T} PRIVATE "${VICEHOOK_SDK}/lib/ViceHook.lib")
  target_compile_definitions(${T} PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN BIKESTASH_BAGS=${BAGS})
  target_compile_options(${T} PRIVATE /W4 /WX /utf-8)
endforeach()

# vhsim, the plugin simulator, in build/vhsim: tests the plugin without opening the game.
option(VICEHOOK_SIM "Build vhsim, the plugin simulator" ON)
if(VICEHOOK_SIM AND EXISTS "${VICEHOOK_SDK}/sim/CMakeLists.txt")
  add_subdirectory("${VICEHOOK_SDK}/sim" vhsim-build)
endif()
