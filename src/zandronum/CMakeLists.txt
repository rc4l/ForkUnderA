# [SB] Set the minimum version to 3.5, since it's the lowest CMake 4.0 will accept.
cmake_minimum_required( VERSION 3.5 )
project(Zandronum)

# [Doruk-Aksoy] Without the compiler's environment every check below fails without a word and Direct3D 12 is left out, so a plain cmake on a Ninja folder stops here.
if( MSVC AND CMAKE_GENERATOR MATCHES "^Ninja" AND "$ENV{WindowsSDKVersion}" STREQUAL "" )
	message( FATAL_ERROR "This Ninja folder needs Visual Studio's compiler environment: run `fuactl build`, with --set NAME=VALUE for an option, or use an x64 Native Tools prompt." )
endif()

if( COMMAND cmake_policy )
	if( POLICY CMP0011 )
		cmake_policy( SET CMP0011 NEW )
	endif( POLICY CMP0011 )
	if( POLICY CMP0054 )
		cmake_policy( SET CMP0054 NEW )
	endif( POLICY CMP0054 )
endif( COMMAND cmake_policy )

list( APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR} )

# [rc4l] The browser build (the `web` preset): WebAssembly's own exceptions for the engine's throws, and threads, which Diligent's web build is compiled with, on every object so they all link together.
if( EMSCRIPTEN )
	add_compile_options( -fwasm-exceptions -pthread )
	add_link_options( -fwasm-exceptions -pthread )
endif()
include( FindPackageHandleStandardArgs )

# Generator expression are available some time in CMake 2.8. Due to
# cmake_minimum_required, we can assume a minor version of > 7 implies major >= 2
if(${CMAKE_MAJOR_VERSION} GREATER 2 OR ${CMAKE_MINOR_VERSION} GREATER 7)
	option( NO_GENERATOR_EXPRESSIONS "Disable generator expressions (for building pk3s with IDEs)." OFF )
else(${CMAKE_MAJOR_VERSION} GREATER 2 OR ${CMAKE_MINOR_VERSION} GREATER 7)
	set( NO_GENERATOR_EXPRESSIONS ON )
endif(${CMAKE_MAJOR_VERSION} GREATER 2 OR ${CMAKE_MINOR_VERSION} GREATER 7)

# Support cross compiling
option( FORCE_CROSSCOMPILE "Turn on cross compiling." NO )
if( FORCE_CROSSCOMPILE )
	set( CMAKE_CROSSCOMPILING TRUE )
endif( FORCE_CROSSCOMPILE )

if(CMAKE_CROSSCOMPILING)
	set(IMPORT_EXECUTABLES "IMPORTFILE-NOTFOUND" CACHE FILEPATH "Export file from native build.")
	include(${IMPORT_EXECUTABLES})
endif(CMAKE_CROSSCOMPILING)

# [rc4l] The engine's own data pk3 carries a build key in its name: fua_core_<key>.pk3.
#
# A fixed zandronum.pk3 loads happily when it is stale, and the engine then misbehaves somewhere far
# from the cause. Keyed, a mismatched pair simply is not found and the engine says so at startup.
# That is the point of this: turning a silent wrong-data bug into a loud one.
#
# COMPUTED HERE AND NOWHERE ELSE. The exe is told the same string through FUA_CORE_PK3_NAME below,
# so the name it looks for and the name zipdir writes cannot drift apart within a build tree. A glob
# would reintroduce exactly the ambiguity this removes once a player has several cores in one folder.
# FUA_VERSION is the fork's own release tag, the same string GetFuaVersionTag() reports. Asking git
# is right even during a release build, where the tag does not exist yet: _build.yml already runs
# `git tag -f "<version>" HEAD` on all three platforms before compiling, so describe answers with the
# release being cut. The override is for builds with no git at all.
if( NOT FUA_VERSION )
	find_package( Git QUIET )
	if( GIT_FOUND )
		# --match is load-bearing. This repo also carries server-registry-v* tags for the registry
		# image, and the newest tag overall is often one of those, which named the engine's pk3
		# fua_core_server-registry-v0.1.5.pk3. Match the engine's own v* line only, the same pattern
		# release.yml bumps from.
		# [rc4l] A tag on this very commit names it, and otherwise the newest stable one does, so an experimental tag such as v0.3.2.CROSSPLAY.0 on an older main commit never names a later build.
		execute_process( COMMAND ${GIT_EXECUTABLE} describe --tags --exact-match --match "v[0-9]*"
			WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
			OUTPUT_VARIABLE FUA_VERSION
			OUTPUT_STRIP_TRAILING_WHITESPACE
			ERROR_QUIET )
		if( NOT FUA_VERSION )
			execute_process( COMMAND ${GIT_EXECUTABLE} describe --tags --abbrev=0 --match "v[0-9]*" --exclude "v*.*.*.*"
				WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
				OUTPUT_VARIABLE FUA_VERSION
				OUTPUT_STRIP_TRAILING_WHITESPACE
				ERROR_QUIET )
		endif()
	endif()
endif()
if( NOT FUA_VERSION )
	set( FUA_VERSION "dev" )
endif()

# Anything a filename cannot carry becomes a dash rather than being dropped, so two different
# versions can never collapse onto one name.
string( REGEX REPLACE "[^A-Za-z0-9._-]" "-" FUA_CORE_KEY "${FUA_VERSION}" )

set( FUA_CORE_PK3_NAME "fua_core_${FUA_CORE_KEY}.pk3" )
message( STATUS "Engine data pk3: ${FUA_CORE_PK3_NAME}" )

# The exe is told the same string, so BASEWAD and the file zipdir writes come from one place.
add_definitions( -DFUA_CORE_PK3_NAME="${FUA_CORE_PK3_NAME}" )

