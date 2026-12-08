# cli/CMakeLists.txt: gridview, the command
add_executable(gridview main.c cli_daemon.c cli_layout.c cli_action.c)
target_link_libraries(gridview PRIVATE gv_settings gv_grid gv_spread gv_margin
	gv_swaystate gv_ctl gv_notify gv_capture m)
install(TARGETS gridview RUNTIME DESTINATION bin)
