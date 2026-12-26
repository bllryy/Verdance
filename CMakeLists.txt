cmake_minimum_required(VERSION 3.31)
project(Verdance)

# Product version reported by the server and release binaries. Empty derives from the
# checked-out tag so local builds and release workflows share one source of truth.
set(VERDANCE_VERSION "" CACHE STRING "Product version reported by Verdance (default: git describe)")
# An explicit cache value is an override. An empty value is re-derived at build time so incremental
# builds pick up a new checkout or a dirty working tree.
set(VERDANCE_VERSION_OVERRIDE "${VERDANCE_VERSION}")
if (VERDANCE_VERSION STREQUAL "")
    find_package(Git QUIET)
    if (Git_FOUND)
        # git describe walks up to a parent repository. Only use it when the discovered worktree
        # is this source tree, so an export unpacked inside another checkout keeps the fallback.
        execute_process(
                COMMAND "${GIT_EXECUTABLE}" rev-parse --show-toplevel
                WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
                OUTPUT_VARIABLE VERDANCE_GIT_TOPLEVEL
                OUTPUT_STRIP_TRAILING_WHITESPACE
                RESULT_VARIABLE VERDANCE_GIT_TOPLEVEL_RESULT
                ERROR_QUIET
        )
        if (VERDANCE_GIT_TOPLEVEL_RESULT EQUAL 0 AND VERDANCE_GIT_TOPLEVEL)
            file(REAL_PATH "${CMAKE_CURRENT_SOURCE_DIR}" VERDANCE_SOURCE_REAL)
            file(REAL_PATH "${VERDANCE_GIT_TOPLEVEL}" VERDANCE_GIT_TOPLEVEL_REAL)
            if (VERDANCE_SOURCE_REAL STREQUAL VERDANCE_GIT_TOPLEVEL_REAL)
                execute_process(
                        COMMAND "${GIT_EXECUTABLE}" describe --tags --always --dirty
                        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
                        OUTPUT_VARIABLE VERDANCE_GIT_DESCRIBE
                        OUTPUT_STRIP_TRAILING_WHITESPACE
                        RESULT_VARIABLE VERDANCE_GIT_DESCRIBE_RESULT
                        ERROR_QUIET
                )
                if (VERDANCE_GIT_DESCRIBE_RESULT EQUAL 0 AND NOT "${VERDANCE_GIT_DESCRIBE}" STREQUAL "")
                    set(VERDANCE_VERSION "${VERDANCE_GIT_DESCRIBE}")
                endif ()
            endif ()
        endif ()
    endif ()
    if (VERDANCE_VERSION STREQUAL "")
        set(VERDANCE_VERSION "0.0.0-dev")
    endif ()
endif ()
message(STATUS "Verdance version: ${VERDANCE_VERSION}")
# Preserve the complete value as a C++ string literal, including any semicolons or quotes.
string(REPLACE "\\" "\\\\" VERDANCE_VERSION_ESCAPED "${VERDANCE_VERSION}")
string(REPLACE "\"" "\\\"" VERDANCE_VERSION_ESCAPED "${VERDANCE_VERSION_ESCAPED}")
configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/VerdanceVersion.hpp.in"
        "${CMAKE_CURRENT_BINARY_DIR}/generated/VerdanceVersion.hpp"
        @ONLY
)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/generated/VerdanceVersionOverride.txt" "${VERDANCE_VERSION_OVERRIDE}")
add_custom_target(VerdanceVersionHeader
        COMMAND "${CMAKE_COMMAND}"
        "-DVERDANCE_SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
        "-DVERDANCE_VERSION_OVERRIDE_FILE=${CMAKE_CURRENT_BINARY_DIR}/generated/VerdanceVersionOverride.txt"
        "-DVERDANCE_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/generated/VerdanceVersion.hpp"
        "-DVERDANCE_GIT_EXECUTABLE=${GIT_EXECUTABLE}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/WriteVerdanceVersion.cmake"
        BYPRODUCTS "${CMAKE_CURRENT_BINARY_DIR}/generated/VerdanceVersion.hpp"
        VERBATIM
)

