// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/iwad-registry/computation/iwadregistry_compute.h"

#include <algorithm>
#include <sstream>

namespace
{

char LowerAscii(char c)
{
	return (c >= 'A' && c <= 'Z') ? char(c - 'A' + 'a') : c;
}

bool IsHexDigit(char c)
{
	return ((c >= '0') && (c <= '9')) || ((c >= 'a') && (c <= 'f')) || ((c >= 'A') && (c <= 'F'));
}

// No trailing separator of either kind, normalised to '/' so the store has one shape everywhere.
std::string WithoutTrailingSlash(const std::string &s)
{
	std::string out = s;
	while (!out.empty() && ((out[out.size() - 1] == '/') || (out[out.size() - 1] == '\\')))
		out.erase(out.size() - 1);
	return out;
}

} // namespace

namespace zx
{

std::string NormalizeDigest(const std::string &sha256Hex)
{
	// Exactly 64, since anything else is not a SHA-256 and so not an identity to file under.
	if (sha256Hex.size() != 64)
		return std::string();

	std::string out;
	out.reserve(64);

	for (size_t i = 0; i < sha256Hex.size(); ++i)
	{
		if (!IsHexDigit(sha256Hex[i]))
			return std::string();

		out.push_back(LowerAscii(sha256Hex[i]));
	}

	return out;
}

bool IsSafeStoreName(const std::string &fileName)
{
	if (fileName.empty())
		return false;

	// "." and ".." are places rather than names, and a leaf of ".." would put the copy in the folder
	// above its digest, where every other digest's folder lives.
	if ((fileName == ".") || (fileName == ".."))
		return false;

	for (size_t i = 0; i < fileName.size(); ++i)
	{
		const char c = fileName[i];

		if ((c == '/') || (c == '\\'))
			return false;

		// A colon is a drive or an NTFS stream, and both leave the folder we meant to write in.
		if (c == ':')
			return false;

		// Control characters never appear in a name anyone typed, and do appear in one somebody
		// built to be mishandled.
		if ((unsigned char)c < 0x20)
			return false;
	}

	return true;
}

std::string IwadStoreDir(const std::string &root, const std::string &sha256Hex)
{
	const std::string digest = NormalizeDigest(sha256Hex);
	if (digest.empty() || root.empty())
		return std::string();

	return WithoutTrailingSlash(root) + "/iwads/" + digest;
}

std::string IwadStorePath(const std::string &root, const std::string &sha256Hex,
                          const std::string &fileName)
{
	if (!IsSafeStoreName(fileName))
		return std::string();

	const std::string dir = IwadStoreDir(root, sha256Hex);
	if (dir.empty())
		return std::string();

	return dir + "/" + fileName;
}

std::vector<IwadRecord> ComputeIwadRecords(const std::string &text)
{
	std::vector<IwadRecord> out;
	std::istringstream lines(text);
	std::string line;

	while (std::getline(lines, line))
	{
		std::istringstream fields(line);
		IwadRecord record;
		if (!(fields >> record.size >> record.mtime >> record.digest) || (fields.get() != ' '))
			continue;

		std::getline(fields, record.path);
		record.digest = NormalizeDigest(record.digest);
		if (!record.path.empty() && !record.digest.empty())
			out.push_back(record);
	}

	return out;
}

std::string ComputeIwadRecordsText(const std::vector<IwadRecord> &records)
{
	std::ostringstream out;
	for (size_t i = 0; i < records.size(); ++i)
		out << records[i].size << ' ' << records[i].mtime << ' ' << records[i].digest << ' ' << records[i].path << '\n';
	return out.str();
}

std::string ComputeIwadRecordedDigest(const std::vector<IwadRecord> &records, const std::string &path,
                                      long long size, long long mtime)
{
	const std::vector<IwadRecord>::const_iterator at = std::find_if(records.begin(), records.end(),
		[&](const IwadRecord &r) { return (r.path == path) && (r.size == size) && (r.mtime == mtime); });
	return (at != records.end()) ? at->digest : std::string();
}

void ComputeIwadRecordAdd(std::vector<IwadRecord> &records, const IwadRecord &record, size_t cap)
{
	records.erase(std::remove_if(records.begin(), records.end(),
		[&](const IwadRecord &r) { return r.path == record.path; }), records.end());
	records.push_back(record);
	if (records.size() > cap)
		records.erase(records.begin(), records.end() - cap);
}

} // namespace zx