# [rc4l] GAMEVER_STRING is the version clients and servers hand each other and refuse to mix across
# (sv_main.cpp compares it with stricmp), so it has to be OUR release rather than the Zandronum
# release we forked from. Zandronum sets it to its own release for exactly this reason; leaving it
# at 3.2.1 said every build of ours was interchangeable with every other, which was never true.
string( REGEX REPLACE "^v" "" FUA_GAMEVER "${FUA_VERSION}" )
add_definitions( -DFUA_GAMEVER_STRING="${FUA_GAMEVER}" )

# Simplify pk3 building, add_pk3(filename srcdirectory)
function( add_pk3 PK3_NAME PK3_DIR )
	# Generate target name. Just use "pk3" for main pk3 target.
	string( REPLACE "." "_" PK3_TARGET ${PK3_NAME} )
	# [BB] Replaced 'zdoom' with 'zandronum'
	if( ${PK3_TARGET} STREQUAL "zandronum_pk3" )
		set( PK3_TARGET "pk3" )
	endif( ${PK3_TARGET} STREQUAL "zandronum_pk3" )
	# [rc4l] The core pk3's FILENAME now carries a build key, so deriving the target name from it
	# would rename the target on every rebuild and break everything that depends on "pk3".
	if( ${PK3_NAME} STREQUAL ${FUA_CORE_PK3_NAME} )
		set( PK3_TARGET "pk3" )
	endif()

	if( NOT NO_GENERATOR_EXPRESSIONS AND NOT ZDOOM_OUTPUT_OLDSTYLE )
		add_custom_command( OUTPUT ${ZDOOM_OUTPUT_DIR}/${PK3_NAME}
			COMMAND zipdir -udf ${ZDOOM_OUTPUT_DIR}/${PK3_NAME} ${PK3_DIR}
			COMMAND ${CMAKE_COMMAND} -E copy_if_different ${ZDOOM_OUTPUT_DIR}/${PK3_NAME} $<TARGET_FILE_DIR:zdoom>/${PK3_NAME}
			DEPENDS zipdir )
	else( NOT NO_GENERATOR_EXPRESSIONS AND NOT ZDOOM_OUTPUT_OLDSTYLE )
		add_custom_command( OUTPUT ${ZDOOM_OUTPUT_DIR}/${PK3_NAME}
			COMMAND zipdir -udf ${ZDOOM_OUTPUT_DIR}/${PK3_NAME} ${PK3_DIR}
			DEPENDS zipdir )
	endif( NOT NO_GENERATOR_EXPRESSIONS AND NOT ZDOOM_OUTPUT_OLDSTYLE )

	if( NOT NO_GENERATOR_EXPRESSIONS )
		# Touch the zipdir executable here so that the pk3s are forced to
		# rebuild each time since their dependecy has "changed."
		add_custom_target( ${PK3_TARGET} ALL
			COMMAND ${CMAKE_COMMAND} -E touch $<TARGET_FILE:zipdir>
			DEPENDS ${ZDOOM_OUTPUT_DIR}/${PK3_NAME} )
	endif( NOT NO_GENERATOR_EXPRESSIONS )
endfunction( add_pk3 )

# [rc4l] make_release_only, shared with tools/web/hosttools.
include( "${CMAKE_CURRENT_SOURCE_DIR}/ReleaseOnly.cmake" )
# [Doruk-Aksoy] fua_debug_twins, which hands a Debug build the Debug copies of vcpkg's libraries.
include( "${CMAKE_CURRENT_SOURCE_DIR}/FuaDebugTwins.cmake" )

IF( NOT CMAKE_BUILD_TYPE )
	SET( CMAKE_BUILD_TYPE Debug CACHE STRING
		"Choose the type of build, options are: Debug Release RelWithDebInfo MinSizeRel."
		FORCE )
ENDIF( NOT CMAKE_BUILD_TYPE )

set( ZDOOM_OUTPUT_DIR ${CMAKE_BINARY_DIR} CACHE PATH "Directory where zdoom.pk3 and the executable will be created." )
set( ZDOOM_EXE_NAME "forkundera" CACHE STRING "Name of the executable to create" )

# [rc4l] The native MCP control bridge (features/mcp-bridge). OFF by default so RELEASE binaries
# contain zero remote-control surface -- a shipped player build cannot be driven, period. Dev/test
# builds turn it on (-DFUA_MCP_BRIDGE=ON, or ZX_MCP_BRIDGE=1 for the compile scripts). See
# features/mcp-bridge/README.md. Even when ON it is runtime opt-in (ZANDRONUM_BRIDGE_PORT) + loopback.
option( FUA_MCP_BRIDGE "Build the in-engine MCP control bridge (DEV ONLY -- never ship it ON)" OFF )

# [Doruk-Aksoy] Telemetry, seams, allocation tracking and the dev-mode tools (docs/diagnostics.md), OFF so a public build carries none of them; test builds turn it on (-DFUA_DIAGNOSTICS=ON, or ZX_DIAGNOSTICS=1 for the compile scripts), and the bridge, which reads them, needs it.
option( FUA_DIAGNOSTICS "Build the telemetry, seams and dev-mode tools (TEST BUILDS ONLY -- never ship it ON)" OFF )
if( FUA_MCP_BRIDGE AND NOT FUA_DIAGNOSTICS )
	message( STATUS "FUA_MCP_BRIDGE reads the telemetry, so FUA_DIAGNOSTICS is on too" )
	set( FUA_DIAGNOSTICS ON CACHE BOOL "Build the telemetry, seams and dev-mode tools (TEST BUILDS ONLY -- never ship it ON)" FORCE )
endif()

