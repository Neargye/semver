include(CheckCXXCompilerFlag)

set(SOURCES
    test_operators.cpp
    test_parse.cpp
    test_ranges.cpp
    test_range_queries.cpp
    test_to_string.cpp
    test_validation.cpp
    test_api.cpp
)

# Each first-use file is a separate translation unit; see the comment at the top of each file.
set(CONSTEXPR_SOURCES
    constexpr/range.cpp
    constexpr/range_text.cpp
    constexpr/diagnose.cpp
    constexpr/parse.cpp
    constexpr/queries.cpp
    constexpr/inc.cpp
    constexpr/to_string.cpp
    constexpr/literal.cpp
)

if(MSVC OR CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    set(SEMVER_MSVC_FRONTEND ON)
else()
    set(SEMVER_MSVC_FRONTEND OFF)
endif()

if(SEMVER_MSVC_FRONTEND)
    list(APPEND SOURCES test_windows_minmax.cpp)
    set(OPTIONS /W4 /WX /FS)
    check_cxx_compiler_flag(/permissive- HAS_PERMISSIVE_FLAG)
    if(HAS_PERMISSIVE_FLAG)
        set(OPTIONS ${OPTIONS} /permissive-)
    endif()
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set(CMAKE_VERBOSE_MAKEFILE ON)
    set(OPTIONS -Wall -Wextra -Wundef -pedantic-errors -Werror)
endif()

# The doctest runner is compiled once and shared by every doctest target.
# It does not include semver.hpp, so mixing standards across targets does not mix semver configurations.
function(make_test_main target)
    add_library(${target} OBJECT test.cpp)
    target_compile_definitions(${target} PUBLIC DOCTEST_CONFIG_USE_STD_HEADERS ${ARGN})
    target_compile_options(${target} PRIVATE ${OPTIONS})
    target_include_directories(${target} SYSTEM PUBLIC 3rdparty/doctest)
    set_target_properties(${target} PROPERTIES CXX_EXTENSIONS OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
endfunction()

make_test_main(${PROJECT_NAME}-test-main)

# Shared setup of a test executable: warnings, the semver target, and a pinned standard.
# std is a CXX_STANDARD value, or empty when the caller passes the standard flag itself.
function(setup_test_target target std)
    target_compile_options(${target} PRIVATE ${OPTIONS})
    target_link_libraries(${target} PRIVATE ${PROJECT_NAME})
    set_target_properties(${target} PROPERTIES CXX_EXTENSIONS OFF)
    if(std)
        target_compile_features(${target} PRIVATE cxx_std_${std})
        set_target_properties(${target} PROPERTIES CXX_STANDARD ${std} CXX_STANDARD_REQUIRED ON)
    endif()
endfunction()

function(make_test target std)
    cmake_parse_arguments(PARSE_ARGV 2 TEST "" "MAIN" "SOURCES;DEFINITIONS")
    if(NOT TEST_MAIN)
        set(TEST_MAIN ${PROJECT_NAME}-test-main)
    endif()
    add_executable(${target} ${TEST_SOURCES})
    setup_test_target(${target} "${std}")
    target_compile_definitions(${target} PRIVATE ${TEST_DEFINITIONS})
    target_link_libraries(${target} PRIVATE ${TEST_MAIN})
    add_test(NAME ${target} COMMAND ${target})
endfunction()

function(make_config_test target std)
    add_executable(${target} test_config.cpp)
    setup_test_target(${target} ${std})
    target_compile_definitions(${target} PRIVATE SEMVER_CONFIG_FILE=\"semver_test_config.hpp\" ${ARGN})
    target_include_directories(${target} PRIVATE config)
    add_test(NAME ${target} COMMAND ${target})
endfunction()

function(make_standalone_test target std)
    add_executable(${target} test_standalone.cpp)
    target_compile_definitions(${target} PRIVATE
        SEMVER_TEST_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
        SEMVER_TEST_VERSION_MINOR=${PROJECT_VERSION_MINOR}
        SEMVER_TEST_VERSION_PATCH=${PROJECT_VERSION_PATCH}
    )
    setup_test_target(${target} ${std})
    add_test(NAME ${target} COMMAND ${target})
endfunction()

# Known flag values: a flag that wrongly becomes 0 would silently disable the constexpr tests.
function(expect_constexpr_flags target core optional ranges)
    target_compile_definitions(${target} PRIVATE
        SEMVER_TEST_EXPECT_CONSTEXPR_CORE=${core}
        SEMVER_TEST_EXPECT_CONSTEXPR_OPTIONAL=${optional}
        SEMVER_TEST_EXPECT_CONSTEXPR_RANGES=${ranges}
        SEMVER_TEST_EXPECT_CONSTEVAL_LITERAL=${core}
    )
endfunction()

# The compile-fail targets are built by ctest, which then checks the static_assert text.
function(make_compile_fail_test case_name case_id expected_text)
    set(target ${PROJECT_NAME}-compile-fail-${case_name})
    add_executable(${target} EXCLUDE_FROM_ALL compile_fail.cpp)
    # C++17 reports the static_assert; C++20 reports the requires clause first.
    setup_test_target(${target} 17)
    target_compile_definitions(${target} PRIVATE SEMVER_COMPILE_FAIL_CASE=${case_id})
    add_test(
        NAME ${target}
        COMMAND ${CMAKE_COMMAND}
            "-DBUILD_DIR=${CMAKE_BINARY_DIR}"
            "-DTARGET_NAME=${target}"
            "-DCONFIG=$<CONFIG>"
            "-DEXPECTED_TEXT=${expected_text}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/check_compile_fail.cmake"
    )
    set_tests_properties(${target} PROPERTIES RUN_SERIAL TRUE)
endfunction()

make_test(${PROJECT_NAME}-cpp17.t 17 SOURCES ${SOURCES})
make_config_test(${PROJECT_NAME}-config-cpp17.t 17)
make_standalone_test(${PROJECT_NAME}-standalone-cpp17.t 17)
if(SEMVER_MSVC_FRONTEND)
    expect_constexpr_flags(${PROJECT_NAME}-standalone-cpp17.t 0 0 0)
endif()
# The regular-expression oracle is slow to build and run, so it uses one standard only.
make_test(${PROJECT_NAME}-oracle-cpp17.t 17 SOURCES test_oracle.cpp)

# Global allocation replacement must not affect doctest or other test executables.
add_executable(${PROJECT_NAME}-allocation-failure.t test_allocation_failure.cpp)
setup_test_target(${PROJECT_NAME}-allocation-failure.t 17)
if(SEMVER_MSVC_FRONTEND)
    # Debug string proxies allocate inside noexcept STL constructors. Injecting failure there
    # terminates even without semver; isolate buffer failures without changing the other tests.
    target_compile_definitions(${PROJECT_NAME}-allocation-failure.t PRIVATE _ITERATOR_DEBUG_LEVEL=0)
endif()
add_test(NAME ${PROJECT_NAME}-allocation-failure.t COMMAND ${PROJECT_NAME}-allocation-failure.t)

# Error reporting without exceptions: the default std::abort() path, a SEMVER_THROW(msg) handler, and
# SEMVER_NOEXCEPTION with exceptions enabled. With exceptions enabled, a SEMVER_THROW(msg) handler may throw its own type.
if(SEMVER_MSVC_FRONTEND)
    set(NO_EXCEPTIONS_OPTIONS /EHs-c- /D_HAS_EXCEPTIONS=0)
else()
    set(NO_EXCEPTIONS_OPTIONS -fno-exceptions)
endif()
function(make_no_exceptions_test variant std)
    set(target ${PROJECT_NAME}-${variant}-cpp${std}.t)
    add_executable(${target} test_no_exceptions.cpp)
    setup_test_target(${target} ${std})
    target_compile_definitions(${target} PRIVATE ${ARGN})
    if(NOT variant MATCHES "^(noexception-macro|throwing-hook)$")
        target_compile_options(${target} PRIVATE ${NO_EXCEPTIONS_OPTIONS})
    endif()
    add_test(NAME ${target} COMMAND ${target})
endfunction()
make_no_exceptions_test(no-exceptions 17)
make_no_exceptions_test(throw-hook 17 SEMVER_TEST_THROW_HOOK)
make_no_exceptions_test(noexception-macro 17 SEMVER_NOEXCEPTION)
make_no_exceptions_test(throwing-hook 17 SEMVER_TEST_THROWING_HOOK)

make_compile_fail_test(bool-component 1 "semver: I1 must be an unsigned integral type")
make_compile_fail_test(signed-component 2 "semver: I1 must be an unsigned integral type")
make_compile_fail_test(cv-component 3 "semver: I1 must be an unsigned integral type")
make_compile_fail_test(char-minor 4 "semver: I2 must be an unsigned integral type")
make_compile_fail_test(floating-patch 5 "semver: I3 must be an unsigned integral type")
make_compile_fail_test(zero-input-length 6 "semver: SEMVER_MAX_INPUT_LENGTH must be a positive integer")
make_compile_fail_test(negative-input-length 7 "semver: SEMVER_MAX_INPUT_LENGTH must be a positive integer")
make_compile_fail_test(signed-valid 8 "semver: I1, I2, and I3 must be unsigned integral types")
make_compile_fail_test(bool-diagnose 9 "semver: I1, I2, and I3 must be unsigned integral types")
make_compile_fail_test(signed-diagnose-range 10 "semver: I1, I2, and I3 must be unsigned integral types")

if("cxx_std_20" IN_LIST CMAKE_CXX_COMPILE_FEATURES)
    make_config_test(${PROJECT_NAME}-config-cpp20.t 20 SEMVER_TEST_LEGACY_OPTIONAL)

    if(NOT SEMVER_MSVC_FRONTEND)
        # libstdc++ debug containers change the ABI, so this target needs its own runner.
        make_test_main(${PROJECT_NAME}-test-main-glibcxx-debug _GLIBCXX_DEBUG)
        make_test(${PROJECT_NAME}-glibcxx-debug-cpp20.t 20
            MAIN ${PROJECT_NAME}-test-main-glibcxx-debug
            SOURCES constexpr/range.cpp constexpr/range_text.cpp constexpr/inc.cpp)
    endif()
endif()

set(SEMVER_TEST_LATEST_STANDARD "")
foreach(std IN ITEMS 20 23 26)
    if("cxx_std_${std}" IN_LIST CMAKE_CXX_COMPILE_FEATURES)
        make_test(${PROJECT_NAME}-cpp${std}.t ${std} SOURCES ${SOURCES})
        make_test(${PROJECT_NAME}-constexpr-cpp${std}.t ${std} SOURCES ${CONSTEXPR_SOURCES})
        set(SEMVER_TEST_LATEST_STANDARD ${std})
    endif()
endforeach()

if(SEMVER_TEST_LATEST_STANDARD)
    make_standalone_test(${PROJECT_NAME}-standalone-cpp${SEMVER_TEST_LATEST_STANDARD}.t ${SEMVER_TEST_LATEST_STANDARD})
    if(SEMVER_MSVC_FRONTEND AND CMAKE_CXX_COMPILER_ID STREQUAL "MSVC" AND MSVC_VERSION GREATER_EQUAL 1940)
        expect_constexpr_flags(${PROJECT_NAME}-standalone-cpp${SEMVER_TEST_LATEST_STANDARD}.t 1 1 1)
    elseif(SEMVER_MSVC_FRONTEND AND (CMAKE_CXX_COMPILER_ID MATCHES "Clang" OR MSVC_VERSION LESS 1930))
        # clang-cl and MSVC 2019.
        expect_constexpr_flags(${PROJECT_NAME}-standalone-cpp${SEMVER_TEST_LATEST_STANDARD}.t 1 0 0)
    endif()
    make_no_exceptions_test(no-exceptions ${SEMVER_TEST_LATEST_STANDARD})
    make_no_exceptions_test(throw-hook ${SEMVER_TEST_LATEST_STANDARD} SEMVER_TEST_THROW_HOOK)
endif()

# CMake 3.28/3.29 do not know C++26 for every compiler that accepts it.
if(NOT "cxx_std_26" IN_LIST CMAKE_CXX_COMPILE_FEATURES AND NOT SEMVER_MSVC_FRONTEND AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    check_cxx_compiler_flag(-std=c++26 SEMVER_HAS_CPP26_FLAG)
    if(SEMVER_HAS_CPP26_FLAG)
        make_test(${PROJECT_NAME}-cpp26.t "" SOURCES ${SOURCES})
        make_test(${PROJECT_NAME}-constexpr-cpp26.t "" SOURCES ${CONSTEXPR_SOURCES})
        foreach(target IN ITEMS ${PROJECT_NAME}-cpp26.t ${PROJECT_NAME}-constexpr-cpp26.t)
            target_compile_options(${target} PRIVATE -std=c++26)
        endforeach()
    endif()
endif()
