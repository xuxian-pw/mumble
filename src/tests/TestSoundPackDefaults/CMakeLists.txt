# Copyright The Mumble Developers. All rights reserved.
# Use of this source code is governed by a BSD-style license
# that can be found in the LICENSE file at the root of the
# Mumble source tree or at <https://www.mumble.info/LICENSE>.

set(MUMBLE_SOURCE_DIR "${CMAKE_SOURCE_DIR}/src/mumble")

set(TESTSOUNDPACKDEFAULTS_SOURCES
	TestSoundPackDefaults.cpp

	"${MUMBLE_SOURCE_DIR}/SoundPackDefaults.cpp"
	"${MUMBLE_SOURCE_DIR}/SoundPackDefaults.h"
)

add_executable(TestSoundPackDefaults ${TESTSOUNDPACKDEFAULTS_SOURCES})

set_target_properties(TestSoundPackDefaults PROPERTIES AUTOMOC ON)

target_include_directories(TestSoundPackDefaults PRIVATE ${MUMBLE_SOURCE_DIR})

target_link_libraries(TestSoundPackDefaults PRIVATE Qt5::Test)

add_test(
	NAME TestSoundPackDefaults
	COMMAND $<TARGET_FILE:TestSoundPackDefaults>
	# Specifying the working directory is necessary, to make sure the dependent DLLs are found (on Windows)
	WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
)
