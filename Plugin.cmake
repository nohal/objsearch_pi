# ~~~
# Summary:      Local, non-generic plugin setup
# Copyright (c) 2020-2021 Mike Rossiter
# License:      GPLv3+
# ~~~

# This program is free software; you can redistribute it and/or modify it under
# the terms of the GNU General Public License as published by the Free Software
# Foundation; either version 3 of the License, or (at your option) any later
# version.

# -------- Options ----------

set(OCPN_TEST_REPO
    "nohal/opencpn-plugins"
    CACHE STRING "Default repository for untagged builds")
set(OCPN_BETA_REPO
    "nohal/objsearch_pi-beta"
    CACHE STRING "Default repository for tagged builds matching 'beta'")
set(OCPN_RELEASE_REPO
    "nohal/objsearch_pi-stable"
    CACHE STRING "Default repository for tagged builds not matching 'beta'")

#
# -------  Plugin setup --------
#
set(PKG_NAME objsearch_pi)
set(PKG_VERSION "0.30.0")
set(PKG_PRERELEASE "") # Empty, or a tag like 'beta'

set(DISPLAY_NAME objsearch) # Dialogs, installer artifacts, ...
set(PLUGIN_API_NAME ObjSearch) # As of GetCommonName() in plugin API
set(PKG_SUMMARY "Chart object search plugin for OpenCPN")
set(PKG_DESCRIPTION
    [=[
Vector chart object search  plugin for OpenCPN
]=])

set(PKG_AUTHOR "Pavel Kalian")
set(PKG_IS_OPEN_SOURCE "yes")
set(PKG_HOMEPAGE https://github.com/nohal/objsearch_pi)
set(PKG_INFO_URL https://opencpn.org/OpenCPN/plugins/objsearch.html)

option(WITH_TESTS "Whether or not to build the tests" OFF)
option(SANITIZE "What sanitizers to use" "")

if(NOT "${SANITIZE}" STREQUAL "OFF" AND NOT "${SANITIZE}" STREQUAL "")
  add_compile_options(-fsanitize=${SANITIZE} -fno-omit-frame-pointer)
  add_link_options(-fsanitize=${SANITIZE} -fno-omit-frame-pointer)
endif()

add_definitions(-DOBJSEARCH_USE_SVG)
if(APPLE)
  add_definitions(-DSQLITE3MC_OMIT_AES_HARDWARE_SUPPORT=1)
endif()
if(QT_ANDROID)
  # NDK clang 14 arm_neon.h does not expose the AES intrinsics
  add_definitions(-DSQLITE3MC_OMIT_AES_HARDWARE_SUPPORT=1
                  -DAEGIS_OMIT_AES_HARDWARE_SUPPORT=1)
endif()
# GCC 15 defaults to C23, making sqlite3mc call memset_explicit, which glibc <
# 2.43 (e.g. flatpak runtime 25.08) lacks
set(CMAKE_C_STANDARD 17)

include_directories(${CMAKE_SOURCE_DIR}/include)
include_directories(${CMAKE_SOURCE_DIR}/wxsqlite3-5.0.2/include)
include_directories(
  ${CMAKE_SOURCE_DIR}/sqlite3mc-2.6.1-sqlite-3.54.0-amalgamation)

set(HDR_OBJSEARCH
    ${CMAKE_SOURCE_DIR}/include/clcpopup.h
    ${CMAKE_SOURCE_DIR}/include/csv_parser.h
    ${CMAKE_SOURCE_DIR}/include/ObjSearchDialog.h
    ${CMAKE_SOURCE_DIR}/include/objsearch_pi.h)
set(SRC_OBJSEARCH
    ${CMAKE_SOURCE_DIR}/src/clcpopup.cpp ${CMAKE_SOURCE_DIR}/src/csv_parser.cpp
    ${CMAKE_SOURCE_DIR}/src/ObjSearchDialog.cpp
    ${CMAKE_SOURCE_DIR}/src/objsearch_pi.cpp)

set(SRC
    ${HDR_OBJSEARCH}
    ${SRC_OBJSEARCH}
    ${CMAKE_SOURCE_DIR}/sqlite3mc-2.6.1-sqlite-3.54.0-amalgamation/sqlite3mc_amalgamation.c
    ${CMAKE_SOURCE_DIR}/wxsqlite3-5.0.2/src/wxsqlite3.cpp)

set(PKG_API_LIB api-18) # A dir in opencpn-libs/ e. g., api-17 or api-16

macro(late_init)
  # Perform initialization after the PACKAGE_NAME library, compilers and
  # ocpn::api is available.
endmacro()

macro(add_plugin_libraries)
  if(QT_ANDROID)
    add_subdirectory(opencpn-libs/jsoncpp)
    target_link_libraries(${PACKAGE_NAME} ocpn::jsoncpp)
    add_subdirectory(opencpn-libs/webconfig)
    target_link_libraries(${PACKAGE_NAME} ocpn::webconfig)
    target_sources(
      ${PACKAGE_NAME} PRIVATE ${CMAKE_SOURCE_DIR}/include/objsearchwebconfig.h
                              ${CMAKE_SOURCE_DIR}/src/objsearchwebconfig.cpp)
  elseif(WITH_TESTS)
    enable_testing()
    add_subdirectory(opencpn-libs/jsoncpp)
    add_subdirectory(opencpn-libs/webconfig)
    add_executable(
      webconfig_test
      tests/webconfig_test.cpp src/objsearchwebconfig.cpp
      wxsqlite3-5.0.2/src/wxsqlite3.cpp
      sqlite3mc-2.6.1-sqlite-3.54.0-amalgamation/sqlite3mc_amalgamation.c)
    target_link_libraries(webconfig_test ocpn::jsoncpp ocpn::webconfig
                          ${wxWidgets_LIBRARIES})
    add_test(NAME webconfig COMMAND webconfig_test)
  endif()
  # Add libraries required by this plugin
  if(WIN32)
    # add_subdirectory("${CMAKE_SOURCE_DIR}/opencpn-libs/WindowsHeaders")
    # target_link_libraries(${PACKAGE_NAME} windows::headers)
  endif()

endmacro()
