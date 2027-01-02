# [SB] Removed for CMake 4.0 compatibility.
#cmake_minimum_required( VERSION 2.4 )

if( COMMAND cmake_policy )
	cmake_policy( SET CMP0003 NEW )
endif( COMMAND cmake_policy )

include( CheckCXXSourceCompiles )
include( CheckFunctionExists )
include( CheckCXXCompilerFlag )
include( FindPkgConfig )
include( FindOpenGL )
# [BL] I can't seem to find where ZDoom gets this
include( CheckLibraryExists )
# [TP] For the code generator
find_package( PythonInterp 3 REQUIRED )

if( NOT APPLE )
	option( NO_ASM "Disable assembly code" OFF )
else( NOT APPLE )
	# At the moment asm code doesn't work with OS X, so disable by default
	option( NO_ASM "Disable assembly code" ON )
endif( NOT APPLE )
if( "${CMAKE_CXX_COMPILER_ID}" STREQUAL "GNU" OR "${CMAKE_CXX_COMPILER_ID}" STREQUAL "Clang" )
	option( NO_STRIP "Do not strip Release or MinSizeRel builds" )
	# At least some versions of Xcode fail if you strip with the linker
	# instead of the separate strip utility.
	if( APPLE )
		set( NO_STRIP ON )
	endif( APPLE )
	# [EP]
	if( RELEASE_WITH_DEBUG_FILE )
		set( NO_STRIP ON )
	endif( RELEASE_WITH_DEBUG_FILE )
endif( "${CMAKE_CXX_COMPILER_ID}" STREQUAL "GNU" OR "${CMAKE_CXX_COMPILER_ID}" STREQUAL "Clang" )


if( CMAKE_SIZEOF_VOID_P MATCHES "8" )
	set( X64 64 )
endif( CMAKE_SIZEOF_VOID_P MATCHES "8" )


if( NOT ZDOOM_LIBS )
	set( ZDOOM_LIBS "" )
endif( NOT ZDOOM_LIBS )

if( WIN32 )
	if( X64 )
		set( WIN_TYPE Win64 )
		set( XBITS x64 )
	else( X64 )
		set( WIN_TYPE Win32 )
		set( XBITS x86 )
	endif( X64 )
	
	add_definitions( -D_WIN32 )
	
	set( NASM_NAMES nasmw nasm )
	
	find_path( D3D_INCLUDE_DIR d3d9.h
		PATHS ENV DXSDK_DIR
		PATH_SUFFIXES Include )
	if( NOT D3D_INCLUDE_DIR )
		message( SEND_ERROR "Could not find DirectX 9 header files" )
	else( NOT D3D_INCLUDE_DIR )
		include_directories( ${D3D_INCLUDE_DIR} )
	endif( NOT D3D_INCLUDE_DIR )
	
	find_path( XINPUT_INCLUDE_DIR xinput.h
		PATHS ENV DXSDK_DIR
		PATH_SUFFIXES Include )
	if( NOT XINPUT_INCLUDE_DIR )
		message( WARNING "Could not find xinput.h. XInput will be disabled." )	# [rc4l] uzdoom@719dfbe5a -- a missing optional SDK header should not fail configuration
		add_definitions( -DNO_XINPUT )
	else( NOT XINPUT_INCLUDE_DIR )
		include_directories( ${XINPUT_INCLUDE_DIR} )
	endif( NOT XINPUT_INCLUDE_DIR )

	find_library( DX_dxguid_LIBRARY dxguid
		PATHS ENV DXSDK_DIR
		PATH_SUFFIXES Lib Lib/${XBITS} )
	find_library( DX_dinput8_LIBRARY dinput8
		PATHS ENV DXSDK_DIR
		PATH_SUFFIXES Lib Lib/${XBITS} )

	set( DX_LIBS_FOUND YES )
	if( NOT DX_dxguid_LIBRARY )
		set( DX_LIBS_FOUND NO )
	endif( NOT DX_dxguid_LIBRARY )
	if( NOT DX_dinput8_LIBRARY )
		set( DX_LIBS_FOUND NO )
	endif( NOT DX_dinput8_LIBRARY )

	if( NOT DX_LIBS_FOUND )
		message( FATAL_ERROR "Could not find DirectX 9 libraries" )
	endif( NOT DX_LIBS_FOUND )

	set( ZDOOM_LIBS
		wsock32
		winmm
		"${DX_dxguid_LIBRARY}"
		"${DX_dinput8_LIBRARY}"
		ole32
		user32
		gdi32
		comctl32
		comdlg32
		ws2_32
		setupapi
		oleaut32
		uuid
		winhttp
		DelayImp )
else( WIN32 )
	if( APPLE )
		set( NO_GTK ON )

		# [BL] We need to compile without ASM code for now.
		# [AL] OpenGL on OS X is enabled by default
		set( NO_ASM ON )
	else( APPLE )
		option( NO_GTK "Disable GTK+ dialogs (Not applicable to Windows)" )
		option( VALGRIND "Add special Valgrind sequences to self-modifying code" )
		# [BB] Added SERVERONLY and NO_SOUND.
		option( SERVERONLY "Build a server only binary" )
		option( NO_SOUND "Turn of sound support" )
		# [rc4l] OpenAL is the only sound backend; FMOD was removed for GPL compliance.
		option( NO_OPENAL "Disable the OpenAL sound backend" OFF )

		# [BB] The server doesn't need sound or GTK.
		if( SERVERONLY )
			set( NO_SOUND ON )
			set( NO_GTK ON )
			# [rc4l] NO_REPLAY is forced beside its own option() further down, NOT here, and the
			# asymmetry is a trap rather than a style choice. The three switches above survive being
			# set here only because their option() calls happen just above; option( NO_REPLAY ) is
			# hundreds of lines below and would overwrite a plain set() with its OFF default, because
			# CMP0077 is OLD under the CMAKE_POLICY_VERSION_MINIMUM=3.5 this project configures with.
			# A set() here looks correct, changes nothing, and the only symptom is a headless binary
			# still linking FFmpeg.
			add_definitions ( -DSERVER_ONLY=1 )
			set( ZDOOM_EXE_NAME ${ZDOOM_EXE_NAME}-server )
		endif( SERVERONLY )

		# Use GTK+ for the IWAD picker, if available.
		if( NOT NO_GTK )
			pkg_check_modules( GTK2 gtk+-2.0 )
			if( GTK2_FOUND )
				set( ZDOOM_LIBS ${ZDOOM_LIBS} ${GTK2_LIBRARIES} )
				include_directories( ${GTK2_INCLUDE_DIRS} )
			else( GTK2_FOUND )
				set( NO_GTK ON )
			endif( GTK2_FOUND )
		endif( NOT NO_GTK )

		# [rc4l] The Xcursor detection is gone: SDL2's native color cursors
		# (SDL_CreateColorCursor in posix/i_system.cpp) replaced the USE_XCURSOR hack that
		# reached into SDL 1.2's private structs for the XDisplay.
	endif( APPLE )
	set( NASM_NAMES nasm )
	
	if( NO_GTK )
		add_definitions( -DNO_GTK=1 )
	endif( NO_GTK )
	
	# [rc4l] Declared here rather than beside the platform-source selection because the SDL link
	# decision below is the first thing that needs it.
	if( APPLE )
		option( ZX_COCOA_BACKEND "Use the native Cocoa backend on macOS instead of SDL2" ON )
	endif()

	# [rc4l] Native SDL2, not the sdl12-compat shim: SDL 1.2 cannot request a GL version or profile, which is what capped macOS at a 2.1 compatibility context.
	#
	# [rc4l] macOS on the Cocoa backend needs no SDL at all -- not the video/input layer, and since
	# the instant-replay sink moved to AudioQueue, not the audio either. Linking it anyway would
	# leave a dependency nothing calls, and SDL2main in particular would fight our own main() in
	# posix/cocoa/i_main.mm for the entry point. Linux still needs both.
	if( EMSCRIPTEN )
		# [rc4l] Emscripten's own SDL2 port, whose window is the page's canvas.
		add_compile_options( -sUSE_SDL=2 )
		set( ZDOOM_LIBS ${ZDOOM_LIBS} -sUSE_SDL=2 )
	elseif( NOT ( APPLE AND ZX_COCOA_BACKEND ) )
		find_package( SDL2 REQUIRED )
		set( ZDOOM_LIBS ${ZDOOM_LIBS} SDL2::SDL2 SDL2::SDL2main )
	endif()

	find_path( FPU_CONTROL_DIR fpu_control.h )
	if( FPU_CONTROL_DIR )
		include_directories( ${FPU_CONTROL_DIR} )
		add_definitions( -DHAVE_FPU_CONTROL )
	endif( FPU_CONTROL_DIR )

	# [BB] Only the Windows version has the server console GUI.
	add_definitions( -DNO_SERVER_GUI=1 )

	# [BB] Turning off sound needs special handling in the code, activated with the define NO_SOUND.
	# [ZandroX] NO_SOUND implies no OpenAL backend.
	if( NO_SOUND )
		add_definitions( -DNO_SOUND=1 )
		set( NO_OPENAL ON )
	endif( NO_SOUND )

endif( WIN32 )

if( X64 )
	set( NO_ASM ON )
endif( X64 )

# [Doruk-Aksoy] The system OpenGL library, which the backend's OpenGL device and its start-up probe call.
if( FUA_OPENGL )
	if( NOT OPENGL_FOUND )
		message( FATAL_ERROR "OpenGL is required for building." )
	endif( NOT OPENGL_FOUND )
	# [rc4l] Flight 1: GLU dependency removed (gluScaleImage replaced by the tested
	# imageresize_compute unit).
	# [rc4l] OPENGL_gl_LIBRARY only, NOT OPENGL_LIBRARIES: the latter bundles GLU, which Flight 1
	# removed -- leaving it linked let a missed gluPerspective call slip through on mac/linux while
	# only Windows enforced the removal. The linker is part of the tripwire now.
	set( ZDOOM_LIBS ${ZDOOM_LIBS} ${OPENGL_gl_LIBRARY} )
	include_directories( ${OPENGL_INCLUDE_DIR} )
endif( FUA_OPENGL )


if( NOT NO_OPENAL )
	if( EMSCRIPTEN )
		# [rc4l] Emscripten's OpenAL is a JavaScript library over Web Audio, linked by name, with its headers in the sysroot.
		set( OPENAL_INCLUDE_DIR "${EMSCRIPTEN_SYSROOT}/include/AL" )
		set( OPENAL_LIBRARY -lopenal )
	else()
		find_package( OpenAL )
	endif()
	if( OPENAL_INCLUDE_DIR AND OPENAL_LIBRARY )
		message( STATUS "OpenAL found at ${OPENAL_LIBRARY}" )
		include_directories( ${OPENAL_INCLUDE_DIR} )
	else()
		message( STATUS "Could not find OpenAL; disabling OpenAL backend" )
		set( NO_OPENAL ON )
	endif()
endif( NOT NO_OPENAL )

if( NO_OPENAL )
	add_definitions( -DNO_OPENAL=1 )
endif( NO_OPENAL )

# [ZandroX] Sample decoders used by the OpenAL backend.
if( NOT NO_OPENAL )
	find_package( SndFile )
	find_package( MPG123 )
	if( SNDFILE_FOUND )
		add_definitions( -DHAVE_SNDFILE )
		include_directories( "${SNDFILE_INCLUDE_DIRS}" )
	endif( SNDFILE_FOUND )
	if( MPG123_FOUND )
		add_definitions( -DHAVE_MPG123 )
		include_directories( "${MPG123_INCLUDE_DIR}" )
	endif( MPG123_FOUND )
endif( NOT NO_OPENAL )


# Search for NASM

if( NOT NO_ASM )
	if( UNIX AND X64 )
		find_program( GAS_PATH as )
		
		if( GAS_PATH )
			set( ASSEMBLER ${GAS_PATH} )
		else( GAS_PATH )
			message( STATUS "Could not find as. Disabling assembly code." )
			set( NO_ASM ON )
		endif( GAS_PATH )
	else( UNIX AND X64 )
		find_program( NASM_PATH NAMES ${NASM_NAMES} )
		find_program( YASM_PATH yasm )

		if( X64 )
			if( YASM_PATH )
				set( ASSEMBLER ${YASM_PATH} )
			else( YASM_PATH )
				message( STATUS "Could not find YASM. Disabling assembly code." )
				set( NO_ASM ON )
			endif( YASM_PATH )
		else( X64 )
			if( NASM_PATH )
				set( ASSEMBLER ${NASM_PATH} )
			else( NASM_PATH )
				message( STATUS "Could not find NASM. Disabling assembly code." )
				set( NO_ASM ON )
			endif( NASM_PATH )
		endif( X64 )
	endif( UNIX AND X64 )

	# I think the only reason there was a version requirement was because the
	# executable name for Windows changed from 0.x to 2.0, right? This is
	# how to do it in case I need to do something similar later.
	
	#	execute_process( COMMAND ${NASM_PATH} -v
	#		OUTPUT_VARIABLE NASM_VER_STRING )
	#	string( REGEX REPLACE ".*version ([0-9]+[.][0-9]+).*" "\\1" NASM_VER "${NASM_VER_STRING}" )
	#	if( NOT NASM_VER LESS 2 )
	#		message( SEND_ERROR "NASM version should be 2 or later. (Installed version is ${NASM_VER}.)" )
	#	endif( NOT NASM_VER LESS 2 )
endif( NOT NO_ASM )

if( NOT NO_ASM )
	# Valgrind support is meaningless without assembly code.
	if( VALGRIND )
		add_definitions( -DVALGRIND_AWARE=1 )
		# If you're Valgrinding, you probably want to keep symbols around.
		set( NO_STRIP ON )
	endif( VALGRIND )

	# Tell CMake how to assemble our files
	if( UNIX )
		set( ASM_OUTPUT_EXTENSION .o )
		if( X64 )
			set( ASM_FLAGS )
			set( ASM_SOURCE_EXTENSION .s )
		else( X64 )
			if( APPLE )
				set( ASM_FLAGS -fmacho -DM_TARGET_MACHO )
			else( APPLE )
				set( ASM_FLAGS -felf -DM_TARGET_LINUX )
			endif( APPLE )
			set( ASM_FLAGS "${ASM_FLAGS}" -i${CMAKE_CURRENT_SOURCE_DIR}/ )
			set( ASM_SOURCE_EXTENSION .asm )
		endif( X64 )
	else( UNIX )
		set( ASM_OUTPUT_EXTENSION .obj )
		set( ASM_SOURCE_EXTENSION .asm )
		if( X64 )
			set( ASM_FLAGS -f win64 -DWIN32 -DWIN64 )
		else( X64 )
			set( ASM_FLAGS -f win32 -DWIN32 -i${CMAKE_CURRENT_SOURCE_DIR}/ )
		endif( X64 )
	endif( UNIX )
	# [rc4l] uzdoom@601852d22: fixrtext patches 32-bit MSVC object files; Win64 has no
	# use for it and running it there is wrong.
	if( WIN32 AND NOT X64 )
		set( FIXRTEXT fixrtext )
	else( WIN32 AND NOT X64 )
		set( FIXRTEXT "" )
	endif( WIN32 AND NOT X64 )
	message( STATUS "Selected assembler: ${ASSEMBLER}" )
	MACRO( ADD_ASM_FILE indir infile )
		set( ASM_OUTPUT_${infile} "${CMAKE_CURRENT_BINARY_DIR}/CMakeFiles/zdoom.dir/${indir}/${infile}${ASM_OUTPUT_EXTENSION}" )
		if( WIN32 )
			set( FIXRTEXT_${infile} COMMAND ${FIXRTEXT} "${ASM_OUTPUT_${infile}}" )
		else( WIN32 )
			set( FIXRTEXT_${infile} COMMAND "" )
		endif( WIN32 )
		add_custom_command( OUTPUT ${ASM_OUTPUT_${infile}}
			COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/CMakeFiles/zdoom.dir/${indir}
			COMMAND ${ASSEMBLER} ${ASM_FLAGS} -o"${ASM_OUTPUT_${infile}}" "${CMAKE_CURRENT_SOURCE_DIR}/${indir}/${infile}${ASM_SOURCE_EXTENSION}"
			${FIXRTEXT_${infile}}
			DEPENDS ${indir}/${infile}.asm ${FIXRTEXT} )
		set( ASM_SOURCES ${ASM_SOURCES} "${ASM_OUTPUT_${infile}}" )
	ENDMACRO( ADD_ASM_FILE )
