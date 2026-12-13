set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(APP_SOURCES
	main.cpp
	countrymodel.cpp
	countrymodel.h
	glcontextfactory.cpp
	glcontextfactory.h
	mapengine.cpp
	mapengine.h
	mapitem.cpp
	mapitem.h
	network.cpp
	network.h
	profiler.cpp
	profiler.h
	searchmodel.cpp
	secondcore.cpp
	secondcore.h
	searchmodel.h
	simulatedposition.cpp
	simulatedposition.h
	"${OMIM_ROOT}/qt/qt_common/qtoglcontext.cpp"
	"${OMIM_ROOT}/qt/qt_common/qtoglcontext.hpp"
)

if(HOST_BUILD)
	qt_add_executable(asteroid-maps ${APP_SOURCES})
else()
	add_library(asteroid-maps SHARED ${APP_SOURCES})
	set_target_properties(asteroid-maps PROPERTIES PREFIX "")
endif()

file(GLOB QML_FILES RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" CONFIGURE_DEPENDS qml/*.qml)
file(GLOB ICON_FILES RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" CONFIGURE_DEPENDS icons/*.svg)
foreach(file ${QML_FILES} ${ICON_FILES})
	get_filename_component(name "${file}" NAME)
	if(file MATCHES "^icons/")
		set(name "icons/${name}")
	endif()
	set_source_files_properties("${file}" PROPERTIES QT_RESOURCE_ALIAS "${name}")
endforeach()

qt_add_qml_module(asteroid-maps
	URI Maps
	VERSION 1.0
	RESOURCE_PREFIX "/"
	NO_PLUGIN
	QML_FILES ${QML_FILES}
	RESOURCES ${ICON_FILES}
)

set_target_properties(asteroid-maps PROPERTIES UNITY_BUILD OFF)
target_include_directories(asteroid-maps PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(asteroid-maps PRIVATE -Wall -Wextra -Wno-unused-parameter)

if(HOST_BUILD)
	target_compile_definitions(asteroid-maps PRIVATE
		HOST_BUILD
		MAPS_DATA_DIR="${OMIM_ROOT}/data"
		HOST_IMPORTS_DIR="${CMAKE_SOURCE_DIR}/build/imports"
	)
else()
	target_compile_definitions(asteroid-maps PRIVATE MAPS_DATA_DIR="${CMAKE_INSTALL_FULL_DATADIR}/asteroid-maps")
	target_link_libraries(asteroid-maps PRIVATE Asteroid::AsteroidApp6)
endif()

target_link_libraries(asteroid-maps
	PRIVATE
		map
		drape_frontend
		routing
		search
		storage
		platform
		Qt6::DBus
		Qt6::Gui
		Qt6::OpenGL
		Qt6::Positioning
		Qt6::Qml
		Qt6::Quick
		Qt6::Sensors
)

install(TARGETS asteroid-maps DESTINATION ${CMAKE_INSTALL_LIBDIR})
if(NOT HOST_BUILD)
	install(FILES ../asteroid-maps.tmpfiles.conf DESTINATION /usr/lib/tmpfiles.d RENAME asteroid-maps.conf)
endif()