include(CTest)
include(CMakeDependentOption)
find_package(Threads REQUIRED)

option(BUILD_BINARY_NINJA_PLUGIN "Build the Verdance Binary Ninja architecture/view plugin" OFF)
if (BUILD_BINARY_NINJA_PLUGIN)
    # The plugin links the Verdance static libraries into a shared library, so
    # their objects must be relocatable on platforms that build the plugin as
    # a shared object on Linux.
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
endif ()


set(CMAKE_CXX_STANDARD 23)
option(USE_CCACHE "Use ccache as the compiler launcher when available." ON)

option(ALLOW_NON_STANDARD_MATH "Enable non-standard fast-math optimizations." OFF)
option(DEBUG_INFORMATION_EXTENSIVE "Emit extensive debug information." ON)
option(DEBUG_NO_INLINING "Disable function inlining for Debug builds." ON)
option(USE_LTO "Enable link-time optimization." OFF)

option(PRODUCTION_BUILD "Remove selected internal information from production builds." OFF)

option(ENABLE_PGO_CLANG_INSTRUMENT "Enable Clang PGO instrumentation." OFF)
option(ENABLE_PGO_CLANG_USE "Enable Clang PGO usage." OFF)

option(ENABLE_ASAN "Enable AddressSanitizer." OFF)
option(ENABLE_UBSAN "Enable UndefinedBehaviorSanitizer." OFF)
option(BUILD_LIBFUZZER "Build Verdance.FuzzTarget, the coverage-guided libFuzzer bytecode target (clang, GNU front-end)." OFF)
cmake_dependent_option(USE_MIMALLOC "Use mimalloc for Verdance-owned allocations." OFF "NOT ENABLE_ASAN" OFF)

if (CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "GNU")
    # Third-party C sources still use legacy declarations and pointer conversions.
    add_compile_options($<$<COMPILE_LANGUAGE:C>:-Wno-error=incompatible-pointer-types>)
    add_compile_options($<$<COMPILE_LANGUAGE:C>:-Wno-implicit-function-declaration>)
    add_compile_options($<$<COMPILE_LANGUAGE:C>:-Wno-deprecated-declarations>)
    add_compile_options($<$<COMPILE_LANGUAGE:C>:-Wno-unused-parameter>)
    if (CMAKE_C_COMPILER_ID MATCHES "Clang")
        add_compile_options($<$<COMPILE_LANGUAGE:C>:-Wno-c2y-extensions>)
    endif ()
endif ()


if (CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "GNU")
    if (USE_LTO AND (ENABLE_ASAN OR ENABLE_UBSAN))
        message(FATAL_ERROR "You must disable Link Time Optimization to use sanitisers.")
    endif ()

    if (ENABLE_ASAN AND ENABLE_UBSAN)
        add_compile_options(
                -fsanitize=address,undefined
        )
        add_link_options(
                -fsanitize=address,undefined
        )
    elseif (ENABLE_ASAN)
        add_compile_options(
                -fsanitize=address
        )
        add_link_options(
                -fsanitize=address
        )
    elseif (ENABLE_UBSAN)
        add_compile_options(
                -fsanitize=undefined
        )
        add_link_options(
                -fsanitize=undefined
        )
    endif ()

    if (BUILD_LIBFUZZER)
        # fuzzer-no-link without indirect-calls: clang 22 drops std::function destructor calls under that instrumentation
        add_compile_options(-fsanitize-coverage=inline-8bit-counters,pc-table,trace-cmp)
        add_link_options(-fsanitize=fuzzer-no-link)
    endif ()
endif ()

if (USE_CCACHE)
    include(cmake/ccache.cmake)
endif ()


include(FetchContent)
option(VERDANCE_FETCH_DEPENDENCIES "Allow CMake to fetch third-party dependencies" OFF)
if (NOT VERDANCE_FETCH_DEPENDENCIES)
    set(FETCHCONTENT_FULLY_DISCONNECTED ON)
endif ()
include(CheckCXXCompilerFlag)

