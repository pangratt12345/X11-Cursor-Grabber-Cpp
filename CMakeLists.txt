cmake_minimum_required(VERSION 3.10)
project(X11-Cursor-Grabber LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20) # at least C++20 is needed because std::set::contains method is used
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(X11 REQUIRED)
add_executable(X11-Cursor-Grabber x-cursor-grabber.cpp)
target_link_libraries(X11-Cursor-Grabber PRIVATE
        ${X11_LIBRARIES} ${X11_Xtst_LIB} ${X11_Xi_LIB})
target_include_directories(X11-Cursor-Grabber PRIVATE ${X11_INCLUDE_DIR})
