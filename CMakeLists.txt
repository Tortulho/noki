cmake_minimum_required(VERSION 3.16)

project(noki LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Mesma lista de ficheiros que o makefile usa em SRC.
set(NOKI_SOURCES
    src/ast.cpp
    src/builtin.cpp
    src/interpreter.cpp
    src/lexer.cpp
    src/main.cpp
    src/parser.cpp
    src/runner.cpp
    src/runtime/runtime.cpp
    src/runtime/runtimeval.cpp
    src/runtime/runtimevalRange.cpp
    src/runtime/runtimeiterator.cpp
    src/runtime/objects/runtimeobjectReference.cpp
    src/runtime/objects/runtimeobject.cpp
    src/runtime/objects/runtimeobjectManager.cpp
    src/runtime/objects/methodRegistry.cpp
    src/runtime/objects/runtimeobjectType.cpp
    src/runtime/objects/runtimeobjectTypeInitializer.cpp
    src/runtime/objects/runtimefunc.cpp
    src/runtime/objects/functionRegistry.cpp
    src/runtime/objects/functionRef.cpp
    src/runtime/objects/nokiClass.cpp
    src/runtime/objects/nokiClassInstance.cpp
    src/env/environment.cpp
    src/lib/libmanager.cpp
    src/lib/nokiModule.cpp
    nokilibs/libcpp/dummy/dummy.cpp
    nokilibs/libcpp/file/file.cpp
    nokilibs/libcpp/file/fileObject.cpp
    nokilibs/libcpp/string/strings.cpp
    nokilibs/libcpp/vector/vectors.cpp
    nokilibs/libcpp/time/time.cpp
    nokilibs/libcpp/array/array.cpp
)

add_executable(nokifer ${NOKI_SOURCES})

# Mesmos -I do makefile em BASE_CXXFLAGS.
target_include_directories(nokifer PRIVATE
    include
    include/runtime
    include/runtime/objects
    include/env
    include/lib
    nokilibs/libcpp/dummy
    nokilibs/libcpp/file
    nokilibs/libcpp/string
    nokilibs/libcpp/vector
    nokilibs/libcpp/time
    nokilibs/libcpp/array
)

if (MSVC)
    target_compile_options(nokifer PRIVATE /W4 /utf-8)
else()
    target_compile_options(nokifer PRIVATE -Wall -Wextra)

    include(CheckCXXCompilerFlag)
    check_cxx_compiler_flag("-march=native" NOKI_HAS_MARCH_NATIVE)

    if (NOKI_HAS_MARCH_NATIVE)
        target_compile_options(nokifer PRIVATE -march=native -mtune=native)
    endif()
endif()

# A configuração Debug/Release escolhe-se no Visual Studio (menu
# de configuração) ou com -DCMAKE_BUILD_TYPE=Debug|Release. O
# makefile original definia DEBUG só na build de debug; replica-se
# essa macro aqui da mesma forma.
target_compile_definitions(nokifer PRIVATE $<$<CONFIG:Debug>:DEBUG>)
