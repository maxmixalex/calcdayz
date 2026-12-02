cmake_minimum_required(VERSION 3.15)
project(CalcDayZ VERSION 1.0.0 LANGUAGES C)
include(GenerateG3A)
find_package(Gint 2.9 REQUIRED)
file(GLOB CORE CONFIGURE_DEPENDS ../../src/core/*.c)
file(GLOB RENDER CONFIGURE_DEPENDS ../../src/render/*.c)
add_executable(calcdayz ${CORE} ${RENDER} ../common/runtime.c main.c)
target_include_directories(calcdayz PRIVATE ../../include)
target_compile_features(calcdayz PRIVATE c_std_11)
target_compile_options(calcdayz PRIVATE -Os -Wall -Wextra -ffunction-sections -fdata-sections)
target_link_options(calcdayz PRIVATE -Wl,--gc-sections,-Map=${CMAKE_CURRENT_BINARY_DIR}/CalcDayZ.map)
target_link_libraries(calcdayz Gint::Gint)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/../../build/cg)
generate_g3a(TARGET calcdayz OUTPUT ${CMAKE_CURRENT_SOURCE_DIR}/../../build/cg/CalcDayZ.g3a NAME "CalcDayZ"
    ICONS ../../assets/icon-cg-uns.png ../../assets/icon-cg-sel.png)
add_custom_command(TARGET calcdayz POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:calcdayz> ${CMAKE_CURRENT_SOURCE_DIR}/../../build/cg/CalcDayZ.elf
    COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_BINARY_DIR}/CalcDayZ.map ${CMAKE_CURRENT_SOURCE_DIR}/../../build/cg/CalcDayZ.map)
add_custom_target(calcdayz_assets ALL
    COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/../../assets/calcdayz.cdza ${CMAKE_CURRENT_SOURCE_DIR}/../../build/cg/calcdayz.cdza)
