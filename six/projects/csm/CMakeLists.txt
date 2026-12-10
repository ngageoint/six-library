if (MSVC)
    # We are including headers from an external library (CSMAPI) and we can't change it to fix these problems
    add_compile_options(/wd4251) # class '...' needs to have dll-interface to be used by clients of class '...'
    add_compile_options(/wd4275) # non dll-interface class '...' used as base for dll-interface class '...'
    add_compile_options(/wd4267) # conversion from '...' to '...'
    add_compile_options(/wd4996) # '...': This function or variable may be unsafe
    add_compile_options(/wd4244) # 'return': conversion from '...' to '...'
endif()

add_subdirectory(external)

set(MODULE_NAME csm-plugin)

# construct final plugin filename
file(READ "../../modules/c++/six/include/six/Version.h" version_source)
string(REGEX MATCH "#define SIX_VERSION_MAJOR[ \t]+([0-9]+)" _ ${version_source})
set(PLUGIN_VERSION "${CMAKE_MATCH_1}")
string(REGEX MATCH "#define SIX_VERSION_MINOR[ \t]+([0-9]+)" _ ${version_source})
set(PLUGIN_VERSION "${PLUGIN_VERSION}${CMAKE_MATCH_1}")
string(REGEX MATCH "#define SIX_VERSION_PATCH[ \t]+([0-9]+)" _ ${version_source})
set(PLUGIN_VERSION "${PLUGIN_VERSION}${CMAKE_MATCH_1}")

if ("${PLUGIN_VERSION}" STREQUAL "")
    message(FATAL_ERROR "Could not extract CSM plugin version string from source code.")
endif()

message("Extracted CSM plugin version string ${PLUGIN_VERSION} from source")

if("${CMAKE_SYSTEM_NAME}" MATCHES "Linux")
    set(PLATFORM_NAME "linux")
    set(PLUGIN_SUFFIX "")
elseif("${CMAKE_SYSTEM_NAME}" MATCHES "Windows")
    set(PLATFORM_NAME "win")
    set(PLUGIN_SUFFIX "[U]")
else()
    message(FATAL_ERROR "Platform not recognized.  Unable to determine CSM plugin filename.")
endif()

set(PLUGIN_FILENAME "SIX_SAR_CACI_${PLUGIN_VERSION}_${PLATFORM_NAME}_CSM${csmapi_VERSION}${PLUGIN_SUFFIX}")

# Build two libraries:
#
# (1) A shared library which is the CSM plugin itself.  This receives a special
# name which is the delivered file name.
#
# (2) A static library, which is to only be used for unit testing.
file(GLOB SOURCES source/*.cpp)

# Shared library version (the CSM plugin)
#
# This cannot use coda_add_module because we need to set the final filename so
# it is not libcsm-plugin.so.  This means some of these are duplicated from
# CodaBuild.cmake.
add_library(${MODULE_NAME} SHARED ${SOURCES})
target_link_libraries(${MODULE_NAME} scene-c++ six.sicd-c++ six.sidd-c++ CSMAPI)
target_include_directories(${MODULE_NAME} PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
set_target_properties(${MODULE_NAME} PROPERTIES PREFIX "" OUTPUT_NAME "${PLUGIN_FILENAME}")

# Manually need to create install target
set(CODA_EXPORT_SET_NAME "${CMAKE_PROJECT_NAME}Targets")
install(TARGETS ${MODULE_NAME}
        EXPORT ${CODA_EXPORT_SET_NAME}
        LIBRARY DESTINATION "share/CSM/plugins/")

# These tests run using the non-static version of the CSMAPI so they can load
# external plugins from dll or so files.  These need to be in a different target
# group than the unit tests below (which use the static CSMAPI library), so this
# is mostly code copied from CodaBuild.cmake
set(test_group_tgt "${MODULE_NAME}_nonstatictests")
set(DEPS scene-c++ six.sicd-c++ six.sidd-c++ CSMAPI)

add_custom_target(${test_group_tgt})

file(GLOB_RECURSE local_tests RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" "tests/*.cpp")

foreach(test_src ${local_tests})
    # Use the base name of the source file as the name of the test
    get_filename_component(test_name "${test_src}" NAME_WE)
    set(test_target "${MODULE_NAME}_${test_name}")
    add_executable(${test_target} "${test_src}")
    set_target_properties(${test_target} PROPERTIES OUTPUT_NAME ${test_name})
    add_dependencies(${test_group_tgt} ${test_target})

    target_link_libraries(${test_target} PRIVATE ${DEPS})
    target_include_directories(${test_target} PRIVATE ${include_dirs})

    install(TARGETS ${test_target}
            ${CODA_INSTALL_OPTION}
            RUNTIME DESTINATION "bin")
endforeach()


# Static library version
#
# The unit test is statically linked against the CSMAPI and the SIX CSM
# functionality.  This is the only use for the static version of those two
# libraries.  By statically linking them, the unit test can run without any
# problems encountered in needing to specify where the two plugins (CSMAPI and
# SIX_CSM) exist.
set(TARGET_LANGUAGE c++)
coda_add_module(
    ${MODULE_NAME}-static
    SOURCES ${SOURCES}
    DEPS scene-c++ six.sicd-c++ six.sidd-c++ CSMAPI-static)
coda_add_tests(
    MODULE_NAME ${MODULE_NAME}-static
    DIRECTORY "unittests"
    UNITTEST)
