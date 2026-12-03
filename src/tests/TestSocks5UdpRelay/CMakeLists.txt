# Copyright The Mumble Developers. All rights reserved.
# Use of this source code is governed by a BSD-style license
# that can be found in the LICENSE file at the root of the
# Mumble source tree or at <https://www.mumble.info/LICENSE>.

set(MUMBLE_SOURCE_DIR "${CMAKE_SOURCE_DIR}/src/mumble")

set(TESTSOCKS5UDPRELAY_SOURCES
	TestSocks5UdpRelay.cpp

	"${MUMBLE_SOURCE_DIR}/Socks5UdpRelay.cpp"
	"${MUMBLE_SOURCE_DIR}/Socks5UdpRelay.h"
)

add_executable(TestSocks5UdpRelay ${TESTSOCKS5UDPRELAY_SOURCES})

set_target_properties(TestSocks5UdpRelay PROPERTIES AUTOMOC ON)

target_include_directories(TestSocks5UdpRelay PRIVATE ${MUMBLE_SOURCE_DIR})

target_link_libraries(TestSocks5UdpRelay PRIVATE shared Qt5::Test)

add_test(
	NAME TestSocks5UdpRelay
	COMMAND $<TARGET_FILE:TestSocks5UdpRelay>
	# Specifying the working directory is necessary, to make sure the dependent DLLs are found (on Windows)
	WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
)
