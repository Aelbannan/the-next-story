cmake_minimum_required(VERSION 3.25)

project(TheNextStory LANGUAGES C CXX)

if (ANDROID)
    include(cmake/Android.cmake)
endif ()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Xcode 16.x (used on GitHub's macos-15 runner) gates std::jthread / std::stop_token
# (needed by extern/aurora/lib/thread.hpp) behind -fexperimental-library.
if (APPLE AND CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang")
    add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-fexperimental-library>)
    add_link_options(-fexperimental-library)
endif ()

# ---------------------------------------------------------------------------
# Version: the file VERSION, unless a release build passes its tag as -DTNS_VERSION=X.Y.Z
# ---------------------------------------------------------------------------
set(TNS_VERSION "" CACHE STRING "Version of this build. Empty: from the file VERSION")
set(TNS_VERSION_STRING "${TNS_VERSION}")
if (TNS_VERSION_STRING STREQUAL "")
    file(READ "${CMAKE_SOURCE_DIR}/VERSION" TNS_VERSION_STRING)
    string(STRIP "${TNS_VERSION_STRING}" TNS_VERSION_STRING)
endif ()
if (NOT TNS_VERSION_STRING MATCHES "^(0|[1-9][0-9]*)\\.(0|[1-9][0-9]*)\\.(0|[1-9][0-9]*)(-[0-9A-Za-z-]+(\\.[0-9A-Za-z-]+)*)?$")
    message(FATAL_ERROR "'${TNS_VERSION_STRING}' is not a version like 1.2.3 or 1.2.3-rc1")
endif ()
set(TNS_VERSION_MAJOR "${CMAKE_MATCH_1}")
set(TNS_VERSION_MINOR "${CMAKE_MATCH_2}")
set(TNS_VERSION_PATCH "${CMAKE_MATCH_3}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/VERSION")

# The commit, which source archives do not have
set(TNS_GIT_HASH "unknown")
find_package(Git QUIET)
if (GIT_FOUND)
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" rev-parse --short=7 HEAD
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
        OUTPUT_VARIABLE _tns_git_hash OUTPUT_STRIP_TRAILING_WHITESPACE
        RESULT_VARIABLE _tns_git_result ERROR_QUIET)
    if (_tns_git_result EQUAL 0)
        set(TNS_GIT_HASH "${_tns_git_hash}")
        # Changes with every commit and checkout, so that the hash does not get old
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" rev-parse --git-path logs/HEAD
            WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
            OUTPUT_VARIABLE _tns_git_log OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
        get_filename_component(_tns_git_log "${_tns_git_log}" ABSOLUTE
            BASE_DIR "${CMAKE_SOURCE_DIR}")
        if (EXISTS "${_tns_git_log}")
            set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_tns_git_log}")
        endif ()
    endif ()
endif ()

set(TNS_GENERATED_DIR "${CMAKE_BINARY_DIR}/generated")
configure_file(cmake/version.h.in "${TNS_GENERATED_DIR}/tns_version.h" @ONLY)
message(STATUS "The Next Story ${TNS_VERSION_STRING} (${TNS_GIT_HASH})")

option(TNS_ENABLE_AURORA "Build with Aurora GX/SDL3 backend" ON)

include(cmake/files.cmake)

# Common interface target for all game & middleware libraries
add_library(tns_common INTERFACE)

target_compile_definitions(tns_common INTERFACE
    NONMATCHING=1
    TARGET_PC=1
)

# libs/PowerPC_EABI_Support/include and its stl/ are the C and C++ library of the Wii compiler. They must stay off
# this list: the native library is used instead, and include/tns_platform has what that lacks.
target_include_directories(tns_common INTERFACE
    ${CMAKE_SOURCE_DIR}/include/tns_platform
    ${CMAKE_SOURCE_DIR}/include
    ${TNS_GENERATED_DIR}
    ${CMAKE_SOURCE_DIR}/libs/nw4r/include
    ${CMAKE_SOURCE_DIR}/libs/RVL_SDK/include
    ${CMAKE_SOURCE_DIR}/libs/boost/include
)

if (WIN32)
    target_compile_definitions(tns_common INTERFACE
        _USE_MATH_DEFINES=1
        NOMINMAX
    )
endif ()

