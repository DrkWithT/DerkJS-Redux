cmake_minimum_required(VERSION 4.2.0)

project(derkjs)

add_library(derkjs_impl)
target_sources(
    derkjs_impl
    PUBLIC FILE_SET derkjs_impl_modules
    TYPE CXX_MODULES
    FILES src/derkjs_impl/derkjs.ixx
    src/derkjs_impl/frontend/lexicals.ixx
    src/derkjs_impl/frontend/ast.ixx
    src/derkjs_impl/frontend/parse.ixx
)

add_executable(derkjs_tco src/main_tco.cpp)

if (CMAKE_BUILD_TYPE STREQUAL "Debug" OR CMAKE_BUILD_TYPE STREQUAL "RelWithDebInfo")
    message(NOTICE "Sanitizers are enabled for this ${CMAKE_BUILD_TYPE} build.")
    target_link_options(derkjs_impl PRIVATE "-fsanitize=address")
endif()

if (DEFINED SETUP_USES_CLANG)
    set_property(SOURCE src/derkjs_impl/runtime/vm.ixx APPEND PROPERTY COMPILE_OPTIONS "-foptimize-sibling-calls")
    target_link_directories(derkjs_tco PUBLIC ${CMAKE_RUNTIME_OUTPUT_DIRECTORY} PUBLIC ${MY_LLVM_LIBCXX_DIR})
else ()
    message(WARNING "This project is mainly developed on Clang 21+ via macOS Homebrew. Build support on Linux distros may be wonky.")
    target_link_directories(derkjs_tco PUBLIC ${CMAKE_RUNTIME_OUTPUT_DIRECTORY})
endif ()

target_link_libraries(derkjs_tco PUBLIC derkjs_impl)
message(NOTICE "Executable at: ./build/derkjs_tco")

# enable_testing()
# add_subdirectory(tests)
