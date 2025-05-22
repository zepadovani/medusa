cmake_minimum_required(VERSION 3.15)
project(AudioMultiSys LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)

add_subdirectory(shared_core)
add_subdirectory(pd_integration)
add_subdirectory(max_integration)

# TODO: Add other integrations (SuperCollider, Python) when ready
