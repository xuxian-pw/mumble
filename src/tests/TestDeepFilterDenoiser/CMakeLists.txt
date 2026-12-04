# Copyright The Mumble Developers. All rights reserved.
# Use of this source code is governed by a BSD-style license
# that can be found in the LICENSE file at the root of the
# Mumble source tree or at <https://www.mumble.info/LICENSE>.

set(MUMBLE_SOURCE_DIR "${CMAKE_SOURCE_DIR}/src/mumble")

include(DeepFilterNet)

set(TESTDEEPFILTERDENOISER_SOURCES
	TestDeepFilterDenoiser.cpp

	"${MUMBLE_SOURCE_DIR}/DeepFilterDenoiser.cpp"
	"${MUMBLE_SOURCE_DIR}/DeepFilterDenoiser.h"
)

add_executable(TestDeepFilterDenoiser ${TESTDEEPFILTERDENOISER_SOURCES})

set_target_properties(TestDeepFilterDenoiser PROPERTIES AUTOMOC ON)

target_include_directories(TestDeepFilterDenoiser PRIVATE ${MUMBLE_SOURCE_DIR})

target_link_libraries(TestDeepFilterDenoiser PRIVATE Qt5::Test mumble_dfn)

add_test(
	NAME TestDeepFilterDenoiser
	COMMAND $<TARGET_FILE:TestDeepFilterDenoiser>
	# Specifying the working directory is necessary, to make sure the dependent DLLs are found (on Windows)
	WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
)