if (MSVC)
    target_compile_options(tns_common INTERFACE
        /utf-8          # the sources have Japanese texts
        /bigobj
        /fp:precise
        /wd4068 # unknown pragma
        /wd4100 # unreferenced formal parameter
        /wd4244 # narrowing conversion
        /wd4267 # size_t conversion
        /wd4996 # deprecated POSIX/CRT names
        # Casts of a pointer to a smaller integer. Clang and GCC refuse them in C++; MSVC would only warn.
        /we4302
        /we4311
    )
    target_compile_options(tns_common INTERFACE
        # Rules of the standard that Clang and GCC enforce, above all for names in templates. They do let a text
        # be a char*, and refuse to call a function of C that is not declared.
        $<$<COMPILE_LANGUAGE:CXX>:/permissive->
        $<$<COMPILE_LANGUAGE:CXX>:/Zc:strictStrings->
        $<$<COMPILE_LANGUAGE:C>:/we4013>
        # Or __cplusplus is 199711L, and lang.h defines the word override away
        $<$<COMPILE_LANGUAGE:CXX>:/Zc:__cplusplus>
        # CMake's /EHsc says that extern "C" functions never throw, but a thread may end that way inside of
        # functions like OSExitThread: the functions that call them would skip their destructors.
        $<$<COMPILE_LANGUAGE:CXX>:/EHs>
        $<$<COMPILE_LANGUAGE:CXX>:/EHc->
    )
else ()
    target_compile_options(tns_common INTERFACE
        -fsigned-char # as on the Wii. ARM Linux and Android have an unsigned one.
        -fno-strict-aliasing
        -fno-delete-null-pointer-checks
        -fwrapv
        -ffp-contract=off
        -Wno-unknown-pragmas
        -Wno-multichar
        -Wno-deprecated-declarations
        -Wno-unused-parameter
        -Wno-unused-variable
        -Wno-unused-function
        -Wno-sign-compare
        -Wno-switch
        $<$<COMPILE_LANGUAGE:CXX>:-Wno-reorder>
        $<$<COMPILE_LANGUAGE:CXX>:-Wno-delete-non-virtual-dtor>
        $<$<COMPILE_LANGUAGE:CXX>:-Wno-invalid-offsetof>
    )
endif ()

# ---------------------------------------------------------------------------
# Subsystem libraries
# ---------------------------------------------------------------------------

add_library(tns_nw4r OBJECT ${TNS_NW4R_SOURCES})
target_link_libraries(tns_nw4r PRIVATE tns_common)

add_library(tns_nw4hbm OBJECT ${TNS_NW4HBM_SOURCES})
target_link_libraries(tns_nw4hbm PRIVATE tns_common)
target_include_directories(tns_nw4hbm PRIVATE
    ${CMAKE_SOURCE_DIR}/libs/RVL_SDK/src/revolution/hbm/include
)

# GameSpy, and DWC, which contains it
set(TNS_GAMESPY_INCLUDE_DIRS
    ${CMAKE_SOURCE_DIR}/libs/gamespy
    ${CMAKE_SOURCE_DIR}/libs/gamespy/common
    ${CMAKE_SOURCE_DIR}/libs/gamespy/common/revolution
    ${CMAKE_SOURCE_DIR}/libs/gamespy/rvl/os
    ${CMAKE_SOURCE_DIR}/libs/gamespy/GP
    ${CMAKE_SOURCE_DIR}/libs/gamespy/gt2
    ${CMAKE_SOURCE_DIR}/libs/gamespy/qr2
    ${CMAKE_SOURCE_DIR}/libs/gamespy/ghttp
    ${CMAKE_SOURCE_DIR}/libs/gamespy/gstats
    ${CMAKE_SOURCE_DIR}/libs/gamespy/serverbrowsing
    ${CMAKE_SOURCE_DIR}/libs/gamespy/natneg
)

add_library(tns_gamespy OBJECT ${TNS_GAMESPY_SOURCES})
target_link_libraries(tns_gamespy PRIVATE tns_common)
target_compile_definitions(tns_gamespy PRIVATE _REVOLUTION=1)
target_include_directories(tns_gamespy PRIVATE ${TNS_GAMESPY_INCLUDE_DIRS})

add_library(tns_atn OBJECT ${TNS_ATN_SOURCES})
target_link_libraries(tns_atn PRIVATE tns_common)

