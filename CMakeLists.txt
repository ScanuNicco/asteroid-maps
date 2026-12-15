cmake_minimum_required(VERSION 3.22.1)

project(
	asteroid-nav
	VERSION 0.1.1
	DESCRIPTION "Offline maps and navigation for AsteroidOS, based on CoMaps"
	LANGUAGES C CXX
)

set(COMAPS_DIR "${CMAKE_SOURCE_DIR}/../comaps" CACHE PATH "Patched CoMaps source tree")
option(HOST_BUILD "Build a desktop executable for development instead of the watch app" OFF)
option(MAKE_IPK "Add a package target that makes an .ipk, for SDK builds" OFF)

# ---- CoMaps core libraries -------------------------------------------------
# This does what CoMaps' own top-level CMakeLists.txt does, but only for the
# libraries: no desktop app, generator or tools.

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_C_STANDARD 23)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_C_VISIBILITY_PRESET hidden)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")

get_filename_component(OMIM_ROOT "${COMAPS_DIR}" ABSOLUTE)
list(APPEND CMAKE_MODULE_PATH "${OMIM_ROOT}/cmake")

set(USE_GLES2 ON)
set(SKIP_TESTS ON)
set(SKIP_TOOLS ON)
set(SKIP_QT_GUI ON)
set(CATEGORIES_IN_SYSTEM_LANGUAGE_ONLY ON)

include(OmimPlatform)
include(OmimOptions)
include(OmimConfig)
include(OmimHelpers)
include(OmimTesting)

if(USE_CCACHE)
	find_program(CCACHE_PROGRAM ccache)
	if(CCACHE_PROGRAM)
		set(CMAKE_C_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
		set(CMAKE_CXX_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
	endif()
endif()

add_compile_options(
	-ffast-math
	$<$<CXX_COMPILER_ID:GNU>:-Wno-psabi>
	-ffile-prefix-map=${OMIM_ROOT}=comaps
	-ffile-prefix-map=${CMAKE_SOURCE_DIR}=.
	-ffunction-sections
	-fdata-sections
)
add_link_options(LINKER:--gc-sections)

if(CMAKE_BUILD_TYPE STREQUAL "Debug")
	add_compile_definitions(DEBUG)
else()
	add_compile_definitions(RELEASE)
endif()

find_package(Threads REQUIRED)
find_package(Qt6 6.4 REQUIRED COMPONENTS Core DBus Gui Network OpenGL Qml Quick Positioning Sensors)
find_package(Freetype REQUIRED)
find_package(harfbuzz REQUIRED)
find_package(ZLIB REQUIRED)
find_package(Python3 REQUIRED COMPONENTS Interpreter)

include_directories("${OMIM_ROOT}" "${OMIM_ROOT}/libs" "${OMIM_ROOT}/tools")
# Boost is only used for its headers, and the submodule needs bootstrapping first.
find_package(Boost REQUIRED)
include_directories(SYSTEM ${Boost_INCLUDE_DIRS})

# Only what the app links against is built.
add_subdirectory("${OMIM_ROOT}/3party" 3party EXCLUDE_FROM_ALL)
# CoMaps' own small ICU, built in like on Android and iOS. The system's ICU renames its library and symbols with every
# version, so linking it would tie the app to the one ICU version of the image it was built for.
add_subdirectory("${OMIM_ROOT}/3party/icu" 3party/icu EXCLUDE_FROM_ALL)
# Its built-in data (stubdata.cpp) is in icui18n, but icuuc is what needs it. Saying so lets CMake repeat the two in
# the link as often as needed.
target_link_libraries(icuuc INTERFACE icui18n)
include_directories("${PROJECT_BINARY_DIR}/3party/gflags/include")
add_subdirectory("${OMIM_ROOT}/libs" libs EXCLUDE_FROM_ALL)

# ---- The app ----------------------------------------------------------------
include(GNUInstallDirs)

if(HOST_BUILD)
	# Packs the map symbols, see tools/prepare-symbols.sh.
	find_package(Qt6 REQUIRED COMPONENTS Svg Widgets Xml)
	add_subdirectory("${OMIM_ROOT}/tools/skin_generator" skin_generator EXCLUDE_FROM_ALL)
else()
	find_package(ECM REQUIRED NO_MODULE)
	find_package(AsteroidApp6 REQUIRED)
	# Asks for the PC's lrelease the way that also works with the SDK.
	find_package(Qt6 REQUIRED COMPONENTS LinguistTools)
	list(APPEND CMAKE_MODULE_PATH ${ECM_MODULE_PATH} ${ASTEROID_MODULE_PATH})
	include(Asteroid6Translations)
endif()

add_subdirectory(src)

if(NOT HOST_BUILD)
	include(data.cmake)
	configure_file(asteroid-nav.in asteroid-nav @ONLY)
	install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/asteroid-nav DESTINATION ${CMAKE_INSTALL_BINDIR})
	build_translations(i18n)
	generate_desktop(${CMAKE_SOURCE_DIR} asteroid-nav)
	if(MAKE_IPK)
		include(cmake/ipk.cmake)
	endif()
endif()