# [rc4l] DiligentCore (Apache-2.0, deps/DiligentCore), the renderer of every client build, off for a server, which has no renderer.
if( SERVERONLY )
	set( FUA_DILIGENT_DEFAULT OFF )
else()
	set( FUA_DILIGENT_DEFAULT ON )
endif()
option( FUA_DILIGENT "Build the Diligent (Vulkan) render backend" ${FUA_DILIGENT_DEFAULT} )
# [rc4l] Voice chat (Opus and RNNoise), which a build can leave out on its own as well as with its sound.
option( ZX_VOIP "Build voice chat (Opus, RNNoise)" ON )
# [rc4l] Signed anonymous accounts (OpenSSL's Ed25519 and X25519); without them the identity reports failure and online play goes unsigned.
option( ZX_ACCOUNTS "Build signed accounts (OpenSSL)" ON )
# [rc4l] The features that reach other machines (src/CMakeLists.txt ONLINE_SOURCES); without them a build plays offline only, as the browser's does.
option( ZX_ONLINE "Build hosting, the server browser, wad downloads, the updater and accounts" ON )
# [rc4l] The same backend on WebGPU: Dawn beside Vulkan on the desktop (-webgpu), where the browser build's renderer is checked against Vulkan.
option( FUA_WEBGPU "Build the Diligent backend's WebGPU device (Dawn on the desktop)" OFF )
# [Doruk-Aksoy] The same backend on OpenGL (-opengl, vid_backend 3), beside Vulkan on Windows and Linux; a Mac's GL 4.1 has no storage buffers.
if( (WIN32 OR (UNIX AND NOT APPLE)) AND NOT EMSCRIPTEN )
	set( FUA_OPENGL_DEFAULT ON )
else()
	set( FUA_OPENGL_DEFAULT OFF )
endif()
option( FUA_OPENGL "Build the Diligent backend's OpenGL device" ${FUA_OPENGL_DEFAULT} )
# [Doruk-Aksoy] The same backend on Direct3D 12 and 11 (-d3d12, -d3d11, vid_backend 4 and 5), on Windows with MSVC, whose ATL Diligent's Direct3D devices need.
if( MSVC )
	set( FUA_DIRECT3D_DEFAULT ON )
else()
	set( FUA_DIRECT3D_DEFAULT OFF )
endif()
option( FUA_DIRECT3D "Build the Diligent backend's Direct3D 12 and 11 devices" ${FUA_DIRECT3D_DEFAULT} )
# [rc4l] Off only for a server; a client has no other renderer.
if( FUA_DILIGENT AND SERVERONLY )
	message( STATUS "FUA_DILIGENT: off for a build without a renderer" )
	set( FUA_DILIGENT OFF CACHE BOOL "Build the Diligent (Vulkan) render backend" FORCE )
endif()
if( NOT FUA_DILIGENT AND NOT SERVERONLY )
	message( FATAL_ERROR "A client build draws only with the Diligent backend: configure with -DFUA_DILIGENT=ON, or -DSERVERONLY=ON for a dedicated server." )
