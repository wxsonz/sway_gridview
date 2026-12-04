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
gv_tests(sys/exec gv_exec)
gv_tests(sys/ctl gv_ctl)
gv_tests(sys/notify gv_notify)
gv_tests(sys/capture gv_capture gv_swayipc)
gv_tests(cli)
if(WITH_GUI)
	gv_tests(gui)
endif()
