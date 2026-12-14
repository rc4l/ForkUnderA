// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/net/computation/httpstatus_compute.h"

namespace zx { namespace net {

HttpFileResult ComputeHttpStatusResult(int status)
{
	if (status >= 200 && status < 300) return HttpFileResult::Ok;
	if (status == 404 || status == 410) return HttpFileResult::NotFound;
	if (status == 503) return HttpFileResult::Busy;
	return HttpFileResult::HttpError;
}

}} // namespace zx::net
