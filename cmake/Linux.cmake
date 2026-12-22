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
	Platform/Win32OnSDL.cpp Platform/Di7frameSDL.cpp Platform/NativeStubs.cpp Platform/PathInterpose.cpp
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

# =====================================================================================
# Runtime environment: the build directory doubles as the Orbiter root directory
# =====================================================================================
add_custom_target(CopyData ALL
	COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/BinAssets/ ${CMAKE_BINARY_DIR}
	COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/Scenarios/ ${CMAKE_BINARY_DIR}/Scenarios
	COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/Textures/ ${ORBITER_BINARY_TEXTURES_DIR}
	COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/Meshes/ ${CMAKE_BINARY_DIR}/Meshes
	COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/Script/ ${CMAKE_BINARY_DIR}/Script
	COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/Config/ ${CMAKE_BINARY_DIR}/Config
	COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/GravityModels/ ${CMAKE_BINARY_DIR}/GravityModels
	COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/Kernels/ ${CMAKE_BINARY_DIR}/Kernels
	COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/Flights/ ${CMAKE_BINARY_DIR}/Flights
	# user interface fonts
	COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/Fonts
	COMMAND ${CMAKE_COMMAND} -E copy_if_different
		${imgui_SOURCE_DIR}/misc/fonts/Roboto-Medium.ttf
		${imgui_SOURCE_DIR}/misc/fonts/Cousine-Regular.ttf
		${CMAKE_SOURCE_DIR}/Extern/imgui/fa-solid-900.ttf
		${CMAKE_SOURCE_DIR}/Extern/imgui/Lekton-Bold.ttf
		${CMAKE_SOURCE_DIR}/Extern/imgui/architext.regular.ttf
		${CMAKE_BINARY_DIR}/Fonts
)

# Initial master configuration: Vulkan client active, optional external planet textures.
# Orbiter rewrites this file itself, so it is only created when missing.
set(ORBITER_PLANET_TEXTURE_INSTALL_DIR "" CACHE PATH "Directory holding the planet textures (optional)")
if(NOT EXISTS ${CMAKE_BINARY_DIR}/Orbiter.cfg)
	set(_cfg "; === ORBITER Master Configuration File ===\n")
	if(ORBITER_PLANET_TEXTURE_INSTALL_DIR)
		string(APPEND _cfg "PlanetTexDir = ${ORBITER_PLANET_TEXTURE_INSTALL_DIR}\n")
	endif()
	string(APPEND _cfg "\nACTIVE_MODULES\n  VulkanClient\nEND_MODULES\n")
	file(WRITE ${CMAKE_BINARY_DIR}/Orbiter.cfg "${_cfg}")
endif()

