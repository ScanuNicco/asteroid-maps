# CoMaps data files that the app reads, from the prepared CoMaps tree (see
# tools/prepare-data.sh and tools/prepare-symbols.sh).

set(DATA "${OMIM_ROOT}/data")
set(DATA_DEST "${CMAKE_INSTALL_DATADIR}/asteroid-nav")

set(DATA_FILES
	World.mwm
	WorldCoasts.mwm
	icudt75l.dat
	categories.txt
	categories_brands.txt
	classificator.txt
	colors.txt
	countries.txt
	countries_meta.txt
	editor.config
	mapcss-mapping.csv
	packed_polygons.bin
	patterns.txt
	subtypes.csv
	transit_colors.txt
	types.txt
	drules_proto_vehicle_light.bin
	drules_proto_vehicle_dark.bin
)
# Styles for public transport and the ones without a travel mode aren't used.
foreach(mode walking cycling driving)
	foreach(look light dark outdoor_light outdoor_dark)
		list(APPEND DATA_FILES drules_proto_${mode}_${look}.bin)
	endforeach()
endforeach()

foreach(file ${DATA_FILES})
	if(NOT EXISTS "${DATA}/${file}")
		message(FATAL_ERROR "${DATA}/${file} is missing, run tools/prepare-data.sh first")
	endif()
	# World maps are symlinks to versioned files.
	get_filename_component(target "${DATA}/${file}" REALPATH)
	install(FILES "${target}" DESTINATION ${DATA_DEST} RENAME "${file}")
endforeach()

# The Apache License asks for these to go with the binaries.
install(FILES "${OMIM_ROOT}/LICENSE" DESTINATION ${DATA_DEST} RENAME COMAPS-LICENSE)
install(FILES "${OMIM_ROOT}/NOTICE" DESTINATION ${DATA_DEST} RENAME COMAPS-NOTICE)
# ICU is built into the app, see CMakeLists.txt. Its license asks for this to go with it.
install(FILES "${OMIM_ROOT}/3party/icu/icu/LICENSE" DESTINATION ${DATA_DEST} RENAME ICU-LICENSE)

install(DIRECTORY "${DATA}/fonts" "${DATA}/countries-strings" DESTINATION ${DATA_DEST})
install(DIRECTORY "${DATA}/symbols/default" DESTINATION ${DATA_DEST}/symbols)
foreach(density mdpi hdpi xhdpi 6plus)
	foreach(look light dark)
		if(NOT EXISTS "${DATA}/symbols/${density}/${look}/symbols.png")
			message(FATAL_ERROR "Map symbols are missing, run tools/prepare-symbols.sh first")
		endif()
		install(DIRECTORY "${DATA}/symbols/${density}/${look}" DESTINATION ${DATA_DEST}/symbols/${density})
	endforeach()
endforeach()
