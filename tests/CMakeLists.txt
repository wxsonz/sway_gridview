# tests/CMakeLists.txt: finds every test. A .c file in tests/<folder>/ is one
# program linked with the folder's libraries; a .sh file is one script.
# Exit 0 = pass, 77 = skipped, anything else = fail.
set(env
	"GRIDVIEW=$<TARGET_FILE:gridview>"
	"GV_TESTLIB=${CMAKE_CURRENT_SOURCE_DIR}/lib"
	"GV_DATA=${CMAKE_CURRENT_SOURCE_DIR}/data"
	"QT_QPA_PLATFORM=offscreen")
if(WITH_GUI)
	list(APPEND env "GRIDVIEW_WINDOW=$<TARGET_FILE:gridview-window>")
endif()

# tests/lib/vpointer: a pointer for the window tests (no input devices in a
# headless sway); its protocol's client code is generated like sys/capture's
find_package(PkgConfig REQUIRED)
pkg_check_modules(VP_WAYLAND REQUIRED IMPORTED_TARGET wayland-client)
find_program(VP_SCANNER wayland-scanner REQUIRED)
set(vp_xml ${CMAKE_CURRENT_SOURCE_DIR}/lib/wlr-virtual-pointer-unstable-v1.xml)
set(vp_gen ${CMAKE_CURRENT_BINARY_DIR}/vpointer-gen)
file(MAKE_DIRECTORY ${vp_gen})
add_custom_command(
	OUTPUT ${vp_gen}/wlr-virtual-pointer-unstable-v1-client-protocol.h
		${vp_gen}/wlr-virtual-pointer-unstable-v1.c
	COMMAND ${VP_SCANNER} client-header ${vp_xml}
		${vp_gen}/wlr-virtual-pointer-unstable-v1-client-protocol.h
	COMMAND ${VP_SCANNER} private-code ${vp_xml}
		${vp_gen}/wlr-virtual-pointer-unstable-v1.c
	DEPENDS ${vp_xml})
add_executable(vpointer lib/vpointer.c
	${vp_gen}/wlr-virtual-pointer-unstable-v1-client-protocol.h
	${vp_gen}/wlr-virtual-pointer-unstable-v1.c)
target_include_directories(vpointer PRIVATE ${vp_gen})
target_link_libraries(vpointer PRIVATE PkgConfig::VP_WAYLAND)
list(APPEND env "VPOINTER=$<TARGET_FILE:vpointer>")

# tests/lib/shadowed: a window with a see-through border of its own drawing
# (core/margin); xdg-shell's client code generated the same way
pkg_get_variable(SH_PROTOCOLS wayland-protocols pkgdatadir)
set(sh_xml ${SH_PROTOCOLS}/stable/xdg-shell/xdg-shell.xml)
set(sh_gen ${CMAKE_CURRENT_BINARY_DIR}/shadowed-gen)
file(MAKE_DIRECTORY ${sh_gen})
add_custom_command(
	OUTPUT ${sh_gen}/xdg-shell-client-protocol.h ${sh_gen}/xdg-shell.c
	COMMAND ${VP_SCANNER} client-header ${sh_xml}
		${sh_gen}/xdg-shell-client-protocol.h
	COMMAND ${VP_SCANNER} private-code ${sh_xml} ${sh_gen}/xdg-shell.c
	DEPENDS ${sh_xml})
add_executable(shadowed lib/shadowed.c ${sh_gen}/xdg-shell-client-protocol.h
	${sh_gen}/xdg-shell.c)
target_include_directories(shadowed PRIVATE ${sh_gen})
target_link_libraries(shadowed PRIVATE PkgConfig::VP_WAYLAND)
list(APPEND env "SHADOWED=$<TARGET_FILE:shadowed>")

# tests/lib/capfollow: one window's live frames, through sys/capture
add_executable(capfollow lib/capfollow.c)
target_link_libraries(capfollow PRIVATE gv_capture)
list(APPEND env "CAPFOLLOW=$<TARGET_FILE:capfollow>")
# tests/lib/capgpu: a window's GPU frames read back through EGL
pkg_check_modules(TEST_EGL REQUIRED IMPORTED_TARGET egl glesv2 gbm)
add_executable(capgpu lib/capgpu.c)
target_link_libraries(capgpu PRIVATE gv_capture PkgConfig::TEST_EGL)
list(APPEND env "CAPGPU=$<TARGET_FILE:capgpu>")

# gv_tests(folder lib...): every test in tests/<folder>/, linked with libs
function(gv_tests folder)
	set(dir ${CMAKE_CURRENT_SOURCE_DIR}/${folder})
	file(GLOB cs CONFIGURE_DEPENDS ${dir}/*.c)
	file(GLOB shs CONFIGURE_DEPENDS ${dir}/*.sh)
	string(REPLACE "/" "_" tag ${folder})
	foreach(f IN LISTS cs)
		get_filename_component(n ${f} NAME_WE)
		add_executable(t_${tag}_${n} ${f})
		target_include_directories(t_${tag}_${n} PRIVATE
			${CMAKE_CURRENT_SOURCE_DIR}/lib)
		target_link_libraries(t_${tag}_${n} PRIVATE ${ARGN})
		add_test(NAME ${folder}/${n} COMMAND t_${tag}_${n})
	endforeach()
	foreach(f IN LISTS shs)
		get_filename_component(n ${f} NAME)
		add_test(NAME ${folder}/${n} COMMAND bash ${f})
	endforeach()
	get_property(all DIRECTORY PROPERTY TESTS)
	foreach(t IN LISTS all)
		if(t MATCHES "^${folder}/")
			set_tests_properties(${t} PROPERTIES SKIP_RETURN_CODE 77
				ENVIRONMENT "${env}" LABELS ${folder} TIMEOUT 120)
		endif()
	endforeach()
endfunction()

gv_tests(lib/json gv_json)
gv_tests(core/settings gv_settings)
gv_tests(core/swaytext gv_swaytext)
gv_tests(core/grid gv_grid m)
gv_tests(core/spread gv_spread m)
gv_tests(core/margin gv_margin m)
gv_tests(sys/exec gv_exec)
gv_tests(sys/ctl gv_ctl)
gv_tests(sys/notify gv_notify)
gv_tests(sys/swaystate gv_swaystate)
gv_tests(sys/capture gv_capture gv_swayipc)
gv_tests(cli)
if(WITH_GUI)
	gv_tests(gui)
endif()
