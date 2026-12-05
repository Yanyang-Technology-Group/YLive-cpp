cmake_minimum_required(VERSION 3.16)
project(YLive-cpp VERSION 2.0.0 LANGUAGES CXX)
set(YLIVE_RELEASE_VERSION 2.0.0 CACHE STRING "Version embedded in the application")
if(NOT YLIVE_RELEASE_VERSION MATCHES "^[0-9]+[.][0-9]+[.][0-9]+([.-][A-Za-z0-9.-]+)?$")
    message(FATAL_ERROR "YLIVE_RELEASE_VERSION must use semantic versioning")
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Network)
include(CTest)
add_executable(YLive-cpp
    src/main.cpp src/mainwindow.cpp src/mainwindow.h
    src/workspace.cpp src/uitheme.cpp src/uitheme.h
    src/config.cpp src/config.h
    src/gstreamer.cpp src/gstreamer.h src/mediasmoke.cpp
    src/processmanager.cpp src/processmanager.h
    src/portreservations.cpp src/portreservations.h
    src/portsettings.cpp
    src/logmanager.cpp src/logmanager.h
)
qt_add_resources(YLive-cpp "branding" PREFIX "/brand" BASE "resources" FILES resources/app-icon.png)
target_link_libraries(YLive-cpp PRIVATE Qt6::Widgets Qt6::Network)
target_compile_definitions(YLive-cpp PRIVATE YLIVE_VERSION="${YLIVE_RELEASE_VERSION}")
if(MSVC)
    target_compile_options(YLive-cpp PRIVATE /W4 /permissive- /utf-8)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(YLive-cpp PRIVATE -Wall -Wextra -Wpedantic)
endif()
if(BUILD_TESTING)
    add_executable(ylive-config-tests tests/config_test.cpp src/config.cpp src/config.h)
    target_link_libraries(ylive-config-tests PRIVATE Qt6::Core Qt6::Gui)
    target_include_directories(ylive-config-tests PRIVATE src)
    if(MSVC)
        target_compile_options(ylive-config-tests PRIVATE /utf-8)
    endif()
    add_test(NAME ylive-config COMMAND ylive-config-tests)
    add_executable(ylive-port-tests tests/portreservations_test.cpp src/portreservations.cpp src/portreservations.h)
    target_include_directories(ylive-port-tests PRIVATE src)
    target_link_libraries(ylive-port-tests PRIVATE Qt6::Network)
    if(WIN32)
        target_link_libraries(ylive-port-tests PRIVATE ws2_32 iphlpapi)
    endif()
    if(MSVC)
        target_compile_options(ylive-port-tests PRIVATE /utf-8)
    endif()
    add_test(NAME ylive-port-reservations COMMAND ylive-port-tests)
    add_test(NAME ylive-ui-smoke COMMAND YLive-cpp --smoke-test)
    set_tests_properties(ylive-ui-smoke PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 20)
endif()
if(WIN32)
    target_link_libraries(YLive-cpp PRIVATE ws2_32 iphlpapi)
    set_target_properties(YLive-cpp PROPERTIES WIN32_EXECUTABLE TRUE)
    target_sources(YLive-cpp PRIVATE resources/app.rc)
    set_source_files_properties(resources/app.rc PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/resources/app-icon.ico")
elseif(APPLE)
    set_target_properties(YLive-cpp PROPERTIES MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_ICON_FILE "app-icon.icns"
        MACOSX_BUNDLE_BUNDLE_NAME "YLive"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${YLIVE_RELEASE_VERSION}"
        MACOSX_BUNDLE_GUI_IDENTIFIER "studio.yanyang.ylive")
    set_source_files_properties(resources/app-icon.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    target_sources(YLive-cpp PRIVATE resources/app-icon.icns)
endif()
