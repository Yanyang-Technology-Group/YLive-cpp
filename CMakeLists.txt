cmake_minimum_required(VERSION 3.16)
project(YLive-cpp VERSION 1.0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
option(YLIVE_STATIC_QT "Link static Qt platform plugins" OFF)

find_package(Qt6 REQUIRED COMPONENTS Widgets Network)
find_path(HTTPLIB_INCLUDE_DIR httplib.h REQUIRED)

add_executable(YLive-cpp
    src/main.cpp
    src/mainwindow.cpp
    src/mainwindow.h
    src/config.h
    src/processmanager.cpp
    src/processmanager.h
    src/httpserver.cpp
    src/httpserver.h
    src/logmanager.cpp
    src/logmanager.h
)

target_include_directories(YLive-cpp PRIVATE ${HTTPLIB_INCLUDE_DIR})
target_link_libraries(YLive-cpp PRIVATE Qt6::Widgets Qt6::Network)

if(YLIVE_STATIC_QT)
    qt_import_plugins(YLive-cpp INCLUDE Qt6::QXcbIntegrationPlugin)
endif()

# cpp-httplib will detect OpenSSL automatically; no manual define needed

# Windows: set app icon via .rc file
if(WIN32)
    target_sources(YLive-cpp PRIVATE ${CMAKE_SOURCE_DIR}/resources/app.rc)
endif()
