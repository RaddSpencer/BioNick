cmake_minimum_required(VERSION 3.20)
project(bcr1_host CXX)
set(CMAKE_CXX_STANDARD 20)

# the recompiled game code, compiled straight into the exe so the import
# stubs below can override the weak thunk functions
file(GLOB PPC_SRC CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../ppc/*.cpp")

# Recomp Achievements (https://github.com/elripalda/RecompAchievements, commit 3b95f14, unmodified): achievements through RecompLauncher
# (achievements.cpp). C sources built with the C++ compiler driver, so the project needs no C language.
set(RLACH_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../thirdparty/recompachievements)
file(GLOB RLACH_SRC CONFIGURE_DEPENDS ${RLACH_DIR}/src/*.c ${RLACH_DIR}/cjson/*.c ${RLACH_DIR}/rcheevos/src/runtime/*.c ${RLACH_DIR}/rcheevos/src/util/*.c)
set_source_files_properties(${RLACH_SRC} PROPERTIES LANGUAGE CXX COMPILE_OPTIONS "/TC;/O2;/w;/I${RLACH_DIR}/include;/I${RLACH_DIR}/cjson;/I${RLACH_DIR}/rcheevos/include;/I${RLACH_DIR}/rcheevos/src;/I${RLACH_DIR}/rcheevos/src/runtime;/I${RLACH_DIR}/rcheevos/src/util" COMPILE_DEFINITIONS "_CRT_SECURE_NO_WARNINGS;RC_DISABLE_LUA")
set_source_files_properties(achievements.cpp PROPERTIES COMPILE_OPTIONS "/I${RLACH_DIR}/include")

add_executable(bcr1 main.cpp achievements.cpp extract.cpp firstrun.cpp imports.cpp kstring.cpp xma.cpp bundle_overlay.cpp dinput_pads.cpp hooks.cpp tu1.cpp swing.cpp gpu.cpp shaderpack.cpp settings.cpp upgradecycle.cpp kbm.cpp audio.cpp generated/import_stubs.cpp version.rc app.manifest ${RLACH_SRC} ${PPC_SRC})
set_source_files_properties(version.rc PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/version.h;${CMAKE_CURRENT_SOURCE_DIR}/app.ico")
set_source_files_properties(gpu.cpp shaderpack.cpp PROPERTIES COMPILE_OPTIONS "/O2")   # the renderer decodes textures and copies vertices
target_link_libraries(bcr1 PRIVATE d3d11 dxgi d3dcompiler user32 gdi32 ole32 windowscodecs comdlg32 shell32)
target_link_options(bcr1 PRIVATE /MAP:bcr1.map)
target_include_directories(bcr1 PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../ppc
    ${CMAKE_CURRENT_SOURCE_DIR}/generated
    C:/dev/XenonRecomp/thirdparty/simde)
set(BCR1_GUEST_OPT "/O2" CACHE STRING "Optimisation flag for the recompiled game code: /O2 (fastest), /Os or /O1 (smaller).")
option(BCR1_OPTIMIZE_GUEST "Optimise the recompiled game code." ON)
if(BCR1_OPTIMIZE_GUEST)
    # Guest memory is shared between threads and read through byte-swapping macros, so keep aliasing rules off.
    target_compile_options(bcr1 PRIVATE ${BCR1_GUEST_OPT} /w -msse4.1 /clang:-fno-strict-aliasing)
else()
    target_compile_options(bcr1 PRIVATE /Od /w -msse4.1)
endif()
# first-time setup tool: unpacks the game from its content package (also built into bcr1.exe as --extract)
add_executable(bcr1_extract extract.cpp)
target_compile_definitions(bcr1_extract PRIVATE BCR1_EXTRACT_MAIN)
target_compile_options(bcr1_extract PRIVATE /O2)
option(BCR1_STATIC_CRT "Link the C/C++ runtime statically, so a release needs no Visual C++ redistributable." OFF)
if(BCR1_STATIC_CRT)
    set_property(TARGET bcr1 bcr1_extract PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")
endif()

# FFmpeg (LGPL, shared): the XMA decoder (xma.cpp). thirdpartyfmpeg holds the BtbN "lgpl-shared" Windows build's headers, import libraries and
# the three DLLs used (copied from the Asura project); the DLLs go next to the exe.
set(FFMPEG_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../thirdparty/ffmpeg)
target_include_directories(bcr1 PRIVATE ${FFMPEG_DIR}/include)
target_link_directories(bcr1 PRIVATE ${FFMPEG_DIR}/lib)
file(GLOB FFMPEG_DLLS ${FFMPEG_DIR}/bin/avcodec-*.dll ${FFMPEG_DIR}/bin/avutil-*.dll ${FFMPEG_DIR}/bin/swresample-*.dll)
add_custom_command(TARGET bcr1 POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different ${FFMPEG_DLLS} $<TARGET_FILE_DIR:bcr1>)

# Controllers that aren't XInput go through DirectInput 8 (dinput_pads.cpp), which is part of Windows: nothing to ship.
