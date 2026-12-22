cmake_minimum_required(VERSION 3.20)
project(Reel603 CXX C)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_CXX_FLAGS_RELEASE "-O2 -g")

# Get Bass on core603 (the submodule core/): the programs reel603 and
# reel603_headless, for Linux, Windows and Android
include(cmake/reel603.cmake)
