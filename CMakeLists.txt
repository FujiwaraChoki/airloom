cmake_minimum_required(VERSION 3.21)
project(airloom VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(LayerShellQt REQUIRED)
find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2 DBus Test)

# Everything but main.cpp, shared by the app and the tests, so each source
# compiles once and a new file in src/ needs no line here.
file(GLOB airloom_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM airloom_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)
add_library(airloom_core STATIC ${airloom_sources})
target_include_directories(airloom_core PUBLIC src)
target_link_libraries(airloom_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::DBus)
target_compile_options(airloom_core PUBLIC -Wall -Wextra)

add_executable(airloom src/main.cpp src/resources.qrc)
target_compile_definitions(airloom PRIVATE AIRLOOM_VERSION="${PROJECT_VERSION}")
target_link_libraries(airloom PRIVATE airloom_core LayerShellQt::Interface)

# The tests load the real Main.qml, so they carry the resources too.
enable_testing()
add_executable(airloom_tests tests/airloom_tests.cpp src/resources.qrc)
target_link_libraries(airloom_tests PRIVATE airloom_core Qt6::Test)
add_test(NAME airloom_tests COMMAND airloom_tests)
set_tests_properties(airloom_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# `cmake --install build --prefix ~/.local` puts the app in the launcher
# before it is packaged; a package installs the same files under /usr.
include(GNUInstallDirs)
install(TARGETS airloom RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/airloom.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/airloom.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/airloom)
# Resolve the service path at install time so --prefix and DESTDIR both work.
install(CODE "
  set(AIRLOOM_BINARY \"\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_BINDIR}/airloom\")
  configure_file(\"${CMAKE_CURRENT_SOURCE_DIR}/share/airloom.service.in\" \"${CMAKE_CURRENT_BINARY_DIR}/airloom.service\" @ONLY)
")
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/airloom.service DESTINATION ${CMAKE_INSTALL_DATADIR}/systemd/user)
install(FILES share/airloom.lua DESTINATION ${CMAKE_INSTALL_DATADIR}/airloom)
install(FILES CHANGELOG.md DESTINATION ${CMAKE_INSTALL_DOCDIR})

add_executable(bluetooth_tests tests/bluetooth_tests.cpp src/resources.qrc)
target_link_libraries(bluetooth_tests PRIVATE airloom_core Qt6::Test)
add_test(NAME bluetooth_tests COMMAND dbus-run-session -- $<TARGET_FILE:bluetooth_tests>)
set_tests_properties(bluetooth_tests PROPERTIES ENVIRONMENT "AIRLOOM_TEST_BUS=1;QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

add_executable(airloom_demo EXCLUDE_FROM_ALL art/demo.cpp src/resources.qrc)
target_link_libraries(airloom_demo PRIVATE airloom_core)

foreach(tool capture film)
  add_executable(airloom_${tool} EXCLUDE_FROM_ALL art/${tool}.cpp src/resources.qrc)
  target_link_libraries(airloom_${tool} PRIVATE airloom_core)
endforeach()

add_executable(audio_tests tests/audio_tests.cpp)
target_link_libraries(audio_tests PRIVATE airloom_core Qt6::Test)
add_test(NAME audio_tests COMMAND audio_tests)
set_tests_properties(airloom_tests bluetooth_tests audio_tests PROPERTIES TIMEOUT 35)
