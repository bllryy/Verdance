cmake_minimum_required(VERSION 3.31)
project(Verdance.BinaryNinja CXX)

# Binary Ninja install and API checkout. The API revision must match the installed
# core, otherwise the plugin is rejected at load time.
set(_bn_install_default "$ENV{HOME}/binaryninja")
set(_bn_plugins_default "$ENV{HOME}/.binaryninja/plugins")

set(BN_INSTALL_DIR "${_bn_install_default}" CACHE PATH "Binary Ninja installation directory")
set(BN_USER_PLUGINS_DIR "${_bn_plugins_default}" CACHE PATH "Binary Ninja user plugin directory")
set(BN_API_PATH "" CACHE PATH "Local binaryninja-api checkout matching the installed Binary Ninja")
set(BN_API_REVISION "775c3b5eed8598217b20e1087afe7aa092a9b4b1" CACHE STRING
    "binaryninja-api revision matching BN_INSTALL_DIR/api_REVISION.txt")

if(NOT EXISTS "${BN_INSTALL_DIR}")
    message(FATAL_ERROR "Binary Ninja installation not found at '${BN_INSTALL_DIR}'. Set BN_INSTALL_DIR.")
endif()

# UI headers are not required for an architecture/view plugin, and the headless
# build keeps the dependency surface small.
set(HEADLESS ON CACHE BOOL "" FORCE)

if(BN_API_PATH AND EXISTS "${BN_API_PATH}/CMakeLists.txt")
    message(STATUS "Using local binaryninja-api checkout: ${BN_API_PATH}")
    add_subdirectory("${BN_API_PATH}" "${CMAKE_BINARY_DIR}/binaryninja-api" EXCLUDE_FROM_ALL)
else()
    FetchContent_Declare(binaryninjaapi
        GIT_REPOSITORY https://github.com/Vector35/binaryninja-api.git
        GIT_TAG ${BN_API_REVISION}
        EXCLUDE_FROM_ALL
    )
    FetchContent_MakeAvailable(binaryninjaapi)
endif()

# Small compiler driver used to build realistic test samples. It is deliberately
# independent of Binary Ninja so it can run in CI or on a developer machine.
add_executable(Verdance.LuauCompile tools/LuauCompile.cpp)
target_link_libraries(Verdance.LuauCompile PRIVATE Luau.Compiler Luau.Ast)
target_compile_features(Verdance.LuauCompile PRIVATE cxx_std_23)
set_target_properties(Verdance.LuauCompile PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/out/bin")

add_executable(Verdance.LuauRun tools/LuauRun.cpp)
target_link_libraries(Verdance.LuauRun PRIVATE Luau.VM)
target_compile_features(Verdance.LuauRun PRIVATE cxx_std_23)
set_target_properties(Verdance.LuauRun PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/out/bin")

# Bytecode parsing/image layer, independent of Binary Ninja so it can be tested
# in CI and from the command line.
add_library(Verdance.BinaryNinja.Core STATIC
    src/Image.cpp
    src/Intrinsics.cpp
    include/Image.hpp
    include/Intrinsics.hpp
)
target_include_directories(Verdance.BinaryNinja.Core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(Verdance.BinaryNinja.Core PUBLIC Verdance.Decompiler)
target_compile_features(Verdance.BinaryNinja.Core PUBLIC cxx_std_23)

add_executable(Verdance.BinaryNinja.Verify tools/Verify.cpp)
target_link_libraries(Verdance.BinaryNinja.Verify PRIVATE Verdance.BinaryNinja.Core)
target_compile_features(Verdance.BinaryNinja.Verify PRIVATE cxx_std_23)
set_target_properties(Verdance.BinaryNinja.Verify PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/out/bin")

# Per-proto decompilation probe. Kept out of the default build; used to debug
# function-level output when a nested proto is decompiled in isolation.
add_executable(Verdance.BinaryNinja.DumpProto EXCLUDE_FROM_ALL tools/DumpProto.cpp)
target_link_libraries(Verdance.BinaryNinja.DumpProto PRIVATE Verdance.BinaryNinja.Core)
target_compile_features(Verdance.BinaryNinja.DumpProto PRIVATE cxx_std_23)
set_target_properties(Verdance.BinaryNinja.DumpProto PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/out/bin")

add_custom_target(Verdance.BinaryNinja.Check
    COMMAND "$<TARGET_FILE:Verdance.BinaryNinja.Verify>" "${CMAKE_CURRENT_SOURCE_DIR}/samples/kitchen_sink.luac"
    COMMAND "$<TARGET_FILE:Verdance.BinaryNinja.Verify>" "${CMAKE_CURRENT_SOURCE_DIR}/samples/kitchen_sink_O0.luac"
    COMMAND "$<TARGET_FILE:Verdance.BinaryNinja.Verify>" "${CMAKE_CURRENT_SOURCE_DIR}/samples/stress.luac"
    COMMAND "$<TARGET_FILE:Verdance.BinaryNinja.Verify>" "${CMAKE_CURRENT_SOURCE_DIR}/samples/stress_O0.luac"
    COMMAND "$<TARGET_FILE:Verdance.BinaryNinja.Verify>" "${CMAKE_CURRENT_SOURCE_DIR}/samples/renamers.luac"
    DEPENDS Verdance.BinaryNinja.Verify
    COMMENT "Verifying checked-in Luau bytecode fixtures"
    VERBATIM)

add_library(Verdance.BinaryNinja SHARED
    src/Architecture.cpp
    src/Plugin.cpp
    src/View.cpp
    include/Architecture.hpp
    include/View.hpp
    README.md
)
target_include_directories(Verdance.BinaryNinja PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(Verdance.BinaryNinja PRIVATE Verdance.BinaryNinja.Core binaryninjaapi)
target_compile_features(Verdance.BinaryNinja PRIVATE cxx_std_23)
set_target_properties(Verdance.BinaryNinja PROPERTIES
    PREFIX ""
    OUTPUT_NAME "Verdance.BinaryNinja"
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
)

install(TARGETS Verdance.BinaryNinja
    RUNTIME DESTINATION "${BN_USER_PLUGINS_DIR}" COMPONENT VerdancePlugin
    LIBRARY DESTINATION "${BN_USER_PLUGINS_DIR}" COMPONENT VerdancePlugin)
