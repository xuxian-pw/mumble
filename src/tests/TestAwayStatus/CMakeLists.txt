# Copyright The Mumble Developers. All rights reserved.
# Use of this source code is governed by a BSD-style license
# that can be found in the LICENSE file at the root of the
# Mumble source tree or at <https://www.mumble.info/LICENSE>.

set(MUMBLE_SOURCE_DIR "${CMAKE_SOURCE_DIR}/src/mumble")

set(TESTAWAYSTATUS_SOURCES
	TestAwayStatus.cpp

	"${MUMBLE_SOURCE_DIR}/AwayStatus.cpp"
	"${MUMBLE_SOURCE_DIR}/AwayStatus.h"
)

add_executable(TestAwayStatus ${TESTAWAYSTATUS_SOURCES})

set_target_properties(TestAwayStatus PROPERTIES AUTOMOC ON)

target_include_directories(TestAwayStatus PRIVATE ${MUMBLE_SOURCE_DIR})

target_link_libraries(TestAwayStatus PRIVATE Qt5::Test)

add_test(
	NAME TestAwayStatus
	COMMAND $<TARGET_FILE:TestAwayStatus>
	# Specifying the working directory is necessary, to make sure the dependent DLLs are found (on Windows)
	WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
)
