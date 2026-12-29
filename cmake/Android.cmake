# Android (arm64-v8a, Vulkan 1.1+). CMakeLists.txt includes this before extern/aurora is added.

if (NOT ANDROID)
    return()
endif ()
include_guard(GLOBAL)

if (NOT ANDROID_ABI STREQUAL "arm64-v8a")
    message(FATAL_ERROR "The Next Story supports only arm64-v8a on Android, not '${ANDROID_ABI}'")
endif ()

set(TNS_ANDROID_MIN_API 28) # the first with Vulkan 1.1
if (ANDROID_PLATFORM_LEVEL LESS TNS_ANDROID_MIN_API)
    message(FATAL_ERROR "The Next Story needs ANDROID_PLATFORM=android-${TNS_ANDROID_MIN_API} or later")
endif ()

if (ANDROID_NDK_MAJOR LESS 29)
    message(FATAL_ERROR "Aurora needs the std::jthread of NDK r29 or later, not r${ANDROID_NDK_MAJOR}")
endif ()

# The object libraries end up in a shared library
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# The NDK makes an error of printf(text), which the game does
add_compile_options(-Wno-error=format-security)

# Android 15 devices can have 16 KB pages
add_link_options("-Wl,-z,max-page-size=16384")

# ---------------------------------------------------------------------------
# Aurora
# ---------------------------------------------------------------------------
set(AURORA_SDL3_PROVIDER vendor CACHE STRING "Aurora supports no other on Android")
set(AURORA_SDL3_LINKAGE static CACHE STRING "libmain.so contains SDL")
set(AURORA_DAWN_LINKAGE static CACHE STRING "libmain.so contains Dawn")
set(AURORA_NOD_LINKAGE static CACHE STRING "libmain.so contains nod")

# Vulkan only. Aurora caches these as ON for Android; normal variables hide its cache entries.
set(DAWN_ENABLE_OPENGLES OFF)
set(DAWN_ENABLE_DESKTOP_GL OFF)

# There is no prebuilt nod for Android: Corrosion builds it with this Rust target
set(Rust_CARGO_TARGET aarch64-linux-android CACHE STRING "Rust target triple")

# These would find the libraries of the build machine
set(CMAKE_DISABLE_FIND_PACKAGE_PkgConfig ON)
set(CMAKE_DISABLE_FIND_PACKAGE_zstd ON)
set(FT_DISABLE_BZIP2 ON CACHE BOOL "") # Freetype looks for it with pkg-config in its own way

# ---------------------------------------------------------------------------
# Java
# ---------------------------------------------------------------------------

# SDL's activity compares its version with the library's when it starts. Runs at the end of
# CMakeLists.txt, when Aurora has fetched SDL.
function(_tns_android_check_sdl_java)
    if (NOT AURORA_SDL3_JAVA_SOURCE_DIR)
        return() # TNS_ENABLE_AURORA is off
    endif ()
    set(_ours "${CMAKE_SOURCE_DIR}/platforms/android/app/src/main/java/org/libsdl/app")
    file(GLOB _files RELATIVE "${AURORA_SDL3_JAVA_SOURCE_DIR}/org/libsdl/app"
        "${AURORA_SDL3_JAVA_SOURCE_DIR}/org/libsdl/app/*.java")
    foreach (_file IN LISTS _files)
        execute_process(
            COMMAND ${CMAKE_COMMAND} -E compare_files --ignore-eol
                "${AURORA_SDL3_JAVA_SOURCE_DIR}/org/libsdl/app/${_file}" "${_ours}/${_file}"
            RESULT_VARIABLE _differs
            OUTPUT_QUIET ERROR_QUIET)
        if (_differs)
            message(WARNING "${_ours}/${_file} is not from the SDL release that Aurora uses. "
                "Run platforms/android/scripts/sync-sdl-java.sh.")
            return()
        endif ()
    endforeach ()
endfunction()

cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL _tns_android_check_sdl_java)
