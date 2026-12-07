// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] libcurl fetches on worker threads held against the process exit, which cleans OpenSSL up while a TLS handshake may still be using it (zx_httpsget.cpp, zx_httpfile.cpp).

#ifndef ZX_CURLEXIT_H
#define ZX_CURLEXIT_H

namespace zx { namespace net {

// [Doruk-Aksoy] Whether a fetch may start, false once exit has begun; each true is paired with EndCurlFetch.
bool BeginCurlFetch();
// [Doruk-Aksoy] After the fetch's curl_easy_init, which initialises OpenSSL, so the exit's wait is registered after OpenSSL's cleanup and runs before it.
void CurlInitialised();
// [Doruk-Aksoy] Whether a running fetch should stop, asked from its transfer-info callback.
bool CurlFetchAborted();
void EndCurlFetch();

}} // namespace zx::net

#endif // ZX_CURLEXIT_H
