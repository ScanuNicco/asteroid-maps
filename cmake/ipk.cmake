# Packs the installed app into an .ipk for opkg, for builds with the AsteroidOS
# SDK (see .github/workflows/build.yml). A Yocto build makes its own packages
# and doesn't use this. An .ipk is a Debian package with another extension.

set(CPACK_GENERATOR DEB)
set(CPACK_PACKAGE_NAME asteroid-nav)
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${PROJECT_DESCRIPTION}")
set(CPACK_PACKAGE_CONTACT "https://github.com/ScanuNicco/asteroid-maps")
set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE armv7vehf-neon)
set(CPACK_DEBIAN_FILE_NAME "asteroid-nav_${PROJECT_VERSION}_armv7vehf-neon.ipk")
set(CPACK_DEBIAN_COMPRESSION_TYPE gzip)
set(CPACK_DEBIAN_PACKAGE_SECTION x11/applications)
set(CPACK_STRIP_FILES TRUE)

# Package names from the AsteroidOS feed.
string(JOIN ", " CPACK_DEBIAN_PACKAGE_DEPENDS
	ca-certificates curl
	libasteroidapp6-2 libfreetype6 libharfbuzz0
	libkeepalive1 libngf-qt6-1 nemo-qml-plugin-configuration
	qtbase qtbase-qmlplugins qtdeclarative qtdeclarative-qmlplugins qtpositioning qtsensors
	qtvirtualkeyboard qtvirtualkeyboard-plugins qtvirtualkeyboard-qmlplugins
)
# The GPS plugin isn't in every AsteroidOS release yet. Without it the app
# still works, only without a position.
set(CPACK_DEBIAN_PACKAGE_RECOMMENDS qtpositioning-geoclue)
# The app's name before 0.1.1. Installing this package takes its place.
set(CPACK_DEBIAN_PACKAGE_REPLACES asteroid-maps)
set(CPACK_DEBIAN_PACKAGE_CONFLICTS asteroid-maps)

# Applies the rule that lets the app turn on the second CPU core, see
# asteroid-nav.tmpfiles.conf. Without this it only applies after a reboot.
file(WRITE "${CMAKE_BINARY_DIR}/ipk/postinst"
	"#!/bin/sh\n[ -n \"$D\" ] || systemd-tmpfiles --create /usr/lib/tmpfiles.d/asteroid-nav.conf || true\n")
file(CHMOD "${CMAKE_BINARY_DIR}/ipk/postinst" PERMISSIONS
	OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
set(CPACK_DEBIAN_PACKAGE_CONTROL_EXTRA "${CMAKE_BINARY_DIR}/ipk/postinst")

include(CPack)
