cmake_minimum_required(VERSION 3.20)
project(konsole_filetreeplugin LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

set(KONSOLE_VERSION "26.08.3" CACHE STRING "Installed Konsole version to build against")
set(KONSOLE_SOURCE_DIR "${CMAKE_SOURCE_DIR}/konsole-src" CACHE PATH "Konsole source tree matching KONSOLE_VERSION")
set(KONSOLE_LIB_DIR "/usr/lib" CACHE PATH "Directory holding libkonsoleprivate/libkonsoleapp")

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets DBus)
foreach(kf CoreAddons I18n XmlGui ConfigWidgets WidgetsAddons Pty Bookmarks Notifications)
    find_package(KF6${kf} REQUIRED)
endforeach()

add_library(konsole_filetreeplugin MODULE
    src/filetreeplugin.cpp
    src/filetreewidget.cpp
    src/filesortproxy.cpp
    src/filesearch.cpp
    src/tabsplitmenu.cpp
)
set_target_properties(konsole_filetreeplugin PROPERTIES PREFIX "")

target_compile_definitions(konsole_filetreeplugin PRIVATE
    TRANSLATION_DOMAIN="konsole"
    QT_NO_CAST_FROM_ASCII
)

target_include_directories(konsole_filetreeplugin PRIVATE
    ${CMAKE_SOURCE_DIR}/compat
    ${KONSOLE_SOURCE_DIR}/src
    ${KONSOLE_SOURCE_DIR}/src/session
    ${KONSOLE_SOURCE_DIR}/src/terminalDisplay
    ${KONSOLE_SOURCE_DIR}/src/pluginsystem
    ${KONSOLE_SOURCE_DIR}/src/widgets
)

target_link_libraries(konsole_filetreeplugin PRIVATE
    Qt6::Core Qt6::Gui Qt6::Widgets Qt6::DBus
    KF6::CoreAddons KF6::I18n KF6::XmlGui KF6::ConfigWidgets KF6::WidgetsAddons KF6::Pty KF6::Bookmarks KF6::Notifications
    ${KONSOLE_LIB_DIR}/libkonsoleprivate.so.${KONSOLE_VERSION}
    ${KONSOLE_LIB_DIR}/libkonsoleapp.so.${KONSOLE_VERSION}
)

install(TARGETS konsole_filetreeplugin LIBRARY DESTINATION lib/qt6/plugins/konsoleplugins)
