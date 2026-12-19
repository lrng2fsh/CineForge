cmake_minimum_required(VERSION 3.20)
project(CineForgeGodot LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
# godot-cpp 4.3 selects its MSVC CRT from CMAKE_BUILD_TYPE at configure
# time, even with multi-config generators. Expose only the matching config
# to prevent /MD vs /MDd and _ITERATOR_DEBUG_LEVEL mismatches.
get_property(is_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(is_multi_config)
    if(NOT CMAKE_BUILD_TYPE)
        set(CMAKE_BUILD_TYPE Release CACHE STRING "Godot build configuration" FORCE)
    endif()
    set(valid_configs Debug Release RelWithDebInfo MinSizeRel)
    if(NOT CMAKE_BUILD_TYPE IN_LIST valid_configs)
        message(FATAL_ERROR "Unsupported Godot build configuration: ${CMAKE_BUILD_TYPE}")
    endif()
    set(CMAKE_CONFIGURATION_TYPES "${CMAKE_BUILD_TYPE}" CACHE STRING
        "Only the configured godot-cpp build type is supported" FORCE)
elseif(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Godot build configuration" FORCE)
endif()

if(MSVC)
    # Match the explicit dynamic CRT flags in pinned godot-cpp.
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
endif()

set(CINEFORGE_GODOT_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/demo/bin"
    CACHE PATH "Directory for the compiled Godot extension")

include(FetchContent)
FetchContent_Declare(godot_cpp GIT_REPOSITORY https://github.com/godotengine/godot-cpp.git GIT_TAG godot-4.3-stable GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(godot_cpp)
add_library(cineforge_godot SHARED extension.cpp ../../engine/core.cpp)
target_include_directories(cineforge_godot PRIVATE ../../engine)
target_link_libraries(cineforge_godot PRIVATE godot-cpp)
set_target_properties(cineforge_godot PROPERTIES PREFIX "" OUTPUT_NAME cineforge LIBRARY_OUTPUT_DIRECTORY "${CINEFORGE_GODOT_OUTPUT_DIRECTORY}" RUNTIME_OUTPUT_DIRECTORY "${CINEFORGE_GODOT_OUTPUT_DIRECTORY}")
foreach(config DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
set_target_properties(cineforge_godot PROPERTIES LIBRARY_OUTPUT_DIRECTORY_${config} "${CINEFORGE_GODOT_OUTPUT_DIRECTORY}" RUNTIME_OUTPUT_DIRECTORY_${config} "${CINEFORGE_GODOT_OUTPUT_DIRECTORY}")
endforeach()
