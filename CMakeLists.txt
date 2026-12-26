cmake_minimum_required(VERSION 3.21)
project(borderworlds LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2 DBus Test)

# Everything but main.cpp, shared by the app and the tests, so each source
# compiles once and a new file in src/ needs no line here.
file(GLOB borderworlds_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM borderworlds_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)
add_library(borderworlds_core STATIC ${borderworlds_sources})
target_include_directories(borderworlds_core PUBLIC src)
target_link_libraries(borderworlds_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::DBus)
target_compile_options(borderworlds_core PUBLIC -Wall -Wextra)

add_executable(borderworlds src/main.cpp src/resources.qrc)
target_link_libraries(borderworlds PRIVATE borderworlds_core)

# The tests load the real Main.qml, so they carry the resources too.
enable_testing()
add_executable(borderworlds_tests tests/borderworlds_tests.cpp src/resources.qrc)
target_link_libraries(borderworlds_tests PRIVATE borderworlds_core Qt6::Test)
add_test(NAME borderworlds_tests COMMAND borderworlds_tests)
set_tests_properties(borderworlds_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

include(GNUInstallDirs)
install(TARGETS borderworlds RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/borderworlds.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/borderworlds.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/borderworlds)
