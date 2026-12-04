# gui/CMakeLists.txt: gridview-window, the resident window (APP-5).
# gv_gui: gui/bridge/*.cpp but main.cpp, plus gui/qml/*.qml as resources
# under qrc:/gridview/; gridview-window: main.cpp on gv_gui.
find_package(Qt6 6.5 REQUIRED COMPONENTS Quick GLOBAL)
find_package(LayerShellQt REQUIRED GLOBAL)
set(CMAKE_AUTOMOC ON)

file(GLOB bridge CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/bridge/*.cpp)
list(FILTER bridge EXCLUDE REGEX "/main\\.cpp$")
file(GLOB headers CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/bridge/*.h)
file(GLOB qml CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/qml/*.qml)

add_library(gv_gui STATIC ${bridge} ${headers})
qt_add_resources(gv_gui gridview_qml PREFIX /gridview
	BASE ${CMAKE_CURRENT_SOURCE_DIR}/qml FILES ${qml})
target_link_libraries(gv_gui PUBLIC Qt6::Quick LayerShellQt::Interface
	gv_settings gv_grid gv_spread gv_swaytext gv_swaystate gv_ctl gv_notify
	gv_capture m)

add_executable(gridview-window ${CMAKE_CURRENT_SOURCE_DIR}/bridge/main.cpp)
target_link_libraries(gridview-window PRIVATE gv_gui)
install(TARGETS gridview-window RUNTIME DESTINATION bin)