# =====================================================================================
# Add-on modules (shared objects loaded by the core at run time)
# =====================================================================================
# Modules resolve the Orbiter API and Dear ImGui from the executable's exported symbols.
add_library(Orbitersdk STATIC ${CMAKE_SOURCE_DIR}/Src/Orbitersdk/Orbitersdk.cpp)
target_include_directories(Orbitersdk PUBLIC
	${ORBITER_SOURCE_SDK_INCLUDE_DIR} ${imgui_SOURCE_DIR} ${implot_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/Src/Compat/include)

add_library(DlgCtrl STATIC ${CMAKE_SOURCE_DIR}/Src/Compat/dlgctrl_native.cpp)
target_include_directories(DlgCtrl PRIVATE ${ORBITER_SOURCE_SDK_INCLUDE_DIR} ${CMAKE_SOURCE_DIR}/Src/Compat/include)

set(OrbiterTgt Orbiter)
set(ORBITER_LIB "")
set(ORBITER_SDK_LIB Orbitersdk)
set(SPICE_BUILD TRUE)
set(BUILD64 1)
include_directories(${CMAKE_SOURCE_DIR}/Src/Compat/include ${ORBITER_SOURCE_SDK_INCLUDE_DIR} ${imgui_SOURCE_DIR})

# Given a source directory and a target root, list the files found there and
# the corresponding output files (same helper as in the top-level CMakeLists.txt)
function(srcdir_to_tgtlist srcdir tgtroot srclist tgtlist)
	file(GLOB_RECURSE infiles RELATIVE ${srcdir} ${srcdir}/*)
	set(local_srclist ${infiles})
	list(TRANSFORM local_srclist PREPEND "${srcdir}/")
	set(local_tgtlist ${infiles})
	list(TRANSFORM local_tgtlist PREPEND "${tgtroot}/")
	set(srclist ${local_srclist} PARENT_SCOPE)
	set(tgtlist ${local_tgtlist} PARENT_SCOPE)
endfunction()

add_subdirectory(Utils/meshc)
set(ORBITER_TOOL_MESHC "$<TARGET_FILE:meshc>")

add_subdirectory(Src/Celbody)
# Dragonfly is left out: its instrument panel is drawn with legacy OpenGL (GLU)
set(ORBITER_NATIVE_VESSELS Atlantis Carina DeltaGlider HST ISS LDEF Leonardo MMU Quadcopter ScriptVessel ShuttleA ShuttlePB Solarsail
	CACHE STRING "Vessel modules to build")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${ORBITER_BINARY_VESSEL_DIR})
set(VESSEL_COMMON_DIR ${CMAKE_SOURCE_DIR}/Src/Vessel/Common)
foreach(v ${ORBITER_NATIVE_VESSELS})
	add_subdirectory(Src/Vessel/${v})
endforeach()

# The module build scripts place DLLs with CMAKE_RUNTIME_OUTPUT_DIRECTORY; shared objects
# are "library" artefacts, so mirror that setting, and drop the "lib" prefix.
function(orbiter_fix_module_targets dir)
	get_property(tgts DIRECTORY ${dir} PROPERTY BUILDSYSTEM_TARGETS)
	foreach(t ${tgts})
		get_target_property(type ${t} TYPE)
		if(type STREQUAL "SHARED_LIBRARY" OR type STREQUAL "MODULE_LIBRARY")
			get_target_property(out ${t} RUNTIME_OUTPUT_DIRECTORY)
			if(out)
				set_target_properties(${t} PROPERTIES LIBRARY_OUTPUT_DIRECTORY ${out})
			endif()
			set_target_properties(${t} PROPERTIES PREFIX "")
		endif()
	endforeach()
	get_property(subs DIRECTORY ${dir} PROPERTY SUBDIRECTORIES)
	foreach(s ${subs})
		orbiter_fix_module_targets(${s})
	endforeach()
endfunction()
orbiter_fix_module_targets(${CMAKE_SOURCE_DIR}/Src/Celbody)
# Atmosphere models are looked up below the directory of the body they belong to
foreach(atm EarthAtm2006 EarthAtmJ71G EarthAtmNRLMSISE00 MarsAtm2006 VenusAtm2006)
	string(REGEX MATCH "^(Earth|Mars|Venus)" body ${atm})
	set_target_properties(${atm} PROPERTIES LIBRARY_OUTPUT_DIRECTORY ${ORBITER_BINARY_CELBODY_DIR}/${body}/Atmosphere)
endforeach()
foreach(v ${ORBITER_NATIVE_VESSELS})
	orbiter_fix_module_targets(${CMAKE_SOURCE_DIR}/Src/Vessel/${v})
endforeach()

# =====================================================================================
# Vulkan graphics client
# =====================================================================================
option(ORBITER_BUILD_VULKANCLIENT "Build the Vulkan graphics client" ON)
if(ORBITER_BUILD_VULKANCLIENT)
	include(FetchContent)
	FetchContent_Declare(vulkan_headers GIT_REPOSITORY https://github.com/KhronosGroup/Vulkan-Headers.git
		GIT_TAG vulkan-sdk-1.3.296.0 GIT_SHALLOW TRUE SOURCE_SUBDIR _noop_header_only)
	FetchContent_Declare(volk GIT_REPOSITORY https://github.com/zeux/volk.git
		GIT_TAG vulkan-sdk-1.3.296.0 GIT_SHALLOW TRUE SOURCE_SUBDIR _noop_header_only)
	FetchContent_Declare(vk_bootstrap GIT_REPOSITORY https://github.com/charles-lunarg/vk-bootstrap.git
		GIT_TAG v1.3.296 GIT_SHALLOW TRUE SOURCE_SUBDIR _noop_header_only)
	FetchContent_Declare(vma GIT_REPOSITORY https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator.git
		GIT_TAG v3.1.0 GIT_SHALLOW TRUE SOURCE_SUBDIR _noop_header_only)
	FetchContent_MakeAvailable(vulkan_headers volk vk_bootstrap vma)

	set(VK ${CMAKE_SOURCE_DIR}/OVP/VulkanClient)
	file(GLOB VKCLIENT_SOURCES ${VK}/Vk*.cpp)
	add_library(VulkanClient SHARED
		${VKCLIENT_SOURCES}
		${VK}/VulkanClient.cpp
		${vk_bootstrap_SOURCE_DIR}/src/VkBootstrap.cpp
		${imgui_SOURCE_DIR}/backends/imgui_impl_vulkan.cpp
	)
	target_include_directories(VulkanClient PRIVATE
		${VK} ${VK}/Shaders
		${CMAKE_SOURCE_DIR}/OVP
		${ORBITER_SOURCE_SDK_INCLUDE_DIR}
		${vulkan_headers_SOURCE_DIR}/include
		${volk_SOURCE_DIR}
		${vk_bootstrap_SOURCE_DIR}/src
		${vma_SOURCE_DIR}/include
		${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends
		${stb_SOURCE_DIR}
	)
	target_compile_definitions(VulkanClient PRIVATE VK_NO_PROTOTYPES IMGUI_IMPL_VULKAN_USE_VOLK)
	find_package(PkgConfig REQUIRED)
	pkg_check_modules(FONTCONFIG REQUIRED IMPORTED_TARGET fontconfig)
	target_link_libraries(VulkanClient PRIVATE Orbitersdk stb_impl SDL3::SDL3 PkgConfig::FONTCONFIG Threads::Threads ${CMAKE_DL_LIBS})
	set_target_properties(VulkanClient PROPERTIES
		PREFIX ""
		LIBRARY_OUTPUT_DIRECTORY ${ORBITER_BINARY_PLUGIN_DIR})
endif()
