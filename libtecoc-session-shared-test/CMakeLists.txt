cmake_minimum_required(VERSION 3.16)

project(libtecoc_session_shared_test C)

find_path(LIBTECOC_INCLUDE_DIR
	NAMES libtecoc.h)

find_library(LIBTECOC_LIBRARY
	NAMES tecoc)

if(NOT LIBTECOC_INCLUDE_DIR)
	message(FATAL_ERROR "Could not find libtecoc.h in system include paths")
endif()

if(NOT LIBTECOC_LIBRARY)
	message(FATAL_ERROR "Could not find libtecoc shared library in system library paths")
endif()

add_executable(demo demo.c)
target_include_directories(demo PRIVATE ${LIBTECOC_INCLUDE_DIR})
target_link_libraries(demo PRIVATE ${LIBTECOC_LIBRARY})