# Not main.cpp: TheNextStory builds it in another way
list(REMOVE_ITEM TNS_GAME_SOURCES src/main.cpp)
add_library(tns_game OBJECT ${TNS_GAME_SOURCES})
target_link_libraries(tns_game PRIVATE tns_common)
add_library(tns_game_main OBJECT src/main.cpp)
target_link_libraries(tns_game_main PRIVATE tns_common)
set_property(SOURCE ${TNS_DWC_SOURCES} APPEND PROPERTY COMPILE_DEFINITIONS _REVOLUTION=1)
set_property(SOURCE ${TNS_DWC_SOURCES} APPEND PROPERTY INCLUDE_DIRECTORIES ${TNS_GAMESPY_INCLUDE_DIRS})

# Aggregate target for Milestone 0 compile verification across all 5 subsystems
add_custom_target(tns_compile_all
    DEPENDS tns_nw4r tns_nw4hbm tns_gamespy tns_atn tns_game tns_game_main
)

# ---------------------------------------------------------------------------
# Platform shims (Milestone 2: headless runtime + boot executable)
# ---------------------------------------------------------------------------
set(TNS_PLATFORM_COMMON_SOURCES
    src/tns/os/alarm.cpp
    src/tns/os/arena.cpp
    src/tns/os/cache.cpp
    src/tns/os/font.cpp
    src/tns/os/globals.cpp
    src/tns/os/interrupt.cpp
    src/tns/os/memory_writes.cpp
    src/tns/os/message.cpp
    src/tns/os/mutex.cpp
    src/tns/os/report.cpp
    src/tns/os/system.cpp
    src/tns/os/thread.cpp
    src/tns/os/time.cpp
    src/tns/mem/allocator.cpp
    src/tns/mem/exp_heap.cpp
    src/tns/mem/frame_heap.cpp
    src/tns/mem/heap_common.cpp
    src/tns/mtx/mtx.cpp
    src/tns/mtx/vec_quat.cpp
    src/tns/config/config.cpp
    src/tns/config/graphics_presets.cpp
    src/tns/fs/arc.cpp
    src/tns/fs/disc_nod.cpp
    src/tns/fs/dvd.cpp
    src/tns/fs/nand.cpp
    src/tns/net/host_socket.cpp
    src/tns/net/net_dwc.cpp
    src/tns/net/protocol.cpp
    src/tns/net/reliable_channel.cpp
    src/tns/net/secure_random.cpp
    src/tns/net/session.cpp
    src/tns/net/udp_socket.cpp
    src/tns/net/wfc.cpp
    src/tns/save/save_format.cpp
    src/tns/sys/cx.cpp
    src/tns/sys/enc.cpp
    src/tns/sys/hbm.cpp
    src/tns/sys/ipc_so.cpp
    src/tns/sys/nwc24.cpp
    src/tns/sys/sc.cpp
    src/tns/sys/thp.cpp
    src/tns/sys/tpl.cpp
)

# src/tns/net/host_socket.cpp, udp_socket.cpp and secure_random.cpp
set(TNS_PLATFORM_LIBRARIES Threads::Threads)
if (WIN32)
    list(APPEND TNS_PLATFORM_LIBRARIES bcrypt ws2_32)
endif ()

# What the graphics backends share
set(TNS_GFX_COMMON_SOURCES
    src/tns/gfx_common/button_glyphs.cpp
    src/tns/gfx_common/gx_fifo.cpp
    src/tns/gfx_common/gx_render_modes.cpp
    src/tns/gfx_common/gx_tex_obj.cpp
    src/tns/gfx_common/vi_settings.cpp
)

# What the input backends share
set(TNS_INPUT_COMMON_SOURCES
    src/tns/input_common/input_script.cpp
    src/tns/input_common/remote_common.cpp
)