endif()
if( FUA_DILIGENT )
	# [rc4l] DiligentCore is a submodule; a clone without its submodules gets told how to fetch them rather than a wall of missing-file errors.
	if( NOT EXISTS "${CMAKE_SOURCE_DIR}/../../deps/DiligentCore/ThirdParty/glslang/CMakeLists.txt" )
		message( FATAL_ERROR "deps/DiligentCore and its submodules are missing: run `git submodule update --init --recursive`, which every client build needs." )
	endif()
	# [Doruk-Aksoy] Our fixes to DiligentCore (deps/patches/DiligentCore, README there), each applied once, so a configure after it touches no file and rebuilds nothing.
	set( FUA_DILIGENT_DIR "${CMAKE_SOURCE_DIR}/../../deps/DiligentCore" )
	# [Doruk-Aksoy] CONFIGURE_DEPENDS, so a patch that arrives with a pull configures the next build instead of being left out of it.
	file( GLOB FUA_DILIGENT_PATCHES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/../../deps/patches/DiligentCore/*.patch" )
	list( SORT FUA_DILIGENT_PATCHES )
	if( FUA_DILIGENT_PATCHES )
		find_package( Git REQUIRED )
	endif()
	foreach( patch ${FUA_DILIGENT_PATCHES} )
		execute_process( COMMAND ${GIT_EXECUTABLE} apply --ignore-whitespace --reverse --check "${patch}"
			WORKING_DIRECTORY "${FUA_DILIGENT_DIR}" RESULT_VARIABLE FUA_PATCH_IN OUTPUT_QUIET ERROR_QUIET )
		if( NOT FUA_PATCH_IN EQUAL 0 )
			execute_process( COMMAND ${GIT_EXECUTABLE} apply --ignore-whitespace --whitespace=nowarn "${patch}"
				WORKING_DIRECTORY "${FUA_DILIGENT_DIR}" RESULT_VARIABLE FUA_PATCH_FAILED ERROR_VARIABLE FUA_PATCH_ERROR )
			if( FUA_PATCH_FAILED )
				message( FATAL_ERROR "${patch} does not apply to deps/DiligentCore (${FUA_PATCH_ERROR}): reset the submodule (git -C deps/DiligentCore checkout -- .) or update the patch for its new commit." )
			endif()
			message( STATUS "DiligentCore: applied ${patch}" )
		endif()
	endforeach()
	# [Doruk-Aksoy] Diligent's DXCompiler.cpp includes atlbase.h on MSVC, which only Visual Studio's optional ATL component installs, so a machine without it fails here instead of minutes into the build.
	if( MSVC )
		include( CheckIncludeFileCXX )
		check_include_file_cxx( atlbase.h FUA_HAVE_ATLBASE_H )
		if( NOT FUA_HAVE_ATLBASE_H )
			unset( FUA_HAVE_ATLBASE_H CACHE )
			message( FATAL_ERROR "atlbase.h not found: DiligentCore needs Visual Studio's ATL component. Add \"C++ ATL for latest v143 build tools (x86 & x64)\" (Microsoft.VisualStudio.Component.VC.ATL) in the Visual Studio Installer, which every client build needs." )
		endif()
	endif()
	# [rc4l] The engine links the STATIC CRT (/MT, set in REL_C_FLAGS below); Diligent defaults to the
	# dynamic one, and the two cannot link -- LNK2038 on RuntimeLibrary across every Diligent object.
	# Exactly the failure the tests build documents for GoogleTest, and it must be set BEFORE
	# add_subdirectory, since that is when Diligent's CMake reads it.
	# CMAKE_MSVC_RUNTIME_LIBRARY does not work here: it needs CMP0091 NEW, and Diligent's own
	# cmake_minimum_required resets the policy before its targets are defined. The pre-CMP0091 idiom
	# -- rewriting /MD to /MT in the inherited flag variables -- does work, because subdirectory
	# targets inherit these.
	foreach( flag_var
		CMAKE_C_FLAGS   CMAKE_C_FLAGS_RELEASE   CMAKE_C_FLAGS_DEBUG   CMAKE_C_FLAGS_RELWITHDEBINFO
		CMAKE_CXX_FLAGS CMAKE_CXX_FLAGS_RELEASE CMAKE_CXX_FLAGS_DEBUG CMAKE_CXX_FLAGS_RELWITHDEBINFO )
		string( REPLACE "/MDd" "/MTd" ${flag_var} "${${flag_var}}" )
		string( REPLACE "/MD"  "/MT"  ${flag_var} "${${flag_var}}" )
	endforeach()
	set( DILIGENT_BUILD_TESTS      OFF CACHE BOOL "" FORCE )
	set( DILIGENT_BUILD_SAMPLES    OFF CACHE BOOL "" FORCE )
	if( FUA_DIRECT3D )
		set( DILIGENT_NO_DIRECT3D11 OFF CACHE BOOL "" FORCE )
		set( DILIGENT_NO_DIRECT3D12 OFF CACHE BOOL "" FORCE )
		# [Doruk-Aksoy] dgglsl.cpp's spirv-cross-hlsl, which builds on spirv-cross-glsl, forced as OpenGL's is since DiligentCore caches its own choice.
		set( SPIRV_CROSS_ENABLE_GLSL ON CACHE BOOL "" FORCE )
		set( SPIRV_CROSS_ENABLE_HLSL ON CACHE BOOL "" FORCE )
	else()
		set( DILIGENT_NO_DIRECT3D11 ON CACHE BOOL "" FORCE )
		set( DILIGENT_NO_DIRECT3D12 ON CACHE BOOL "" FORCE )
	endif()
	if( FUA_OPENGL )
		set( DILIGENT_NO_OPENGL OFF CACHE BOOL "" FORCE )
		# [Doruk-Aksoy] dgglsl.cpp's spirv-cross-glsl, forced since DiligentCore caches its own choice and a build folder configured without OpenGL keeps it off.
		set( SPIRV_CROSS_ENABLE_GLSL ON CACHE BOOL "" FORCE )
		# [Doruk-Aksoy] Diligent's GL device links the engine's own GLEW through a GLEW::glew target, where its bundled copy would define every GLEW symbol a second time.
		find_path( GLEW_INCLUDE_DIR GL/glew.h PATHS "/usr/include" "/usr/local/include" "/opt/homebrew/include" )
		find_library( GLEW_LIBRARY NAMES GLEW glew32 PATHS "/usr/lib" "/usr/local/lib" "/opt/homebrew/lib" )
		if( NOT GLEW_INCLUDE_DIR OR NOT GLEW_LIBRARY )
			message( FATAL_ERROR "FUA_OPENGL needs GLEW (include=${GLEW_INCLUDE_DIR} lib=${GLEW_LIBRARY}), or configure with -DFUA_OPENGL=OFF." )
		endif()
		# [Doruk-Aksoy] A DLL's import library (windows_assets' glew32.lib) cannot serve Diligent's GL code, which declares GLEW static, so Diligent builds its bundled copy and the engine links that one instead.
		get_filename_component( FUA_GLEW_LIB_DIR "${GLEW_LIBRARY}" DIRECTORY )
		set( FUA_GLEW_BUNDLED OFF )
		if( WIN32 AND EXISTS "${FUA_GLEW_LIB_DIR}/../bin/glew32.dll" )
			set( FUA_GLEW_BUNDLED ON )
			message( STATUS "GLEW: ${GLEW_LIBRARY} is a DLL's import library; the engine and Diligent link Diligent's static GLEW" )
		endif()
		if( NOT FUA_GLEW_BUNDLED AND NOT TARGET GLEW::glew )
			add_library( GLEW::glew UNKNOWN IMPORTED )
			set_target_properties( GLEW::glew PROPERTIES IMPORTED_LOCATION "${GLEW_LIBRARY}" INTERFACE_INCLUDE_DIRECTORIES "${GLEW_INCLUDE_DIR}" )
			fua_debug_twin_path( FUA_GLEW_DEBUG "${GLEW_LIBRARY}" )
			if( FUA_GLEW_DEBUG )
				set_target_properties( GLEW::glew PROPERTIES IMPORTED_LOCATION_DEBUG "${FUA_GLEW_DEBUG}" )
			endif()
		endif()
	else()
		set( DILIGENT_NO_OPENGL ON CACHE BOOL "" FORCE )
	endif()
	set( DILIGENT_NO_ARCHIVER      ON  CACHE BOOL "" FORCE )
	# [rc4l] Super resolution is unused, and its NVIDIA library is built against the dynamic CRT, which a whole-solution build fails to link beside /MT.
	set( DILIGENT_NO_SUPER_RESOLUTION ON CACHE BOOL "" FORCE )
	if( FUA_WEBGPU )
		set( DILIGENT_NO_WEBGPU OFF CACHE BOOL "" FORCE )
	else()
		set( DILIGENT_NO_WEBGPU ON CACHE BOOL "" FORCE )
	endif()
	# [Doruk-Aksoy] Diligent builds itself and its shader compilers for AVX2 on x86-64, whose BMI2 and AVX2 instructions crash CPUs older than Haswell (an i7-3770) when the renderer starts, so they keep the engine's baseline.
	# [Doruk-Aksoy] /GL makes every engine link generate all of Diligent's code again, so a bridge (dev) build leaves it off; pass -DFUA_DILIGENT_LTCG=ON to measure performance on one.
	if( FUA_MCP_BRIDGE )
		set( FUA_DILIGENT_LTCG_DEFAULT OFF )
	else()
		set( FUA_DILIGENT_LTCG_DEFAULT ON )
	endif()
	option( FUA_DILIGENT_LTCG "Compile Diligent with MSVC's whole program optimization (/GL)" ${FUA_DILIGENT_LTCG_DEFAULT} )
	if( FUA_DILIGENT_LTCG )
		set( DILIGENT_MSVC_RELEASE_COMPILE_OPTIONS "/GL" CACHE STRING "" FORCE )
	else()
		set( DILIGENT_MSVC_RELEASE_COMPILE_OPTIONS "" CACHE STRING "" FORCE )
	endif()
	add_subdirectory( "${CMAKE_SOURCE_DIR}/../../deps/DiligentCore" "${CMAKE_BINARY_DIR}/DiligentCore" )
	# [Doruk-Aksoy] Clang's -mavx2 is a plain variable inside Diligent that no cache entry overrides, so it comes off the settings target instead.
	get_target_property( FUA_DG_BUILD_OPTIONS Diligent-BuildSettings INTERFACE_COMPILE_OPTIONS )
	string( REGEX REPLACE ";?-mavx2" "" FUA_DG_BUILD_OPTIONS "${FUA_DG_BUILD_OPTIONS}" )
	set_property( TARGET Diligent-BuildSettings PROPERTY INTERFACE_COMPILE_OPTIONS "${FUA_DG_BUILD_OPTIONS}" )
endif()
if( MSVC )
	# Allow the user to use ZDOOM_OUTPUT_DIR as a single release point.
	# Use zdoom, zdoomd, zdoom64, and zdoomd64 for the binary names
	option( ZDOOM_OUTPUT_OLDSTYLE "Don't use Release/Debug directories." OFF )
else( MSVC )
	set( ZDOOM_OUTPUT_OLDSTYLE OFF )
endif( MSVC )

if( "${CMAKE_CXX_COMPILER_ID}" STREQUAL "GNU" OR "${CMAKE_CXX_COMPILER_ID}" STREQUAL "Clang" )
	set( PROFILE 0 CACHE BOOL "Enable profiling with gprof for Debug and RelWithDebInfo build types." )
endif( "${CMAKE_CXX_COMPILER_ID}" STREQUAL "GNU" OR "${CMAKE_CXX_COMPILER_ID}" STREQUAL "Clang" )

set(CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}")

# [EP/BB]
if( CMAKE_BUILD_TYPE MATCHES Release AND ( CMAKE_COMPILER_IS_GNUCXX OR MSVC ) AND NOT APPLE )
	option( RELEASE_WITH_DEBUG_FILE "Create the debug symbols file for the release build." ON )
endif( CMAKE_BUILD_TYPE MATCHES Release AND ( CMAKE_COMPILER_IS_GNUCXX OR MSVC ) AND NOT APPLE )

# [rc4l] The same thing again for a MULTI-CONFIG generator, which is what Visual Studio is and so
# what every local Windows build uses. Those pick the config at BUILD time, leaving CMAKE_BUILD_TYPE
# empty at configure time, so the block above never even created the option and a local Release
# build got no /Zi and no PDB whatsoever. SymFromAddr then has nothing to read: mcp_crash.cpp writes
# unsymbolised backtraces and the sampling profiler cannot name one of our own functions. Found when
# perf.sample reported 13% of a kill storm as "[unknown]" inside forkundera.
#
# Tied to the BRIDGE rather than turned on for everyone, because "everyone" includes the release CI
# that builds what players download. That path already emits its PDB deliberately and separately
# (ZX_WITH_SYMBOLS, src/CMakeLists.txt), gated so ordinary dev and PR builds stay lean -- and this
# must not quietly override that decision. A bridge build is a dev build by construction (the bridge
# is never ON in a shipped binary), and it is the one that needs symbols to be worth anything.
if( FUA_MCP_BRIDGE AND CMAKE_CONFIGURATION_TYPES AND MSVC AND NOT APPLE )
	option( RELEASE_WITH_DEBUG_FILE "Create the debug symbols file for the release build." ON )
endif( )

find_package( BZip2 )
find_package( JPEG )
find_package( ZLIB )

if( MSVC )
	# Eliminate unreferenced functions and data
	# Perform identical COMDAT folding
	set( REL_LINKER_FLAGS "/opt:ref /opt:icf /nodefaultlib:msvcrt /TSAWARE" )

	# String pooling
	# Function-level linking
	# Disable run-time type information
	# Set floating point model to fast or the GL render will suffer for it.
	set( ALL_C_FLAGS "/GF /Gy /GR- /fp:fast" )
	
	if( CMAKE_SIZEOF_VOID_P MATCHES "4")
		# SSE2 option (mostly to switch it off in VC2012 and later where it's the default
		option (ZDOOM_USE_SSE2	"Use SSE2 instruction set")
		if (ZDOOM_USE_SSE2)
			set( ALL_C_FLAGS "${ALL_C_FLAGS} /arch:SSE2")
		else (ZDOOM_USE_SSE2)
			if (MSVC_VERSION GREATER 1699)
				# On Visual C++ 2012 and later SSE2 is the default, so we need to switch it off explicitly
				set( ALL_C_FLAGS "${ALL_C_FLAGS} /arch:IA32")
			endif (MSVC_VERSION GREATER 1699)
		endif (ZDOOM_USE_SSE2)
	endif( CMAKE_SIZEOF_VOID_P MATCHES "4")
	
	# Avoid CRT DLL dependancies in release builds, optionally generate assembly output for checking crash locations.
	option( ZDOOM_GENERATE_ASM "Generate assembly output." OFF )
	if( ZDOOM_GENERATE_ASM )
		set( REL_C_FLAGS "/MT /Oy /Oi /FAcs" )
	else( ZDOOM_GENERATE_ASM )
		set( REL_C_FLAGS "/MT /Oy /Oi" )
	endif( ZDOOM_GENERATE_ASM )

	
	# Debug allocations in debug builds
	set( DEB_C_FLAGS "/D _CRTDBG_MAP_ALLOC /MTd" )

	# Disable warnings for unsecure CRT functions from VC8+
	if( MSVC_VERSION GREATER 1399 )
		set( ALL_C_FLAGS "${ALL_C_FLAGS} /wd4996" )
	endif( MSVC_VERSION GREATER 1399 )
	
	# The CMake configurations set /GR and /MD by default, which conflict with our settings.
	string(REPLACE "/MD " " " CMAKE_CXX_FLAGS_RELEASE ${CMAKE_CXX_FLAGS_RELEASE} )
	string(REPLACE "/MD " " " CMAKE_CXX_FLAGS_MINSIZEREL ${CMAKE_CXX_FLAGS_MINSIZEREL} )
	string(REPLACE "/MD " " " CMAKE_CXX_FLAGS_RELWITHDEBINFO ${CMAKE_CXX_FLAGS_RELWITHDEBINFO} )
	string(REPLACE "/MDd " " " CMAKE_CXX_FLAGS_DEBUG ${CMAKE_CXX_FLAGS_DEBUG} )
	string(REPLACE "/MD " " " CMAKE_C_FLAGS_RELEASE ${CMAKE_C_FLAGS_RELEASE} )
	string(REPLACE "/MD " " " CMAKE_C_FLAGS_MINSIZEREL ${CMAKE_C_FLAGS_MINSIZEREL} )
	string(REPLACE "/MD " " " CMAKE_C_FLAGS_RELWITHDEBINFO ${CMAKE_C_FLAGS_RELWITHDEBINFO} )
	string(REPLACE "/MDd " " " CMAKE_C_FLAGS_DEBUG ${CMAKE_C_FLAGS_DEBUG} )
	string(REPLACE " /GR" " " CMAKE_CXX_FLAGS ${CMAKE_CXX_FLAGS} )
else( MSVC )
	set( REL_LINKER_FLAGS "" )
	set( ALL_C_FLAGS "" )
	set( REL_C_FLAGS "" )
	set( DEB_C_FLAGS "" )
endif( MSVC )

set( CMAKE_EXE_LINKER_FLAGS_RELEASE "${CMAKE_EXE_LINKER_FLAGS_RELEASE} ${REL_LINKER_FLAGS}" )
set( CMAKE_EXE_LINKER_FLAGS_MINSIZEREL "${CMAKE_EXE_LINKER_FLAGS_MINSIZEREL} ${REL_LINKER_FLAGS}" )
set( CMAKE_EXE_LINKER_FLAGS_RELWITHDEBINFO "${CMAKE_EXE_LINKER_FLAGS_RELWITHDEBINFO} ${REL_LINKER_FLAGS}" )

set( CMAKE_C_FLAGS "${CMAKE_C_FLAGS} ${ALL_C_FLAGS}" )
set( CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE} ${REL_C_FLAGS}" )
set( CMAKE_C_FLAGS_MINSIZEREL "${CMAKE_C_FLAGS_MINSIZEREL} ${REL_C_FLAGS}" )
set( CMAKE_C_FLAGS_RELWITHDEBINFO "${CMAKE_C_FLAGS_RELWITHDEBINFO} ${REL_C_FLAGS}" )
set( CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG} ${DEB_C_FLAGS} -D_DEBUG" )

set( CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${ALL_C_FLAGS}" )
set( CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} ${REL_C_FLAGS}" )
set( CMAKE_CXX_FLAGS_MINSIZEREL "${CMAKE_CXX_FLAGS_MINSIZEREL} ${REL_C_FLAGS}" )
set( CMAKE_CXX_FLAGS_RELWITHDEBINFO "${CMAKE_CXX_FLAGS_RELWITHDEBINFO} ${REL_C_FLAGS}" )
set( CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} ${DEB_C_FLAGS} -D_DEBUG" )

option(FORCE_INTERNAL_ZLIB "Use internal zlib")
option(FORCE_INTERNAL_JPEG "Use internal jpeg")
option(FORCE_INTERNAL_BZIP2 "Use internal bzip2")

# [rc4l] Matches UZDoom's option of the same name. brightmaps.pk3 is derived from
# commercial id/Raven/Rogue artwork, so a commercial standalone game must build with
# -DBUILD_NONFREE=OFF; see wadsrc_bm/static/license.md.
option( BUILD_NONFREE "Build non-free assets used by commercial games" ON )

if( ZLIB_FOUND AND NOT FORCE_INTERNAL_ZLIB )
	message( STATUS "Using system zlib" )
else( ZLIB_FOUND AND NOT FORCE_INTERNAL_ZLIB )
	message( STATUS "Using internal zlib" )
	add_subdirectory( zlib )
	set( ZLIB_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/zlib )
	set( ZLIB_LIBRARIES z )
	set( ZLIB_LIBRARY z )
endif( ZLIB_FOUND AND NOT FORCE_INTERNAL_ZLIB )

if( JPEG_FOUND AND NOT FORCE_INTERNAL_JPEG )
	message( STATUS "Using system jpeg library" )
else( JPEG_FOUND AND NOT FORCE_INTERNAL_JPEG )
	message( STATUS "Using internal jpeg library" )
	add_subdirectory( jpeg-6b )
	set( JPEG_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/jpeg-6b )
	set( JPEG_LIBRARIES jpeg )
	set( JPEG_LIBRARY jpeg )
endif( JPEG_FOUND AND NOT FORCE_INTERNAL_JPEG )

if( BZIP2_FOUND AND NOT FORCE_INTERNAL_BZIP2 )
	message( STATUS "Using system bzip2 library" )
else( BZIP2_FOUND AND NOT FORCE_INTERNAL_BZIP2 )
	message( STATUS "Using internal bzip2 library" )
	add_subdirectory( bzip2 )
	set( BZIP2_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/bzip2" )
	set( BZIP2_LIBRARIES bz2 )
	set( BZIP2_LIBRARY bz2 )
endif( BZIP2_FOUND AND NOT FORCE_INTERNAL_BZIP2 )

# [Doruk-Aksoy] UZDoom's music system plays every song (deps/zmusic/VENDORED.md), linked into every build so no music code needs a stub.
if( SERVERONLY )
	# [Doruk-Aksoy] A dedicated server plays no song, so its copy links no ALSA, libsndfile or mpg123 that a server image would have to carry.
	set( CMAKE_DISABLE_FIND_PACKAGE_ALSA TRUE )
	set( CMAKE_DISABLE_FIND_PACKAGE_SndFile TRUE )
	set( CMAKE_DISABLE_FIND_PACKAGE_MPG123 TRUE )
else()
	find_package( SndFile )
	find_package( MPG123 )
	# [Doruk-Aksoy] ZMusic links these two targets, made here from the engine's own libraries so it never loads them at run time.
	if( SNDFILE_FOUND )
		add_library( SndFile::sndfile INTERFACE IMPORTED GLOBAL )
		set_target_properties( SndFile::sndfile PROPERTIES INTERFACE_INCLUDE_DIRECTORIES "${SNDFILE_INCLUDE_DIRS}" INTERFACE_LINK_LIBRARIES "${SNDFILE_LIBRARIES}" )
	endif()
	if( MPG123_FOUND )
		add_library( mpg123 INTERFACE IMPORTED GLOBAL )
		set_target_properties( mpg123 PROPERTIES INTERFACE_INCLUDE_DIRECTORIES "${MPG123_INCLUDE_DIR}" INTERFACE_LINK_LIBRARIES "${MPG123_LIBRARIES}" )
	endif()
endif()
set( DYN_SNDFILE OFF CACHE BOOL "" FORCE )
set( DYN_MPG123 OFF CACHE BOOL "" FORCE )
set( BUILD_SHARED_LIBS OFF )
# [Doruk-Aksoy] ZMusic picks fast math per target itself, so it builds without the engine's /fp:fast, as in UZDoom, and its synths render the same samples.
set( ZX_SAVED_C_FLAGS "${CMAKE_C_FLAGS}" )
set( ZX_SAVED_CXX_FLAGS "${CMAKE_CXX_FLAGS}" )
string( REPLACE "/fp:fast" "" CMAKE_C_FLAGS "${CMAKE_C_FLAGS}" )
string( REPLACE "/fp:fast" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}" )
add_subdirectory( "${CMAKE_SOURCE_DIR}/../../deps/zmusic" "${CMAKE_BINARY_DIR}/zmusic" EXCLUDE_FROM_ALL )
if( WIN32 AND FUA_MCP_BRIDGE AND CMAKE_GENERATOR MATCHES "^Ninja" )
	include( "${CMAKE_SOURCE_DIR}/ZxShortObjectPaths.cmake" )
	zx_short_object_paths( "${CMAKE_SOURCE_DIR}/../../deps/zmusic" )
	if( FUA_DILIGENT )
		zx_short_object_paths( "${CMAKE_SOURCE_DIR}/../../deps/DiligentCore" )
	endif()
endif()
set( CMAKE_C_FLAGS "${ZX_SAVED_C_FLAGS}" )
set( CMAKE_CXX_FLAGS "${ZX_SAVED_CXX_FLAGS}" )
# [Doruk-Aksoy] DUMB carries its own copy of libvorbis' lpc.c, renamed here so it never clashes with the vorbis that libsndfile links.
target_compile_definitions( dumb PRIVATE vorbis_lpc_from_data=zmusic_dumb_lpc_from_data vorbis_lpc_predict=zmusic_dumb_lpc_predict )
unset( BUILD_SHARED_LIBS )
unset( CMAKE_DISABLE_FIND_PACKAGE_ALSA )
unset( CMAKE_DISABLE_FIND_PACKAGE_SndFile )
unset( CMAKE_DISABLE_FIND_PACKAGE_MPG123 )

set( LZMA_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/lzma/C" )

# [EP/BB]
if( RELEASE_WITH_DEBUG_FILE )
	if ( MSVC )
		# [Doruk-Aksoy] /Z7 keeps each object's debug info in the object, which a compiler cache can store where /Zi's shared PDB cannot be.
		set(CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE} /Z7")
		set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} /Z7")
		# [Doruk-Aksoy] An incremental link redoes only what changed (2 s, not 10) but keeps unused and duplicate code, so a build whose performance is measured (FUA_DILIGENT_LTCG) never uses it.
		if( FUA_MCP_BRIDGE AND NOT FUA_DILIGENT_LTCG AND CMAKE_GENERATOR MATCHES "^Ninja" )
			string( REPLACE "/INCREMENTAL:NO" "" CMAKE_EXE_LINKER_FLAGS_RELEASE "${CMAKE_EXE_LINKER_FLAGS_RELEASE}" )
			set(CMAKE_EXE_LINKER_FLAGS_RELEASE "${CMAKE_EXE_LINKER_FLAGS_RELEASE} /DEBUG /INCREMENTAL /OPT:NOREF /OPT:NOICF")
		else()
			set(CMAKE_EXE_LINKER_FLAGS_RELEASE "${CMAKE_EXE_LINKER_FLAGS_RELEASE} /DEBUG /OPT:REF /OPT:ICF")
		endif()
	else ( MSVC )
		set( CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE} -g3" )
		set( CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -g3" )
	endif ( MSVC )
endif( RELEASE_WITH_DEBUG_FILE )

# [BB] Library that allows to map IP addresses to country names.
add_subdirectory( GeoIP )
# [BB]
# [rc4l] Browser players' WebRTC, which the registry and an online engine both link.
if( ZX_ONLINE OR NOT EMSCRIPTEN )
	include( ZxWebRtc )
endif()
# [rc4l] The registry is a native server program, so the browser build leaves it out.
if( NOT EMSCRIPTEN )
	add_subdirectory( server-registry )
endif()
# [BB] Library for the database backend.
add_subdirectory( sqlite )
add_subdirectory( lzma )
add_subdirectory( tools )
add_subdirectory( gdtoa )

# [rc4l] sentry-native crash reporting -> our self-hosted GlitchTip. Built with the inproc
# backend (no external handler binary). Empty ZX_SENTRY_DSN disables it at compile time.
set( ZX_SENTRY_DSN "https://6e61a7f0-0c4b-47d7-9444-ecbef0957bfc@crash.cantstopscrolling.net/1"
	CACHE STRING "Sentry/GlitchTip DSN for crash reporting (empty string disables it)" )
option( ZX_ENABLE_SENTRY "Build with sentry-native crash reporting" ON )
if( ZX_ENABLE_SENTRY AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/sentry-native/CMakeLists.txt" )
	set( SENTRY_BACKEND inproc CACHE STRING "" FORCE )
	set( SENTRY_BUILD_TESTS OFF CACHE BOOL "" FORCE )
	set( SENTRY_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE )
	set( SENTRY_BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE )
	add_subdirectory( sentry-native )
else()
	set( ZX_ENABLE_SENTRY OFF )
endif()

# [rc4l] Whether this build's symbols will be published, which is the only honest licence to report a
# crash: a report nobody can symbolicate is noise that outlives the build it came from (issue #228).
#
# OFF by default and set only by the release workflow, deliberately. It cannot be inferred locally --
# the tempting test, whether `git describe` lands exactly on a tag, says yes for a developer building
# at a tagged commit, and crash-sync would then read their binary with the official release's symbols.
# Only the machine that publishes the symbols can assert that they exist.
option( ZX_OFFICIAL_BUILD "This build's symbols are published, so crash reporting is meaningful" OFF )
if( ZX_OFFICIAL_BUILD )
	add_definitions( -DZX_OFFICIAL_BUILD=1 )
	message( STATUS "ZX crash reporting: official build (reports enabled)" )
else()
	message( STATUS "ZX crash reporting: unofficial build (reports disabled -- no symbols would be published)" )
endif()

# [rc4l] Guard against silently shipping crash reporting that can't deliver: if sentry is enabled it
# MUST have a DSN, or every report goes nowhere (a whole class of "works locally, dead in release"
# bugs). Emit a status line CI asserts on (see .github/workflows/_build.yml).
if( ZX_ENABLE_SENTRY )
	if( ZX_SENTRY_DSN STREQUAL "" )
		message( FATAL_ERROR "ZX_ENABLE_SENTRY is ON but ZX_SENTRY_DSN is empty -- crash reports would "
			"go nowhere. Set -DZX_SENTRY_DSN=... or build with -DZX_ENABLE_SENTRY=OFF." )
	endif()
	message( STATUS "ZX crash reporting: sentry ENABLED (DSN baked in)" )
else()
	message( STATUS "ZX crash reporting: sentry DISABLED" )
endif()

add_subdirectory( wadsrc )
add_subdirectory( wadsrc_bm )
# [Doruk-Aksoy] UZDoom's stock lights, as lights.pk3 beside the core pk3 rather than Zandronum's DEFS lumps inside it (features/stock-extras).
add_subdirectory( wadsrc_lights )
# [BB] Compatibility wad to support Skulltag mods.
add_subdirectory( wadsrc_st )
add_subdirectory( src )

# [AK] Library for noise suppression for VoIP.
if ( NOT NO_SOUND AND ZX_VOIP )
	add_subdirectory( rnnoise )
endif ( NOT NO_SOUND AND ZX_VOIP )

if( NOT CMAKE_CROSSCOMPILING )
	export(TARGETS ${CROSS_EXPORTS} FILE "${CMAKE_BINARY_DIR}/ImportExecutables.cmake" )
endif( NOT CMAKE_CROSSCOMPILING )
