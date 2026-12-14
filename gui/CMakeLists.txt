# gui/CMakeLists.txt: gridview-window, the resident window (APP-5).
# gv_gui: gui/bridge/*.cpp but main.cpp, plus gui/qml/*.qml as resources
# under qrc:/gridview/ and gui/shaders/*.frag compiled (qsb) next to them;
# gridview-window: main.cpp on gv_gui.
find_package(Qt6 6.5 REQUIRED COMPONENTS Quick ShaderTools GLOBAL)
find_package(LayerShellQt REQUIRED GLOBAL)
set(CMAKE_AUTOMOC ON)

file(GLOB bridge CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/bridge/*.cpp)
list(FILTER bridge EXCLUDE REGEX "/main\\.cpp$")
file(GLOB headers CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/bridge/*.h)
file(GLOB qml CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/qml/*.qml)
file(GLOB shaders CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/shaders/*.frag)

add_library(gv_gui STATIC ${bridge} ${headers})
qt_add_resources(gv_gui gridview_qml PREFIX /gridview
	BASE ${CMAKE_CURRENT_SOURCE_DIR}/qml FILES ${qml})
qt_add_shaders(gv_gui gridview_shaders PREFIX /gridview
	BASE ${CMAKE_CURRENT_SOURCE_DIR}/shaders FILES ${shaders})
find_package(PkgConfig REQUIRED)
pkg_check_modules(EGL REQUIRED IMPORTED_TARGET egl)
pkg_check_modules(WAYLAND_CLIENT REQUIRED IMPORTED_TARGET wayland-client)
target_link_libraries(gv_gui PUBLIC Qt6::Quick LayerShellQt::Interface
	PkgConfig::EGL PkgConfig::WAYLAND_CLIENT
	gv_settings gv_grid gv_spread gv_margin gv_swaytext gv_swaystate gv_ctl
	gv_notify gv_capture m)

add_executable(gridview-window ${CMAKE_CURRENT_SOURCE_DIR}/bridge/main.cpp)
target_link_libraries(gridview-window PRIVATE gv_gui)
install(TARGETS gridview-window RUNTIME DESTINATION bin)
