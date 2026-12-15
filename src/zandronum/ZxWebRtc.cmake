# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 rc4l

# [rc4l] Browser players' WebRTC (src/features/net-webrtc) as the target zx_webrtc_lib: libdatachannel natively and datachannel-wasm in a browser build, both from deps/.
if( TARGET zx_webrtc_lib )
	return( )
endif( )
get_filename_component( ZX_WEBRTC_DEPS "${CMAKE_CURRENT_LIST_DIR}/../../deps" ABSOLUTE )
add_library( zx_webrtc_lib INTERFACE )
if( EMSCRIPTEN )
	add_subdirectory( "${ZX_WEBRTC_DEPS}/datachannel-wasm" "${CMAKE_BINARY_DIR}/datachannel-wasm" EXCLUDE_FROM_ALL )
	target_link_libraries( zx_webrtc_lib INTERFACE datachannel-wasm )
else( )
	# [rc4l] Data channels and the registry's WebSocket only, so no media stack (libsrtp) is built.
	set( NO_MEDIA ON CACHE BOOL "" FORCE )
	set( NO_EXAMPLES ON CACHE BOOL "" FORCE )
	set( NO_TESTS ON CACHE BOOL "" FORCE )
	# [rc4l] Static unless the build says otherwise, since libdatachannel's option() would otherwise create BUILD_SHARED_LIBS ON for the whole build and turn the engine's own libraries added after it (gdtoa, lzma, sqlite3) into .so files no package carries.
	if( NOT DEFINED BUILD_SHARED_LIBS )
		set( BUILD_SHARED_LIBS OFF CACHE BOOL "Build shared libraries" )
	endif( )
	# [rc4l] Without the including project's -std (the registry's -std=c++14), since CMake adds no C++17 flag of its own where the compiler's default already meets libdatachannel's, and the older one would then win.
	set( ZX_WEBRTC_CXX_FLAGS "${CMAKE_CXX_FLAGS}" )
	string( REGEX REPLACE "-std=[^ ]*" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}" )
	add_subdirectory( "${ZX_WEBRTC_DEPS}/libdatachannel" "${CMAKE_BINARY_DIR}/libdatachannel" EXCLUDE_FROM_ALL )
	set( CMAKE_CXX_FLAGS "${ZX_WEBRTC_CXX_FLAGS}" )
	# [rc4l] libdatachannel casts its channels with dynamic_pointer_cast, so it keeps the RTTI the engine's flags turn off.
	if( MSVC )
		target_compile_options( datachannel-static PRIVATE /GR )
	else( )
		target_compile_options( datachannel-static PRIVATE -frtti )
	endif( )
	target_link_libraries( zx_webrtc_lib INTERFACE LibDataChannel::LibDataChannelStatic )
endif( )
