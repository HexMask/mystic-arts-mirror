cmake_minimum_required(VERSION 3.21)
project(mystic_mirror_reflections LANGUAGES CXX)
set(BUILD_SHARED_LIBS ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
find_package(ECM REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH})
find_package(Qt6 REQUIRED COMPONENTS DBus Quick Widgets)
find_package(KF6CoreAddons REQUIRED)
find_package(KWin REQUIRED)
kcoreaddons_add_plugin(mystic_mirror_reflections SOURCES mirror-reflections.cpp INSTALL_NAMESPACE "kwin/effects/plugins")
target_link_libraries(mystic_mirror_reflections PRIVATE KWin::kwin)

# KWin 6.8 changed the paint chain's return type. Probe the real headers,
# not the distro name or an assumed version cutoff.
include(CheckCXXSourceCompiles)
set(CMAKE_REQUIRED_LIBRARIES KWin::kwin)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
check_cxx_source_compiles([=[
#include <effect/effect.h>
#include <type_traits>
template<typename C, typename Return, typename... Args>
constexpr bool returns_bool(Return (C::*)(Args...)) { return std::is_same_v<Return, bool>; }
static_assert(returns_bool(&KWin::Effect::paintWindow));
int main() { return 0; }
]=] MIRROR_KWIN_PAINT_RETURNS_BOOL)
unset(CMAKE_TRY_COMPILE_TARGET_TYPE)
unset(CMAKE_REQUIRED_LIBRARIES)
if(MIRROR_KWIN_PAINT_RETURNS_BOOL)
    target_compile_definitions(mystic_mirror_reflections PRIVATE MIRROR_KWIN_PAINT_RETURNS_BOOL)
endif()
