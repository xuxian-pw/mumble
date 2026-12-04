# Copyright The Mumble Developers. All rights reserved.
# Use of this source code is governed by a BSD-style license
# that can be found in the LICENSE file at the root of the
# Mumble source tree or at <https://www.mumble.info/LICENSE>.

# Builds the Rust wrapper around DeepFilterNet (3rdparty/mumble-dfn) with cargo and provides it as the
# imported static library target "mumble_dfn".
# cargo downloads the crates listed in 3rdparty/mumble-dfn/Cargo.lock, so the first build needs network access.

if(TARGET mumble_dfn)
	return()
endif()

find_program(CARGO_EXECUTABLE cargo
	HINTS "$ENV{CARGO_HOME}/bin" "$ENV{HOME}/.cargo/bin" "$ENV{USERPROFILE}/.cargo/bin"
)
if(NOT CARGO_EXECUTABLE)
	message(FATAL_ERROR "deepfilternet: cargo not found. Install Rust (https://rustup.rs) or set CARGO_EXECUTABLE.")
endif()

set(MUMBLE_DFN_SOURCE_DIR "${3RDPARTY_DIR}/mumble-dfn")
set(MUMBLE_DFN_TARGET_DIR "${CMAKE_BINARY_DIR}/mumble-dfn")

if(MSVC)
	set(MUMBLE_DFN_LIBRARY "${MUMBLE_DFN_TARGET_DIR}/release/mumble_dfn.lib")
else()
	set(MUMBLE_DFN_LIBRARY "${MUMBLE_DFN_TARGET_DIR}/release/libmumble_dfn.a")
endif()

# Always invoke cargo: it tracks the Rust sources (including the DeepFilterNet submodule) itself and is a
# quick no-op when nothing changed.
add_custom_target(mumble_dfn_build
	COMMAND "${CARGO_EXECUTABLE}" build --release --locked
		--manifest-path "${MUMBLE_DFN_SOURCE_DIR}/Cargo.toml"
		--target-dir "${MUMBLE_DFN_TARGET_DIR}"
	BYPRODUCTS "${MUMBLE_DFN_LIBRARY}"
	WORKING_DIRECTORY "${MUMBLE_DFN_SOURCE_DIR}"
	COMMENT "Building DeepFilterNet (cargo)"
	USES_TERMINAL
	VERBATIM
)

add_library(mumble_dfn STATIC IMPORTED GLOBAL)
add_dependencies(mumble_dfn mumble_dfn_build)

# System libraries the Rust standard library and the crates need, as reported by
# cargo rustc --release -- --print native-static-libs
if(WIN32)
	set(MUMBLE_DFN_SYSTEM_LIBS bcrypt advapi32 kernel32 ntdll userenv ws2_32 dbghelp synchronization)
elseif(APPLE)
	set(MUMBLE_DFN_SYSTEM_LIBS "-framework CoreFoundation" "-framework Security" iconv m)
else()
	set(MUMBLE_DFN_SYSTEM_LIBS dl pthread m)
endif()

set_target_properties(mumble_dfn PROPERTIES
	IMPORTED_LOCATION "${MUMBLE_DFN_LIBRARY}"
	INTERFACE_INCLUDE_DIRECTORIES "${MUMBLE_DFN_SOURCE_DIR}/include"
	INTERFACE_LINK_LIBRARIES "${MUMBLE_DFN_SYSTEM_LIBS}"
)
