# Builds rust/tta_core (the CHIMERA engine and the angels) with cargo and exposes it as the
# imported static library `tta_core`. macOS builds every architecture in
# CMAKE_OSX_ARCHITECTURES and merges them with lipo.

find_program(CARGO_EXECUTABLE cargo HINTS "$ENV{HOME}/.cargo/bin" "$ENV{USERPROFILE}/.cargo/bin" REQUIRED)

set(TTA_RUST_DIR "${CMAKE_CURRENT_SOURCE_DIR}/rust/tta_core")
set(TTA_CARGO_TARGET_DIR "${CMAKE_BINARY_DIR}/cargo")
file(GLOB_RECURSE TTA_RUST_SOURCES CONFIGURE_DEPENDS "${TTA_RUST_DIR}/src/*.rs" "${TTA_RUST_DIR}/Cargo.toml")

if(WIN32)
    set(TTA_RUST_LIBNAME "tta_core.lib")
else()
    set(TTA_RUST_LIBNAME "libtta_core.a")
endif()

set(TTA_RUST_TRIPLES)
if(APPLE)
    set(_archs ${CMAKE_OSX_ARCHITECTURES})
    if(NOT _archs)
        set(_archs ${CMAKE_HOST_SYSTEM_PROCESSOR})
    endif()
    foreach(_a IN LISTS _archs)
        if(_a STREQUAL "arm64" OR _a STREQUAL "aarch64")
            list(APPEND TTA_RUST_TRIPLES aarch64-apple-darwin)
        else()
            list(APPEND TTA_RUST_TRIPLES x86_64-apple-darwin)
        endif()
    endforeach()
endif()

set(TTA_RUST_LIB "${TTA_CARGO_TARGET_DIR}/tta_core_merged/${TTA_RUST_LIBNAME}")
set(_cmds)
set(_libs)
if(TTA_RUST_TRIPLES)
    foreach(_t IN LISTS TTA_RUST_TRIPLES)
        list(APPEND _cmds COMMAND ${CMAKE_COMMAND} -E env MACOSX_DEPLOYMENT_TARGET=${CMAKE_OSX_DEPLOYMENT_TARGET}
            ${CARGO_EXECUTABLE} build --release --manifest-path "${TTA_RUST_DIR}/Cargo.toml" --target-dir "${TTA_CARGO_TARGET_DIR}" --target ${_t})
        list(APPEND _libs "${TTA_CARGO_TARGET_DIR}/${_t}/release/${TTA_RUST_LIBNAME}")
    endforeach()
    list(LENGTH _libs _n)
    if(_n GREATER 1)
        list(APPEND _cmds COMMAND lipo -create ${_libs} -output "${TTA_RUST_LIB}")
    else()
        list(APPEND _cmds COMMAND ${CMAKE_COMMAND} -E copy ${_libs} "${TTA_RUST_LIB}")
    endif()
else()
    list(APPEND _cmds COMMAND ${CARGO_EXECUTABLE} build --release --manifest-path "${TTA_RUST_DIR}/Cargo.toml" --target-dir "${TTA_CARGO_TARGET_DIR}")
    list(APPEND _cmds COMMAND ${CMAKE_COMMAND} -E copy "${TTA_CARGO_TARGET_DIR}/release/${TTA_RUST_LIBNAME}" "${TTA_RUST_LIB}")
endif()

add_custom_command(OUTPUT "${TTA_RUST_LIB}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${TTA_CARGO_TARGET_DIR}/tta_core_merged"
    ${_cmds}
    DEPENDS ${TTA_RUST_SOURCES}
    WORKING_DIRECTORY "${TTA_RUST_DIR}"
    COMMENT "Building the CHIMERA core (cargo)"
    USES_TERMINAL
    VERBATIM)
add_custom_target(tta_core_build DEPENDS "${TTA_RUST_LIB}")

add_library(tta_core STATIC IMPORTED GLOBAL)
set_target_properties(tta_core PROPERTIES
    IMPORTED_LOCATION "${TTA_RUST_LIB}"
    INTERFACE_INCLUDE_DIRECTORIES "${TTA_RUST_DIR}/include")
add_dependencies(tta_core tta_core_build)

if(WIN32)
    set_property(TARGET tta_core PROPERTY INTERFACE_LINK_LIBRARIES ws2_32 userenv bcrypt ntdll synchronization advapi32 kernel32)
elseif(APPLE)
    set_property(TARGET tta_core PROPERTY INTERFACE_LINK_LIBRARIES "-framework CoreFoundation" "-framework Security")
else()
    set_property(TARGET tta_core PROPERTY INTERFACE_LINK_LIBRARIES pthread dl m)
endif()
