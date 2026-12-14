cmake_minimum_required(VERSION 3.15)

project(semver
    VERSION "1.0.1"
    HOMEPAGE_URL "https://github.com/Neargye/semver"
    DESCRIPTION "Header-only C++17 library for Semantic Versioning 2.0.0"
    LANGUAGES CXX
)

include(GNUInstallDirs)
string(COMPARE EQUAL "${CMAKE_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}" SEMVER_IS_TOP_LEVEL)

option(SEMVER_OPT_BUILD_EXAMPLES "Build semver examples" ${SEMVER_IS_TOP_LEVEL})
option(SEMVER_OPT_BUILD_TESTS "Build and perform semver tests" ${SEMVER_IS_TOP_LEVEL})
option(SEMVER_OPT_INSTALL "Generate and install semver target" ${SEMVER_IS_TOP_LEVEL})

add_library(semver INTERFACE)
add_library(semver::semver ALIAS semver)
set(INCLUDES "${CMAKE_CURRENT_SOURCE_DIR}/include")

file(STRINGS "${INCLUDES}/semver.hpp" semver_version_definitions
    REGEX "^#define SEMVER_VERSION_(MAJOR|MINOR|PATCH) [0-9]+$"
)
foreach(component IN ITEMS MAJOR MINOR PATCH)
    set(expected "#define SEMVER_VERSION_${component} ${PROJECT_VERSION_${component}}")
    if(NOT expected IN_LIST semver_version_definitions)
        message(FATAL_ERROR "Expected '${expected}' in include/semver.hpp for project version ${PROJECT_VERSION}")
    endif()
endforeach()
list(LENGTH semver_version_definitions definition_count)
if(NOT definition_count EQUAL 3)
    message(FATAL_ERROR "Duplicate SEMVER_VERSION definition in include/semver.hpp")
endif()

target_include_directories(semver
    INTERFACE
        $<BUILD_INTERFACE:${INCLUDES}>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_compile_features(semver INTERFACE cxx_std_17)

if(SEMVER_OPT_BUILD_EXAMPLES)
    add_subdirectory(example)
endif()

if(SEMVER_OPT_BUILD_TESTS)
    enable_testing()
    add_subdirectory(test)
endif()

if(SEMVER_OPT_INSTALL)
    include(CMakePackageConfigHelpers)
    set(semver_package_dir "${CMAKE_INSTALL_LIBDIR}/cmake/semver")
    set(semver_version_file "${CMAKE_CURRENT_BINARY_DIR}/semverConfigVersion.cmake")

    install(TARGETS semver EXPORT semver)
    set(semver_install_header "${CMAKE_CURRENT_BINARY_DIR}/CMakeFiles/semver-install/semver.hpp")
    configure_file("${INCLUDES}/semver.hpp" "${semver_install_header}" COPYONLY)
    install(FILES "${semver_install_header}"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
    )
    install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/${PROJECT_NAME}"
    )

    install(EXPORT semver
        FILE semverConfig.cmake
        NAMESPACE semver::
        DESTINATION "${semver_package_dir}"
    )
    export(EXPORT semver
        FILE "${CMAKE_CURRENT_BINARY_DIR}/semverConfig.cmake"
        NAMESPACE semver::
    )

    write_basic_package_version_file(
        "${semver_version_file}"
        VERSION "${PROJECT_VERSION}"
        COMPATIBILITY SameMajorVersion
        ARCH_INDEPENDENT
    )
    install(FILES "${semver_version_file}"
        DESTINATION "${semver_package_dir}"
    )
endif()