endif( NOT NO_ASM )

# Decide on SSE setup

set( SSE_MATTERS NO )

# with global use of SSE 2 we do not need special handling for selected files
if (NOT ZDOOM_USE_SSE2)
	# SSE only matters on 32-bit targets. We check compiler flags to know if we can do it.
	if( CMAKE_SIZEOF_VOID_P MATCHES "4" AND NOT CMAKE_OSX_ARCHITECTURES MATCHES ppc )
		CHECK_CXX_COMPILER_FLAG( "-msse2 -mfpmath=sse" CAN_DO_MFPMATH )
		CHECK_CXX_COMPILER_FLAG( -arch:SSE2 CAN_DO_ARCHSSE2 )
		if( CAN_DO_MFPMATH )
			set( SSE1_ENABLE "-msse -mfpmath=sse" )
			set( SSE2_ENABLE "-msse2 -mfpmath=sse" )
			set( SSE_MATTERS YES )
		elseif( CAN_DO_ARCHSSE2 )
			set( SSE1_ENABLE -arch:SSE )
			set( SSE2_ENABLE -arch:SSE2 )
			set( SSE_MATTERS YES )
		endif( CAN_DO_MFPMATH )
	endif( CMAKE_SIZEOF_VOID_P MATCHES "4" AND NOT CMAKE_OSX_ARCHITECTURES MATCHES ppc )
endif (NOT ZDOOM_USE_SSE2)

if( SSE_MATTERS )
	if( WIN32 )
		set( BACKPATCH 1 CACHE BOOL "Enable backpatching." )
	else( WIN32 )
		CHECK_FUNCTION_EXISTS(mprotect HAVE_MPROTECT)
		if( HAVE_MPROTECT )
			set( BACKPATCH 1 CACHE BOOL "Enable backpatching." )
		else( HAVE_MPROTECT )
			set( BACKPATCH 0 )
		endif( HAVE_MPROTECT )
	endif( WIN32 )
	set( SSE 1 CACHE BOOL "Build SSE and SSE2 versions of key code." )
else( SSE_MATTERS )
	set( BACKPATCH 0 )
endif( SSE_MATTERS )

# Set up flags for GCC

