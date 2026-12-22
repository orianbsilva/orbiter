# Copyright (c) Orbiter contributors
# Licensed under the MIT License
#
# Native (non-Windows) build of Orbiter.
#
# Included from the top-level CMakeLists.txt when not targeting Windows; the
# Windows build does not use this file. The native build uses SDL3 for
# windowing and input, the Vulkan graphics client, and the Win32 type
# stand-ins in Src/Compat for code that has not been converted yet.

include(FetchContent)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
	set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

find_package(SDL3 REQUIRED CONFIG)
find_package(Threads REQUIRED)

set(ORBITER_COMPAT_DIR ${CMAKE_SOURCE_DIR}/Src/Compat)
set(ORBITER_COMPAT_INCLUDE_DIR ${ORBITER_COMPAT_DIR}/include)

# MSVC accepts a number of constructs that GCC/Clang reject by default.
add_compile_options(
	-ferror-limit=0
	-Wno-write-strings
	-Wno-narrowing
	-Wno-multichar
	-Wno-deprecated-declarations
	-fno-strict-aliasing
	-fvisibility=default
)
add_compile_definitions(NOMINMAX ORBITER_NATIVE)

# Modules resolve the Orbiter API from the executable that loads them.
set(CMAKE_SHARED_MODULE_PREFIX "")
set(CMAKE_SHARED_LIBRARY_PREFIX "lib")

option(ORBITER_TRACY_PROFILER "Build orbiter with profiler support" OFF)
include(cmake/tracy.cmake)

add_subdirectory(Extern/Lua)
add_subdirectory(Extern/zlib)
add_subdirectory(Extern/imgui)

FetchContent_MakeAvailable(imgui implot)

# stb single-file libraries (image decoding/encoding, font rasterising)
FetchContent_Declare(stb
	GIT_REPOSITORY https://github.com/nothings/stb.git
	GIT_TAG        21866938dc8288aec83f31bb02e655a0d3847cd7
	SOURCE_SUBDIR  _noop_header_only
)
FetchContent_MakeAvailable(stb)
add_library(stb_impl STATIC ${ORBITER_COMPAT_DIR}/stb_impl.c)
target_include_directories(stb_impl PUBLIC ${stb_SOURCE_DIR})


# ---------------------------------------------------------------------------
# Win32 stand-in library
# ---------------------------------------------------------------------------
add_library(win32compat STATIC ${ORBITER_COMPAT_DIR}/win32compat.cpp)
target_include_directories(win32compat PUBLIC ${ORBITER_COMPAT_INCLUDE_DIR})
target_link_libraries(win32compat PUBLIC ${CMAKE_DL_LIBS} Threads::Threads)

# ---------------------------------------------------------------------------
# Orbiter core
# ---------------------------------------------------------------------------
set(ORB ${CMAKE_SOURCE_DIR}/Src/Orbiter)
set(Orbiter_core_src
	Astro.cpp Camera.cpp cmdline.cpp Config.cpp Element.cpp elevmgr.cpp Help.cpp Input.cpp Keymap.cpp
	LightEmitter.cpp Mesh.cpp Nav.cpp Orbiter.cpp PlaybackEd.cpp Psys.cpp Script.cpp Shadow.cpp State.cpp
	Vecmat.cpp VectorMap.cpp ConsoleManager.cpp TimeData.cpp
	DlgCamera.cpp DlgCapture.cpp DlgFocus.cpp DlgFunction.cpp DlgHelp.cpp DlgInfo.cpp DlgMap.cpp
	DlgMenuCfg.cpp DlgMgr.cpp DlgOptions.cpp DlgRecorder.cpp DlgTacc.cpp Select.cpp
	Body.cpp BodyIntegrator.cpp PinesGrav.cpp Celbody.cpp Planet.cpp Rigidbody.cpp Star.cpp
	FlightRecorder.cpp CollisionCore.cpp SuperVessel.cpp Vessel.cpp Vesselbase.cpp Vesselstatus.cpp
	Base.cpp Baseobj.cpp
	Defpanel.cpp hud.cpp MenuInfoBar.cpp Pane.cpp Panel.cpp Panel2D.cpp VCockpit.cpp
	Mfd.cpp MfdAlign.cpp MfdComms.cpp MfdDocking.cpp MfdHsi.cpp MfdLanding.cpp MfdMap.cpp MfdMap_old.cpp
	MfdOrbit.cpp MfdSurface.cpp MfdSync.cpp MfdTransfer.cpp MfdUser.cpp
	CamAPI.cpp CelSphereAPI.cpp DrawAPI.cpp GraphicsAPI.cpp MFDAPI.cpp ModuleAPI.cpp OrbiterAPI.cpp
	D3dmath.cpp Log.cpp Util.cpp ZTreeMgr.cpp
	DialogWin.cpp
	# native platform layer (replaces the Win32 Launchpad, DirectInput, console, ...)
	Platform/Win32OnSDL.cpp Platform/Di7frameSDL.cpp Platform/NativeStubs.cpp
)
list(TRANSFORM Orbiter_core_src PREPEND ${ORB}/)

add_executable(Orbiter
	${Orbiter_core_src}
	${imgui_SOURCE_DIR}/imgui.cpp
	${imgui_SOURCE_DIR}/imgui_demo.cpp
	${imgui_SOURCE_DIR}/imgui_draw.cpp
	${imgui_SOURCE_DIR}/imgui_tables.cpp
	${imgui_SOURCE_DIR}/imgui_widgets.cpp
	${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp
	${implot_SOURCE_DIR}/implot.cpp
	${implot_SOURCE_DIR}/implot_items.cpp
)
set_target_properties(Orbiter PROPERTIES
	RUNTIME_OUTPUT_DIRECTORY ${ORBITER_BINARY_ROOT_DIR}
	ENABLE_EXPORTS 1
)
target_compile_definitions(Orbiter PRIVATE NOGRAPHICS EXPORT_IMGUI_CONTEXT)
target_include_directories(Orbiter PUBLIC
	${ORB}
	${CMAKE_SOURCE_DIR}/Orbitersdk/include
	${CMAKE_SOURCE_DIR}/OVP
	${CMAKE_CURRENT_BINARY_DIR}/Src/Orbiter
	${TRACY_CLIENT_INCLUDE}
	${imgui_SOURCE_DIR}
	${imgui_SOURCE_DIR}/backends
	${implot_SOURCE_DIR}
)
target_link_libraries(Orbiter PUBLIC win32compat stb_impl zlib lua SDL3::SDL3)

string(TIMESTAMP DATE "%d %b %Y")
string(TIMESTAMP VERSION "%y%m%d")
configure_file(${ORB}/about.hpp.in ${CMAKE_CURRENT_BINARY_DIR}/Src/Orbiter/about.hpp @ONLY)
