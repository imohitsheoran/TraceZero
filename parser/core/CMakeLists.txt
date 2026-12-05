cmake_minimum_required(VERSION 3.20)
project(tracezero_core C)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
option(TZ_ENABLE_SANITIZERS "Enable ASan and UBSan" OFF)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  add_compile_options(-Wall -Wextra -Werror -pedantic)
endif()

add_library(tzcore
  src/reader.c
  src/sha256.c
  src/arena.c
  src/vec.c
  src/mutf8.c
  src/strbuf.c
  src/hashmap.c
  src/limits.c
  src/errors.c
  src/diag.c
  src/json_out.c
)
target_include_directories(tzcore PUBLIC include)

if(TZ_ENABLE_SANITIZERS AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(tzcore PUBLIC -fsanitize=address,undefined -fno-omit-frame-pointer)
  target_link_options(tzcore PUBLIC -fsanitize=address,undefined)
endif()

enable_testing()
foreach(test_name reader sha256 memory mutf8 strbuf hashmap limits_diag json_out)
  add_executable(${test_name}_test tests/${test_name}_test.c)
  target_link_libraries(${test_name}_test PRIVATE tzcore)
  add_test(NAME ${test_name}_test COMMAND ${test_name}_test)
endforeach()

if(CMAKE_C_COMPILER_ID MATCHES "Clang")
  add_executable(reader_fuzz fuzz/reader_fuzz.c)
  target_link_libraries(reader_fuzz PRIVATE tzcore)
  target_compile_options(reader_fuzz PRIVATE -fsanitize=fuzzer,address,undefined)
  target_link_options(reader_fuzz PRIVATE -fsanitize=fuzzer,address,undefined)
  add_executable(mutf8_fuzz fuzz/mutf8_fuzz.c)
  target_link_libraries(mutf8_fuzz PRIVATE tzcore)
  target_compile_options(mutf8_fuzz PRIVATE -fsanitize=fuzzer,address,undefined)
  target_link_options(mutf8_fuzz PRIVATE -fsanitize=fuzzer,address,undefined)
endif()
