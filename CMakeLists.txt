cmake_minimum_required(VERSION 3.20)
project(DoioKB16Studio LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(SDL3 CONFIG REQUIRED)

add_executable(DoioKB16Studio
    main.cpp
    kb16_device.hpp
    kb16_model.hpp
    kb16_win_tools.hpp
)

target_link_libraries(DoioKB16Studio PRIVATE SDL3::SDL3)

if(WIN32)
    set_target_properties(DoioKB16Studio PROPERTIES WIN32_EXECUTABLE TRUE)
endif()
