# Windows: cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=cmake/mingw64.cmake && cmake --build build
# (or a native MinGW-w64 GCC 13+ on Windows, without the toolchain file)
cmake_minimum_required(VERSION 3.16)
project(CryptKiller VERSION 1.5 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_C_FLAGS_RELEASE "-O2")
set(CMAKE_CXX_FLAGS_RELEASE "-O2")
add_compile_options(-w)
set(M ${CMAKE_SOURCE_DIR}/third_party/musashi)
set(GEN ${CMAKE_BINARY_DIR}/gen)
file(MAKE_DIRECTORY ${GEN})
# Musashi generates its opcode table with a small host program.
find_program(HOST_CC NAMES gcc cc REQUIRED)
add_custom_command(OUTPUT ${GEN}/m68kops.c ${GEN}/m68kops.h
  COMMAND ${HOST_CC} -O1 -w -o ${GEN}/m68kmake ${M}/m68kmake.c
  COMMAND ${GEN}/m68kmake ${GEN} ${M}/m68k_in.c DEPENDS ${M}/m68kmake.c ${M}/m68k_in.c)
add_library(board STATIC src/cpu.cpp src/gte.cpp src/board.cpp src/gpu.cpp src/sound.cpp src/settings.cpp src/scene.cpp
  third_party/mame/gte.cpp third_party/mame/tms57002.cpp third_party/mame/tms57kdec.cpp ${M}/m68kcpu.c ${M}/softfloat/softfloat.c ${GEN}/m68kops.c)
target_include_directories(board PUBLIC src ${GEN} ${M} third_party/mame)
if(WIN32)
  enable_language(RC)
  set(C third_party/libchdr)
  # SDL3, only its controller part. Downloaded while configuring; the hash makes sure it is this exact version.
  include(FetchContent)
  FetchContent_Declare(SDL3 URL https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-3.4.22.tar.gz
    URL_HASH SHA256=60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427)
  foreach(o SDL_SHARED SDL_VIDEO SDL_POWER SDL_SENSOR SDL_DIALOG SDL_TRAY SDL_JOYSTICK_VIRTUAL SDL_TEST_LIBRARY SDL_INSTALL SDL_DISABLE_UNINSTALL)
    option(${o} "" OFF)
  endforeach()
  set(SDL_STATIC ON CACHE BOOL "")
  # Not for sound: SDL only reads DirectInput joysticks when its sound or video part is there.
  set(SDL_AUDIO ON CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(SDL3)
  add_executable(CryptKiller WIN32 src/winapp.cpp src/render.cpp src/media.cpp src/pads.cpp src/keys.cpp src/guns.cpp src/outputs.cpp third_party/chd_unity.c res/app.rc)
  target_compile_definitions(CryptKiller PRIVATE UNICODE _UNICODE)
  target_compile_definitions(board PRIVATE UNICODE _UNICODE)
  add_compile_definitions(WINVER=0x0A00 _WIN32_WINNT=0x0A00)
  target_include_directories(CryptKiller PRIVATE third_party ${C}/include ${C}/src ${C}/deps/miniz-3.1.2 ${C}/deps/lzma-26.02/include ${C}/deps/zstd-1.6.0)
  target_link_options(CryptKiller PRIVATE -municode -static -s)
  target_link_libraries(CryptKiller PRIVATE board SDL3::SDL3-static d3d11 dxgi d3dcompiler_47 winmm gdi32 uuid ws2_32)
  # The release: cmake --build build --target release_zip
  set(ZIP ${CMAKE_BINARY_DIR}/CryptKiller-${PROJECT_VERSION}-Windows-x64.zip)
  set(IN_ZIP CryptKiller.exe README.txt LICENSES.txt recomplauncher.json)
  set(S ${CMAKE_SOURCE_DIR})
  add_custom_target(release_zip
    COMMAND ${CMAKE_COMMAND} -E rm -rf release ${ZIP}
    COMMAND ${CMAKE_COMMAND} -E make_directory release
    COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:CryptKiller> ${S}/README.txt ${S}/LICENSES.txt ${S}/recomplauncher.json release
    COMMAND ${CMAKE_COMMAND} -E chdir release ${CMAKE_COMMAND} -E tar cf ${ZIP} --format=zip ${IN_ZIP}
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR} DEPENDS CryptKiller VERBATIM)
else()
  add_executable(headless src/headless.cpp)
  target_link_libraries(headless PRIVATE board m)
endif()
