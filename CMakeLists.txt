cmake_minimum_required(VERSION 3.20)
project(recomp_remix_api VERSION 1.0.0 LANGUAGES C)

include(CTest)

option(RECOMP_REMIX_API_BUILD_SAMPLE "Build the small public sample core" OFF)

add_library(recomp_remix_api_headers INTERFACE)
add_library(recomp-remix-api::headers ALIAS recomp_remix_api_headers)
target_include_directories(recomp_remix_api_headers INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>)
target_compile_features(recomp_remix_api_headers INTERFACE c_std_11)

add_library(recomp_remix_stub STATIC src/recomp_remix_stub.c)
add_library(recomp-remix-api::stub ALIAS recomp_remix_stub)
target_link_libraries(recomp_remix_stub PUBLIC recomp-remix-api::headers)
set_target_properties(recomp_remix_stub PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    target_compile_definitions(recomp_remix_stub PRIVATE _CRT_SECURE_NO_WARNINGS)
    target_compile_options(recomp_remix_stub PRIVATE /W4)
else()
    target_compile_options(recomp_remix_stub PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(RECOMP_REMIX_API_BUILD_SAMPLE OR BUILD_TESTING)
    add_library(recomp_remix_sample_core STATIC
        samples/sample_core/recomp_remix_sample_core.c)
    add_library(recomp-remix-api::sample_core ALIAS recomp_remix_sample_core)
    target_link_libraries(recomp_remix_sample_core PUBLIC recomp-remix-api::headers)
    set_target_properties(recomp_remix_sample_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
    if(MSVC)
        target_compile_definitions(recomp_remix_sample_core PRIVATE _CRT_SECURE_NO_WARNINGS)
        target_compile_options(recomp_remix_sample_core PRIVATE /W4)
    else()
        target_compile_options(recomp_remix_sample_core PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endif()

if(BUILD_TESTING)
    add_executable(recomp_remix_stub_test tests/recomp_remix_api_test.c)
    target_compile_definitions(recomp_remix_stub_test PRIVATE
        RRMX_TEST_EXPECT_STUB=1
        RRMX_TEST_EXAMPLES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/examples")
    target_link_libraries(recomp_remix_stub_test PRIVATE recomp-remix-api::stub)
    if(MSVC)
        target_compile_definitions(recomp_remix_stub_test PRIVATE _CRT_SECURE_NO_WARNINGS)
        target_compile_options(recomp_remix_stub_test PRIVATE /W4)
    else()
        target_compile_options(recomp_remix_stub_test PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME recomp_remix_stub COMMAND recomp_remix_stub_test)

    add_executable(recomp_remix_sample_core_test tests/recomp_remix_api_test.c)
    target_compile_definitions(recomp_remix_sample_core_test PRIVATE
        RRMX_TEST_EXPECT_STUB=0
        RRMX_TEST_EXAMPLES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/examples")
    target_link_libraries(recomp_remix_sample_core_test PRIVATE recomp-remix-api::sample_core)
    if(MSVC)
        target_compile_definitions(recomp_remix_sample_core_test PRIVATE _CRT_SECURE_NO_WARNINGS)
        target_compile_options(recomp_remix_sample_core_test PRIVATE /W4)
    else()
        target_compile_options(recomp_remix_sample_core_test PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME recomp_remix_sample_core COMMAND recomp_remix_sample_core_test)
endif()
