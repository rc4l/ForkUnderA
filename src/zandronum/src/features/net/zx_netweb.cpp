// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] A browser build's features/net: no HTTPS fetch of its own and no IPv6 lookup, and a WAD fetched over its server's WebRTC connection rather than by curl.

#include "features/net/zx_httpfile.h"
#include "features/net/zx_httpsget.h"
#include "features/net/zx_resolve.h"
#include "doomtype.h"
#include "networkshared.h"

namespace zx {

// [rc4l] Who fetches for HttpGetToFile (SetBrowserFetcher), none until features/net-webrtc installs itself.
static BrowserFetcher g_BrowserFetcher = NULL;

void SetBrowserFetcher( BrowserFetcher fetcher )
{
	g_BrowserFetcher = fetcher;
}

// [rc4l] The page cannot reach other sites without their leave, so the registry list and the like keep what the build shipped with.
bool HttpsGet( const char *, const char *, char *, int )
{
	return false;
}

bool ResolveHostV6( const char *, NETADDRESS_s & )
{
	return false;
}

// [rc4l] Only what the installed fetcher reaches, a server's own data channel; with none, every source answers as a failure so the next is tried.
HttpFileResult HttpGetToFile( const char *url, const char *destPath, long long maxBytes, HttpFileProgressProc onProgress, void *user )
{
	if ( g_BrowserFetcher == NULL )
		return HttpFileResult::NetworkError;
	return g_BrowserFetcher( url, destPath, maxBytes, onProgress, user );
}

} // namespace zx