# The software AX. output_null.cpp or output_sdl3.cpp plays what it mixes. The effects and the encoder for the
# speaker of the Wii Remote are plain C of the SDK, which runs unchanged.
set(TNS_AUDIO_COMMON_SOURCES
    src/tns/audio/ai_dsp.cpp
    src/tns/audio/ax_driver.cpp
    src/tns/audio/ax_mixer.cpp
    src/tns/audio/ax_voice.cpp
    src/tns/audio/axfx_extra.cpp
    libs/RVL_SDK/src/revolution/axfx/AXFXChorusExp.c
    libs/RVL_SDK/src/revolution/axfx/AXFXChorusExpDpl2.c
    libs/RVL_SDK/src/revolution/axfx/AXFXDelayExp.c
    libs/RVL_SDK/src/revolution/axfx/AXFXDelayExpDpl2.c
    libs/RVL_SDK/src/revolution/axfx/AXFXLfoTable.c
    libs/RVL_SDK/src/revolution/axfx/AXFXReverbHi.c
    libs/RVL_SDK/src/revolution/axfx/AXFXReverbHiExp.c
    libs/RVL_SDK/src/revolution/axfx/AXFXReverbStdExp.c
    libs/RVL_SDK/src/revolution/axfx/AXFXReverbStdExpDpl2.c
    libs/RVL_SDK/src/revolution/axfx/AXFXSrcCoef.c
    libs/RVL_SDK/src/revolution/wenc/wenc.c
)

set(TNS_HEADLESS_BACKEND_SOURCES
    ${TNS_GFX_COMMON_SOURCES}
    ${TNS_INPUT_COMMON_SOURCES}
    ${TNS_AUDIO_COMMON_SOURCES}
    src/tns/audio/output_null.cpp
    src/tns/gfx_headless/gx_headless.cpp
    src/tns/gfx_headless/vi_headless.cpp
    src/tns/input_headless/pad_headless.cpp
)

find_package(Threads REQUIRED)

add_executable(TheNextStory_headless
    $<TARGET_OBJECTS:tns_game>
    $<TARGET_OBJECTS:tns_game_main>
    $<TARGET_OBJECTS:tns_atn>
    $<TARGET_OBJECTS:tns_nw4r>
    $<TARGET_OBJECTS:tns_nw4hbm>
    $<TARGET_OBJECTS:tns_gamespy>
    ${TNS_PLATFORM_COMMON_SOURCES}
    ${TNS_HEADLESS_BACKEND_SOURCES}
)
target_link_libraries(TheNextStory_headless PRIVATE tns_common ${TNS_PLATFORM_LIBRARIES})

# Tests of the platform code, against the classes of the game: cmake --build <dir> --target tns_tests, then run it or
# ctest. They need no disc.
enable_testing()
add_executable(tns_tests EXCLUDE_FROM_ALL
    tests/main.cpp
    tests/button_glyphs_test.cpp
    tests/config_test.cpp
    tests/coop_test.cpp
    tests/draw_distance_test.cpp
    tests/effect_locator_test.cpp
    tests/frame_rate_test.cpp
    tests/graphics_presets_test.cpp
    tests/hud_scale_test.cpp
    tests/net_test.cpp
    tests/normalized_view_test.cpp
    tests/recording_timeline_test.cpp
    tests/resolution_scale_test.cpp
    tests/save_format_test.cpp
    tests/thp_test.cpp
    tests/update_checker_test.cpp
    tests/wfc_test.cpp
    tests/wire_test.cpp
    src/tns/update/update_checker.cpp
    $<TARGET_OBJECTS:tns_game>
    $<TARGET_OBJECTS:tns_atn>
    $<TARGET_OBJECTS:tns_nw4r>
    $<TARGET_OBJECTS:tns_nw4hbm>
    $<TARGET_OBJECTS:tns_gamespy>
    ${TNS_PLATFORM_COMMON_SOURCES}
    ${TNS_HEADLESS_BACKEND_SOURCES}
)
target_link_libraries(tns_tests PRIVATE tns_common ${TNS_PLATFORM_LIBRARIES} $<$<PLATFORM_ID:Windows>:winhttp>)
add_test(NAME tns_tests COMMAND tns_tests)

