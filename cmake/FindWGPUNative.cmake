# Find or download prebuilt wgpu-native (WebGPU C API -> Metal / D3D12 / Vulkan).
#
# Sets:
#   WGPUNative_FOUND
#   WGPUNative::wgpu_native  (IMPORTED SHARED target)
#   WGPU_NATIVE_RUNTIME_LIB  (path to .so / .dylib / .dll to stage & install)

set(WGPU_NATIVE_VERSION "v29.0.1.1" CACHE STRING "wgpu-native release tag")

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64")
        set(_wgpu_archive "wgpu-linux-aarch64-release.zip")
    else()
        set(_wgpu_archive "wgpu-linux-x86_64-release.zip")
    endif()
    set(_wgpu_lib_name "libwgpu_native.so")
    set(_wgpu_implib_name "")
elseif(APPLE)
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "arm64|aarch64")
        set(_wgpu_archive "wgpu-macos-aarch64-release.zip")
    else()
        set(_wgpu_archive "wgpu-macos-x86_64-release.zip")
    endif()
    set(_wgpu_lib_name "libwgpu_native.dylib")
    set(_wgpu_implib_name "")
elseif(WIN32)
    if(MINGW)
        set(_wgpu_archive "wgpu-windows-x86_64-gnu-release.zip")
        set(_wgpu_implib_name "libwgpu_native.dll.a")
    elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "ARM64|aarch64")
        set(_wgpu_archive "wgpu-windows-aarch64-msvc-release.zip")
        set(_wgpu_implib_name "wgpu_native.dll.lib")
    else()
        set(_wgpu_archive "wgpu-windows-x86_64-msvc-release.zip")
        set(_wgpu_implib_name "wgpu_native.dll.lib")
    endif()
    set(_wgpu_lib_name "wgpu_native.dll")
else()
    message(STATUS "WGPUNative: unsupported platform ${CMAKE_SYSTEM_NAME}/${CMAKE_SYSTEM_PROCESSOR}")
    set(WGPUNative_FOUND FALSE)
    return()
endif()

# Locate an existing unpacked directory via WGPU_NATIVE_ROOT or environment variable.
set(_wgpu_root "")
if(DEFINED WGPU_NATIVE_ROOT AND EXISTS "${WGPU_NATIVE_ROOT}/include/webgpu/webgpu.h")
    set(_wgpu_root "${WGPU_NATIVE_ROOT}")
elseif(DEFINED ENV{WGPU_NATIVE_ROOT} AND EXISTS "$ENV{WGPU_NATIVE_ROOT}/include/webgpu/webgpu.h")
    set(_wgpu_root "$ENV{WGPU_NATIVE_ROOT}")
else()
    set(_wgpu_root "${CMAKE_BINARY_DIR}/_deps/wgpu-native-${WGPU_NATIVE_VERSION}")
    if(NOT EXISTS "${_wgpu_root}/include/webgpu/webgpu.h" OR NOT EXISTS "${_wgpu_root}/lib/${_wgpu_lib_name}")
        set(_wgpu_zip "${CMAKE_BINARY_DIR}/_deps/${_wgpu_archive}")
        set(_wgpu_url "https://github.com/gfx-rs/wgpu-native/releases/download/${WGPU_NATIVE_VERSION}/${_wgpu_archive}")
        message(STATUS "Downloading wgpu-native (${WGPU_NATIVE_VERSION}): ${_wgpu_url}")
        file(MAKE_DIRECTORY "${_wgpu_root}")
        file(DOWNLOAD "${_wgpu_url}" "${_wgpu_zip}"
            SHOW_PROGRESS
            STATUS _dl_status
            TLS_VERIFY ON
        )
        list(GET _dl_status 0 _dl_code)
        if(NOT _dl_code EQUAL 0)
            list(GET _dl_status 1 _dl_msg)
            message(WARNING "WGPUNative: failed to download ${_wgpu_url}: ${_dl_msg}")
            set(WGPUNative_FOUND FALSE)
            return()
        endif()
        file(ARCHIVE_EXTRACT INPUT "${_wgpu_zip}" DESTINATION "${_wgpu_root}")
    endif()
endif()

set(_wgpu_include_dir "${_wgpu_root}/include")
set(_wgpu_src_runtime "${_wgpu_root}/lib/${_wgpu_lib_name}")

if(NOT EXISTS "${_wgpu_include_dir}/webgpu/webgpu.h" OR NOT EXISTS "${_wgpu_src_runtime}")
    message(WARNING "WGPUNative: incomplete installation at ${_wgpu_root}")
    set(WGPUNative_FOUND FALSE)
    return()
endif()

# Stage runtime library directly into the build output tree so CTest / binaries find it immediately.
if(WIN32)
    set(_wgpu_staged_runtime "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/${_wgpu_lib_name}")
    file(MAKE_DIRECTORY "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
    file(COPY_FILE "${_wgpu_src_runtime}" "${_wgpu_staged_runtime}" ONLY_IF_DIFFERENT)
    if(DEFINED SYNFIG_BUILD_ROOT)
        file(MAKE_DIRECTORY "${SYNFIG_BUILD_ROOT}/test")
        file(COPY_FILE "${_wgpu_src_runtime}" "${SYNFIG_BUILD_ROOT}/test/${_wgpu_lib_name}" ONLY_IF_DIFFERENT)
    endif()
    set(_wgpu_implib "${_wgpu_root}/lib/${_wgpu_implib_name}")
else()
    set(_wgpu_staged_runtime "${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/${_wgpu_lib_name}")
    file(MAKE_DIRECTORY "${CMAKE_LIBRARY_OUTPUT_DIRECTORY}")
    file(COPY_FILE "${_wgpu_src_runtime}" "${_wgpu_staged_runtime}" ONLY_IF_DIFFERENT)
endif()

if(NOT TARGET WGPUNative::wgpu_native)
    add_library(WGPUNative::wgpu_native SHARED IMPORTED GLOBAL)
    set_target_properties(WGPUNative::wgpu_native PROPERTIES
        INTERFACE_INCLUDE_DIRECTORIES "${_wgpu_include_dir}"
        IMPORTED_LOCATION "${_wgpu_staged_runtime}"
    )
    if(WIN32)
        set_target_properties(WGPUNative::wgpu_native PROPERTIES
            IMPORTED_IMPLIB "${_wgpu_implib}"
        )
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        # Upstream prebuilt libwgpu_native.so omits DT_SONAME; IMPORTED_NO_SONAME
        # ensures the linker records clean DT_NEEDED=libwgpu_native.so via -L/-l.
        set_target_properties(WGPUNative::wgpu_native PROPERTIES
            IMPORTED_NO_SONAME TRUE
        )
    endif()
endif()

set(WGPU_NATIVE_RUNTIME_LIB "${_wgpu_staged_runtime}" CACHE INTERNAL "Staged wgpu-native runtime library")
set(WGPUNative_FOUND TRUE)
message(STATUS "Found WGPUNative (${WGPU_NATIVE_VERSION}): ${_wgpu_staged_runtime}")
