cmake_minimum_required(VERSION 3.20)
project(tracezero_jvm C)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
add_subdirectory(../core ${CMAKE_CURRENT_BINARY_DIR}/core)
add_library(tzjvm src/class_file.c src/inspect_json.c)
target_include_directories(tzjvm PUBLIC include)
target_link_libraries(tzjvm PUBLIC tzcore)
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
 target_compile_options(tzjvm PRIVATE -Wall -Wextra -Werror -pedantic)
endif()
enable_testing()
add_executable(class_file_test tests/class_file_test.c)
target_link_libraries(class_file_test PRIVATE tzjvm)
add_test(NAME class_file_test COMMAND class_file_test)
add_test(NAME javac_class_integration COMMAND class_file_test ${CMAKE_CURRENT_BINARY_DIR}/Hello.class)
add_executable(class_file_corpus tests/class_file_corpus.c)
target_link_libraries(class_file_corpus PRIVATE tzjvm)
add_executable(class_file_inspect tests/class_file_inspect.c)
target_link_libraries(class_file_inspect PRIVATE tzjvm)

if(CMAKE_C_COMPILER_ID MATCHES "Clang")
 add_executable(jvm_class_fuzz tests/class_file_fuzz.c)
 target_link_libraries(jvm_class_fuzz PRIVATE tzjvm)
 target_compile_options(jvm_class_fuzz PRIVATE -fsanitize=fuzzer,address,undefined -fno-omit-frame-pointer)
 target_link_options(jvm_class_fuzz PRIVATE -fsanitize=fuzzer,address,undefined)
endif()

option(TZ_BUILD_WASM "Build the browser WebAssembly JVM parser module" OFF)
if(TZ_BUILD_WASM)
 if(NOT EMSCRIPTEN)
  message(FATAL_ERROR "TZ_BUILD_WASM requires the Emscripten toolchain")
 endif()
 add_executable(tzjvm_wasm src/wasm_api.c)
 target_link_libraries(tzjvm_wasm PRIVATE tzjvm)
 set_target_properties(tzjvm_wasm PROPERTIES SUFFIX ".js")
 target_link_options(tzjvm_wasm PRIVATE
  "-sMODULARIZE=1"
  "-sEXPORT_NAME=createTzJvmModule"
  "-sENVIRONMENT=web,worker"
  "-sALLOW_MEMORY_GROWTH=1"
  "-sFILESYSTEM=0"
  "-sEXPORTED_FUNCTIONS=['_malloc','_free','_tz_jvm_wasm_inspect','_tz_jvm_wasm_free']"
  "-sEXPORTED_RUNTIME_METHODS=['HEAPU8','HEAPU32']")
endif()