# ---------------------------------------------------------------------------
# Aurora (GX / WebGPU / SDL3 / DVD / WPAD / KPAD) and the windowed game
# ---------------------------------------------------------------------------
if (TNS_ENABLE_AURORA)
    if (NOT EXISTS "${CMAKE_SOURCE_DIR}/extern/aurora/CMakeLists.txt")
        message(FATAL_ERROR "extern/aurora is empty. Run: git submodule update --init --recursive")
    endif ()
    set(AURORA_RVL ON CACHE BOOL "" FORCE)
    set(AURORA_ENABLE_GX ON CACHE BOOL "" FORCE)
    set(AURORA_ENABLE_DVD ON CACHE BOOL "" FORCE)
    set(AURORA_ENABLE_CARD OFF CACHE BOOL "" FORCE)
    set(AURORA_ENABLE_THP OFF CACHE BOOL "" FORCE)
    set(AURORA_ENABLE_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(AURORA_ENABLE_TESTS OFF CACHE BOOL "" FORCE)
    add_subdirectory(extern/aurora EXCLUDE_FROM_ALL)

    # The font of the settings window
    set(TNS_UI_FONT_FILE ${CMAKE_SOURCE_DIR}/assets/fonts/texgyreheros-regular.otf)
    set(TNS_UI_FONT_SOURCE ${TNS_GENERATED_DIR}/ui_font_data.cpp)
    add_custom_command(
        OUTPUT ${TNS_UI_FONT_SOURCE}
        COMMAND ${CMAKE_COMMAND}
            "-DFONT_FILE=${TNS_UI_FONT_FILE}"
            -DHEADER=ui_font.hpp
            "-DOUTPUT=${TNS_UI_FONT_SOURCE}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed_ui_font.cmake"
        DEPENDS
            "${TNS_UI_FONT_FILE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed_ui_font.cmake"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/tns/ui/ui_font.hpp"
        VERBATIM)

    # The video encoder of the system (src/tns/recording/encoder.hpp)
    if (WIN32)
        set(TNS_VIDEO_ENCODER src/tns/recording/encoder_win32.cpp)
    elseif (APPLE)
        # Also OBJC, or CMake compiles the .m files of SDL as Objective-C++
        enable_language(OBJC)
        enable_language(OBJCXX)
        set(TNS_VIDEO_ENCODER src/tns/recording/encoder_apple.mm)
        set_source_files_properties(${TNS_VIDEO_ENCODER} PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    else ()
        set(TNS_VIDEO_ENCODER src/tns/recording/encoder_none.cpp)
    endif ()

    # The only sources that see Aurora's headers. Those declare the same names as
    # libs/RVL_SDK, down to file names that differ only in case, so the two sets
    # of include directories must not meet in one target.
    add_library(tns_aurora_host OBJECT
        src/tns/main_aurora.cpp
        src/tns/audio/output_sdl3.cpp
        src/tns/gfx_aurora/ambient_occlusion.cpp
        src/tns/gfx_aurora/aurora_host.cpp
        src/tns/gfx_aurora/button_prompts.cpp
        src/tns/gfx_aurora/fxaa.cpp
        src/tns/gfx_aurora/input_aurora.cpp
        src/tns/gfx_aurora/picture_finish.cpp
        src/tns/gfx_aurora/screenshot.cpp
        src/tns/gfx_aurora/smaa.cpp
        src/tns/gfx_aurora/video_capture.cpp
        src/tns/recording/recorder.cpp
        ${TNS_VIDEO_ENCODER}
        $<$<BOOL:${WIN32}>:src/tns/gfx_aurora/timer_win32.cpp>
        src/tns/test_rpc/test_rpc.cpp
        src/tns/ui/tns_ui.cpp
        src/tns/update/update_checker.cpp
        ${TNS_UI_FONT_SOURCE}
    )
    target_compile_definitions(tns_aurora_host PUBLIC TNS_HAS_TEST_RPC=1)
    target_include_directories(tns_aurora_host PRIVATE
        ${TNS_GENERATED_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/src/tns/ui # for the source file of the font
    )
    if (WIN32)
        target_link_libraries(tns_aurora_host PRIVATE
            ws2_32 # test_rpc.cpp
            winhttp # update_checker.cpp
            mfplat mfreadwrite mfuuid ole32 # encoder_win32.cpp
        )
        if (MSVC)
            # The "N" editions of Windows lack them, and the game has to start there too
            target_link_libraries(tns_aurora_host PRIVATE delayimp)
            target_link_options(tns_aurora_host INTERFACE /DELAYLOAD:mfplat.dll /DELAYLOAD:mfreadwrite.dll)
        endif ()
    elseif (APPLE)
        target_link_libraries(tns_aurora_host PRIVATE
            "-framework AVFoundation" "-framework CoreMedia" "-framework CoreVideo" "-framework Foundation")
    endif ()
    set_target_properties(tns_aurora_host PROPERTIES
        CXX_STANDARD 20
        OBJCXX_STANDARD 20 # encoder_apple.mm
        OBJCXX_STANDARD_REQUIRED ON
    )
    # Not aurora::os, aurora::dvd and aurora::mtx: src/tns has its own
    target_link_libraries(tns_aurora_host PRIVATE
        aurora::main
        aurora::kpad
        aurora::wpad
        aurora::pad
        aurora::gx
        aurora::vi
        aurora::core
    )

    # The windowed game. It has its own build of the game's main().
    set(TNS_WINDOWED_SOURCES
        $<TARGET_OBJECTS:tns_game>
        src/main.cpp
        $<TARGET_OBJECTS:tns_atn>
        $<TARGET_OBJECTS:tns_nw4r>
        $<TARGET_OBJECTS:tns_nw4hbm>
        $<TARGET_OBJECTS:tns_gamespy>
        ${TNS_PLATFORM_COMMON_SOURCES}
        ${TNS_GFX_COMMON_SOURCES}
        ${TNS_INPUT_COMMON_SOURCES}
        ${TNS_AUDIO_COMMON_SOURCES}
        src/tns/gfx_aurora/aurora_abi_rvl.cpp
        src/tns/gfx_aurora/gx_aurora_bridge.cpp
        src/tns/gfx_aurora/kpad_aurora_bridge.cpp
        src/tns/gfx_aurora/vi_aurora.cpp
        src/tns/test_rpc/game_commands.cpp
    )
    if (ANDROID)
        # The activity of SDL loads libmain.so
        add_library(TheNextStory SHARED ${TNS_WINDOWED_SOURCES})
        set_target_properties(TheNextStory PROPERTIES OUTPUT_NAME main)
        target_link_options(TheNextStory PRIVATE
            # Only Java refers to this function, so the linker would leave it out of the library
            "-Wl,-u,SDL_main"
            # Or a missing symbol is only noticed on the device
            "-Wl,--no-undefined"
        )
        target_link_libraries(TheNextStory PRIVATE android log)
        set_target_properties(TheNextStory_headless PROPERTIES EXCLUDE_FROM_ALL ON)
    else ()
        add_executable(TheNextStory ${TNS_WINDOWED_SOURCES})
    endif ()
    target_compile_definitions(TheNextStory PRIVATE TNS_USE_AURORA_MAIN=1)
    target_link_libraries(TheNextStory PRIVATE tns_common tns_aurora_host ${TNS_PLATFORM_LIBRARIES})

    # nod reads disc images (src/tns/fs/disc_nod.cpp). Aurora finds the prebuilt package in its own
    # directory scope, where the imported target stays: find it again for this one.
    if (NOT TARGET nod::nod)
        set(_tns_saved_bsl "${BUILD_SHARED_LIBS}")
        if (AURORA_NOD_LINKAGE STREQUAL "static")
            set(BUILD_SHARED_LIBS OFF)
        else ()
            set(BUILD_SHARED_LIBS ON)
        endif ()
        find_package(nod CONFIG QUIET)
        set(BUILD_SHARED_LIBS "${_tns_saved_bsl}")
        unset(_tns_saved_bsl)
    endif ()
    if (TARGET nod::nod)
        foreach (_tns_target IN ITEMS TheNextStory TheNextStory_headless tns_tests)
            target_compile_definitions(${_tns_target} PRIVATE TNS_HAS_NOD=1)
            target_link_libraries(${_tns_target} PRIVATE nod::nod)
        endforeach ()
        # nod.dll next to both executables. One target copies it, before either is linked, so that
        # their builds do not write the file at the same time. The folder may not exist yet: with a
        # generator for several configurations it is only made by the first link.
        if (WIN32 AND TARGET nod::nod_shared AND NOT AURORA_NOD_LINKAGE STREQUAL "static")
            add_custom_target(tns_nod_runtime
                COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:TheNextStory>
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    $<TARGET_FILE:nod::nod_shared> $<TARGET_FILE_DIR:TheNextStory>
                VERBATIM)
            add_dependencies(TheNextStory tns_nod_runtime)
            add_dependencies(TheNextStory_headless tns_nod_runtime)
            add_dependencies(tns_tests tns_nod_runtime)
        endif ()
    else ()
        message(WARNING "nod not found: TheNextStory will not read disc images")
    endif ()

    # SDL3, Dawn, nod and what Dawn loads by itself, next to the executable
    include(extern/aurora/cmake/AuroraCopyRuntimeDLLs.cmake)
    aurora_copy_runtime_dlls(TheNextStory)
endif ()
