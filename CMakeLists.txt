cmake_minimum_required(VERSION 3.10)

# Set the project name
project(DiskAssigner)

# Set the C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Add the executable
add_executable(DiskAssigner DiskAssigner.cpp utils.cpp)

# Link against necessary libraries for Windows API
if(WIN32)
    target_link_libraries(DiskAssigner kernel32 user32 advapi32 shell32)
endif()
