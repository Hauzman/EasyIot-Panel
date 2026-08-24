cmake_minimum_required(VERSION 3.16)

get_filename_component(PROJECT_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)

file(READ "${PROJECT_ROOT}/version.txt" VERSION_TEXT)
string(STRIP "${VERSION_TEXT}" PROJECT_VERSION)
if(NOT PROJECT_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
    message(FATAL_ERROR "version.txt must contain one semantic version")
endif()

file(READ "${PROJECT_ROOT}/CMakeLists.txt" ROOT_CMAKE)
if(NOT ROOT_CMAKE MATCHES "file\\(READ .*version.txt")
    message(FATAL_ERROR "CMakeLists.txt does not derive its version from version.txt")
endif()

file(READ "${PROJECT_ROOT}/TODO.md" TODO_TEXT)
string(REGEX MATCH "Current checkpoint: v([0-9]+\\.[0-9]+\\.[0-9]+)"
       TODO_VERSION_MATCH "${TODO_TEXT}")
if(NOT TODO_VERSION_MATCH)
    message(FATAL_ERROR "TODO.md has no semantic Current checkpoint")
endif()
set(TODO_VERSION "${CMAKE_MATCH_1}")

file(READ "${PROJECT_ROOT}/CHANGELOG.md" CHANGELOG_TEXT)
string(REGEX MATCH "## \\[([0-9]+\\.[0-9]+\\.[0-9]+)\\]"
       CHANGELOG_VERSION_MATCH "${CHANGELOG_TEXT}")
if(NOT CHANGELOG_VERSION_MATCH)
    message(FATAL_ERROR "CHANGELOG.md has no released semantic-version heading")
endif()
set(CHANGELOG_VERSION "${CMAKE_MATCH_1}")

if(NOT PROJECT_VERSION STREQUAL TODO_VERSION OR
   NOT PROJECT_VERSION STREQUAL CHANGELOG_VERSION)
    message(FATAL_ERROR
            "Version mismatch: CMake=${PROJECT_VERSION}, "
            "TODO=${TODO_VERSION}, changelog=${CHANGELOG_VERSION}")
endif()

message(STATUS "EasyIot-Panel milestone metadata agrees at v${PROJECT_VERSION}")
