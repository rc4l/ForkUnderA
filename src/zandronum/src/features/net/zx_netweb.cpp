// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] A browser build's features/net: no HTTPS fetch of its own and no IPv6 lookup, and a WAD fetched over its server's WebRTC connection rather than by curl.

#include "features/net/zx_httpfile.h"
#include "features/net/zx_httpsget.h"
#include "features/net/zx_resolve.h"
#include "features/net-webrtc/zx_webrtcfetch.h"
#include "features/net-webrtc/computation/httpresponse_compute.h"
#include "features/net-webrtc/computation/webrtcpolicy_compute.h"
#include "doomtype.h"
#include "networkshared.h"

namespace zx {

// [rc4l] The page cannot reach other sites without their leave, so the registry list and the like keep what the build shipped with.
bool HttpsGet( const char *, const char *, char *, int )
{
	return false;
}

bool ResolveHostV6( const char *, NETADDRESS_s & )
{
	return false;
}

// [rc4l] Only a server's own download address, which a browser build gives as its game address, is reachable; a mirror elsewhere answers as a failure so the next source is tried.
HttpFileResult HttpGetToFile( const char *url, const char *destPath, long long maxBytes, HttpFileProgressProc onProgress, void *user )
{
	std::string authority, path;
	NETADDRESS_s server;
	if ( url == NULL || !webrtc::ComputeSplitHttpUrl( url, authority, path ) || !webrtc::ComputeIsNumericAddress( authority ) || !server.LoadFromString( authority.c_str( )))
		return HttpFileResult::NetworkError;
	return webrtc::FetchFromServer( server, path, destPath, maxBytes, onProgress, user );
}

} // namespace zx
