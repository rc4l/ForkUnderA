// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] A browser build's features/net: no HTTPS fetch of its own and no IPv6 lookup, and a WAD fetched by the page, from its own site or over its server's WebRTC connection, rather than by curl.

#include "features/net/zx_httpfile.h"
#include "features/net/zx_httpsget.h"
#include "features/net/zx_pagecopy.h"
#include "features/net/zx_resolve.h"
#include "doomtype.h"
#include "networkshared.h"

#include <emscripten.h>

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

// [rc4l] From the page's own site (web/site.js) or a server's own data channel, the installed fetcher's; every other source answers as a failure so the next is tried.
HttpFileResult HttpGetToFile( const char *url, const char *destPath, long long maxBytes, HttpFileProgressProc onProgress, void *user )
{
	const int copy = MAIN_THREAD_EM_ASM_INT({ return Module.fuaSite ? Module.fuaSite(UTF8ToString($0), UTF8ToString($1), $2) : 0; }, url, destPath, static_cast<double>( maxBytes ));
	if ( copy != 0 )
		return FollowPageCopy( copy, destPath, onProgress, user );
	if ( g_BrowserFetcher == NULL )
		return HttpFileResult::NetworkError;
	return g_BrowserFetcher( url, destPath, maxBytes, onProgress, user );
}

} // namespace zx
