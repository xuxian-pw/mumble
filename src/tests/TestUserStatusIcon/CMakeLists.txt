# Copyright The Mumble Developers. All rights reserved.
# Use of this source code is governed by a BSD-style license
# that can be found in the LICENSE file at the root of the
# Mumble source tree or at <https://www.mumble.info/LICENSE>.

set(MUMBLE_SOURCE_DIR "${CMAKE_SOURCE_DIR}/src/mumble")

set(TESTUSERSTATUSICON_SOURCES
	TestUserStatusIcon.cpp

	"${MUMBLE_SOURCE_DIR}/UserStatusIcon.cpp"
	"${MUMBLE_SOURCE_DIR}/UserStatusIcon.h"
)

add_executable(TestUserStatusIcon ${TESTUSERSTATUSICON_SOURCES})

set_target_properties(TestUserStatusIcon PROPERTIES AUTOMOC ON)

target_include_directories(TestUserStatusIcon PRIVATE ${MUMBLE_SOURCE_DIR})

target_link_libraries(TestUserStatusIcon PRIVATE Qt5::Test)

add_test(
	NAME TestUserStatusIcon
	COMMAND $<TARGET_FILE:TestUserStatusIcon>
	# Specifying the working directory is necessary, to make sure the dependent DLLs are found (on Windows)
	WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
)
