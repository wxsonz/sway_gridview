# sys/capture/CMakeLists.txt: gv_capture, with the client code of the four
# Wayland protocols it speaks, generated into the build folder (SHAPE-7),
# and GBM for its GPU buffers (decisions/005)
find_package(PkgConfig REQUIRED)
pkg_check_modules(WAYLAND_CLIENT REQUIRED IMPORTED_TARGET wayland-client)
pkg_check_modules(GBM REQUIRED IMPORTED_TARGET gbm libdrm)
pkg_get_variable(WL_PROTOCOLS wayland-protocols pkgdatadir)
find_program(WAYLAND_SCANNER wayland-scanner REQUIRED)

set(gen ${CMAKE_CURRENT_BINARY_DIR}/gen)
file(MAKE_DIRECTORY ${gen})
set(protocol_srcs)
foreach(p
		staging/ext-foreign-toplevel-list/ext-foreign-toplevel-list-v1
		staging/ext-image-capture-source/ext-image-capture-source-v1
		staging/ext-image-copy-capture/ext-image-copy-capture-v1
		stable/linux-dmabuf/linux-dmabuf-v1)
	get_filename_component(n ${p} NAME)
	set(xml ${WL_PROTOCOLS}/${p}.xml)
	add_custom_command(OUTPUT ${gen}/${n}-client-protocol.h ${gen}/${n}.c
		COMMAND ${WAYLAND_SCANNER} client-header ${xml}
			${gen}/${n}-client-protocol.h
		COMMAND ${WAYLAND_SCANNER} private-code ${xml} ${gen}/${n}.c
		DEPENDS ${xml})
	list(APPEND protocol_srcs ${gen}/${n}-client-protocol.h ${gen}/${n}.c)
endforeach()

add_library(gv_capture STATIC
	${CMAKE_CURRENT_SOURCE_DIR}/capture.c ${protocol_srcs})
target_include_directories(gv_capture PRIVATE ${gen})
target_link_libraries(gv_capture PUBLIC PkgConfig::WAYLAND_CLIENT
	PkgConfig::GBM)