if( "${CMAKE_CXX_COMPILER_ID}" STREQUAL "GNU" OR "${CMAKE_CXX_COMPILER_ID}" STREQUAL "Clang" )
	if( PROFILE )
		set( CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG} -pg" )
		set( CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -pg" )
		set( CMAKE_C_FLAGS_RELWITHDEBINFO "${CMAKE_C_FLAGS_RELWITHDEBINFO} -pg" )
		set( CMAKE_CXX_FLAGS_RELWITHDEBINFO "${CMAKE_CXX_FLAGS_RELWITHDEBINFO} -pg" )
	endif( PROFILE )

	set( REL_CXX_FLAGS "-fno-rtti" )
	# [rc4l] uzdoom@9479a89b6: on OS X frame pointers are required for exception handling,
	# at least with Clang -- omitting them crashes Release builds.
	if( NOT PROFILE AND NOT APPLE )
		set( REL_CXX_FLAGS "${REL_CXX_FLAGS} -fomit-frame-pointer" )
	endif( NOT PROFILE AND NOT APPLE )
	set( CMAKE_CXX_FLAGS_RELEASE "${REL_CXX_FLAGS} ${CMAKE_CXX_FLAGS_RELEASE}" )
	set( CMAKE_CXX_FLAGS_MINSIZEREL "${REL_CXX_FLAGS} ${CMAKE_CXX_FLAGS_MINSIZEREL}" )
	set( CMAKE_CXX_FLAGS_RELWITHDEBINFO "${REL_CXX_FLAGS} ${CMAKE_CXX_FLAGS_RELWITHDEBINFO}" )

	if(APPLE AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
		set( CMAKE_CXX_FLAGS "-Wno-inconsistent-missing-override ${CMAKE_CXX_FLAGS}" )
	endif()
	set( CMAKE_CXX_FLAGS "-Wall -Wextra -Wno-unused -Wno-unused-parameter -Wno-missing-field-initializers ${CMAKE_CXX_FLAGS}" )

	# Use the highest C++ standard available since VS2015 compiles with C++14
	# but we only require C++11.  The recommended way to do this in CMake is to
	# probably to use target_compile_features, but I don't feel like maintaining
	# a list of features we use.
	CHECK_CXX_COMPILER_FLAG( "-std=c++14" CAN_DO_CPP14 )
	if ( CAN_DO_CPP14 )
		set ( CMAKE_CXX_FLAGS "-std=c++14 ${CMAKE_CXX_FLAGS}" )
	else ()
		CHECK_CXX_COMPILER_FLAG( "-std=c++1y" CAN_DO_CPP1Y )
		if ( CAN_DO_CPP1Y )
			set ( CMAKE_CXX_FLAGS "-std=c++1y ${CMAKE_CXX_FLAGS}" )
		else ()
			CHECK_CXX_COMPILER_FLAG( "-std=c++11" CAN_DO_CPP11 )
			if ( CAN_DO_CPP11 )
				set ( CMAKE_CXX_FLAGS "-std=c++11 ${CMAKE_CXX_FLAGS}" )
			else ()
				CHECK_CXX_COMPILER_FLAG( "-std=c++0x" CAN_DO_CPP0X )
				if ( CAN_DO_CPP0X )
					set ( CMAKE_CXX_FLAGS "-std=c++0x ${CMAKE_CXX_FLAGS}" )
				endif ()
			endif ()
		endif ()
	endif ()

	# With standard Apple tools -stdlib=libc++ needs to be specified in order to get
	# C++11 support using SDKs 10.7 and 10.8.
	if ( APPLE AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang" )
		set( CMAKE_CXX_FLAGS "-stdlib=libc++ ${CMAKE_CXX_FLAGS}" )
		set( CMAKE_EXE_LINKER_FLAGS "-stdlib=libc++ ${CMAKE_EXE_LINKER_FLAGS}" )
	endif ()

	# Remove extra warnings when using the official DirectX headers.
	# Also, TDM-GCC 4.4.0 no longer accepts glibc-style printf formats as valid,
	# which is a royal pain. The previous version I had been using was fine with them.
	if( WIN32 )
		set( CMAKE_CXX_FLAGS "-Wno-unknown-pragmas -Wno-comment -Wno-format ${CMAKE_CXX_FLAGS}" )
	endif( WIN32 )

	if( NOT NO_STRIP )
		set (CMAKE_EXE_LINKER_FLAGS_RELEASE "${CMAKE_EXE_LINKER_FLAGS_RELEASE} -s" )
		set (CMAKE_EXE_LINKER_FLAGS_MINSIZEREL "${CMAKE_EXE_LINKER_FLAGS_MINSIZEREL} -s" )
	endif( NOT NO_STRIP )
endif( "${CMAKE_CXX_COMPILER_ID}" STREQUAL "GNU" OR "${CMAKE_CXX_COMPILER_ID}" STREQUAL "Clang" )

# MSVC Flags

# [rc4l] Only under Visual Studio, which hands cl many files at once; Ninja starts one cl per file already, and a compiler cache (sccache in CI) caches one file per call.
if( MSVC AND CMAKE_GENERATOR MATCHES "Visual Studio" )
	# [BB] Use object level parallelism for our main target.
	set( CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /MP" )
endif()

# Check for functions that may or may not exist.

CHECK_FUNCTION_EXISTS( filelength FILELENGTH_EXISTS )
if( FILELENGTH_EXISTS )
	add_definitions( -DHAVE_FILELENGTH=1 )
endif( FILELENGTH_EXISTS )

CHECK_FUNCTION_EXISTS( strupr STRUPR_EXISTS )
if( NOT STRUPR_EXISTS )
	add_definitions( -DNEED_STRUPR=1 )
endif( NOT STRUPR_EXISTS )

CHECK_FUNCTION_EXISTS( strlwr STRLWR_EXISTS )
if( NOT STRLWR_EXISTS )
	add_definitions( -DNEED_STRLWR=1 )
endif( NOT STRLWR_EXISTS )

CHECK_FUNCTION_EXISTS( stricmp STRICMP_EXISTS )
if( NOT STRICMP_EXISTS )
	add_definitions( -Dstricmp=strcasecmp )
endif( NOT STRICMP_EXISTS )

CHECK_FUNCTION_EXISTS( strnicmp STRNICMP_EXISTS )
if( NOT STRNICMP_EXISTS )
	add_definitions( -Dstrnicmp=strncasecmp )
endif( NOT STRNICMP_EXISTS )

if( NOT MSVC )
	add_definitions( -D__forceinline=inline )
endif( NOT MSVC )

# Fix stat in v140_xp (broken in RTM and Update 1 so far)
if( MSVC AND MSVC_VERSION EQUAL 1900 AND CMAKE_GENERATOR_TOOLSET STREQUAL "v140_xp" )
	add_definitions( -D_stat64i32=VS14Stat )
endif( MSVC AND MSVC_VERSION EQUAL 1900 AND CMAKE_GENERATOR_TOOLSET STREQUAL "v140_xp" )

if( UNIX )
	CHECK_LIBRARY_EXISTS( rt clock_gettime "" CLOCK_GETTIME_IN_RT )
	if( NOT CLOCK_GETTIME_IN_RT )
		CHECK_FUNCTION_EXISTS( clock_gettime CLOCK_GETTIME_EXISTS )
		if( NOT CLOCK_GETTIME_EXISTS )
			message( STATUS "Could not find clock_gettime. Timing statistics will not be available." )
			add_definitions( -DNO_CLOCK_GETTIME )
		endif( NOT CLOCK_GETTIME_EXISTS )
	else( NOT CLOCK_GETTIME_IN_RT )
		set( ZDOOM_LIBS ${ZDOOM_LIBS} rt )
	endif( NOT CLOCK_GETTIME_IN_RT )
endif( UNIX )

CHECK_CXX_SOURCE_COMPILES(
	"#include <stdarg.h>
	int main() { va_list list1, list2; va_copy(list1, list2); return 0; }"
	HAS_VA_COPY )
if( NOT HAS_VA_COPY )
	CHECK_CXX_SOURCE_COMPILES(
		"#include <stdarg.h>
		int main() { va_list list1, list2; __va_copy(list1, list2); return 0; }"
		HAS___VA_COPY )
	if( HAS___VA_COPY )
		add_definitions( -Dva_copy=__va_copy )
	else( HAS___VA_COPY )
		add_definitions( -DNO_VA_COPY )
	endif( HAS___VA_COPY )
endif( NOT HAS_VA_COPY )

# Flags

if( BACKPATCH )
	add_definitions( -DBACKPATCH )
endif( BACKPATCH )

# Update gitinfo.h

add_custom_target( revision_check ALL
	COMMAND updaterevision src/gitinfo.h
	WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
	DEPENDS updaterevision )

# Libraries ZDoom needs

set( ZDOOM_LIBS ${ZDOOM_LIBS} "${ZLIB_LIBRARIES}" "${JPEG_LIBRARIES}" "${BZIP2_LIBRARIES}" )
include_directories( "${ZLIB_INCLUDE_DIR}" "${BZIP2_INCLUDE_DIR}" "${LZMA_INCLUDE_DIR}" "${JPEG_INCLUDE_DIR}" )
# [ZandroX] Link the OpenAL backend and its sample decoders.
if ( NOT NO_OPENAL )
	set( ZDOOM_LIBS ${OPENAL_LIBRARY} ${ZDOOM_LIBS} )
	if( SNDFILE_FOUND )
		set( ZDOOM_LIBS ${ZDOOM_LIBS} "${SNDFILE_LIBRARIES}" )
	endif( SNDFILE_FOUND )
	if( MPG123_FOUND )
		set( ZDOOM_LIBS ${ZDOOM_LIBS} "${MPG123_LIBRARIES}" )
	endif( MPG123_FOUND )
endif ( NOT NO_OPENAL )

# [rc4l] FUA instant replay: encode gameplay clips as H.264/MP4 via FFmpeg (libav*). Optional --
# if the libraries aren't found the feature compiles as a no-capture stub (ZX_ENABLE_REPLAY off).
option( NO_REPLAY "Disable the FUA instant-replay video feature" OFF )

# [rc4l] The recorder captures the rendered frame, so a build with no renderer cannot use it. Left
# alone, SERVERONLY linked libavcodec, libavformat, libavutil and libswscale for a feature it can
# never reach, and every container had to install them to satisfy the loader.
#
# Forced HERE, immediately after the option(), and it has to be: option() creates the cache entry
# from its own default, so anything set before this line is discarded under CMP0077 OLD. That is why
# the SERVERONLY block cannot do what it does for NO_SOUND and NO_GTK.
if( SERVERONLY )
	set( NO_REPLAY ON )
	message( STATUS "FUA replay: disabled for SERVERONLY -- a headless build has no frame to capture" )
endif()

if( NOT NO_REPLAY )
	# First try pkg-config (macOS Homebrew, Linux distros).
	find_package( PkgConfig QUIET )
	if( PkgConfig_FOUND )
		# Homebrew ffmpeg may live outside the default pkg-config search path; add common prefixes.
		set( ENV{PKG_CONFIG_PATH} "/opt/homebrew/opt/ffmpeg/lib/pkgconfig:/usr/local/opt/ffmpeg/lib/pkgconfig:$ENV{PKG_CONFIG_PATH}" )
		pkg_check_modules( FFMPEG QUIET libavcodec libavformat libavutil libswscale )
	endif()
	# Fallback for toolchains without pkg-config (Windows/vcpkg): find the headers + import libs
	# directly. On Windows the static ffmpeg libs and their deps are also linked via the whole-lib
	# glob in windows_compile.ps1; this just supplies the include dir and flips ZX_ENABLE_REPLAY.
	if( NOT FFMPEG_FOUND )
		find_path( FFMPEG_INCLUDE_DIRS libavcodec/avcodec.h )
		find_library( FFMPEG_AVCODEC_LIB  avcodec )
		find_library( FFMPEG_AVFORMAT_LIB avformat )
		find_library( FFMPEG_AVUTIL_LIB   avutil )
		find_library( FFMPEG_SWSCALE_LIB  swscale )
		if( FFMPEG_INCLUDE_DIRS AND FFMPEG_AVCODEC_LIB AND FFMPEG_AVFORMAT_LIB AND FFMPEG_AVUTIL_LIB AND FFMPEG_SWSCALE_LIB )
			set( FFMPEG_FOUND TRUE )
			set( FFMPEG_LIBRARIES ${FFMPEG_AVFORMAT_LIB} ${FFMPEG_AVCODEC_LIB} ${FFMPEG_SWSCALE_LIB} ${FFMPEG_AVUTIL_LIB} )
		endif()
	endif()
	if( FFMPEG_FOUND )
		message( STATUS "FUA replay: FFmpeg found (${FFMPEG_INCLUDE_DIRS}) -- video capture enabled" )
		add_definitions( -DZX_ENABLE_REPLAY )
		include_directories( ${FFMPEG_INCLUDE_DIRS} )
		fua_debug_twins( FFMPEG_LINK_DIRS ${FFMPEG_LIBRARY_DIRS} )
		link_directories( ${FFMPEG_LINK_DIRS} )
		set( ZDOOM_LIBS ${ZDOOM_LIBS} ${FFMPEG_LIBRARIES} )
	else()
		message( STATUS "FUA replay: FFmpeg not found -- instant replay builds as a no-capture stub" )
	endif()
endif()

# [rc4l] OpenSSL for the accounts' Ed25519 and X25519 (features/identity/zx_identitycrypto_openssl.cpp), and nothing else.
if ( ZX_ACCOUNTS )
	FIND_PACKAGE ( OpenSSL REQUIRED )
	include_directories( ${OPENSSL_INCLUDE_DIR} )
	set ( ZDOOM_LIBS ${ZDOOM_LIBS} ${OPENSSL_LIBRARIES} )
	if( WIN32 )
		set ( ZDOOM_LIBS ${ZDOOM_LIBS} crypt32 )
	endif ( WIN32 )
	set( ZX_IDENTITY_CRYPTO features/identity/zx_identitycrypto_openssl.cpp )
else ( ZX_ACCOUNTS )
	set( ZX_IDENTITY_CRYPTO features/identity/zx_identitycrypto_none.cpp )
endif ( ZX_ACCOUNTS )

# [AK] We need Opus for encoding/decoding VoIP audio packets, and RNNoise for noise suppression.
# [rc4l] voicechat.cpp's stubs stand in under NO_VOIP: no sound, no OpenAL, or ZX_VOIP off.
if ( NO_SOUND OR NO_OPENAL OR NOT ZX_VOIP )
	add_definitions( -DNO_VOIP=1 )
else ()
	find_package( Opus REQUIRED )
	include_directories( ${OPUS_INCLUDE_DIR} )
	set( ZDOOM_LIBS ${ZDOOM_LIBS} ${OPUS_LIBRARIES} rnnoise )
endif ()

# [AK] We also need ZStd for encoding/decoding network packets.
# [KI] Adapted from zandronum@32ff6e13bd13b4c843ef76e9ed1974a214154935: a vendored single-file zstd (deps/zstd) replaces find_package so every platform, Emscripten included, builds one pinned copy.
add_library( fua_zstd STATIC "${CMAKE_SOURCE_DIR}/../../deps/zstd/zstd.c" )
include_directories( "${CMAKE_SOURCE_DIR}/../../deps/zstd" )
set( ZDOOM_LIBS ${ZDOOM_LIBS} fua_zstd )

set( ZDOOM_LIBS ${ZDOOM_LIBS} ${CMAKE_DL_LIBS} )

# Start defining source files for ZDoom
set( PLAT_WIN32_SOURCES
	features/materials/hqnx_asm/hq2x_asm.cpp
	features/materials/hqnx_asm/hq3x_asm.cpp
	features/materials/hqnx_asm/hq4x_asm.cpp
	features/materials/hqnx_asm/hqnx_asm_Image.cpp
	win32/eaxedit.cpp
	win32/fb_d3d9.cpp
	win32/fb_d3d9_wipe.cpp
	win32/fb_ddraw.cpp
	win32/hardware.cpp
	win32/i_input.cpp
	win32/i_keyboard.cpp
	win32/i_mouse.cpp
	win32/i_dijoy.cpp
	win32/i_rawps2.cpp
	win32/i_xinput.cpp
	win32/i_main.cpp
	win32/i_movie.cpp
	win32/i_system.cpp
	win32/st_start.cpp
	win32/win32video_backend.cpp
	win32/win32video.cpp )
# [BB] Add files for G15 support and the Windows server console.
set( PLAT_WIN32_SOURCES ${PLAT_WIN32_SOURCES}
	win32/g15/include/EZ_LCD.cpp
	win32/g15/include/LCDAnimatedBitmap.cpp
	win32/g15/include/LCDBase.cpp
	win32/g15/include/LCDBitmap.cpp
	win32/g15/include/LCDCollection.cpp
	win32/g15/include/LCDGfx.cpp
	win32/g15/include/LCDIcon.cpp
	win32/g15/include/LCDManager.cpp
	win32/g15/include/LCDOutput.cpp
	win32/g15/include/LCDProgressBar.cpp
	win32/g15/include/LCDScrollingText.cpp
	win32/g15/include/LCDStreamingText.cpp
	win32/g15/include/LCDText.cpp
	win32/serverconsole/serverconsole.cpp
	win32/serverconsole/serverconsole_dmflags.cpp
	win32/serverconsole/serverconsole_settings.cpp )
set( PLAT_SDL_SOURCES
	posix/sdl/crashcatcher.c
	posix/sdl/hardware.cpp
	posix/sdl/i_input.cpp
	posix/sdl/i_joystick.cpp
	posix/sdl/i_main.cpp
	posix/sdl/i_system.cpp
	posix/sdl/sdlhost_desktop.cpp
	posix/sdl/sdlvideo.cpp
	posix/sdl/st_start.cpp
	features/app-icon/appicon.cpp )

# [rc4l] Instant-replay audio sink: AudioQueue on macOS (the Cocoa backend removed SDL from the
# engine), SDL on Linux and Windows where SDL is the platform layer anyway.
# [rc4l] The reason for the CoreAudio sink is that the Cocoa backend has no SDL to pull from -- not
# that the platform is Apple. Keying it on the backend rather than on APPLE means the SDL fallback
# build still has a working sink, and makes the two directly comparable.
#
# Windows gets NO sink file at all. SDL is not part of the win32 build, and the replay-audio call
# site in oalsound.cpp is compiled out there (ZX_REPLAY_AUDIO is gated on !_WIN32), so every
# reference to the sink disappears with it. Compiling the SDL sink anyway is what broke the Windows
# build: a file that includes <SDL.h> at file scope, on a platform with no SDL, for a call site that
# never runs. A native win32 sink is the follow-up that would light replay audio up there.
if( APPLE AND ZX_COCOA_BACKEND )
	set( FUA_AUDIOSINK_SOURCES features/openal-sound/fua_audiosink_coreaudio.cpp )
elseif( WIN32 )
	set( FUA_AUDIOSINK_SOURCES )
else()
	set( FUA_AUDIOSINK_SOURCES features/openal-sound/fua_audiosink_sdl.cpp )
endif()
# [rc4l] How much music a stream keeps queued: one file per platform behind streambuffers.h.
if( EMSCRIPTEN )
	set( FUA_STREAMBUFFERS_SOURCES features/openal-sound/streambuffers_web.cpp )
else()
	set( FUA_STREAMBUFFERS_SOURCES features/openal-sound/streambuffers_desktop.cpp )
endif()

set( PLAT_POSIX_SOURCES
	posix/i_movie.cpp
	posix/i_steam.cpp )
set( PLAT_MAC_SOURCES
	features/dynres/displayrefresh_cocoa.mm
	posix/osx/iwadpicker_cocoa.mm
	posix/osx/i_system_cocoa.mm
	posix/osx/i_system_cocoa_net.mm )
if( WIN32 )
	set( SYSTEM_SOURCES_DIR win32 )
	set( SYSTEM_BACKEND_DIR win32 )
	set( SYSTEM_SOURCES ${PLAT_WIN32_SOURCES} )
	set( OTHER_SYSTEM_SOURCES ${PLAT_SDL_SOURCES} ${PLAT_MAC_SOURCES} )
	
	if( "${CMAKE_CXX_COMPILER_ID}" STREQUAL "GNU" OR "${CMAKE_CXX_COMPILER_ID}" STREQUAL "Clang" )
		# CMake is not set up to compile and link rc files with GCC. :(
		add_custom_command( OUTPUT zdoom-rc.o
			COMMAND windres -o zdoom-rc.o -i ${CMAKE_CURRENT_SOURCE_DIR}/win32/zdoom.rc
			DEPENDS win32/zdoom.rc )
		set( SYSTEM_SOURCES ${SYSTEM_SOURCES} zdoom-rc.o )
	else( "${CMAKE_CXX_COMPILER_ID}" STREQUAL "GNU" OR "${CMAKE_CXX_COMPILER_ID}" STREQUAL "Clang" )
		set( SYSTEM_SOURCES ${SYSTEM_SOURCES} win32/zdoom.rc )
		# [BB] Added RC file for the Windows server console.
		set( SYSTEM_SOURCES ${SYSTEM_SOURCES} win32/serverconsole/serverconsole.rc )
	endif( "${CMAKE_CXX_COMPILER_ID}" STREQUAL "GNU" OR "${CMAKE_CXX_COMPILER_ID}" STREQUAL "Clang" )

else( WIN32 )
	set( SYSTEM_SOURCES_DIR posix )

	# [rc4l] uzdoom@1433bf3f7: the shared POSIX tier and the selected backend are separate include
	# roots -- headers like backendfb.h include a backend header unprefixed and resolve through
	# the backend dir, exactly as they used to through the flat sdl/.
	#
	# [rc4l] macOS uses upstream's native Cocoa backend (uzdoom@108dcf122); Linux uses SDL2. The
	# option exists so a bisect can put macOS back on SDL, and goes away once Cocoa has a release
	# behind it.
	set( PLAT_COCOA_SOURCES
		posix/cocoa/critsec.cpp
		posix/cocoa/i_input.mm
		posix/cocoa/i_joystick.cpp
		posix/cocoa/i_main.mm
		posix/cocoa/i_main_except.cpp
		posix/cocoa/i_system.mm
		posix/cocoa/i_timer.cpp
		posix/cocoa/i_video.mm
		posix/cocoa/st_console.mm
		posix/cocoa/st_start.mm )

	if( APPLE AND ZX_COCOA_BACKEND )
		set( SYSTEM_BACKEND_DIR posix/cocoa )
		set( SYSTEM_SOURCES ${PLAT_POSIX_SOURCES} ${PLAT_COCOA_SOURCES} ${PLAT_MAC_SOURCES} )
		set( OTHER_SYSTEM_SOURCES ${PLAT_WIN32_SOURCES} ${PLAT_SDL_SOURCES} )
		add_definitions( -DZX_COCOA_BACKEND )
		# ObjC++ here is manual retain/release, matching upstream and the zandrox_tests_objc target.
		set_source_files_properties( ${PLAT_COCOA_SOURCES} ${PLAT_MAC_SOURCES}
			PROPERTIES COMPILE_OPTIONS "-fno-objc-arc" )
	else()
		set( SYSTEM_BACKEND_DIR posix/sdl )
		set( SYSTEM_SOURCES ${PLAT_POSIX_SOURCES} ${PLAT_SDL_SOURCES} )
		# [rc4l] A browser has no signals to catch a crash with, its frame loop and its frame pacing are the page's, and its host is the page (features/web/webhost.cpp for posix/sdl/sdlhost.h).
		if( EMSCRIPTEN )
			list( REMOVE_ITEM SYSTEM_SOURCES posix/sdl/crashcatcher.c posix/sdl/sdlhost_desktop.cpp )
			list( APPEND SYSTEM_SOURCES features/web/webdriver.cpp features/web/webcrash.cpp features/web/webhost.cpp )
		endif()
		if( APPLE )
			set( SYSTEM_SOURCES ${SYSTEM_SOURCES} ${PLAT_MAC_SOURCES} )
			set( OTHER_SYSTEM_SOURCES ${PLAT_WIN32_SOURCES} ${PLAT_COCOA_SOURCES} )
		else()
			set( OTHER_SYSTEM_SOURCES ${PLAT_WIN32_SOURCES} ${PLAT_MAC_SOURCES} ${PLAT_COCOA_SOURCES} )
		endif()
	endif()
endif( WIN32 )

# [rc4l] features/telemetry's probe of what the OS says about the process: one file per platform behind osprobe.h, none of them testing for a platform inside.
if( WIN32 )
	set( FUA_TELEMETRY_PROBE features/telemetry/osprobe_win32.cpp )
elseif( EMSCRIPTEN )
	set( FUA_TELEMETRY_PROBE features/telemetry/osprobe_web.cpp )
elseif( APPLE )
	set( FUA_TELEMETRY_PROBE features/telemetry/osprobe_mac.cpp features/telemetry/osprobe_stack_posix.cpp )
else()
	set( FUA_TELEMETRY_PROBE features/telemetry/osprobe_linux.cpp features/telemetry/osprobe_stack_posix.cpp )
endif()

# [rc4l] features/wad-folders' folder picker: one file per platform behind zx_folderpicker.h, as the telemetry probe's.
if( WIN32 )
	set( FUA_FOLDERPICKER_SOURCES features/wad-folders/zx_folderpicker_win32.cpp )
elseif( EMSCRIPTEN )
	set( FUA_FOLDERPICKER_SOURCES features/wad-folders/zx_folderpicker_web.cpp )
elseif( APPLE )
	set( FUA_FOLDERPICKER_SOURCES features/wad-folders/zx_folderpicker_mac.mm )
else()
	set( FUA_FOLDERPICKER_SOURCES features/wad-folders/zx_folderpicker_linux.cpp )
endif()
# [rc4l] The folder a player gives the browser page, which a desktop build has none of.
if( EMSCRIPTEN )
	set( FUA_PAGEFOLDER_SOURCES features/wad-folders/zx_pagefolder_web.cpp features/net/zx_pagecopy_web.cpp )
else()
	set( FUA_PAGEFOLDER_SOURCES features/wad-folders/zx_pagefolder_none.cpp )
endif()
# [rc4l] features/jobs' thread priority: one file per platform behind threadpriority.h, as the telemetry probe's.
if( WIN32 )
	set( FUA_THREADPRIORITY_SOURCES features/jobs/threadpriority_win32.cpp )
else()
	set( FUA_THREADPRIORITY_SOURCES features/jobs/threadpriority_none.cpp )
endif()
set( SYSTEM_SOURCES ${SYSTEM_SOURCES} ${FUA_TELEMETRY_PROBE} ${FUA_THREADPRIORITY_SOURCES} )

if( NO_ASM )
	add_definitions( -DNOASM )
else( NO_ASM )
	if( NOT ASM_SOURCES )
		set( ASM_SOURCES "" )
	endif( NOT ASM_SOURCES )
	if( X64 )
		ADD_ASM_FILE( asm_x86_64 tmap3 )
	else( X64 )
		ADD_ASM_FILE( asm_ia32 a )
		ADD_ASM_FILE( asm_ia32 misc )
		ADD_ASM_FILE( asm_ia32 tmap )
		ADD_ASM_FILE( asm_ia32 tmap2 )
		ADD_ASM_FILE( asm_ia32 tmap3 )
	endif( X64 )
endif( NO_ASM )

add_custom_command( OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/xlat_parser.c ${CMAKE_CURRENT_BINARY_DIR}/xlat_parser.h
	COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_CURRENT_SOURCE_DIR}/xlat/xlat_parser.y .
	COMMAND lemon xlat_parser.y
	WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
	DEPENDS lemon ${CMAKE_CURRENT_SOURCE_DIR}/xlat/xlat_parser.y )

add_custom_command( OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/sc_man_scanner.h
	COMMAND re2c --no-generation-date -s -o ${CMAKE_CURRENT_BINARY_DIR}/sc_man_scanner.h ${CMAKE_CURRENT_SOURCE_DIR}/sc_man_scanner.re
	DEPENDS re2c ${CMAKE_CURRENT_SOURCE_DIR}/sc_man_scanner.re )

# [rc4l] Compile the repo-root WAD-download lists into a header. iwadallowlist.txt and
# waddownloadsites.txt are the single source of truth; generating rather than checking the header in
# means the two cannot drift, and building it into the binary rather than reading it at runtime is
# what keeps the IWAD allowlist a gate (a list a player or a mod could append to is not one).
# See tools/gen-wadlists.cmake and features/wad-download/README.md.
set( ZX_REPO_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../../.. )
# waddirectories.txt is tagged per platform and filtered at generation time, so no runtime check.
if( WIN32 )
	set( ZX_WADLIST_PLATFORM windows )
elseif( APPLE )
	set( ZX_WADLIST_PLATFORM macos )
else()
	set( ZX_WADLIST_PLATFORM linux )
endif()
add_custom_command( OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/zx_waddownload_lists.h
	COMMAND ${CMAKE_COMMAND}
		-DIWAD_LIST=${ZX_REPO_ROOT}/config/iwadallowlist.txt
		-DSITE_LIST=${ZX_REPO_ROOT}/config/waddownloadsites.txt
		-DSUBST_LIST=${ZX_REPO_ROOT}/config/iwadsubstitutes.txt
		-DDIR_LIST=${ZX_REPO_ROOT}/config/waddirectories.txt
		-DPLATFORM=${ZX_WADLIST_PLATFORM}
		-DOUT=${CMAKE_CURRENT_BINARY_DIR}/zx_waddownload_lists.h
		-P ${ZX_REPO_ROOT}/tools/gen-wadlists.cmake
	DEPENDS ${ZX_REPO_ROOT}/config/iwadallowlist.txt ${ZX_REPO_ROOT}/config/waddownloadsites.txt
		${ZX_REPO_ROOT}/config/iwadsubstitutes.txt
		${ZX_REPO_ROOT}/config/waddirectories.txt
		${ZX_REPO_ROOT}/tools/gen-wadlists.cmake
	COMMENT "Generating zx_waddownload_lists.h from iwadallowlist.txt / waddownloadsites.txt" )

include_directories( ${CMAKE_CURRENT_BINARY_DIR} )

if( SSE_MATTERS )
	if( SSE )
		set( X86_SOURCES nodebuild_classify_sse2.cpp )
		set_source_files_properties( nodebuild_classify_sse2.cpp PROPERTIES COMPILE_FLAGS "${SSE2_ENABLE}" )
	else( SSE )
		add_definitions( -DDISABLE_SSE )
	endif( SSE )
else( SSE_MATTERS )
	add_definitions( -DDISABLE_SSE )
	set( X86_SOURCES )
endif( SSE_MATTERS )


# [BB] Only complile the gl sources, if we want GL support.

# Project files should be aware of the header files. We can GLOB these since
# there's generally a new cpp for every header so this file will get changed
if( WIN32 )
	set( EXTRA_HEADER_DIRS win32/*.h )
else( WIN32 )
	set( EXTRA_HEADER_DIRS posix/*.h posix/sdl/*.h )
endif( WIN32 )
file( GLOB HEADER_FILES
	${EXTRA_HEADER_DIRS}
	fragglescript/*.h
	g_doom/*.h
	g_heretic/*.h
	g_hexen/*.h
	g_raven/*.h
	g_shared/*.h
	g_strife/*.h
	intermission/*.h
	menu/*.h
	r_data/*.h
	resourcefiles/*.h
	posix/*.h
	posix/sdl/*.h
	sfmt/*.h
	sound/*.h
	textures/*.h
	thingdef/*.h
	xlat/*.h
	features/materials/hqnx/*.h
	features/materials/hqnx_asm/*.h
	*.h
)

# These files will be flagged as "headers" so that they appear in project files
# without being compiled.
set( NOT_COMPILED_SOURCE_FILES
	${OTHER_SYSTEM_SOURCES}
	sc_man_scanner.h
	sc_man_scanner.re
	g_doom/a_arachnotron.cpp
	g_doom/a_archvile.cpp
	g_doom/a_bossbrain.cpp
	g_doom/a_bruiser.cpp
	g_doom/a_cacodemon.cpp
	g_doom/a_cyberdemon.cpp
	g_doom/a_demon.cpp
	g_doom/a_doomimp.cpp
	g_doom/a_doomweaps.cpp
	g_doom/a_fatso.cpp
	g_doom/a_keen.cpp
	g_doom/a_lostsoul.cpp
	g_doom/a_painelemental.cpp
	g_doom/a_possessed.cpp
	g_doom/a_revenant.cpp
	g_doom/a_scriptedmarine.cpp
	g_doom/a_spidermaster.cpp
	g_heretic/a_chicken.cpp
	g_heretic/a_dsparil.cpp
	g_heretic/a_hereticartifacts.cpp
	g_heretic/a_hereticimp.cpp
	g_heretic/a_hereticweaps.cpp
	g_heretic/a_ironlich.cpp
	g_heretic/a_knight.cpp
	g_heretic/a_wizard.cpp
	g_hexen/a_bats.cpp
	g_hexen/a_flies.cpp
	g_hexen/a_bishop.cpp
	g_hexen/a_blastradius.cpp
	g_hexen/a_boostarmor.cpp
	g_hexen/a_centaur.cpp
	g_hexen/a_clericflame.cpp
	g_hexen/a_clericholy.cpp
	g_hexen/a_clericmace.cpp
	g_hexen/a_clericstaff.cpp
	g_hexen/a_dragon.cpp
	g_hexen/a_fighteraxe.cpp
	g_hexen/a_fighterhammer.cpp
	g_hexen/a_fighterplayer.cpp
	g_hexen/a_fighterquietus.cpp
	g_hexen/a_firedemon.cpp
	g_hexen/a_flechette.cpp
	g_hexen/a_fog.cpp
	g_hexen/a_healingradius.cpp
	g_hexen/a_heresiarch.cpp
	g_hexen/a_hexenspecialdecs.cpp
	g_hexen/a_iceguy.cpp
	g_hexen/a_korax.cpp
	g_hexen/a_magecone.cpp
	g_hexen/a_magelightning.cpp
	g_hexen/a_magestaff.cpp
	g_hexen/a_pig.cpp
	g_hexen/a_serpent.cpp
	g_hexen/a_spike.cpp
	g_hexen/a_summon.cpp
	g_hexen/a_teleportother.cpp
	g_hexen/a_wraith.cpp
	g_strife/a_acolyte.cpp
	g_strife/a_alienspectres.cpp
	g_strife/a_coin.cpp
	g_strife/a_crusader.cpp
	g_strife/a_entityboss.cpp
	g_strife/a_inquisitor.cpp
	g_strife/a_oracle.cpp
	g_strife/a_programmer.cpp
	g_strife/a_reaver.cpp
	g_strife/a_rebels.cpp
	g_strife/a_sentinel.cpp
	g_strife/a_stalker.cpp
	g_strife/a_strifeitems.cpp
	g_strife/a_strifeweapons.cpp
	g_strife/a_templar.cpp
	g_strife/a_thingstoblowup.cpp
	g_shared/sbarinfo_commands.cpp
	xlat/xlat_parser.y
	xlat_parser.c
	xlat_parser.h

	# [TP] Make the protocol specification and the code generator show up in IDEs
	${CMAKE_SOURCE_DIR}/protocolspec/spec.txt
	${CMAKE_SOURCE_DIR}/protocolspec/spec.protocol.txt
	${CMAKE_SOURCE_DIR}/protocolspec/spec.map.txt
	${CMAKE_SOURCE_DIR}/protocolspec/spec.players.txt
	${CMAKE_SOURCE_DIR}/protocolspec/spec.print.txt
	${CMAKE_SOURCE_DIR}/protocolspec/spec.things.txt
	${CMAKE_SOURCE_DIR}/protocolspec/spec.sectors.txt
	${CMAKE_SOURCE_DIR}/protocolspec/spec.sounds.txt
	${CMAKE_SOURCE_DIR}/protocolspec/spec.weapons.txt
	${CMAKE_SOURCE_DIR}/protocolspec/spec.misc.txt
	${CMAKE_SOURCE_DIR}/protocolspec/generator/codegenerator.py
	${CMAKE_SOURCE_DIR}/protocolspec/generator/outputfile.py
	${CMAKE_SOURCE_DIR}/protocolspec/generator/parametertypes.py
	${CMAKE_SOURCE_DIR}/protocolspec/generator/spec.py

	# We could have the ASM macro add these files, but it wouldn't add all
	# platforms.
	asm_ia32/a.asm
	asm_ia32/misc.asm
	asm_ia32/tmap.asm
	asm_ia32/tmap2.asm
	asm_ia32/tmap3.asm
	asm_x86_64/tmap3.asm
	asm_x86_64/tmap3.s
)

# [TP] servercommands.cpp is generated from the protocol specification. CMake needs to know this or it raises an error
# if it doesn't exist yet.
set_source_files_properties( ${CMAKE_CURRENT_SOURCE_DIR}/network/servercommands.cpp PROPERTIES GENERATED TRUE )

# [rc4l] The features that reach other machines, which a build with ZX_ONLINE off replaces with features/offline (see its README).
set( ONLINE_SOURCES
	features/identity/zx_identity.cpp
	${ZX_IDENTITY_CRYPTO}
	features/identity/zx_identitynet.cpp
	features/net/zx_httpsget.cpp
	features/net/zx_resolve.cpp
	features/net/zx_httpfile.cpp
	features/net/zx_httpfile_win.cpp
	features/net/zx_curlexit.cpp
	features/wad-library/zx_wadlibrary.cpp
	features/wad-library/computation/wadlibrary_compute.cpp
	features/wad-library/computation/loadorder_compute.cpp
	features/wad-library/computation/pathdisplay_compute.cpp
	features/wad-download/zx_waddownload.cpp
	features/wad-download/zx_resolvejob.cpp
	features/wad-download/computation/jobstate_compute.cpp
	features/wad-download/computation/downloadplan_compute.cpp
	features/wad-download/computation/iwadallow_compute.cpp
	features/wad-download/computation/iwadsubstitute_compute.cpp
	features/wad-download/computation/fileresolve_compute.cpp
	features/wad-download/computation/wadstore_compute.cpp
	features/port-mapping/zx_portmap.cpp
	features/port-mapping/computation/ssdp_compute.cpp
	features/port-mapping/computation/upnpsoap_compute.cpp
	features/port-mapping/computation/natpmp_compute.cpp
	features/server-hosting/zx_hosting.cpp
	features/server-hosting/zx_hostprocess.cpp
	features/server-hosting/zx_hostwatchdog.cpp
	features/server-hosting/computation/hostargs_compute.cpp
	features/server-hosting/computation/hostlifecycle_compute.cpp
	features/server-hosting/computation/hostport_compute.cpp
	features/server-hosting/computation/hoststatus_compute.cpp
	features/net/computation/v6mapped_compute.cpp
	features/net/computation/v6prefix_compute.cpp
	features/server-hosting/computation/punchbroker_compute.cpp
	features/server-hosting/zx_punchclient.cpp
	features/server-browser/computation/mapselect_compute.cpp
	features/server-browser/computation/toolgrid_compute.cpp
	features/server-hosting/computation/hostfocus_compute.cpp
	features/server-hosting/computation/hostsettings_compute.cpp
	features/server-hosting/computation/reachprobe_compute.cpp
	features/server-hosting/zx_reachprobe.cpp
	features/server-hosting/zx_registrydirectory.cpp
	features/addon-catalogue/zx_catalogue.cpp
	features/addon-catalogue/computation/addonfile_compute.cpp
	features/addon-catalogue/computation/iwadpick_compute.cpp
	features/addon-catalogue/computation/pickerview_compute.cpp
	features/addon-catalogue/computation/hostplan_compute.cpp
	features/addon-catalogue/computation/compat_compute.cpp
	features/wad-serve/zx_wadserve.cpp
	features/wad-serve/computation/ratebucket_compute.cpp
	features/wad-serve/computation/httpreq_compute.cpp
	features/wad-serve/computation/servepolicy_compute.cpp
	features/server-browser/browser.cpp #ST
	features/server-browser/zx_serverbrowsermenu.cpp
	features/server-browser/zx_joinserver.cpp
	features/server-browser/computation/serverbrowser_compute.cpp
	features/server-browser/computation/registrystatus_compute.cpp
	features/server-browser/computation/browserchrome_compute.cpp
	features/server-browser/computation/choicerow_compute.cpp
	features/server-browser/computation/pointerdrag_compute.cpp
	features/server-browser/computation/browserfocus_compute.cpp
	features/server-browser/computation/browserhit_compute.cpp
	features/server-browser/computation/dialog_compute.cpp
	features/server-browser/computation/pillflow_compute.cpp
	features/server-browser/computation/flagset_compute.cpp
	features/server-browser/computation/customsave_compute.cpp
	features/server-browser/computation/flaghelp_compute.cpp
	features/server-browser/computation/maplist_compute.cpp
	features/server-browser/computation/servervar_compute.cpp
	features/server-browser/zx_customstore.cpp
	features/server-browser/zx_mapscan.cpp
	features/server-browser/zx_flagtable.cpp
	features/server-browser/computation/glowtravel_compute.cpp
	features/server-browser/computation/bytesize_compute.cpp
	features/server-browser/computation/colortext_compute.cpp
	features/server-browser/computation/joinplan_compute.cpp
	features/server-browser/computation/geoiptable_compute.cpp
	features/server-browser/computation/joinintent_compute.cpp
	features/server-browser/computation/joinresume_compute.cpp
	features/server-browser/computation/scrollbar_compute.cpp
	features/server-browser/computation/replyrouting_compute.cpp
	features/server-browser/computation/scrollview_compute.cpp
	features/server-browser/computation/serversearch_compute.cpp
	features/server-browser/computation/serversort_compute.cpp
	features/server-browser/computation/versionrelation_compute.cpp
	features/server-browser/computation/textinput_compute.cpp
	features/server-browser/computation/tooltip_compute.cpp
	features/server-browser/computation/stableline_compute.cpp
	features/server-browser/computation/launcherfields_compute.cpp
	features/launcher-protocol/computation/segmentreassembly_compute.cpp
	features/updater/zx_updater.cpp
	features/updater/zx_updater_net_win.cpp
	features/federated-server-registry/zx_serverregistrylist.cpp
	features/federated-server-registry/computation/serverregistrylist_compute.cpp
	features/net-webrtc/zx_webrtcserver.cpp
)
if( NOT ZX_ONLINE )
	set( ONLINE_SOURCES features/offline/offlinestubs.cpp features/offline/hoststubs.cpp )
# [rc4l] A browser plays online over features/net-webrtc but cannot host, update itself or run curl, so those give hoststubs.cpp's answers.
elseif( EMSCRIPTEN )
	list( REMOVE_ITEM ONLINE_SOURCES
		features/net/zx_httpsget.cpp
		features/net/zx_httpfile.cpp
		features/net/zx_httpfile_win.cpp
		features/net/zx_curlexit.cpp
		features/net/zx_resolve.cpp
		features/port-mapping/zx_portmap.cpp
		features/server-hosting/zx_hosting.cpp
		features/server-hosting/zx_hostprocess.cpp
		features/server-hosting/zx_hostwatchdog.cpp
		features/server-hosting/zx_punchclient.cpp
		features/server-hosting/zx_reachprobe.cpp
		features/wad-serve/zx_wadserve.cpp
		features/updater/zx_updater.cpp
		features/updater/zx_updater_net_win.cpp
		features/net-webrtc/zx_webrtcserver.cpp )
	list( APPEND ONLINE_SOURCES
		features/net-webrtc/zx_webrtcbrowser.cpp
		features/net/zx_netweb.cpp
		features/offline/hoststubs.cpp )
endif()

# [Kaori-Chani] The tic wait is the time base's platform half, so it is a file chosen here
# rather than a browser condition inside one (tools/platform-ifdef-tripwire.sh).
if( EMSCRIPTEN )
	set( ZX_TICTIME_WAIT i_tictime_web.cpp )
else()
	set( ZX_TICTIME_WAIT i_tictime_wait.cpp )
endif()
add_executable( zdoom WIN32
	${HEADER_FILES}
	${NOT_COMPILED_SOURCE_FILES}
	__autostart.cpp
	${ASM_SOURCES}
	${SYSTEM_SOURCES}
	${X86_SOURCES}
	x86.cpp
	actorptrselect.cpp
	am_map.cpp
	announcer.cpp #ST
	astar.cpp #ST
	#b_bot.cpp
	#b_func.cpp
	#b_game.cpp
	#b_move.cpp
	#b_think.cpp
	#bbannouncer.cpp
	botcommands.cpp #ST
	botpath.cpp #ST
	bots.cpp #ST
	callvote.cpp #ST
	campaign.cpp #ST
	c_bind.cpp
	c_cmds.cpp
	c_console.cpp
	c_consolebuffer.cpp
	c_cvars.cpp
	c_dispatch.cpp
	c_expr.cpp
	chat.cpp #ST
	cl_commands.cpp #ST
	cl_demo.cpp #ST
	cl_main.cpp  #ST
	cl_pred.cpp #ST
	cl_statistics.cpp #ST
	cmdlib.cpp
	colormatcher.cpp
	compatibility.cpp
	configfile.cpp
	#ct_chat.cpp
	cooperative.cpp #ST
	d_dehacked.cpp
	d_iwad.cpp
	d_main.cpp
	d_net.cpp
	d_netinfo.cpp
	d_protocol.cpp
	deathmatch.cpp #ST
	decallib.cpp
	dobject.cpp
	dobjgc.cpp
	dobjtype.cpp
	domination.cpp #ST
	doomdef.cpp
	doomstat.cpp
	dsectoreffect.cpp
	dthinker.cpp
	duel.cpp #ST
	f_wipe.cpp
	farchive.cpp
	files.cpp
	g_game.cpp
	g_hub.cpp
	g_doomedmap.cpp
	g_level.cpp
	g_mapinfo.cpp
	g_skill.cpp
	gameconfigfile.cpp
	gamemode.cpp #ST
	gi.cpp
	gitinfo.cpp
	#hu_scores.cpp
	i_net.cpp
	# [Kaori-Chani] features/net-snapshot: the shared tic time base, which the three
	# platform timers read instead of their own clocks.
	i_tictime.cpp
	${ZX_TICTIME_WAIT}
	info.cpp
	invasion.cpp #ST
	joinqueue.cpp #ST
	keysections.cpp
	lastmanstanding.cpp #ST
	lumpconfigfile.cpp
	m_alloc.cpp
	m_argv.cpp
	m_bbox.cpp
	m_cheat.cpp
	m_joy.cpp
	m_misc.cpp
	m_oldrandom.cpp #ST
	m_png.cpp
	m_random.cpp
	m_specialpaths.cpp
	maprotation.cpp #ST
	memarena.cpp
	md5.cpp
	medal.cpp #ST
	name.cpp
	network.cpp #ST
	networkshared.cpp #ST
	network/netcommand.cpp #ZA
	network/nettraffic.cpp #ST
	network/packetarchive.cpp #ZA
	network/servercommands.cpp #ZA
	# [rc4l] Vendored Cephes portable math (from UZDoom common/thirdparty/math): bit-exact
	# c_atan2 for the node builder, so GL node building is deterministic across platforms.
	# Apple ARM libm's atan2 rounds differently from MSVC's, which flipped seg orderings at
	# near-ties and assembled corrupt subsector rings (holes in floors/walls) on macOS only.
	math/atan.c
	math/const.c
	math/isnan.c
	math/mtherr.c
	math/polevl.c
	nodebuild.cpp
	nodebuild_classify_nosse2.cpp
	nodebuild_events.cpp
	nodebuild_extract.cpp
	nodebuild_gl.cpp
	nodebuild_utility.cpp
	p_3dfloors.cpp
	p_3dmidtex.cpp
	p_acs.cpp
	p_buildmap.cpp
	p_ceiling.cpp
	p_conversation.cpp
	p_doors.cpp
	p_effect.cpp
	p_enemy.cpp
	p_floor.cpp
	p_glnodes.cpp
	p_interaction.cpp
	p_lights.cpp
	p_linkedsectors.cpp
	p_lnspec.cpp
	p_map.cpp
	p_maputl.cpp
	p_mobj.cpp
	p_pillar.cpp
	p_plats.cpp
	p_pspr.cpp
	p_saveg.cpp
	p_sectors.cpp
	p_setup.cpp
	p_sight.cpp
	p_slopes.cpp
	p_spec.cpp
	p_states.cpp
	p_switch.cpp
	p_tags.cpp
	p_teleport.cpp
	p_terrain.cpp
	p_things.cpp
	p_tick.cpp
	p_trace.cpp
	p_udmf.cpp
	p_usdf.cpp
	p_user.cpp
	p_writemap.cpp
	p_xlat.cpp
	parsecontext.cpp
	platform.cpp #ST
	po_man.cpp
	possession.cpp #ST
	r_utility.cpp
	r_main.cpp
	r_sky.cpp
	s_advsound.cpp
	s_environment.cpp
	s_playlist.cpp
	s_sndseq.cpp
	s_sound.cpp
	sc_man.cpp
	scoreboard.cpp #ST
	scoreboard_margin.cpp #ZA
	sectinfo.cpp #ST
	st_stuff.cpp
	statistics.cpp
	stats.cpp
	stringtable.cpp
	strnatcmp.c
	survival.cpp #ST
	sv_ban.cpp #ST
	sv_commands.cpp #ST
	sv_main.cpp #ST
	features/federated-server-registry/sv_serverregistry.cpp #ST
	sv_rcon.cpp #ST
	sv_save.cpp #ST
	tables.cpp
	team.cpp #ST
	teaminfo.cpp
	tempfiles.cpp
	unlagged.cpp #ST
	v_blend.cpp
	v_collection.cpp
	v_draw.cpp
	v_font.cpp
	v_palette.cpp
	v_pfx.cpp
	v_text.cpp
	v_video.cpp
	voicechat.cpp #ZA
	w_wad.cpp
	wi_stuff.cpp
	za_database.cpp #ZA
	za_misc.cpp #ZA
	zstrformat.cpp
	zstring.cpp
	# [BL] Huffman is ZAN
	huffman/bitreader.cpp
	huffman/bitwriter.cpp
	huffman/huffcodec.cpp
	huffman/huffman.cpp
	g_doom/a_doomartifacts.cpp #ST
	g_doom/a_doommisc.cpp
	g_doom/doom_sbar.cpp #ST doesn't use the SBARINFO version of the Doom status bar yet.
	g_heretic/a_hereticmisc.cpp
	g_hexen/a_hexenmisc.cpp
	g_raven/a_artitele.cpp
	g_raven/a_minotaur.cpp
	g_strife/a_strifestuff.cpp
	g_strife/strife_sbar.cpp
	g_shared/a_action.cpp
	g_shared/a_armor.cpp
	g_shared/a_artifacts.cpp
	g_shared/a_bridge.cpp
	g_shared/a_camera.cpp
	g_shared/a_debris.cpp
	g_shared/a_decals.cpp
	g_shared/a_fastprojectile.cpp
	g_shared/a_flashfader.cpp
	g_shared/a_fountain.cpp
	g_shared/a_hatetarget.cpp
	g_shared/a_icon.cpp #ST
	g_shared/a_keys.cpp
	g_shared/a_lightning.cpp
	g_shared/a_mapmarker.cpp
	g_shared/a_morph.cpp
	g_shared/a_movingcamera.cpp
	g_shared/a_pickups.cpp
	g_shared/a_puzzleitems.cpp
	g_shared/a_quake.cpp
	g_shared/a_randomspawner.cpp
	g_shared/a_returnzone.cpp #ST
	g_shared/a_secrettrigger.cpp
	g_shared/a_sectoraction.cpp
	g_shared/a_setcolor.cpp
	g_shared/a_skies.cpp
	g_shared/a_soundenvironment.cpp
	g_shared/a_soundsequence.cpp
	g_shared/a_spark.cpp
	g_shared/a_specialspot.cpp
	g_shared/a_springpad.cpp #ST
	g_shared/a_teamitems.cpp #ZA
	g_shared/a_waterzone.cpp
	g_shared/a_weaponpiece.cpp
	g_shared/a_weapons.cpp
	g_shared/hudmessages.cpp
	g_shared/pwo.cpp #ST
	g_shared/sbarinfo.cpp
	g_shared/sbar_mugshot.cpp
	g_shared/shared_hud.cpp
	g_shared/shared_sbar.cpp
	g_shared/st_hud.cpp #ST
	intermission/intermission.cpp
	intermission/intermission_parse.cpp
	menu/colorpickermenu.cpp
	menu/joystickmenu.cpp
	menu/listmenu.cpp
	menu/loadsavemenu.cpp
	menu/menu.cpp
	menu/menudef.cpp
	menu/menuinput.cpp
	menu/messagebox.cpp
	menu/multiplayermenu.cpp #ZA
	menu/optionmenu.cpp
	menu/playerdisplay.cpp
	menu/playermenu.cpp
	menu/readthis.cpp
	menu/videomenu.cpp
	resourcefiles/ancientzip.cpp
	resourcefiles/file_7z.cpp
	resourcefiles/file_grp.cpp
	resourcefiles/file_lump.cpp
	resourcefiles/file_rff.cpp
	resourcefiles/file_wad.cpp
	resourcefiles/file_zip.cpp
	resourcefiles/file_pak.cpp
	resourcefiles/file_directory.cpp
	resourcefiles/resourcefile.cpp
	sfmt/SFMT.cpp
	sound/i_sound.cpp
	textures/animations.cpp
	textures/anim_switches.cpp
	textures/automaptexture.cpp
	textures/bitmap.cpp
	textures/buildtexture.cpp
	textures/canvastexture.cpp
	textures/ddstexture.cpp
	textures/flattexture.cpp
	textures/imgztexture.cpp
	textures/jpegtexture.cpp
	textures/multipatchtexture.cpp
	textures/patchtexture.cpp
	textures/pcxtexture.cpp
	textures/pngtexture.cpp
	textures/rawpagetexture.cpp
	textures/emptytexture.cpp
	textures/texture.cpp
	textures/texturemanager.cpp
	textures/tgatexture.cpp
	textures/warptexture.cpp
	thingdef/olddecorations.cpp
	thingdef/thingdef.cpp
	thingdef/thingdef_codeptr.cpp
	thingdef/thingdef_data.cpp
	thingdef/thingdef_exp.cpp
	thingdef/thingdef_expression.cpp
	thingdef/thingdef_function.cpp
	thingdef/thingdef_parse.cpp
	thingdef/thingdef_properties.cpp
	thingdef/thingdef_states.cpp
	win32/g15/g15.cpp #ST
	xlat/parse_xlat.cpp
	../upnpnat/upnpnat.cpp #ST
	../upnpnat/xmlParser.cpp #ST
	#fragglescript/t_fspic.cpp
	#fragglescript/t_func.cpp
	#fragglescript/t_load.cpp
	#fragglescript/t_oper.cpp
	#fragglescript/t_parse.cpp
	#fragglescript/t_prepro.cpp
	#fragglescript/t_script.cpp
	#fragglescript/t_spec.cpp
	#fragglescript/t_variable.cpp
	#fragglescript/t_cmd.cpp
	r_data/colormaps.cpp
	r_data/sprites.cpp
	r_data/voxels.cpp
	r_data/renderstyle.cpp
	r_data/r_interpolate.cpp
	r_data/r_translate.cpp
	# [rc4l] Feature modules — must link BEFORE zzautozend.cpp so their class
	# registrations land within the [CRegHead, CRegTail] creg section walked by
	# PClass::StaticInit (see features/README.md).
	features/openal-sound/oalsound.cpp
	${FUA_AUDIOSINK_SOURCES}
	${FUA_STREAMBUFFERS_SOURCES}
	features/openal-sound/sndfile_decoder.cpp
	features/openal-sound/mpg123_decoder.cpp
	features/sound-decoders/builtindecoder.cpp
	features/sound-decoders/vendor/decoders_vendor.cpp
	features/image-formats/imageformats.cpp
	features/freeform-menu/freeformmenu.cpp
	features/video-scale/videoscale.cpp
	features/windowed-video/windowedvideo.cpp
	features/crashreport/zx_crashreport.cpp
	features/fatallog/fatallog.cpp
	features/replay/zx_replay.cpp
	features/replay/zx_replay_encoder.cpp
	features/replay/computation/replay_compute.cpp
	features/wadreload/zx_wadreload.cpp
	features/bot-save/zx_botsave.cpp
	features/continue/zx_continue.cpp
	features/controls-search/controlsmenu.cpp
	features/join-screen/joinscreen.cpp
	features/host-command/zx_hostcommand.cpp
	features/playerclass-fallback/zx_playerclassfallback.cpp
	features/fua-caching/fua_caching.cpp
	features/music-cache/musiccache.cpp
	features/zmusic/i_music.cpp
	features/zmusic/mididevices.cpp
	features/zmusic/music.cpp
	features/zmusic/music_config.cpp
	features/zmusic/soundfonts.cpp
	features/iwad-registry/zx_iwadregistry.cpp
	features/startup/zx_startup.cpp
	${ONLINE_SOURCES}
	features/net/zx_offline.cpp
	# [rc4l] Wad hashing and the search of the player's own folders, which an offline build needs too.
	features/wad-download/zx_filehash.cpp
	features/wad-download/zx_wadsearch.cpp
	# [rc4l] The player's WAD folders and the OS folder picker that adds them.
	features/wad-folders/zx_wadfolders.cpp
	# [Doruk-Aksoy] Settings taken from another port's ini.
	features/config-import/zx_configimport.cpp
	${FUA_FOLDERPICKER_SOURCES}
	${FUA_PAGEFOLDER_SOURCES}
	# [rc4l] Generated, and listed so the custom command above runs for this target, offline builds included, whose wad search reads it.
	${CMAKE_CURRENT_BINARY_DIR}/zx_waddownload_lists.h
	features/damage-tint/damagetint.cpp
	features/gamecopy/tintsubject.cpp
	features/global-header/zx_globalheader.cpp
	features/menu-focus/zx_focusglow.cpp
	features/menu-style/browserstyle.cpp
	features/menu-style/menustyle.cpp
	features/global-header/computation/globalheader_compute.cpp
	features/global-header/computation/headerreach_compute.cpp
	features/panel-menu/panelmenu.cpp
	features/panel-menu/computation/panelmenu_compute.cpp
	features/hitboxviz/hitboxviz.cpp
	features/hitboxviz/ticboxgame.cpp
	features/hitboxviz/computation/boxedges_compute.cpp
	features/hitboxviz/computation/vizgate_compute.cpp
	features/levelmesh/levelmesh.cpp
	features/levelmesh/wallcache.cpp
	features/levelmesh/walldecals.cpp
	features/rendersettings/rendersettings.cpp
	features/rendersettings/mapoptions.cpp
	features/rendersettings/computation/mapoptions_compute.cpp
	features/levelprep/levelprep.cpp
	features/nodeholes/nodeholes.cpp
	features/gldefs/gldefs.cpp
	features/trnslate/trnslate.cpp
	features/gldefs/glow.cpp
	features/fakeflat/fakeflat.cpp
	features/models/modeldef.cpp
	features/models/md2model.cpp
	features/models/md3model.cpp
	features/models/voxelmodel.cpp
	features/models/objmodel.cpp
	features/modelreach/modelreach.cpp
	features/dynlights/a_dynlight.cpp
	features/levelmesh/pointlight.cpp
	features/gldefs/lightsettings.cpp
	features/dynlights/cycler.cpp
	features/materials/spriteframe.cpp
	features/stackportals/stackportals.cpp
	features/portals/portals.cpp
	features/portals/computation/portals_compute.cpp
	features/portals/computation/portaleye_compute.cpp
	features/portals/portalcross.cpp
	features/portals/computation/portalcross_compute.cpp
	features/portals/computation/portalshot_compute.cpp
	features/portals/linkedgroups.cpp
	features/portals/portalpairs.cpp
	features/gamecopy/portalactors.cpp
	features/portals/computation/portalgroups_compute.cpp
	features/portals/computation/portalviewpath_compute.cpp
	features/materials/computation/texcoord_compute.cpp
	features/materials/computation/materiallayout_compute.cpp
	features/hwrender/rendererrate.cpp
	features/draw2d/record.cpp
	features/visibility/skyfog.cpp
	features/viewsetup/spriteview.cpp
	features/levelmesh/staticmesh.cpp
	features/levelmesh/flatmesh.cpp
	features/levelmesh/fakeplanes.cpp
	features/levelmesh/projdecals.cpp
	features/levelmesh/modelmesh.cpp
	features/levelmesh/captureshading.cpp
	features/lump-ahead/lumpahead.cpp
	features/materials/materials.cpp
	features/materials/material.cpp
	features/materials/textureinfo.cpp
	features/materials/texturebitmap.cpp
	features/materials/translationpalette.cpp
	features/materials/skyboxtexture.cpp
	features/materials/hqresize.cpp
	features/materials/hirestex.cpp
	features/font-formats/fontformats.cpp
	features/sprite-offsets/spriteoffsets.cpp
	features/defcvars/defcvars.cpp
	features/materials/hqnx/init.cpp
	features/materials/hqnx/hq2x.cpp
	features/materials/hqnx/hq3x.cpp
	features/materials/hqnx/hq4x.cpp
	features/hwshaders/hwshaders.cpp
	features/hwshaders/computation/hwshader_compute.cpp
	features/postprocess/postprocess.cpp
	features/bspgrid/bspgrid.cpp
	features/acs-shaders/acsshaders.cpp
	features/view-fog/viewfog.cpp
	features/view-fog/viewfog_frame.cpp
	features/actormaterials/actormaterials.cpp
	features/acsvec/acsvec.cpp
	features/acs-funcrefs/acsfuncrefs.cpp
	features/acs-parity/acsparity.cpp
	features/warp/warp.cpp
	features/sector-glow/sectorglow.cpp
	features/udmf-keys/udmfcolors.cpp
	features/fog-density/fogdensity.cpp
	features/destructible/destructible.cpp
	features/acs-position/acsposition.cpp
	features/actorresize/actorresize.cpp
	features/burrow/burrow.cpp
	features/sticky/sticky.cpp
	features/effects/effects.cpp
	features/teleport-dests/teleportdests.cpp
	features/plane-impact/planeimpact.cpp
	features/reverse-gravity/reversegravity.cpp
	features/attach-light/attachlight.cpp
	features/change-model/changemodel.cpp
	features/actor-flags/actorflags.cpp
	features/decorate-uzdoom/decorateexpr.cpp
	features/decorate-uzdoom/uservars.cpp
	features/decorate-uzdoom/vanillatrans.cpp
	features/decorate-uzdoom/exactvalues.cpp
	features/decorate-uzdoom/implicitpointers.cpp
	features/decorate-uzdoom/shadowaim.cpp
	features/decorate-uzdoom/renderfeatures.cpp
	features/decorate-uzdoom/mugshot.cpp
	features/decorate-uzdoom/footsteps.cpp
	features/decorate-uzdoom/spritelook.cpp
	features/decorate-uzdoom/clientside.cpp
	features/id24-specials/id24specials.cpp
	features/id24-skydefs/skydefs.cpp
	features/id24-finale/finale.cpp
	features/id24-sbardef/sbardef.cpp
	features/decorate-uzdoom/fieldreads.cpp
	features/decorate-blocks/blocks.cpp
	features/decorate-blocks/fieldwrites.cpp
	features/decorate-methods/methods.cpp
	features/decorate-methods/values.cpp
	features/decorate-methods/queries.cpp
	features/decorate-methods/inventory.cpp
	features/decorate-methods/actorchanges.cpp
	features/decorate-methods/spawns.cpp
	features/decorate-methods/actordata.cpp
	features/acs-handles/acshandles.cpp
	features/actor-refs/actorrefs.cpp
	features/actor-refs/actorindex.cpp
	features/actor-refs/netrefs.cpp
	features/actor-refs/tidreport.cpp
	features/acs-fields/acsfields.cpp
	features/acs-player-fields/playerfields.cpp
	features/acs-queries/acsqueries.cpp
	features/acs-traces/acstraces.cpp
	features/acs-random/acsrandom.cpp
	features/acs-qzandronum/acsqzandronum.cpp
	features/acs-intercept/acsintercept.cpp
	features/actor-motion/actormotion.cpp
	features/subtic/subtic.cpp
	features/move-record/moverecord.cpp
	features/actor-hold/actorhold.cpp
	features/client-setup/clientsetup.cpp
	features/actor-sync/actorsync.cpp
	features/hud-hidden/hudhidden.cpp
	features/acs-keyinput/keyinput.cpp
	features/acs-keyinput/uicursor.cpp
	features/acs-keyinput/uipointer.cpp
	features/sprites/spritebuild.cpp
	features/sprites/modelbuild.cpp
	features/sprites/pspritebuild.cpp
	features/frame/standaloneframe.cpp
	features/frame/playerview.cpp
	features/frame/levelrenderer.cpp
	features/frame/framedriver.cpp
	features/frame/viewtrace.cpp
	features/frame/framestall.cpp
	features/tic-pacing/pacing.cpp
	features/frame/debugorbit.cpp
	features/accurate-aim/accurateaim.cpp
	features/aimassist/aimassist.cpp
	features/framephase/framephase.cpp
	features/crash-summary/crashsummary.cpp
	features/frame-limit/framelimit.cpp
	features/time-scale/timescale.cpp
	features/dynres/dynres.cpp
	features/dynres/displayrefresh.cpp
	features/mainloop/mainloop.cpp
	features/display/display.cpp
	features/hwrender/backendvideo.cpp
	features/draw2d/record2d.cpp
	features/frame/backendrenderer.cpp
	features/visibility/viswalk.cpp
	features/jobs/jobs.cpp
	features/handoff/seam.cpp
	features/gameloop/loop.cpp
	features/gameloop/hud.cpp
	features/handoff/effects.cpp
	features/handoff/snapshot.cpp
	features/handoff/gamethread.cpp
	features/gamecopy/gamecopy.cpp
	features/gamecopy/xfloors.cpp
	features/gamecopy/lights.cpp
	features/gamecopy/particles.cpp
	features/gamecopy/decals.cpp
	features/gamecopy/seen.cpp
	features/gamecopy/polyobjs.cpp
	features/wipe/wiperandoms.cpp
	features/wipe/wipetrace.cpp
	features/decals/decals.cpp
	features/decals/flatdecal.cpp
	features/draw2d/draw2d.cpp
	features/draw2d/screenblend.cpp
	features/viewsetup/viewsetup.cpp
	features/viewsetup/computation/viewsetup_compute.cpp
	features/draw2d/computation/quad2d_compute.cpp
	features/draw2d/computation/screenblend_compute.cpp
	features/visibility/computation/clipranges_compute.cpp
	features/visibility/computation/closedline_compute.cpp
	features/visibility/computation/coverage_compute.cpp
	features/visibility/computation/mirrorview_compute.cpp
	features/visibility/computation/walkslices_compute.cpp
	features/jobs/computation/jobpool_compute.cpp
	features/handoff/computation/handoff_compute.cpp
	features/handoff/computation/lock_compute.cpp
	features/handoff/computation/asks_compute.cpp
	features/handoff/computation/queue_compute.cpp
	features/gamecopy/computation/blend_compute.cpp
	features/gamecopy/computation/prescan_compute.cpp
	features/wipe/computation/wipe_compute.cpp
	features/wipe/computation/wipetrace_compute.cpp
	features/decals/computation/markrules_compute.cpp
	features/surfaces/computation/skywall_compute.cpp
	features/sprites/computation/spritestyle_compute.cpp
	features/sprites/computation/spriteshadow_compute.cpp
	features/sprites/computation/spritequad_compute.cpp
	features/sprites/computation/spritelight_compute.cpp
	features/sprites/computation/spriteclip_compute.cpp
	features/sprites/computation/spriteframe_compute.cpp
	features/sprites/computation/modelpose_compute.cpp
	features/sprites/computation/pspritequad_compute.cpp
	features/frame/computation/actorcull_compute.cpp
	features/frame/computation/cameraseen_compute.cpp
	features/frame/computation/overlaypicture_compute.cpp
	features/frame/computation/viewtrace_compute.cpp
	features/frame/computation/framestall_compute.cpp
	features/tic-pacing/computation/pacing_compute.cpp
	features/frame/computation/frameclock_compute.cpp
	features/frame/computation/debugorbit_compute.cpp
	features/framephase/computation/framephase_compute.cpp
	features/frame-limit/computation/framelimit_compute.cpp
	features/aspect-ratio/computation/ratiobucket_compute.cpp
	features/dynres/computation/dynres_compute.cpp
	features/dynlights/computation/nodeindex_compute.cpp
	features/cvar-alias/computation/cvaralias_compute.cpp
	features/config-migrate/computation/configmigrate_compute.cpp
	features/config-merge/computation/configmerge_compute.cpp
	features/rendersettings/computation/forcedvideo_compute.cpp
	features/display/computation/display_compute.cpp
	features/draw2d/computation/flatfill_compute.cpp
	features/sbarinfo-snap/computation/hudsnap_compute.cpp
	features/levelmesh/computation/shading_compute.cpp
	features/levelmesh/computation/surfacebudget_compute.cpp
	features/levelmesh/computation/lightband_compute.cpp
	features/levelmesh/computation/wallbatch_compute.cpp
	features/levelmesh/computation/flatmesh_compute.cpp
	features/levelmesh/computation/fakeplane_compute.cpp
	features/levelmesh/computation/linequery_compute.cpp
	features/levelmesh/computation/lookhits_compute.cpp
	features/udmf-desaturation/computation/udmfdesaturation_compute.cpp
	features/levelmesh/computation/packedcolor_compute.cpp
	features/levelmesh/computation/decalproject_compute.cpp
	features/levelmesh/computation/walldecal_compute.cpp
	features/levelmesh/computation/wallcache_compute.cpp
	features/surfaces/computation/wallgeom_compute.cpp
	features/surfaces/computation/wallbands_compute.cpp
	features/surfaces/computation/ffblocks_compute.cpp
	features/surfaces/computation/gapfill_compute.cpp
	features/surfaces/computation/walluv_compute.cpp
	features/surfaces/computation/planegeom_compute.cpp
	features/surfaces/computation/surfacechange_compute.cpp
	features/surfaces/surfacebuild.cpp
	features/surfaces/planeuv.cpp
	features/horizon/horizon.cpp
	features/horizon/computation/horizon_compute.cpp
	# [rc4l] The decisions the Diligent backend used to make inline, where they can be tested.
	features/hwrender/computation/surfaceorder_compute.cpp
	features/hwrender/computation/heightsplit_compute.cpp
	features/hwrender/computation/passname_compute.cpp
	features/hwrender/computation/mirrorsheen_compute.cpp
	features/hwrender/computation/desaturate_compute.cpp
	features/hwrender/computation/lightside_compute.cpp
	features/hwrender/computation/lightcluster_compute.cpp
	features/hwrender/computation/warp_compute.cpp
	features/hwrender/computation/sceneconstants_compute.cpp
	features/hwrender/computation/scenebinding_compute.cpp
	features/hwrender/computation/worldpipelines_compute.cpp
	features/hwrender/computation/materialslots_compute.cpp
	features/hwrender/computation/backendchoice_compute.cpp
	features/hwrender/computation/fuzz_compute.cpp
	features/levelmesh/computation/wallglow_compute.cpp
	features/levelmesh/computation/fogboundary_compute.cpp
	features/levelmesh/computation/seamless_compute.cpp
	features/hwrender/computation/flood_compute.cpp
	features/hwrender/computation/planemirror_compute.cpp
	features/hwrender/computation/skyportal_compute.cpp
	features/hwrender/computation/batch_compute.cpp
	features/hwrender/computation/spriteatlas_compute.cpp
	features/hwrender/computation/growbuffer_compute.cpp
	features/hwrender/computation/backendview_compute.cpp
	features/hwrender/computation/wideline_compute.cpp
	features/hwrender/computation/skylook_compute.cpp
	features/hwrender/computation/linemirror_compute.cpp
	features/hwrender/computation/stereo_compute.cpp
	features/hwrender/computation/dynlayout_compute.cpp
	features/hwrender/computation/skyfog_compute.cpp
	features/hwrender/computation/framepacing_compute.cpp
	features/hwrender/computation/texfilter_compute.cpp
	features/hwrender/computation/slotremap_compute.cpp
	features/hwrender/computation/rendererrate_compute.cpp
	features/hwrender/computation/lighttouch_compute.cpp
	features/fov-interp/fovinterp.cpp
	features/fov-interp/fovcvar.cpp
	features/quake-movement/quakemove.cpp
	features/quake-movement/elevatorjump.cpp
	features/speedometer/speedometer.cpp
	features/crosshair/crosshair.cpp
	features/corpse-slide/corpseslide.cpp
	features/level-exit/levelexit.cpp
	features/account-sessions/accountsessions.cpp
	features/join-admission/joinadmission.cpp
	features/player-leaving/playerleaving.cpp
	features/tic-pain/ticpain.cpp
	features/event-scripts/eventscripts.cpp
	features/slope-walk/slopewalk.cpp
	features/monster-stairs/monsterstairs.cpp
	features/chase-trim/chasetrim.cpp
	features/smart-chase/crowd.cpp
	features/smart-chase/follow.cpp
	features/smart-chase/smartchase.cpp
	features/smart-chase/tools.cpp
	features/smart-chase/ways.cpp
	features/smart-chase/world.cpp
	features/fine-chase/finechase.cpp
	features/fine-chase/dodge.cpp
	features/fine-chase/fly.cpp
	features/fine-chase/roam.cpp
	features/smooth-steps/smoothsteps.cpp
	features/swept-missiles/sweptmove.cpp
	features/blockmap-filter/cellarrays.cpp
	features/actor-layout/actorprefetch.cpp
	features/actor-layout/memberblocks.cpp
	features/damage-taken/damagetaken.cpp
	features/net-transport/netconditions.cpp
	features/net-transport/recvthread.cpp
	features/net-webrtc/computation/webrtcpolicy_compute.cpp
	features/net-protocol/commandcapture.cpp
	features/net-protocol/testfaults.cpp
	features/net-session/unlaggedreport.cpp
	features/net-session/syncedcvars.cpp
	features/net-replication/mapstate.cpp
	features/net-replication/actorstate.cpp
	features/net-replication/statechange.cpp
	features/net-replication/stateprints.cpp
	features/net-replication/statesounds.cpp
	features/net-replication/playerstate.cpp
	features/net-replication/rotation.cpp
	features/net-replication/translations.cpp
	features/net-replication/effects.cpp
	features/net-client/netclient.cpp
	features/net-client/ownstops.cpp
	features/net-client/rejoin.cpp
	features/dev-mode/devmode.cpp
	features/latency/latency.cpp
	features/dtoa-lock/dtoalock.cpp
	features/umapinfo/umapinfo.cpp
	features/mapinfo-id24-interlevel/interlevel.cpp
	features/autocompat/autocompat.cpp
	zzautozend.cpp
)

# [BB] To keep the delta to ZDoom small, we keep the target name 'zdoom', but
# change the label, so that it's displayed as 'Zandronum' in an IDE like VC++.
SET_TARGET_PROPERTIES( zdoom PROPERTIES PROJECT_LABEL Zandronum )

# [BB/RC] Added CREATE_PACKET_LOG
OPTION( CREATE_PACKET_LOG "A security debug feature to catch malicious packets." OFF )
IF ( CREATE_PACKET_LOG )
	ADD_DEFINITIONS( -DCREATE_PACKET_LOG )
ENDIF ( CREATE_PACKET_LOG )

set_source_files_properties( xlat/parse_xlat.cpp PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/xlat_parser.c" )
set_source_files_properties( sc_man.cpp PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/sc_man_scanner.h" )
set_source_files_properties( ${NOT_COMPILED_SOURCE_FILES} PROPERTIES HEADER_FILE_ONLY TRUE )

# [ZandroX] Exclude a sound backend's source when that backend is disabled.
if( NO_OPENAL )
	set_source_files_properties( features/openal-sound/oalsound.cpp PROPERTIES HEADER_FILE_ONLY TRUE )
endif( NO_OPENAL )

# [rc4l] features/sound-decoders: the vendored decoders build with their warnings off, since that code is not ours.
set_source_files_properties( features/sound-decoders/vendor/decoders_vendor.cpp PROPERTIES COMPILE_OPTIONS "$<IF:$<CXX_COMPILER_ID:MSVC>,/w,-w>" )

if(${CMAKE_SYSTEM_NAME} STREQUAL "SunOS")
	# [BL] Solaris requires these to be explicitly linked.
	set( ZDOOM_LIBS ${ZDOOM_LIBS} nsl socket)
endif(${CMAKE_SYSTEM_NAME} STREQUAL "SunOS")

# [BB] Added GeoIP, huffman & sqlite
# [Doruk-Aksoy] A Debug build links the Debug copies of vcpkg's libraries, as the Release ones need the Release runtime.
fua_debug_twins( ZDOOM_LINK_LIBS ${ZDOOM_LIBS} )
target_link_libraries( zdoom ${ZDOOM_LINK_LIBS} gdtoa lzma GeoIP sqlite3 zmusic )

# [rc4l] features/net-webrtc: browser players over libdatachannel, whose headers need C++17 and RTTI in the one file that includes them, since MSVC lays out std::function's callbacks differently without RTTI and the library calls them.
if( ZX_ONLINE )
	target_link_libraries( zdoom zx_webrtc_lib )
	if( MSVC )
		set_source_files_properties( features/net-webrtc/zx_webrtcserver.cpp PROPERTIES COMPILE_FLAGS "/std:c++17 /GR" )
	else()
		set_source_files_properties( features/net-webrtc/zx_webrtcserver.cpp features/net-webrtc/zx_webrtcbrowser.cpp PROPERTIES COMPILE_FLAGS "-std=c++17 -frtti" )
	endif()
endif()

# [rc4l] A browser reports its crashes from the page (features/web/webcrash.cpp, web/crashreport.js) to the same tracker, whose DSN only an official build hands it.
if( EMSCRIPTEN )
	set_source_files_properties( features/crashreport/zx_crashreport.cpp PROPERTIES HEADER_FILE_ONLY TRUE )
	target_compile_definitions( zdoom PRIVATE "ZX_SENTRY_DSN=\"${ZX_SENTRY_DSN}\"" )
endif()

# [rc4l] sentry-native crash reporting (the `sentry` target propagates its own include dirs).
if( ZX_ENABLE_SENTRY )
	target_link_libraries( zdoom sentry )
	target_compile_definitions( zdoom PRIVATE ZX_ENABLE_SENTRY "ZX_SENTRY_DSN=\"${ZX_SENTRY_DSN}\"" )
endif()
include_directories( .
	g_doom
	g_heretic
	g_hexen
	g_raven
	g_strife
	g_shared
	huffman #ZAN
	Linux
	sound
	features/openal-sound
	textures
	thingdef
	xlat
	../gdtoa
	../rnnoise/ #ZA
        ../sqlite/ #ZA
	../upnpnat/ #ST
	${CMAKE_BINARY_DIR}/gdtoa
	${SYSTEM_SOURCES_DIR}
	${SYSTEM_BACKEND_DIR} )

add_dependencies( zdoom revision_check )
# [TP]
add_dependencies( zdoom protocolspec )

# Due to some quirks, we need to do this in this order
if( NOT ZDOOM_OUTPUT_OLDSTYLE OR NO_GENERATOR_EXPRESSIONS )
	# RUNTIME_OUTPUT_DIRECTORY does not exist in CMake 2.4.
	# Linux distributions are slow to adopt 2.6. :(
	set_target_properties( zdoom PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${ZDOOM_OUTPUT_DIR} )
	set_target_properties( zdoom PROPERTIES OUTPUT_NAME ${ZDOOM_EXE_NAME} )
else( NOT ZDOOM_OUTPUT_OLDSTYLE OR NO_GENERATOR_EXPRESSIONS )
	set_target_properties( zdoom PROPERTIES
		RUNTIME_OUTPUT_NAME ${ZDOOM_EXE_NAME}
		RUNTIME_OUTPUT_DIRECTORY_RELEASE ${ZDOOM_OUTPUT_DIR}
		RUNTIME_OUTPUT_NAME_DEBUG ${ZDOOM_EXE_NAME}d
		RUNTIME_OUTPUT_DIRECTORY_DEBUG ${ZDOOM_OUTPUT_DIR}
		RUNTIME_OUTPUT_NAME_MINSIZEREL ${ZDOOM_EXE_NAME}msr
		RUNTIME_OUTPUT_DIRECTORY_MINSIZEREL ${ZDOOM_OUTPUT_DIR}
		RUNTIME_OUTPUT_NAME_RELWITHDEBINFO ${ZDOOM_EXE_NAME}rd
		RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO ${ZDOOM_OUTPUT_DIR}
	)
endif( NOT ZDOOM_OUTPUT_OLDSTYLE OR NO_GENERATOR_EXPRESSIONS )

if( MSVC )
	option( ZDOOM_GENERATE_MAPFILE "Generate .map file for debugging." OFF )
	if( ZDOOM_GENERATE_MAPFILE )
		set_target_properties(zdoom PROPERTIES LINK_FLAGS "/MANIFEST:NO /MAP")
	else( ZDOOM_GENERATE_MAPFILE )
		set_target_properties(zdoom PROPERTIES LINK_FLAGS "/MANIFEST:NO")
	endif( ZDOOM_GENERATE_MAPFILE )

	if( NO_GENERATOR_EXPRESSIONS )
		add_custom_command(TARGET zdoom POST_BUILD
			COMMAND "mt.exe" -manifest \"${CMAKE_CURRENT_SOURCE_DIR}\\win32\\zdoom.exe.manifest\" -outputresource:\"$(TargetDir)$(TargetFileName)\"\;\#1
			COMMENT "Adding manifest..."
		)
	else( NO_GENERATOR_EXPRESSIONS )
		add_custom_command(TARGET zdoom POST_BUILD
			COMMAND "mt.exe" -manifest \"${CMAKE_CURRENT_SOURCE_DIR}\\win32\\zdoom.exe.manifest\" -outputresource:\"$<TARGET_FILE:zdoom>\"\;\#1
			COMMENT "Adding manifest..."
		)
	endif( NO_GENERATOR_EXPRESSIONS )
endif( MSVC )

if( NOT WIN32 AND NOT EMSCRIPTEN )
	FILE( WRITE ${CMAKE_CURRENT_BINARY_DIR}/link-make "if [ ! -e ${ZDOOM_OUTPUT_DIR}/${ZDOOM_EXE_NAME} ]; then ln -sf ${CMAKE_CURRENT_BINARY_DIR}/${ZDOOM_EXE_NAME} ${ZDOOM_OUTPUT_DIR}/${ZDOOM_EXE_NAME}; fi" )
	add_custom_command( TARGET zdoom POST_BUILD
		COMMAND chmod +x ${CMAKE_CURRENT_BINARY_DIR}/link-make
		COMMAND /bin/sh -c ${CMAKE_CURRENT_BINARY_DIR}/link-make )
endif( NOT WIN32 AND NOT EMSCRIPTEN )

# [rc4l] The browser module: a heap that grows, a stack deep enough for the node builder, workers ready for the job pool (whose threads a page cannot start mid-frame), and main run by the page once its WebGPU device is ready.
if( EMSCRIPTEN )
	set_target_properties( zdoom PROPERTIES SUFFIX ".js" )
	target_link_options( zdoom PRIVATE
		"SHELL: -s ALLOW_MEMORY_GROWTH=1"
		"SHELL: -s INITIAL_MEMORY=256MB"
		"SHELL: -s STACK_SIZE=8MB"
		"SHELL: -s PTHREAD_POOL_SIZE=9"   # [rc4l] the job pool's workers and the game thread
		"SHELL: -s EXIT_RUNTIME=0"
		"SHELL: -s INVOKE_RUN=0"
		"SHELL: -s FORCE_FILESYSTEM=1"
		"SHELL: -s EXPORTED_RUNTIME_METHODS=callMain,ccall,FS,IDBFS"
		"SHELL: -s EXPORTED_FUNCTIONS=_main,_fua_command,_fua_write_config"
		"SHELL: -lidbfs.js"
		"SHELL:--post-js \"${CMAKE_CURRENT_SOURCE_DIR}/features/net-webrtc/heapviews.js\""   # [rc4l] fresh heap views for datachannel-wasm
		"SHELL:--post-js \"${CMAKE_CURRENT_SOURCE_DIR}/features/openal-sound/webqueue.js\""   # [rc4l] Emscripten's OpenAL, corrected
		"-Wl,--wrap=exit" )
	set_property( TARGET zdoom APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/features/net-webrtc/heapviews.js" "${CMAKE_CURRENT_SOURCE_DIR}/features/openal-sound/webqueue.js" )
endif()
if( "${CMAKE_CXX_COMPILER_ID}" STREQUAL "GNU" OR "${CMAKE_CXX_COMPILER_ID}" STREQUAL "Clang" )
	# Need to enable intrinsics for this file.
	if( SSE_MATTERS )
		set_source_files_properties( x86.cpp PROPERTIES COMPILE_FLAGS "-msse2 -mmmx" )
	endif( SSE_MATTERS )
endif( "${CMAKE_CXX_COMPILER_ID}" STREQUAL "GNU" OR "${CMAKE_CXX_COMPILER_ID}" STREQUAL "Clang" )

# [EP/BB]
if ( RELEASE_WITH_DEBUG_FILE )
	if(  MSVC )
		set_target_properties( zdoom PROPERTIES
			COMPILE_PDB_NAME ${ZDOOM_EXE_NAME}
			COMPILE_PDB_OUTPUT_DIRECTORY ${ZDOOM_OUTPUT_DIR}
		)
	else ( MSVC )
		add_custom_command(TARGET zdoom POST_BUILD
			COMMAND ${CMAKE_OBJCOPY} --only-keep-debug ${ZDOOM_OUTPUT_DIR}/${ZDOOM_EXE_NAME} ${ZDOOM_OUTPUT_DIR}/${ZDOOM_EXE_NAME}.debug
			COMMAND ${CMAKE_STRIP} --strip-debug --strip-unneeded ${ZDOOM_OUTPUT_DIR}/${ZDOOM_EXE_NAME}
			COMMAND ${CMAKE_OBJCOPY} --add-gnu-debuglink ${ZDOOM_OUTPUT_DIR}/${ZDOOM_EXE_NAME}.debug ${ZDOOM_OUTPUT_DIR}/${ZDOOM_EXE_NAME}
			COMMENT "Creating '${ZDOOM_EXE_NAME}.debug' ..."
		)
	endif ( MSVC )
endif ( RELEASE_WITH_DEBUG_FILE )

# [rc4l] Windows debug symbols for crash symbolication: /Z7 emits debug info and /DEBUG makes the
# linker write zandronum.pdb next to the exe. Applied per-target on purpose -- overriding the global
# CMAKE_CXX_FLAGS wipes MSVC's default /DWIN32 /D_WINDOWS defines and breaks the build. Gated on
# ZX_WITH_SYMBOLS so dev/PR builds stay lean.
# [rc4l] /Z7 and not /Zi, since /Zi's shared compile-time PDB failed the first release built through sccache (C1041), and /Z7 keeps each object's debug info in the object for the linker to gather.
if ( ZX_WITH_SYMBOLS AND MSVC )
	target_compile_options( zdoom PRIVATE /Z7 )
	target_link_options( zdoom PRIVATE /DEBUG )
endif()

# [TP] Generate the servercommands.cpp and servercommands.h files.
include_directories(${CMAKE_BINARY_DIR})
add_custom_target( protocolspec ALL
	COMMAND ${PYTHON_EXECUTABLE}
		"${CMAKE_SOURCE_DIR}/protocolspec/generator/codegenerator.py"
		--spec "${CMAKE_SOURCE_DIR}/protocolspec/spec.txt"
		--source "${CMAKE_SOURCE_DIR}/src/network/servercommands.cpp"
		--header "${CMAKE_SOURCE_DIR}/src/network/servercommands.h"
	WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/protocolspec/generator" )

# [BB]
if ( WIN32 )
	option( USE_G15 "Logitech G15 support" OFF )
	if ( USE_G15 )
		add_definitions( -DUSE_G15 )
		find_library( LGLCD_LIBRARY lgLcd )
		if ( NOT LGLCD_LIBRARY )
			message( SEND_ERROR "Could not find lgLcd library" )
		endif ( NOT LGLCD_LIBRARY )
		target_link_libraries( zdoom ${LGLCD_LIBRARY} )
		if ( MSVC )
			# [BB] My lgLcd library version is not compatible with SAFESEH.
			set( CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} /SAFESEH:NO" )
		endif ( MSVC )
	endif ( USE_G15 )
endif ( WIN32 )

source_group("Assembly Files\\ia32" REGULAR_EXPRESSION "^${CMAKE_CURRENT_SOURCE_DIR}/asm_ia32/.+")
source_group("Assembly Files\\x86_64" REGULAR_EXPRESSION "^${CMAKE_CURRENT_SOURCE_DIR}/asm_x86_64/.+")
source_group("Audio Files" REGULAR_EXPRESSION "^${CMAKE_CURRENT_SOURCE_DIR}/sound/.+")
source_group("Decorate++" REGULAR_EXPRESSION "^${CMAKE_CURRENT_SOURCE_DIR}/thingdef/.+")
source_group("FraggleScript" REGULAR_EXPRESSION "^${CMAKE_CURRENT_SOURCE_DIR}/fragglescript/.+")
source_group("Games\\Doom Game" REGULAR_EXPRESSION "^${CMAKE_CURRENT_SOURCE_DIR}/g_doom/.+")
source_group("Games\\Heretic Game" REGULAR_EXPRESSION "^${CMAKE_CURRENT_SOURCE_DIR}/g_heretic/.+")
source_group("Games\\Hexen Game" REGULAR_EXPRESSION "^${CMAKE_CURRENT_SOURCE_DIR}/g_hexen/.+")
source_group("Games\\Raven Shared" REGULAR_EXPRESSION "^${CMAKE_CURRENT_SOURCE_DIR}/g_raven/.+")
source_group("Games\\Strife Game" REGULAR_EXPRESSION "^${CMAKE_CURRENT_SOURCE_DIR}/g_strife/.+")
source_group("Intermission" REGULAR_EXPRESSION "^${CMAKE_CURRENT_SOURCE_DIR}/intermission/.+")
source_group("Menu" REGULAR_EXPRESSION "^${CMAKE_CURRENT_SOURCE_DIR}/menu/.+")
source_group("Materials\\HQ Resize" REGULAR_EXPRESSION "^${CMAKE_CURRENT_SOURCE_DIR}/features/materials/hqnx/.+")
source_group("Materials\\HQ Resize Assembly version" REGULAR_EXPRESSION "^${CMAKE_CURRENT_SOURCE_DIR}/features/materials/hqnx_asm/.+")
source_group("Render Core\\Render Headers" REGULAR_EXPRESSION "^${CMAKE_CURRENT_SOURCE_DIR}/r_.+\\.h$")
source_group("Render Core\\Render Sources" REGULAR_EXPRESSION "^${CMAKE_CURRENT_SOURCE_DIR}/r_.+\\.cpp$")
source_group("Render Data\\Resource Headers" REGULAR_EXPRESSION "^${CMAKE_CURRENT_SOURCE_DIR}/r_data/.+\\.h$")
source_group("Render Data\\Resource Sources" REGULAR_EXPRESSION "^${CMAKE_CURRENT_SOURCE_DIR}/r_data/.+\\.cpp$")
source_group("Render Data\\Textures" REGULAR_EXPRESSION "^${CMAKE_CURRENT_SOURCE_DIR}/textures/.+")
source_group("Render Interface" FILES r_defs.h r_renderer.h r_sky.cpp r_sky.h r_state.h r_utility.cpp r_utility.h)
source_group("Resource Files" REGULAR_EXPRESSION "^${CMAKE_CURRENT_SOURCE_DIR}/resourcefiles/.+")
source_group("POSIX Files" REGULAR_EXPRESSION "^${CMAKE_CURRENT_SOURCE_DIR}/posix/.+")
source_group("SFMT" REGULAR_EXPRESSION "^${CMAKE_CURRENT_SOURCE_DIR}/sfmt/.+")
source_group("Shared Game" REGULAR_EXPRESSION "^${CMAKE_CURRENT_SOURCE_DIR}/g_shared/.+")
source_group("Versioning" FILES version.h win32/zdoom.rc)
source_group("Win32 Files" REGULAR_EXPRESSION "^${CMAKE_CURRENT_SOURCE_DIR}/win32/.+")
source_group("Xlat" REGULAR_EXPRESSION "^${CMAKE_CURRENT_SOURCE_DIR}/xlat/.+" FILES ${CMAKE_CURRENT_BINARY_DIR}/xlat_parser.c ${CMAKE_CURRENT_BINARY_DIR}/xlat_parser.h)
source_group("Source Files" FILES ${CMAKE_CURRENT_BINARY_DIR}/sc_man_scanner.h sc_man_scanner.re)

# [BB] Zandronum specific source groups
source_group("Bots" FILES astar.cpp astar.h REGULAR_EXPRESSION "^${CMAKE_CURRENT_SOURCE_DIR}/bot.+")
source_group("Network\\Client" REGULAR_EXPRESSION "^${CMAKE_CURRENT_SOURCE_DIR}/cl_.+")
source_group("Network\\Misc" REGULAR_EXPRESSION "^${CMAKE_CURRENT_SOURCE_DIR}/network.+")
source_group("Network\\Server" REGULAR_EXPRESSION "^${CMAKE_CURRENT_SOURCE_DIR}/sv_.+")
source_group("Network\\Protocol\\Specs" REGULAR_EXPRESSION "^${CMAKE_SOURCE_DIR}/protocolspec/.+\\.txt$")
source_group("Network\\Protocol\\Generator" REGULAR_EXPRESSION "^${CMAKE_SOURCE_DIR}/protocolspec/generator/.+")

# [rc4l] Native MCP "programmable engine" control bridge -- DEV/TEST ONLY, gated OFF by default so
# release binaries ship without it (no remote-control surface). Enable with -DFUA_MCP_BRIDGE=ON.
# mcp_bridge.cpp = transport/lifecycle (header-pure); mcp_rpc.cpp = typed RPC dispatch + determinism/
# state/session handlers (engine-facing); the rest are reader/crash/input/hud backends.
# [rc4l] Without the backend its entry points answer that there is none, so GL carries every frame.
if( NOT FUA_DILIGENT )
	target_sources( zdoom PRIVATE features/hwrender/backendstubs.cpp )
endif()

# [rc4l] Diligent (Vulkan) backend for the renderer swap -- see features/hwrender/diligent/.
# The probe is the only consumer today; it proves the library links and a device creates in-process.
if( FUA_DILIGENT )
	# [rc4l] The sources that include Diligent's headers, listed once for the build and the C++17 flag below.
	set( FUA_DILIGENT_SOURCES features/hwrender/diligent/dgprobe.cpp features/hwrender/diligent/dgmemory.cpp features/hwrender/diligent/dggputimer.cpp features/hwrender/diligent/dggpuload.cpp features/hwrender/diligent/dgdevice_vk.cpp features/hwrender/diligent/dgdevice_wgpu.cpp features/hwrender/diligent/dgdevice_gl.cpp features/hwrender/diligent/dgdevice_d3d.cpp features/hwrender/diligent/dgglsl.cpp features/hwrender/diligent/dgwindow.cpp features/hwrender/diligent/dgscene.cpp features/hwrender/diligent/dg2d.cpp features/hwrender/diligent/dglights.cpp features/hwrender/diligent/dgsky.cpp features/hwrender/diligent/dgskyportal.cpp features/hwrender/diligent/dgskylooks.cpp features/hwrender/diligent/dgpipelines.cpp features/hwrender/diligent/dgdynamic.cpp features/hwrender/diligent/dgmodelgeo.cpp features/hwrender/diligent/dgatlas.cpp features/hwrender/diligent/dgupload.cpp features/hwrender/diligent/dgviews.cpp features/hwrender/diligent/dgviewtargets.cpp features/hwrender/diligent/dgcamera.cpp features/hwrender/diligent/dgframe.cpp features/hwrender/diligent/dgdiag.cpp features/hwrender/diligent/dgdecals.cpp features/hwrender/diligent/dghorizon.cpp features/hwrender/diligent/dgtexture.cpp features/hwrender/diligent/dgtarget.cpp features/hwrender/diligent/dgwipe.cpp features/hwrender/diligent/dglines.cpp features/hwrender/diligent/dgstereo.cpp features/hwrender/diligent/dgpostprocess.cpp )
	# [rc4l] Each platform's window for it: Win32, Cocoa with a Metal layer through MoltenVK, or SDL2 on X11 and Wayland.
	if( EMSCRIPTEN )
		# [rc4l] The browser's canvas, drawn on through WebGPU alone.
		set( FUA_DILIGENT_PLATFORM_SOURCES features/hwrender/diligent/dgweb.cpp features/hwrender/diligent/dghelpers_none.cpp )
		set( FUA_DILIGENT_PLATFORM PLATFORM_WEB=1 PLATFORM_EMSCRIPTEN=1 )
		set( FUA_DILIGENT_PLATFORM_DIR Emscripten )
	elseif( WIN32 )
		set( FUA_DILIGENT_PLATFORM_SOURCES features/hwrender/diligent/dgwin32.cpp )
		set( FUA_DILIGENT_PLATFORM PLATFORM_WIN32=1 )
		set( FUA_DILIGENT_PLATFORM_DIR Win32 )
	elseif( APPLE )
		if( NOT ZX_COCOA_BACKEND )
			message( FATAL_ERROR "The Vulkan backend on macOS draws through the Cocoa backend: configure with -DZX_COCOA_BACKEND=ON." )
		endif()
		set( FUA_DILIGENT_PLATFORM_SOURCES features/hwrender/diligent/dgcocoa.mm features/hwrender/diligent/dghelpers_none.cpp )
		set( FUA_DILIGENT_PLATFORM PLATFORM_MACOS=1 PLATFORM_APPLE=1 )
		set( FUA_DILIGENT_PLATFORM_DIR Apple )
		set_source_files_properties( features/hwrender/diligent/dgcocoa.mm PROPERTIES COMPILE_OPTIONS "-fno-objc-arc" )
		target_link_libraries( zdoom "-framework QuartzCore" "-framework Metal" )
	else()
		set( FUA_DILIGENT_PLATFORM_SOURCES features/hwrender/diligent/dgsdl.cpp features/hwrender/diligent/dghelpers_none.cpp )
		set( FUA_DILIGENT_PLATFORM PLATFORM_LINUX=1 )
		set( FUA_DILIGENT_PLATFORM_DIR Linux )
	endif()
	target_sources( zdoom PRIVATE ${FUA_DILIGENT_SOURCES} ${FUA_DILIGENT_PLATFORM_SOURCES} )
	# [rc4l] Diligent's RefCountedObjectImpl.hpp uses std::align_val_t (aligned new), which is C++17.
	# The engine compiles at C++14, and raising the whole tree for one dependency is exactly the kind
	# of change that breaks something unrelated three files away -- so the bump is confined to the one
	# translation unit that includes Diligent headers.
	if( MSVC )
		set_source_files_properties( ${FUA_DILIGENT_SOURCES} PROPERTIES COMPILE_FLAGS "/std:c++17" )
	else()
		set_source_files_properties( ${FUA_DILIGENT_SOURCES} PROPERTIES COMPILE_FLAGS "-std=c++17" )
	endif()
	target_compile_definitions( zdoom PRIVATE FUA_DILIGENT ${FUA_DILIGENT_PLATFORM} )
	# [rc4l] Vulkan everywhere but the browser; volk for the entry points Diligent loaded, which dgdevice_vk.cpp reads the device's limits through.
	if( NOT EMSCRIPTEN )
		target_compile_definitions( zdoom PRIVATE FUA_DILIGENT_VULKAN )
		target_link_libraries( zdoom Diligent-GraphicsEngineVk-static volk::volk Vulkan::Headers )
	endif()
	if( FUA_WEBGPU )
		target_compile_definitions( zdoom PRIVATE FUA_WEBGPU )
		target_link_libraries( zdoom Diligent-GraphicsEngineWebGPU-static )
		target_include_directories( zdoom PRIVATE "${CMAKE_SOURCE_DIR}/../../deps/DiligentCore/Graphics/GraphicsEngineWebGPU/interface" )
		# [rc4l] webgpu.h for dgdevice_wgpu.cpp's own calls, which a browser build has from Emscripten.
		if( NOT EMSCRIPTEN )
			target_link_libraries( zdoom dawn_headers )
		endif()
	endif()
	# [Doruk-Aksoy] OpenGL beside Vulkan, with glslang and SPIRV-Cross for dgglsl.cpp's translation of the backend's Vulkan GLSL into GL's.
	if( FUA_OPENGL )
		target_compile_definitions( zdoom PRIVATE FUA_DILIGENT_OPENGL )
		target_link_libraries( zdoom Diligent-GraphicsEngineOpenGL-static Diligent-ShaderTools spirv-cross-glsl )
		target_include_directories( zdoom PRIVATE "${CMAKE_SOURCE_DIR}/../../deps/DiligentCore/Graphics/GraphicsEngineOpenGL/interface" )
	endif()
	# [Doruk-Aksoy] Direct3D 12 and 11 beside Vulkan on Windows, with glslang and SPIRV-Cross for dgglsl.cpp's translation of the backend's Vulkan GLSL into HLSL.
	if( FUA_DIRECT3D )
		target_compile_definitions( zdoom PRIVATE FUA_DILIGENT_D3D FUA_DILIGENT_D3D12 FUA_DILIGENT_D3D11 )
		target_link_libraries( zdoom Diligent-GraphicsEngineD3D12-static Diligent-GraphicsEngineD3D11-static Diligent-ShaderTools spirv-cross-hlsl spirv-cross-glsl )
		target_include_directories( zdoom PRIVATE
			"${CMAKE_SOURCE_DIR}/../../deps/DiligentCore/Graphics/GraphicsEngineD3D12/interface"
			"${CMAKE_SOURCE_DIR}/../../deps/DiligentCore/Graphics/GraphicsEngineD3D11/interface"
			"${CMAKE_SOURCE_DIR}/../../deps/DiligentCore/Graphics/GraphicsEngineD3DBase/interface" )
		# [Doruk-Aksoy] DXC beside the exe as one matched pair from the newest SDK bin folder holding both, since Redist/D3D pairs a 2019 dxcompiler.dll with a newer dxil.dll that rejects its output.
		set( FUA_DXC_DIR "" )
		file( GLOB FUA_DXC_CANDIDATES LIST_DIRECTORIES true "C:/Program Files (x86)/Windows Kits/10/bin/10.*" )
		list( SORT FUA_DXC_CANDIDATES COMPARE NATURAL ORDER DESCENDING )
		foreach( candidate ${FUA_DXC_CANDIDATES} )
			if( NOT FUA_DXC_DIR AND EXISTS "${candidate}/x64/dxcompiler.dll" AND EXISTS "${candidate}/x64/dxil.dll" )
				set( FUA_DXC_DIR "${candidate}/x64" )
			endif()
		endforeach()
		if( FUA_DXC_DIR )
			message( STATUS "Direct3D 12 compiles with DXC from ${FUA_DXC_DIR}" )
			add_custom_command( TARGET zdoom POST_BUILD
				COMMAND ${CMAKE_COMMAND} -E copy_if_different "${FUA_DXC_DIR}/dxcompiler.dll" "${FUA_DXC_DIR}/dxil.dll" "$<TARGET_FILE_DIR:zdoom>" )
		else()
			message( STATUS "No dxcompiler.dll and dxil.dll pair in the Windows SDK's bin folders: Direct3D 12 compiles with FXC" )
		endif()
	endif()
	target_include_directories( zdoom PRIVATE
		"${CMAKE_SOURCE_DIR}/../../deps/DiligentCore/Graphics/GraphicsEngineVulkan/interface"
		"${CMAKE_SOURCE_DIR}/../../deps/DiligentCore/Graphics/GraphicsEngine/interface"
		"${CMAKE_SOURCE_DIR}/../../deps/DiligentCore/Common/interface"
		"${CMAKE_SOURCE_DIR}/../../deps/DiligentCore/Platforms/interface"
		"${CMAKE_SOURCE_DIR}/../../deps/DiligentCore/Platforms/${FUA_DILIGENT_PLATFORM_DIR}/interface"
		"${CMAKE_SOURCE_DIR}/../../deps/DiligentCore/Graphics/GraphicsAccessories/interface"
		"${CMAKE_SOURCE_DIR}/../../deps/DiligentCore/Graphics/GraphicsTools/interface"
		"${CMAKE_SOURCE_DIR}/../../deps/DiligentCore/Primitives/interface" )
endif()

# [Doruk-Aksoy] The telemetry registry, allocation tracking and census only in a diagnostics build; without them telemetry.h's calls are inline no-ops.
if( FUA_DIAGNOSTICS )
	target_sources( zdoom PRIVATE features/telemetry/telemetry.cpp features/telemetry/allocwatch.cpp features/telemetry/census.cpp )
	target_compile_definitions( zdoom PRIVATE FUA_DIAGNOSTICS )
endif()

if( FUA_MCP_BRIDGE )
	target_sources( zdoom PRIVATE mcp_bridge.cpp mcp_rpc.cpp mcp_crash.cpp mcp_event.cpp mcp_renderinfo.cpp mcp_hud.cpp mcp_ticprof.cpp mcp_simtrace.cpp mcp_acsprofile.cpp mcp_sample.cpp )
	target_compile_definitions( zdoom PRIVATE FUA_MCP_BRIDGE )
endif()

# [rc4l] Pure Compute* helpers extracted for testability live in computation/ folders as
# *_compute.cpp. They register no classes, so link order is irrelevant — pull them all in
# via a glob so a new computation needs no CMake edit. (The engine build uses an explicit
# source list; this glob is safe because these TUs never use IMPLEMENT_CLASS.)
file( GLOB_RECURSE ZX_COMPUTE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*_compute.cpp" )
target_sources( zdoom PRIVATE ${ZX_COMPUTE_SOURCES} )

# [Kaori-Chani] features/net-snapshot's engine-side layers, an OBJECT library so that each got the
# real compiler against the real ported headers as step 2 landed it, with the engine's own include
# directories and definitions, which this directory's scope already supplies. The game links them
# now; nothing calls into them until step 3's hooks, so the module is in the binary and inert.
#
# In ALL on purpose: a layer that stops compiling should stop the build rather than wait to be
# noticed. Its prerequisites are the engine's own, since the layers reach the generated
# servercommands.h through network/netcommand.h.
add_library( netsnapshot_layers OBJECT
	features/net-snapshot/capture.cpp
	features/net-snapshot/report.cpp
	features/net-snapshot/clienttrack.cpp
	features/net-snapshot/viewpoints.cpp
	features/net-snapshot/apply.cpp
	features/net-snapshot/entities.cpp
	features/net-snapshot/ghostactor.cpp
	features/net-snapshot/localpred.cpp
	features/net-snapshot/lead.cpp
	features/net-snapshot/missilelog.cpp
	features/net-snapshot/missilerun.cpp
	features/net-snapshot/movers.cpp
	features/net-snapshot/polyobj.cpp
	features/net-snapshot/record.cpp
# [Kaori-Chani] The format layer, which the tests have built all along and the game needs now that
# it links the rest: a .zsnap frame is zstd, built above as fua_zstd.
	features/net-snapshot/recordread.cpp
	features/net-snapshot/stream.cpp
	features/net-snapshot/csnap_replay.cpp
	features/net-snapshot/selftest.cpp
	features/net-snapshot/fuzz.cpp
	features/net-snapshot/formattest.cpp )
add_dependencies( netsnapshot_layers revision_check protocolspec )
# [Kaori-Chani] zdoom's target-scoped definitions and include paths, copied by property, so the
# layers build under the game's own settings and no struct differs now that it links them.
target_compile_definitions( netsnapshot_layers
	PRIVATE $<TARGET_PROPERTY:zdoom,COMPILE_DEFINITIONS> )
target_include_directories( netsnapshot_layers
	PRIVATE $<TARGET_PROPERTY:zdoom,INCLUDE_DIRECTORIES> )
# [Kaori-Chani] COMPILE_OPTIONS (/Z7) is not copied: it changes debug info, not meaning.

# [Kaori-Chani] The module joins the game, which is what lets po_man.cpp's vtables find the five
# polyobject classes' Snap* bodies in polyobj.cpp.
target_link_libraries( zdoom netsnapshot_layers )