function(append_supported_cxx_compile_options out_var)
    foreach (flag IN LISTS ARGN)
        string(MAKE_C_IDENTIFIER "VERDANCE_CXX_SUPPORTS_${flag}" flag_supported_var)
        check_cxx_compiler_flag("${flag}" "${flag_supported_var}")
        if (${flag_supported_var})
            list(APPEND ${out_var} "${flag}")
        endif ()
    endforeach ()

    set(${out_var} "${${out_var}}" PARENT_SCOPE)
endfunction()


set(LIBASSERT_USE_MAGIC_ENUM ON)
# libassert fetches cpptrace itself. Declaring the same revision first lets us patch it.
FetchContent_Declare(cpptrace
        GIT_REPOSITORY https://github.com/jeremy-rifkin/cpptrace.git
        GIT_TAG de1780287e0938c8b33a6dbc7fbdfb39da07f5bb # 1.0.1
        PATCH_COMMAND ${CMAKE_COMMAND}
            -D "HEADER=<SOURCE_DIR>/src/platform/platform.hpp"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/patches/treat-freebsd-as-linux.cmake"
)
FetchContent_Declare(libassert
        GIT_REPOSITORY https://github.com/jeremy-rifkin/libassert.git
        GIT_TAG v2.2.0
        PATCH_COMMAND ${CMAKE_COMMAND}
            -D "SOURCE_DIR=<SOURCE_DIR>"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/patches/libassert-add-algorithm-include.cmake"
        COMMAND ${CMAKE_COMMAND}
            -D "HEADER=<SOURCE_DIR>/src/common.hpp"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/patches/treat-freebsd-as-linux.cmake"
)
FetchContent_Declare(Luau
        GIT_REPOSITORY https://github.com/luau-lang/luau.git
        GIT_TAG 0.748
)
# Only the Luau libraries are used, not its command-line tools or its own tests.
set(LUAU_BUILD_CLI OFF CACHE BOOL "" FORCE)
set(LUAU_BUILD_TESTS OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(libassert Luau)

if (USE_MIMALLOC)
    set(MI_BUILD_SHARED OFF)
    set(MI_BUILD_STATIC ON)
    set(MI_BUILD_OBJECT OFF)
    set(MI_BUILD_TESTS OFF)
    set(MI_OVERRIDE OFF)
    set(MI_STATS OFF)
    FetchContent_Declare(mimalloc
            GIT_REPOSITORY https://github.com/microsoft/mimalloc.git
            GIT_TAG f8401befa675adb13b98decababd7fdc59572477
    )
    FetchContent_MakeAvailable(mimalloc)
endif ()

set(BOOST_INCLUDE_LIBRARIES beast json container CACHE STRING "Boost libraries required by Verdance" FORCE)
set(BOOST_ENABLE_CMAKE ON)
set(BOOST_SKIP_INSTALL_RULES ON)
set(BUILD_SHARED_LIBS OFF)
FetchContent_Declare(Boost
        URL https://github.com/boostorg/boost/releases/download/boost-1.86.0/boost-1.86.0-cmake.tar.xz
        URL_HASH SHA256=2c5ec5edcdff47ff55e27ed9560b0a0b94b07bd07ed9928b476150e16b0efc57
)
FetchContent_MakeAvailable(Boost)

if (TARGET boost_asio)
    target_compile_definitions(boost_asio INTERFACE BOOST_ASIO_DISABLE_BOOST_COROUTINE)
    get_target_property(BOOST_ASIO_LINK_LIBRARIES boost_asio INTERFACE_LINK_LIBRARIES)
    if (BOOST_ASIO_LINK_LIBRARIES)
        list(REMOVE_ITEM BOOST_ASIO_LINK_LIBRARIES Boost::context Boost::coroutine)
        set_target_properties(boost_asio PROPERTIES INTERFACE_LINK_LIBRARIES "${BOOST_ASIO_LINK_LIBRARIES}")
    endif ()
endif ()

set_target_properties(
        Luau.VM
        Luau.VM.Internals
        Luau.Compiler
        Luau.CodeGen
        Luau.Ast
        Luau.Bytecode
        PROPERTIES
        SYSTEM ON
)

if (ENABLE_UBSAN AND CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "GNU")
    # Luau converts NaN/inf numbers to int by raw cast (luai_num2int), which the VM tolerates by design
    target_compile_options(Luau.VM PRIVATE -fno-sanitize=float-cast-overflow)
endif ()

if (CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "GNU")
    set(CXX_COMPILE_OPTIONS -Werror -Wall -Wextra -Wpedantic -pedantic -funroll-loops -fstack-protector-strong -fstack-protector-all)
    set(CXX_LINK_OPTIONS)
    append_supported_cxx_compile_options(CXX_COMPILE_OPTIONS -ftree-vectorize)

    if (CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
        append_supported_cxx_compile_options(CXX_COMPILE_OPTIONS -Wmicrosoft -fslp-vectorize -fvectorize)
    endif ()

    if (CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64")
        list(APPEND CXX_COMPILE_OPTIONS -mavx)
    endif ()

    if (CMAKE_SYSTEM_NAME STREQUAL "Linux")
        list(APPEND CXX_LINK_OPTIONS -static-libgcc -static-libstdc++)
    endif ()

    if (CMAKE_BUILD_TYPE STREQUAL "Debug")
        list(APPEND CXX_COMPILE_OPTIONS -Og)
        if (DEBUG_NO_INLINING)
            list(APPEND CXX_COMPILE_OPTIONS -fno-inline-functions)
        endif ()
    endif ()

    if (USE_LTO)
        if (CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
            list(APPEND CXX_COMPILE_OPTIONS -flto=full -fwhole-program-vtables)
            list(APPEND CXX_LINK_OPTIONS -flto=full -fwhole-program-vtables)
        else ()
            list(APPEND CXX_COMPILE_OPTIONS -flto)
            list(APPEND CXX_LINK_OPTIONS -flto)
        endif ()
    endif ()

    if (ALLOW_NON_STANDARD_MATH)
        list(APPEND CXX_COMPILE_OPTIONS -ffast-math)
    endif ()

    if (DEBUG_INFORMATION_EXTENSIVE)
        list(APPEND CXX_COMPILE_OPTIONS -g3)
        list(APPEND CXX_LINK_OPTIONS -g3)
    endif ()

    if (ENABLE_PGO_CLANG_INSTRUMENT AND ENABLE_PGO_CLANG_USE)
        message(WARNING "PGO_INSTRUMENT and PGO_USE both are as ON, nothing will happen.")
    endif ()

    if (ENABLE_PGO_CLANG_INSTRUMENT AND NOT ENABLE_PGO_CLANG_USE)
        list(APPEND CXX_COMPILE_OPTIONS -fprofile-generate)
        list(APPEND CXX_LINK_OPTIONS -fprofile-generate)
    endif ()

    if (NOT ENABLE_PGO_CLANG_INSTRUMENT AND ENABLE_PGO_CLANG_USE)
        list(APPEND CXX_COMPILE_OPTIONS -fprofile-use=./verdance.profdata)
        list(APPEND CXX_LINK_OPTIONS -fprofile-use=./verdance.profdata)
    endif ()

endif ()

add_library(Verdance.Common STATIC
        Verdance.Common/src/InstructionDecoder.cpp

        Verdance.Common/include/InstructionDecoder.hpp
        Verdance.Common/include/BinaryReader.hpp
)
target_include_directories(Verdance.Common PUBLIC Verdance.Common/include)
if (USE_MIMALLOC)
    target_link_libraries(Verdance.Common PUBLIC mimalloc-static)
    target_compile_definitions(Verdance.Common PUBLIC VERDANCE_USE_MIMALLOC)
endif ()
target_compile_options(Verdance.Common PRIVATE ${CXX_COMPILE_OPTIONS})
target_link_options(Verdance.Common PRIVATE ${CXX_LINK_OPTIONS})

add_library(Verdance.Decompiler STATIC
        Verdance.Decompiler/src/Deserializer.cpp
        Verdance.Decompiler/include/Deserializer.hpp
        Verdance.Decompiler/src/BytecodeLifter.cpp
        Verdance.Decompiler/include/ControlFlowAnalyzer.hpp
        Verdance.Decompiler/src/ControlFlowAnalyzer.cpp
        Verdance.Decompiler/include/DenominatorAnalysis.hpp
        Verdance.Decompiler/src/DenominatorAnalysis.cpp
        Verdance.Decompiler/include/SSABuilder.hpp
        Verdance.Decompiler/src/SSABuilder.cpp
        Verdance.Decompiler/include/Analysis/RobloxTypeInferer.hpp
        Verdance.Decompiler/src/Analysis/RobloxTypeInferer.cpp
        Verdance.Decompiler/include/Analysis/ConstantPropagation.hpp
        Verdance.Decompiler/src/Analysis/ConstantPropagation.cpp
        Verdance.Decompiler/include/Analysis/CorrelatedReads.hpp
        Verdance.Decompiler/src/Analysis/CorrelatedReads.cpp
        Verdance.Decompiler/src/Decompiler.cpp
        Verdance.Decompiler/src/PublicApi.cpp
        Verdance.Decompiler/include/Verdance/Decompiler.hpp
        Verdance.Decompiler/include/Verdance/Verdance.hpp
        Verdance.Decompiler/include/Verdance/Optimizer.hpp
        Verdance.Decompiler/include/Verdance/Renamer.hpp
        Verdance.Decompiler/include/Verdance/Rewriter.hpp
        Verdance.Decompiler/include/Verdance/Types.hpp
        Verdance.Decompiler/include/SafetyGuard.hpp
        Verdance.Decompiler/include/FloatingPointClassify.hpp
        Verdance.Decompiler/include/SourceGenerator/Generator.hpp
        Verdance.Decompiler/include/Rewriters/ASTRewriter.hpp
        Verdance.Decompiler/include/Rewriters/AttributeRenamer.hpp
        Verdance.Decompiler/include/Rewriters/ClassMethodRewriter.hpp
        Verdance.Decompiler/include/Rewriters/GetterRenamer.hpp
        Verdance.Decompiler/include/Rewriters/ExitFlagFolder.hpp
        Verdance.Decompiler/include/Rewriters/GuardedArmOpener.hpp
        Verdance.Decompiler/include/Rewriters/StateMachineReducer.hpp
        Verdance.Decompiler/include/Rewriters/IfChainSimplifier.hpp
        Verdance.Decompiler/include/Rewriters/PatternRenamer.hpp
        Verdance.Decompiler/include/Rewriters/PropertyRenamer.hpp
        Verdance.Decompiler/include/Rewriters/RequireRenamer.hpp
        Verdance.Decompiler/include/Rewriters/ReverseFieldRenamer.hpp
        Verdance.Decompiler/include/Rewriters/ScopeAwareRenamer.hpp
        Verdance.Decompiler/include/Rewriters/ScopeBlockIntroducer.hpp
        Verdance.Decompiler/include/Rewriters/SelfAssignmentEliminator.hpp
        Verdance.Decompiler/include/Rewriters/ShortCircuitFolder.hpp
        Verdance.Decompiler/include/AbstractSyntaxTree/ASTNode.hpp
        Verdance.Decompiler/include/AbstractSyntaxTree/Nodes/RootNode.hpp
        Verdance.Decompiler/include/AbstractSyntaxTree/Visitor.hpp
        Verdance.Decompiler/include/AbstractSyntaxTree/Nodes/CommentNode.hpp
        Verdance.Decompiler/src/ASTLifter.cpp
        Verdance.Decompiler/src/ASTLifterInlining.cpp
        Verdance.Decompiler/src/ASTLifterInlineRegions.cpp
        Verdance.Decompiler/src/InlineCallRecovery.cpp
        Verdance.Decompiler/src/ASTLifterExpressions.cpp
        Verdance.Decompiler/src/ASTLifterConditions.cpp
)

target_include_directories(Verdance.Decompiler PUBLIC Verdance.Decompiler/include)
add_library(Verdance::Decompiler ALIAS Verdance.Decompiler)
target_compile_options(Verdance.Decompiler PRIVATE ${CXX_COMPILE_OPTIONS})
target_link_options(Verdance.Decompiler PRIVATE ${CXX_LINK_OPTIONS})
target_link_libraries(Verdance.Decompiler PUBLIC Verdance.Common libassert::assert Luau.Ast Luau.Compiler Luau.VM Luau.VM.Internals Boost::container Boost::unordered Threads::Threads)

if (BUILD_BINARY_NINJA_PLUGIN)
    add_subdirectory(Verdance.BinaryNinja)
endif ()

add_executable(Verdance.CLI
        Verdance.CLI/src/main.cpp
        Verdance.Decompiler/include/BytecodeLifter.hpp
        Verdance.Decompiler/include/Decompiler.hpp
        Verdance.Decompiler/include/ASTLifter.hpp
)
target_link_libraries(Verdance.CLI PUBLIC Verdance.Decompiler)
target_compile_options(Verdance.CLI PRIVATE ${CXX_COMPILE_OPTIONS})
target_link_options(Verdance.CLI PRIVATE ${CXX_LINK_OPTIONS})

foreach (batch_target Verdance.Batch Verdance.Batch.Worker)
    add_executable(${batch_target} Verdance.Batch/src/main.cpp)
    target_link_libraries(${batch_target} PRIVATE Verdance.Decompiler Boost::json)
    target_compile_options(${batch_target} PRIVATE ${CXX_COMPILE_OPTIONS})
    if (CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND ALLOW_NON_STANDARD_MATH)
        # boost.json's parser names infinity, which -ffast-math flags
        target_compile_options(${batch_target} PRIVATE -Wno-nan-infinity-disabled)
    endif ()
    target_link_options(${batch_target} PRIVATE ${CXX_LINK_OPTIONS})
endforeach ()

add_library(Verdance.Server STATIC
    Verdance.Server/src/Server.cpp
    Verdance.Server/include/Server.hpp
    Verdance.Server/include/ServerTransport.hpp
)
target_include_directories(Verdance.Server PUBLIC
        Verdance.Server/include
        "${CMAKE_CURRENT_BINARY_DIR}/generated"
)
add_dependencies(Verdance.Server VerdanceVersionHeader)
# Consumers of Verdance.Server also compile Boost.Asio headers.
target_link_libraries(Verdance.Server PUBLIC Verdance.Decompiler Boost::beast Boost::json Threads::Threads)
target_compile_options(Verdance.Server PRIVATE ${CXX_COMPILE_OPTIONS})
if (CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_options(Verdance.Server PRIVATE -Wno-error=deprecated-literal-operator)
endif ()
target_link_options(Verdance.Server PRIVATE ${CXX_LINK_OPTIONS})

add_executable(Verdance.Server.CLI
    Verdance.Server/CLI/main.cpp
)
set_target_properties(Verdance.Server.CLI PROPERTIES OUTPUT_NAME Verdance.Server)
add_dependencies(Verdance.Server.CLI VerdanceVersionHeader)
target_link_libraries(Verdance.Server.CLI PUBLIC Verdance.Server)
target_compile_options(Verdance.Server.CLI PRIVATE ${CXX_COMPILE_OPTIONS})
target_link_options(Verdance.Server.CLI PRIVATE ${CXX_LINK_OPTIONS})

# Random-source and bytecode mutation harness.
option(BUILD_FUZZING "Build the Verdance.Fuzzing harness" ON)
if (BUILD_FUZZING)
    add_executable(Verdance.Fuzzing
            Verdance.Fuzzing/src/main.cpp
            Verdance.Fuzzing/src/LuauAstGenerator.cpp
            Verdance.Fuzzing/src/VerdanceAstGenerator.cpp
            Verdance.Fuzzing/include/LuauAstGenerator.hpp
            Verdance.Fuzzing/include/VerdanceAstGenerator.hpp
            Verdance.Fuzzing/include/FuzzOracle.hpp
            Verdance.Fuzzing/include/SemanticOracle.hpp
    )
    target_include_directories(Verdance.Fuzzing PRIVATE Verdance.Fuzzing/include)
    # This Luau version has no transpiler; the harness prints generated AST nodes directly.
    target_link_libraries(Verdance.Fuzzing PRIVATE Verdance.Decompiler)
    target_compile_options(Verdance.Fuzzing PRIVATE ${CXX_COMPILE_OPTIONS})
    target_link_options(Verdance.Fuzzing PRIVATE ${CXX_LINK_OPTIONS})
    target_compile_definitions(Verdance.Fuzzing PRIVATE VERDANCE_FUZZING_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/Verdance.Fuzzing")

    if (BUILD_LIBFUZZER)
        add_executable(Verdance.FuzzTarget Verdance.Fuzzing/src/LibFuzzerTarget.cpp)
        target_link_libraries(Verdance.FuzzTarget PRIVATE Verdance.Decompiler)
        target_compile_options(Verdance.FuzzTarget PRIVATE ${CXX_COMPILE_OPTIONS})
        target_link_options(Verdance.FuzzTarget PRIVATE ${CXX_LINK_OPTIONS} -fsanitize=fuzzer)
    endif ()
endif()

if (BUILD_TESTING)
    FetchContent_Declare(Catch2
            GIT_REPOSITORY https://github.com/catchorg/Catch2.git
            GIT_TAG v3.14.0
    )
    FetchContent_MakeAvailable(Catch2)

    add_executable(Verdance.Tests
            Verdance.Tests/TestLibassertHandler.cpp
            Verdance.Tests/API/PublicApiTests.cpp
            Verdance.Tests/Decoding/BytecodeV6Decoding.cpp
            Verdance.Tests/Decoding/BytecodeV10V12Decoding.cpp
            Verdance.Tests/Decoding/LegacyTypeEncodingRegression.cpp
            Verdance.Tests/CFG/CFGCoherence.cpp
            Verdance.Tests/Decompiler/DecompilationRoundtrip.cpp
            Verdance.Tests/Decompiler/DebugNotesRegressions.cpp
            Verdance.Tests/Decompiler/BindingLifetimeRegressions.cpp
            Verdance.Tests/Decompiler/EmptyLoopConditionRegressions.cpp
            Verdance.Tests/Decompiler/ExpressionLifetimeBatch4Regressions.cpp
            Verdance.Tests/Decompiler/ForwardDeclarationRegressions.cpp
            Verdance.Tests/Decompiler/LoopOperandRegressions.cpp
            Verdance.Tests/Decompiler/RepeatExitRegressions.cpp
            Verdance.Tests/Decompiler/LiftingSemantics.cpp
            Verdance.Tests/Decompiler/LiftingSemanticsPart2.cpp
            Verdance.Tests/Decompiler/LiftingSemanticsPart3.cpp
            Verdance.Tests/Decompiler/RewriterReviewRegressions.cpp
            Verdance.Tests/Decompiler/DeepPrunerRegressions.cpp
            Verdance.Tests/Decompiler/SafetyGuardTests.cpp
            Verdance.Tests/Decompiler/ControlFlowRegressions.cpp
            Verdance.Tests/Decompiler/ControlFlowRegressionRewriters.cpp
            Verdance.Tests/Decompiler/ControlFlowRegressionClosures.cpp
            Verdance.Tests/Decompiler/ControlFlowRewriterRegressions.cpp
            Verdance.Tests/Decompiler/ControlFlowRewriterRegressionsPart2.cpp
            Verdance.Tests/Decompiler/ControlFlowRewriterRegressionsPart3.cpp
            Verdance.Tests/Decompiler/ConditionFolderRegressions.cpp
            Verdance.Tests/Decompiler/ConditionFolderVariationMatrix.cpp
            Verdance.Tests/Decompiler/ComplexControlFlow.cpp
            Verdance.Tests/Decompiler/TypeInference.cpp
            Verdance.Tests/Decompiler/IREquivalence.cpp
            Verdance.Tests/Decompiler/ClassDeclarations.cpp
            Verdance.Tests/Decompiler/CheckPendingRegressions.cpp
            Verdance.Tests/Decompiler/BehaviourCorpus.cpp
            Verdance.Tests/Decompiler/StateMachines.cpp
            Verdance.Tests/Decompiler/ScopeCaptureRegressions.cpp
            Verdance.Tests/Decompiler/RosettaIntegrationRegressions.cpp
            Verdance.Tests/Decompiler/MethodReceiverInliningRegressions.cpp
            Verdance.Tests/Decompiler/RecycledRegisterDeclarations.cpp
            Verdance.Tests/Decompiler/FuzzCampaignRegressions.cpp
            Verdance.Tests/Decompiler/FuzzRecompileRegressions.cpp
            Verdance.Tests/Decompiler/FuzzRecompileLoopSyntaxRegressions.cpp
            Verdance.Tests/Decompiler/FuzzRun35678124075Regressions.cpp
            Verdance.Tests/Decompiler/FuzzRun35687267534Regressions.cpp
            Verdance.Tests/Decompiler/ReplayDivergenceRegressions.cpp
            Verdance.Tests/Decompiler/ReplayDivergenceLoopAudit.cpp
            Verdance.Tests/Decompiler/ReplayDivergenceCompilerAudit.cpp
            Verdance.Tests/Decompiler/LoopShapeMatrix.cpp
            Verdance.Tests/Decompiler/PlacementMatrix.cpp
            Verdance.Tests/Decompiler/SemanticOracleRegressions.cpp
            Verdance.Tests/Decompiler/CompilerLiftingAuditRegressions.cpp
            Verdance.Tests/Decompiler/FuzzSemanticRegressions.cpp
            Verdance.Tests/Decompiler/FuzzSemanticEvaluationRegressions.cpp
            Verdance.Tests/Decompiler/WhileLatchContinueMergeRegressions.cpp
            Verdance.Tests/Decompiler/VarargCapturedAssignmentRegressions.cpp
            Verdance.Tests/Decompiler/ChaosMachineRegression.cpp
            Verdance.Tests/Decompiler/ChaosMachineNestedIfExprRegression.cpp
            Verdance.Tests/Decompiler/ChaosMachineStateMachineRegression.cpp
            Verdance.Tests/SSA/SSAInvariants.cpp
            Verdance.Tests/Server/ServerMemoryLinux.cpp
            Verdance.Tests/Server/ServerBehaviour.cpp
            Verdance.Tests/Server/ServerReadDeadline.cpp
    )

    target_link_libraries(Verdance.Tests PRIVATE
            Verdance.Common
            Verdance.Decompiler
            Verdance.Server
            Catch2::Catch2WithMain
            Catch2
    )

    add_dependencies(Verdance.Tests VerdanceVersionHeader)
    target_compile_options(Verdance.Tests PRIVATE ${CXX_COMPILE_OPTIONS})
    target_link_options(Verdance.Tests PRIVATE ${CXX_LINK_OPTIONS})

    # File-based regressions run from arbitrary working directories.
    target_compile_definitions(Verdance.Tests PRIVATE
            VERDANCE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
            VERDANCE_SERVER_EXE="$<TARGET_FILE:Verdance.Server.CLI>"
    )
    add_dependencies(Verdance.Tests Verdance.Server.CLI)

    list(APPEND CMAKE_MODULE_PATH "${catch2_SOURCE_DIR}/extras")

    include(Catch)
    catch_discover_tests(Verdance.Tests)
    set(service_fixture "${CMAKE_CURRENT_SOURCE_DIR}/Verdance.Tests/Fixtures/ServiceLookup.luau")
    foreach(mode IN ITEMS default opt_in)
        set(test_name "cli_roblox_types_${mode}")
        set(work_dir "${CMAKE_CURRENT_BINARY_DIR}/${test_name}")
        file(MAKE_DIRECTORY "${work_dir}")
        set(options)
        if(mode STREQUAL "opt_in")
            list(APPEND options --infer-roblox-types)
        endif()
        add_test(NAME ${test_name} COMMAND Verdance.CLI --decompile-test "${service_fixture}" ${options})
        set_tests_properties(${test_name} PROPERTIES WORKING_DIRECTORY "${work_dir}")
    endforeach()
    set_tests_properties(cli_roblox_types_default PROPERTIES PASS_REGULAR_EXPRESSION "GetService" FAIL_REGULAR_EXPRESSION ": RunService")
    set_tests_properties(cli_roblox_types_opt_in PROPERTIES PASS_REGULAR_EXPRESSION ": RunService")
endif()
