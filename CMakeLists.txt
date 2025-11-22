cmake_minimum_required(VERSION 3.12...3.26)

get_property(is_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT is_multi_config AND NOT (CMAKE_BUILD_TYPE OR DEFINED ENV{CMAKE_BUILD_TYPE}))
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Release default")
endif()

project(tinyrenderer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)

option(iwyu "Run include-what-you-use")
if(iwyu)
  find_program(IWYU_EXE NAMES include-what-you-use REQUIRED)
  set(CMAKE_CXX_INCLUDE_WHAT_YOU_USE ${IWYU_EXE})
endif()

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU|Intel")
  add_compile_options(-Wall)
endif()

find_package(OpenMP COMPONENTS CXX)

# 添加头文件目录
include_directories(${PROJECT_SOURCE_DIR})

# 源文件
set(SOURCES main.cpp our_gl.cpp model.cpp tgaimage.cpp error_handling.cpp)

# 头文件
set(HEADERS geometry.h model.h tgaimage.h our_gl.h error_handling.h error_handling.tpp)

add_executable(${PROJECT_NAME} ${SOURCES} ${HEADERS})
target_link_libraries(${PROJECT_NAME} PRIVATE $<$<BOOL:${OpenMP_CXX_FOUND}>:OpenMP::OpenMP_CXX>)

# 单元测试支持
option(BUILD_TESTS "Build unit tests" OFF)
if(BUILD_TESTS)
  find_package(GTest REQUIRED)
  include_directories(${GTEST_INCLUDE_DIRS})
  
  set(TEST_SOURCES tests/test_error_handling.cpp tests/test_file_operations.cpp tests/test_memory_management.cpp tests/test_render_pipeline.cpp)
  add_executable(tinyrenderer_tests ${TEST_SOURCES} ${SOURCES} ${HEADERS})
  
  # 排除main.cpp中的main函数
  set_source_files_properties(main.cpp PROPERTIES COMPILE_DEFINITIONS "TESTING")
  
  target_link_libraries(tinyrenderer_tests PRIVATE ${GTEST_BOTH_LIBRARIES} $<$<BOOL:${OpenMP_CXX_FOUND}>:OpenMP::OpenMP_CXX>)
  
  enable_testing()
  add_test(NAME tinyrenderer_tests COMMAND tinyrenderer_tests)
endif()

file(GENERATE OUTPUT .gitignore CONTENT "*")
