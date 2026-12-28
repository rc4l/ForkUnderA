// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Joining a server from the browser: work out which files it wants, get the ones we are
// missing, and reload onto that set already connected.
//
// The WAD search is NOT reimplemented here. D_AddFile resolves a bare name through BaseFileSearch --
// the same lookup the command line uses, covering the progdir, the configured search paths and
// DOOMWADDIR -- and returns false when it cannot find one. So "do we have this?" and "where is it?"
// are the same call, and a player's WADs are found wherever the engine would already have found them.
// It is also why a downloaded file needs no special case: features/wad-download registers its folder
// as a search path, so the retry after a download finds it exactly like any other WAD.
//
// The reload goes through zx::wadreload rather than `restart -connect ... -file ...` (what the old
// browser did) because RequestReload validates the whole set BEFORE tearing the running game down. A
// truncated download refuses the join and leaves you where you were, instead of being discovered
// after the engine has already gone.

#include <map>
#include <string>
#include <vector>

#include "doomtype.h"
#include "c_console.h"
#include "c_cvars.h"
#include "c_dispatch.h"
#include "v_text.h"
#include "d_main.h"		// D_AddFile
#include "menu/menu.h"	// M_StartMessage, M_ClearMenus

#include "features/server-hosting/zx_punchclient.h"
#include "cl_main.h"		// CLIENT_GetConnectionState, CTS_ACTIVE
#include "cl_demo.h"		// CLIENTDEMO_IsPlaying
#include "network.h"		// NETWORK_GetState
#include "v_video.h"		// screen, DTA_*, SCREENWIDTH/HEIGHT -- the ready-to-join line
#include "v_font.h"			// SmallFont
#include "doomstat.h"		// gametic
#include "menu/menu.h"		// menuactive -- the notice hides while a menu is up

#include "features/server-browser/browser.h"
#include "features/server-browser/zx_joinserver.h"
#include "features/server-browser/computation/joinplan_compute.h"
#include "features/server-browser/computation/joinrecheck_compute.h"
#include "features/server-browser/computation/joinsilence_compute.h"
#include "features/server-browser/computation/joinlink_compute.h"
#include "features/server-browser/computation/joinresume_compute.h"
#include "features/server-browser/computation/stableline_compute.h"
#include "features/server-browser/computation/downloadbar_compute.h"
#include "features/menu-style/browserstyle.h"
#include "features/updater/computation/promptpanel_compute.h"
#include "i_system.h"
#include "features/wad-download/computation/iwadsubstitute_compute.h"
#include "features/wad-download/zx_filehash.h"
#include "features/wad-download/zx_wadsearch.h"
#include "features/wad-folders/zx_wadfolders.h"
#include "features/wad-download/zx_waddownload.h"
#include "features/wadreload/zx_wadreload.h"
#include "features/net-session/netrole.h"

namespace zx
{

// [rc4l] Who hears a local game being left (SetLeavingLocalGameListener).
static void ( *g_LeavingLocalGameListener )( void ) = NULL;

void SetLeavingLocalGameListener( void ( *listener )( void ) ) { g_LeavingLocalGameListener = listener; }

} // namespace zx

// [rc4l] Load Freedoom when the server's IWAD is a game you do not own. Only ever a fallback -- the
// server's real IWAD wins whenever it can be found -- and only for the games Freedoom actually
// replaces; see features/wad-download/computation/iwadsubstitute_compute.h.
//
// A CVAR because the player is the one who can tell which case they are in. On a server running a
// PWAD that replaces every map (most of the browser) substitution just works; on one running stock
// Doom II levels the geometry differs and Zandronum's level authentication rejects the client, and
// then this is the switch that gets the plain "you are missing doom2.wad" back.
CVAR( Bool, cl_fua_iwad_substitute, true, CVAR_ARCHIVE | CVAR_GLOBALCONFIG )

namespace
{

// Hex digests differ only in case between sources -- ours are lowercase, a server's are whatever it
// felt like. Compare them the way they are meant to be equal.
bool join_HexEquals(const char *a, const std::string &b)
{
	size_t i = 0;
	for (; ( a[i] != '\0' ) && ( i < b.size( )); ++i)
	{
		const char ca = (( a[i] >= 'A' ) && ( a[i] <= 'Z' )) ? char( a[i] - 'A' + 'a' ) : a[i];
		const char cb = (( b[i] >= 'A' ) && ( b[i] <= 'Z' )) ? char( b[i] - 'A' + 'a' ) : b[i];
		if (ca != cb)
			return false;
	}
	return ( a[i] == '\0' ) && ( i == b.size( ));
}

// Everything the join needs, in the server's own spelling, held apart from the browser's row index.
// It has to survive the download: a transfer takes minutes, and by the time it finishes the list may
// have been refreshed and re-sorted under the player, so resuming from "the selected server" would
// resume onto a different server.
struct JoinPlan
{
	FString iwadName;					// bare name, may be empty
	// [rc4l] MD5 of the BUILD the server runs (SQF2_FUA_IWAD_HASH), empty from a server that did not
	// send it. A name alone cannot distinguish nine releases of doom2.wad from each other.
	FString iwadHash;
	std::vector<std::string> wads;		// bare PWAD names, in the server's order
	// [rc4l] The server's own MD5 for each PWAD, keyed by the name it goes with rather than by index:
	// ComputeJoinWadList drops blanks and duplicates, so positions in `wads` no longer line up with
	// the server's original list. Empty for a server that sent no hashes.
	std::map<std::string, std::string> wadHashes;
	FString address;
	// [rc4l] Only ever used to name the server in a message when something goes wrong.
	FString serverName;
	std::vector<std::string> sites;		// the server's own advertised download site, if any
	// [rc4l] Sources tried only after the public mirrors have missed -- the hosting machine's own
	// direct endpoint lives here, so one residential upload is the fallback, not the first hop.
	std::vector<std::string> lastResortSites;
	bool valid;

	JoinPlan() : valid(false) {}
};

JoinPlan g_pending;

std::vector<std::string> ServerPwadNames(LONG lServer)
{
	std::vector<std::string> out;
	const LONG lCount = BROWSER_GetNumPWADs((ULONG)lServer);
	for (LONG i = 0; i < lCount; ++i)
	{
		const char *name = BROWSER_GetPWADName((ULONG)lServer, (ULONG)i);
		out.push_back(name != NULL ? name : "");
	}
	return out;
}

bool AttemptJoin(const JoinPlan &plan, bool mayDownload);

// [rc4l] The resume that follows a finished download, held while the browser is asking the player
// something they have to answer first.
//
// Without this a download completing one frame into a "cancel this download?" prompt would tear the
// engine down for the reload underneath the prompt -- the player is answering a question about a
// transfer that has already resolved itself, and the answer never lands. A restart appearing out of a
// dialog you were mid-way through is the kind of thing that reads as a crash.
bool g_resumeHeld = false;
bool g_resumePending = false;
bool g_resumePendingSuccess = false;

// [rc4l] A finished download whose join is waiting for the player to come back to it.
bool g_readyPending = false;
FString g_readyName;

// [rc4l] Which of the two ready states the band is showing. They are different promises: one is
// somebody else's server you are about to join, the other is your own game about to start.
static bool g_readyIsHost = false;

// [rc4l] A resume that is NOT a join -- hosting, which wants every part of this except the last
// step. See SetPendingResume. Exactly one of this and g_pending is ever set.
zx::ResumeProc g_pendingProc = NULL;
FString g_pendingProcName;

// Whether anything at all is waiting on the current transfer.
bool HaveSomethingPending()
{
	return g_pending.valid || ( g_pendingProc != NULL );
}

// What the waiting band should call it.
FString PendingName()
{
	return ( g_pendingProc != NULL ) ? g_pendingProcName : g_pending.serverName;
}

void ForgetPending()
{
	g_pending = JoinPlan();
	g_pendingProc = NULL;
	g_pendingProcName = "";
}

void OnDownloadFinished(bool allSucceeded)
{
	// [rc4l] The decision itself is computation/joinresume_compute.h, where every combination of
	// "did it work / is the browser open / are they mid-answer" can be asserted. Getting it wrong
	// throws away whatever the player was doing, and each individual branch reads fine in review,
	// which is exactly the sort of thing that wants a truth table rather than a chain of ifs.
	const zx::ResumeAction action = zx::ComputeResumeAction( HaveSomethingPending(), allSucceeded,
		zx::IsServerBrowserOpen(), g_resumeHeld );

	switch (action)
	{
	case zx::ResumeAction::Nothing:
		return;

	case zx::ResumeAction::Hold:
		g_resumePending = true;
		g_resumePendingSuccess = allSucceeded;
		return;

	case zx::ResumeAction::NotifyReady:
		// It WAITS. The pending thing is kept, and ConsumeJoinReady picks it up when the player next
		// opens the menu.
		g_readyPending = true;
		g_readyIsHost = false;
		g_readyName = PendingName();
		Printf(TEXTCOLOR_GREEN "%s is ready.\n" TEXTCOLOR_NORMAL,
			g_readyName.IsNotEmpty() ? g_readyName.GetChars() : "It");
		return;

	case zx::ResumeAction::ReportFailure:
		ForgetPending();
		// The downloader has already said which file and why, on the console. This is the part the
		// player sees without having opened it.
		zx::ShowBrowserNotice("Couldn't get everything that was needed.\n\n"
			"See the console for what was missing.");
		return;

	case zx::ResumeAction::ProceedNow:
		break;
	}

	// [rc4l] A resume belonging to somebody else -- hosting. Cleared BEFORE the call, for the same
	// reason the join plan is: what it does next may not return either.
	if (g_pendingProc != NULL)
	{
		const zx::ResumeProc proc = g_pendingProc;
		ForgetPending();
		proc(allSucceeded);
		return;
	}

	// Taken by value and cleared BEFORE the retry: AttemptJoin does not return on the path that
	// works (RequestReload throws CRestartException), so anything after the call is unreachable
	// exactly when it matters.
	const JoinPlan plan = g_pending;
	ForgetPending();

	// Second pass, with downloading off: if something is STILL missing after a run that reported
	// success, retrying the download would loop forever on it.
	AttemptJoin(plan, false);
}

// Returns false and reports to the player if the join could not be started; never tears down on that
// path. A started download also returns false -- nothing has been joined yet, and OnDownloadFinished
// takes it from there.
bool AttemptJoin(const JoinPlan &plan, bool mayDownload)
{
	// [rc4l] The IWAD needs resolving too, and for the same reason the PWADs do: the server sends a
	// bare name ("doom2.wad") and the file is wherever the player keeps their WADs. Passing the name
	// through unresolved made RequestReload's loadability check test it against the working directory
	// and refuse every join whose IWAD was not sitting next to the exe -- which is nearly all of them,
	// since the whole point of the search path is that WADs live elsewhere.
	FString iwadPath;
	std::vector<zx::waddownload::WantedFile> missing;

	// [rc4l] Teach the file search about Doomseeker's and GZDoom's folders before resolving anything:
	// a mod already downloaded through another tool should not be downloaded again.
	zx::RegisterKnownWadDirectories();

	if (plan.iwadName.IsNotEmpty())
	{
		// [rc4l] An IWAD in the player's WAD folders counts too, once their index is ready.
		zx::wadfolders::PrepareLookup(plan.iwadName.GetChars());

		// [rc4l] One name is not one file. doom2.wad shipped as 1.666, 1.7, 1.8, 1.9, a French build,
		// BFG Edition and the 2024 KEX re-release, and a player can easily hold two of them -- one
		// from Steam, one in their own WAD folder. Taking whichever the search order reaches first
		// means a coin flip, and losing it costs a join rejected by level authentication with a
		// message about nothing the player can act on.
		//
		// So when the server published its digest (SQF2_FUA_IWAD_HASH), look through every copy and
		// take the one that matches. Nothing is moved or renamed -- their collection stays theirs.
		if (plan.iwadHash.IsNotEmpty())
		{
			TArray<FString> candidates;
			zx::FindAllIwadsInEngineSearchPaths(plan.iwadName.GetChars(), candidates);

			for (unsigned i = 0; i < candidates.Size(); ++i)
			{
				char hex[33];
				if (!zx::Md5OfFile(candidates[i].GetChars(), hex, sizeof hex))
					continue;
				if (!join_HexEquals(hex, std::string(plan.iwadHash.GetChars())))
					continue;

				iwadPath = candidates[i];
				if (i > 0)
				{
					Printf(TEXTCOLOR_GREEN "Using the copy of %s that matches this server.\n"
						TEXTCOLOR_NORMAL, plan.iwadName.GetChars());
				}
				break;
			}

			if (iwadPath.IsEmpty() && candidates.Size() > 0)
			{
				// Say it plainly here rather than letting the connection fail later: level
				// authentication rejects a mismatched IWAD without ever naming the reason.
				Printf(TEXTCOLOR_GOLD "Your %s is a different build from the one this server runs.\n"
					TEXTCOLOR_NORMAL "The join may be rejected. Nothing is wrong with your copy, "
					"that IWAD has shipped in several versions and they are not interchangeable.\n",
					plan.iwadName.GetChars());
			}
		}

		TArray<FString> iwadResolved;
		if (iwadPath.IsNotEmpty())
		{
			// Already settled by digest.
		}
		else if (D_AddFile(iwadResolved, plan.iwadName.GetChars()) && iwadResolved.Size() > 0)
		{
			iwadPath = iwadResolved[0];
		}
		else
		{
			// [rc4l] D_AddFile searches FileSearch.Directories -- the -file path. An IWAD lives
			// wherever the ENGINE looks for IWADs, which is a different list plus every Steam
			// library. Missing this told players who own Doom II on Steam that they did not, and
			// substituted Freedoom for a game sitting on their disk.
			iwadPath = zx::FindIwadInEngineSearchPaths(plan.iwadName.GetChars());
		}

		if (iwadPath.IsEmpty())
		{
			// [rc4l] Owning the server's IWAD always wins -- we only get here having failed to find
			// it. Freedoom is a from-scratch replacement for Doom's data, so a server on doom2.wad
			// is joinable without owning Doom II. Substituting is second-best and says so; refusing
			// the join outright would be worse for the case this mostly hits, which is a server
			// running a PWAD that replaces every map and uses the IWAD only for its resources.
			const std::string sub = cl_fua_iwad_substitute
				? zx::FreeIwadSubstituteFor(plan.iwadName.GetChars()) : std::string();

			// The substitute is an IWAD too, so it gets the same widened search -- a player whose
			// Freedoom came from Doomseeker or Steam should not be told to download it again.
			FString subPath;
			if (!sub.empty())
			{
				TArray<FString> subResolved;
				if (D_AddFile(subResolved, sub.c_str()) && subResolved.Size() > 0)
					subPath = subResolved[0];
				else
					subPath = zx::FindIwadInEngineSearchPaths(sub.c_str());
			}

			if (subPath.IsNotEmpty())
			{
				iwadPath = subPath;
				Printf(TEXTCOLOR_GOLD "This server wants %s, which you don't have. "
					"Loading %s instead.\n" TEXTCOLOR_NORMAL
					"If the server is on its own maps this works; on stock maps it will not, and "
					"cl_fua_iwad_substitute 0 turns it off.\n",
					plan.iwadName.GetChars(), sub.c_str());
			}
			else
			{
				// Ask for the substitute rather than the game itself: the substitute is on the
				// download allowlist, so this is a join that can actually complete. With no
				// substitute we ask for the original, and the gate refuses it with the reason.
				missing.push_back(zx::waddownload::WantedFile(
					sub.empty() ? plan.iwadName.GetChars() : sub, true));
			}
		}
	}

	// [Doruk-Aksoy] Resolve every name to a real file the same way hosting does, so the player's WAD folders count on a join too.
	TArray<FString> resolved;
	for (size_t i = 0; i < plan.wads.size(); ++i)
	{
		// Fold the case for the lookup: ComputeJoinWadList keeps the server's own spelling, and
		// the hash map was keyed the same way, but a server is free to be inconsistent.
		std::map<std::string, std::string>::const_iterator it = plan.wadHashes.find(plan.wads[i]);
		const std::string md5 = ( it != plan.wadHashes.end( )) ? it->second : std::string( );

		// [Doruk-Aksoy] Content before name: with a digest, every copy (store, download folder, search paths, WAD folders) is checked against it.
		const FString verified = md5.empty() ? FString()
			: zx::waddownload::FindVerifiedCopy(plan.wads[i].c_str(), md5.c_str());

		std::vector<std::string> named;
		if (verified.IsEmpty())
		{
			zx::wadfolders::PrepareLookup(plan.wads[i].c_str());
			TArray<FString> byName;
			zx::FindAllFilesInEngineSearchPaths(plan.wads[i].c_str(), byName);
			for (unsigned j = 0; j < byName.Size(); ++j)
				named.push_back(byName[j].GetChars());
		}

		const zx::JoinWadPick pick = zx::ComputeJoinWadPick(!md5.empty(), verified.GetChars(), named);
		if (pick.outcome == zx::JoinWadOutcome::Use)
		{
			resolved.Push(FString(pick.path.c_str()));
			continue;
		}

		// [Doruk-Aksoy] A same-named copy of other bytes (an edited test.wad, another release) is fetched again rather than loaded.
		if (pick.outcome == zx::JoinWadOutcome::Stale)
		{
			Printf(TEXTCOLOR_GOLD "%s is not the copy this server is running; fetching it again.\n"
				TEXTCOLOR_NORMAL, plan.wads[i].c_str());
		}
		missing.push_back(zx::waddownload::WantedFile(plan.wads[i], false, md5));
	}

	if (missing.size() > 0)
	{
		if (mayDownload && zx::waddownload::IsAvailable())
		{
			// The browser stays open rather than putting up a modal: the transfer runs for minutes,
			// and a dialog you cannot dismiss without cancelling is a worse way to spend them than a
			// progress line under a list you can still read. The join resumes on its own.
			if (zx::waddownload::Start(plan.sites, plan.lastResortSites, missing, OnDownloadFinished))
			{
				// [rc4l] The host resume goes with it. Start ABANDONS whatever was in flight, so a
				// transfer that was fetching an experience to host is over the moment this one
				// begins, and leaving its resume parked would fire it when THIS download lands -- we
				// would download a server's files and stand up somebody's duel server with them.
				//
				// Exactly one of these two is ever set. That is the invariant; this is the only place
				// a join could have broken it.
				g_pendingProc = NULL;
				g_pendingProcName = "";

				g_pending = plan;
				g_pending.valid = true;
				return false;
			}
			// Start() refused (downloads off, no sites, or every file blocked by the IWAD gate) and
			// has said why. Fall through to the plain "you are missing these" message.
		}

		// Name every missing file, not just the first: a player chasing them one restart at a time is
		// the worst version of this.
		FString msg = "Can't join. Missing:\n\n";
		for (size_t i = 0; i < missing.size(); ++i)
		{
			msg += missing[i].name.c_str();
			msg += "\n";
		}
		msg += "\npress a key.";
		zx::ShowBrowserNotice(msg.GetChars());
		return false;
	}

	M_ClearMenus();

	// [rc4l] Ask the server's router to let us in, and carry straight on without waiting.
	//
	// Racing rather than waiting is the whole point. The connection below goes out exactly as it
	// always did; this runs beside it, and if it lands the connection already in flight starts
	// working. Nothing here can delay or refuse a join, which is what makes it safe to do on every
	// one: a registry that is down, a server too old to punch, or a punch that simply fails all end
	// where we would have been anyway.
	//
	// Before the reload because the reload does not return, and outbound-first because the packet has
	// to leave OUR side too for the reply to be accepted coming back.
	{
		NETADDRESS_s target;
		if ( target.LoadFromString( plan.address.GetChars( )))
			zx::PunchRequestFor( target, true );
	}

	// [rc4l] Marked BEFORE the reload, because the reload does not return: RequestReload throws
	// CRestartException on the path that works. Anything recorded after it would never run.
	// [rc4l] Snapshot what we are leaving before the reload takes it. This has to be here rather
	// than anywhere nearer the connect: the reload restarts the engine, so by the time a connect is
	// attempted the local game has already gone.
	if ( zx::g_LeavingLocalGameListener != NULL ) zx::g_LeavingLocalGameListener( );

	zx::NoteJoinStarted(plan.serverName.GetChars());

	// RequestReload either connects in place (already on this WAD set), or throws CRestartException
	// and does not return. InvalidWads is the only way back here with nothing done.
	const zx::wadreload::ReloadResult r = zx::wadreload::RequestReload(
		iwadPath.IsNotEmpty() ? iwadPath.GetChars() : NULL, resolved, NULL, plan.address.GetChars());

	if (r == zx::wadreload::ReloadResult::InvalidWads)
	{
		zx::NoteJoinSucceeded();	// nothing is in flight; clear the mark so a later quit is not blamed
		zx::ShowBrowserNotice("Can't join: one of the server's files is not a loadable WAD.");
		return false;
	}
	return true;
}

} // namespace

namespace zx
{

// [Doruk-Aksoy] Joins the row on what it says now; JoinSelectedServer asks the server again before this runs.
static bool JoinServerNow(LONG lServer)
{
	// [rc4l] A transfer already running is no longer a refusal. It used to be -- "still downloading,
	// use fua_download_stop" -- which is what made picking a second server a dead end, and worse, the
	// FIRST download would then finish and drag the player onto the server they had moved away from.
	// waddownload::Start now abandons the old run and queues this one, so the guard that prevented it
	// has to go with it.

	const char *pszIwad = BROWSER_GetIWADName((ULONG)lServer);

	JoinPlan plan;
	plan.iwadName = pszIwad != NULL ? pszIwad : "";
	plan.iwadHash = BROWSER_GetIWADHash((ULONG)lServer);
	plan.serverName = BROWSER_GetHostName((ULONG)lServer);

	// [rc4l] Cheapest possible pre-flight: the browser queried this server seconds ago, so if it was
	// full then it is almost certainly full now. Checking here costs nothing and avoids the worst
	// outcome -- tearing the game down for a reload and then being refused, which used to leave the
	// player at a bare console. It cannot close the race entirely (someone can take the last slot
	// while we reload), which is what the failed-join landing is for.
	const LONG lPlayers = BROWSER_GetNumPlayers((ULONG)lServer);
	const LONG lMaxClients = BROWSER_GetMaxClients((ULONG)lServer);
	if (( lMaxClients > 0 ) && ( lPlayers >= lMaxClients ))
	{
		FString msg;
		msg.Format("%s is full (%d/%d).\n\nNothing has been changed. Try again when a slot opens."
			"\n\npress a key.", plan.serverName.GetChars(), static_cast<int>( lPlayers ),
			static_cast<int>( lMaxClients ));
		zx::ShowBrowserNotice(msg.GetChars());
		return false;
	}
	plan.wads = ComputeJoinWadList(plan.iwadName.GetChars(), ServerPwadNames(lServer));

	// [rc4l] Pair each PWAD with the MD5 the server advertised (SQF2_PWAD_HASHES), so a downloaded
	// mod can be checked against what the server actually runs. Servers that send no hashes leave
	// this empty, which the downloader treats as "cannot check" rather than "fine".
	{
		const LONG lCount = BROWSER_GetNumPWADs((ULONG)lServer);
		for (LONG i = 0; i < lCount; ++i)
		{
			const char *pszName = BROWSER_GetPWADName((ULONG)lServer, (ULONG)i);
			const char *pszHash = BROWSER_GetPWADHash((ULONG)lServer, (ULONG)i);
			if (( pszName != NULL ) && ( pszHash != NULL ) && ( pszHash[0] != '\0' ))
				plan.wadHashes[pszName] = pszHash;
		}
	}
	plan.address = BROWSER_GetAddress((ULONG)lServer).ToString();

	// [rc4l] Where this server says its files live. Zandronum has advertised this since forever --
	// sv_website goes out over the launcher protocol as SQF_URL, and browser.h describes the field it
	// lands in as "Website URL of the wad the server is using". It is already exactly what Odamex
	// added sv_downloadsites for, so a ZandroX client can download from an ordinary Zandronum server
	// that has never heard of us. The player's own cl_fua_downloadsites is appended after it.
	const char *pszWadUrl = BROWSER_GetWadURL((ULONG)lServer);
	if (pszWadUrl != NULL && pszWadUrl[0] != '\0')
		plan.sites.push_back(pszWadUrl);

	// [rc4l] The server's own endpoint, if it serves its files itself (SQF2_FUA_DIRECT_DOWNLOAD).
	//
	// LAST, after the public mirrors. This used to be first by default -- "the server's copy is the
	// one matching the MD5 it advertises" -- but in practice that put every join's whole download on
	// one residential upload, the same link carrying the game's netcode, while six real file hosts
	// sat idle. The md5 gate makes mirrors-first safe (a mirror's wrong copy is deleted and the walk
	// continues), so preferring the host buys nothing but the slowest pipe; a brand-new WAD that
	// exists nowhere else costs only a few fast 404s before the walk reaches the host anyway. The
	// sv_fua_download_prefermirrors hint asked for exactly this order, so it needs no branch now --
	// every client behaves as if it were set.
	const FString directUrl = BROWSER_GetDirectDownloadURL((ULONG)lServer);
	if (directUrl.IsNotEmpty())
		plan.lastResortSites.push_back(directUrl.GetChars());

	plan.valid = true;
	return AttemptJoin(plan, true);
}

// [Doruk-Aksoy] The row a join is asking again, or -1, and when it asked: the browser lists a server as it first answered this session.
static LONG g_recheckSlot = -1;
static unsigned int g_recheckStartMS = 0;
static const int kJoinRecheckTimeoutMS = 5000;

bool JoinSelectedServer()
{
	const LONG lServer = BROWSER_GetSelectedServer();
	if (lServer < 0)
	{
		zx::ShowBrowserNotice("No server selected.");
		return false;
	}

	// [Doruk-Aksoy] Asked again first, so a server restarted onto other files is joined on those; JoinTick joins on the answer.
	BROWSER_RecheckServer((ULONG)lServer);
	g_recheckSlot = lServer;
	g_recheckStartMS = I_MSTime();
	Printf("Asking %s what it is running...\n", BROWSER_GetHostName((ULONG)lServer));
	return true;
}

// [Doruk-Aksoy] Joins a server JoinSelectedServer asked again, once it answers or the wait runs out.
static void StepJoinRecheck()
{
	if (g_recheckSlot < 0)
		return;

	const LONG lServer = g_recheckSlot;
	const JoinRecheckStep step = ComputeJoinRecheckStep(BROWSER_IsRechecking((ULONG)lServer),
		BROWSER_IsActive((ULONG)lServer), static_cast<int>(I_MSTime() - g_recheckStartMS), kJoinRecheckTimeoutMS);
	if (step == JoinRecheckStep::Wait)
		return;

	g_recheckSlot = -1;
	// [rc4l] A row greyed for its version answered too, so the notice names both versions instead of saying it went silent.
	if ((step == JoinRecheckStep::Gone) && (BROWSER_GetActiveState((ULONG)lServer) == AS_VERSIONMISMATCH))
		ShowBrowserNotice(BROWSER_GetVersionRefusalNotice((ULONG)lServer).GetChars());
	else if (step == JoinRecheckStep::Gone)
		ShowBrowserNotice("That server is no longer answering.");
	else
		JoinServerNow(lServer);
}

//*****************************************************************************
//
// [rc4l] A join in flight, and where it should land if it fails.
//
// These survive the WAD reload deliberately. RequestReload throws CRestartException, which unwinds
// and re-runs the startup -- the PROCESS lives, so a static here keeps its value across it. That is
// the only way to know, after the restart, that the connect being attempted is one we started rather
// than something the player typed.
bool g_joinInFlight = false;

// [rc4l] The join in flight came from a link, so it asks to play once it lands.
bool g_joinFromLink = false;

// [Doruk-Aksoy] Where the header bar ends, so the download bar sits under it, installed by the header so this feature never includes it.
int ( *g_NoticeTop )( void ) = NULL;

FString g_joiningName;
bool g_joinFailed = false;
FString g_joinFailReason;

void NoteDownloadFinished( bool allSucceeded )
{
	OnDownloadFinished( allSucceeded );
}

void SetPendingResume( ResumeProc proc, const char *readyName )
{
	// Replaces whatever was pending. Two things cannot be waiting on one transfer, and the last one
	// asked for is the one the player is looking at.
	g_pending = JoinPlan();
	g_pendingProc = proc;
	g_pendingProcName = ( readyName != NULL ) ? readyName : "";
}

void HoldJoinResume()
{
	g_resumeHeld = true;
}

void NoteJoinStarted( const char *serverName )
{
	g_joinInFlight = true;
	g_joinFromLink = false;
	g_joiningName = ( serverName != NULL ) ? serverName : "";
	g_joinFailed = false;
	g_joinFailReason = "";
}

void NoteLinkJoinStarted( const char *name )
{
	NoteJoinStarted( name );
	g_joinFromLink = true;
}

void NoteJoinSucceeded()
{
	g_joinInFlight = false;

}

void NoteJoinFailed( const char *reason )
{
	// Only a connect WE started. Quitting a server normally, or being kicked from one an hour later,
	// is not a failed join and must not drag the player back into the browser.
	if ( !g_joinInFlight )
		return;

	// [rc4l] A NULL reason is a routine teardown, not a refusal.
	//
	// CLIENT_QuitNetworkGame is the disconnect path for EVERYTHING -- including the tidy-up a
	// successful join does on its way in -- and it is called with no message on those. Treating that
	// as a failure is what produced "Couldn't join Filler14." on screen while the player was
	// spectating on Filler14, with no reason under it because there was never a reason to give.
	//
	// The engine already draws this distinction: it passes a string exactly when it has something to
	// say about why the connection ended.
	if (( reason == NULL ) || ( reason[0] == '\0' ))
		return;

	g_joinInFlight = false;
	g_joinFailed = true;
	g_joinFailReason = ( reason != NULL ) ? reason : "";

	// Recorded rather than acted on: this is called from the middle of the disconnect, and opening a
	// menu while the game is still tearing itself down is asking for it. JoinTick does the rest.
}

// [rc4l] How long a join waits on a silent server, longer than the 10 seconds a server ignores a client that retries with a spare identity.
static const int kJoinSilenceLimitMs = 15000;
// [rc4l] The most of one frame that counts toward it.
static const int kJoinSilenceStepMs = 1000;
static int g_joinSilenceMs = 0;
static unsigned int g_joinSilenceFrameMS = 0;
static ULONG g_joinHeardTick = 0;

// [rc4l] Ends a connect whose server has gone silent, which then fails as a refused one does.
static void StepJoinSilence()
{
	const int state = CLIENT_GetConnectionState( );
	const bool joining = zx::net::IsClient( ) && !CLIENTDEMO_IsPlaying( ) && (( state == CTS_ATTEMPTINGCONNECTION )
		|| ( state == CTS_ATTEMPTINGAUTHENTICATION ) || ( state == CTS_REQUESTINGSNAPSHOT ) || ( state == CTS_RECEIVINGSNAPSHOT ));

	// [rc4l] The client stamps the tic it last heard the server on, so a new stamp means the server spoke.
	const ULONG heardTick = CLIENT_GetLastServerTick( );
	const unsigned int now = I_MSTime( );
	const JoinSilence silence = ComputeJoinSilence( g_joinSilenceMs, joining, heardTick != g_joinHeardTick,
		static_cast<int>( now - g_joinSilenceFrameMS ), kJoinSilenceStepMs, kJoinSilenceLimitMs );
	g_joinHeardTick = heardTick;
	g_joinSilenceFrameMS = now;
	g_joinSilenceMs = silence.giveUp ? 0 : silence.ms;

	if ( silence.giveUp )
		CLIENT_QuitNetworkGame( ComputeJoinSilenceReason( state == CTS_ATTEMPTINGCONNECTION ));
}

void JoinTick()
{
	if ( zx::net::IsServer() )
		return;

	StepJoinRecheck( );
	StepJoinSilence( );

	// Connected and playing -- whatever happens from here is not a failed join.
	if ( g_joinInFlight && ( CLIENT_GetConnectionState( ) == CTS_ACTIVE ))
	{
		NoteJoinSucceeded( );
		// [rc4l] The server lets the player in or puts them in line, as it does for the join command.
		if ( ComputeAsksToPlay( g_joinFromLink, players[consoleplayer].bSpectating ))
			PLAYER_JoinGameFromSpectators( 'y' );
	}

	if ( !g_joinFailed )
		return;
	g_joinFailed = false;

	// Back to the list, with the reason, instead of a bare console. The WAD set stays loaded, so
	// picking another server on the same files needs no second reload.
	FString message;
	if ( g_joiningName.IsNotEmpty( ))
		message.Format( TEXTCOLOR_GOLD "%s: %s" TEXTCOLOR_NORMAL, g_joiningName.GetChars( ),
			g_joinFailReason.GetChars( ));
	else
		message.Format( TEXTCOLOR_GOLD "%s" TEXTCOLOR_NORMAL, g_joinFailReason.GetChars( ));

	Printf( "%s\n", message.GetChars( ));

	M_StartControlPanel( false );
	M_SetMenu( "ZA_Browser", -1 );

	// On the browser's own panel, so the reason arrives with the list rather than over a title screen.
	FString notice;
	if ( g_joiningName.IsNotEmpty( ))
		notice.Format( "Couldn't join %s.\n\n%s", g_joiningName.GetChars( ), g_joinFailReason.GetChars( ));
	else
		notice = g_joinFailReason;
	ShowBrowserNotice( notice.GetChars( ));
}

void ReleaseJoinResume(bool proceed)
{
	g_resumeHeld = false;

	if (!proceed)
	{
		// [rc4l] The player said stop, so whatever was waiting is abandoned here -- unconditionally,
		// not only in the race below where the transfer had already finished.
		//
		// Leaving it pending meant the aborted transfer reached OnDownloadFinished looking exactly
		// like a failed one, and the player was told "couldn't get everything, see the console for
		// what was missing" -- a diagnosis, and a homework assignment, for something they had just
		// chosen on purpose and confirmed.
		ForgetPending();

		if (g_resumePending)
		{
			// It finished while they were being asked. The file stays -- it is downloaded and
			// verified, and throwing it away would only mean fetching it again -- but what it was
			// for does not happen, because that is what they answered.
			g_resumePending = false;
			Printf(TEXTCOLOR_GOLD "The download had already finished, so the file is kept, but it "
				"was cancelled as you asked.\n" TEXTCOLOR_NORMAL);
		}
		return;
	}

	if (!g_resumePending)
		return;

	const bool succeeded = g_resumePendingSuccess;
	g_resumePending = false;
	OnDownloadFinished(succeeded);
}

bool IsJoinInFlight()
{
	return g_joinInFlight;
}

void SetNoticeTop( int ( *top )( void ) )
{
	g_NoticeTop = top;
}

const char *JoiningServerName()
{
	return g_joinInFlight ? g_joiningName.GetChars( ) : "";
}

bool IsJoinResumeHeld()
{
	return g_resumeHeld;
}

void NoteHostReady()
{
	g_readyPending = true;
	g_readyIsHost = true;
	g_readyName = "";
	Printf( TEXTCOLOR_GREEN "Your game is ready.\n" TEXTCOLOR_NORMAL );
}

bool ConsumeJoinReady()
{
	if ( !g_readyPending )
		return false;

	// Cleared, but g_pending is left alone: the player is being taken to the browser, and pressing
	// JOIN there starts the join from scratch with files that are now already on disk.
	g_readyPending = false;
	g_readyIsHost = false;
	g_readyName = "";
	return true;
}

// [Doruk-Aksoy] An opaque strip, under the header bar when one is up, so nothing shows through the text and the tabs stay in view.
// [rc4l] Or along the bottom edge, where the join screen puts its key hint.
static NoticeStrip PlaceStrip( bool atBottom )
{
	const int virtW = 640;
	const int virtH = 400;
	int bandY = 9;
	int bandH = SkinFont( )->GetHeight( ) + 6;
	int ignoreX = 0;
	int ignoreW = virtW;
	screen->VirtualToRealCoordsInt( ignoreX, bandY, ignoreW, bandH, virtW, virtH, false, true );

	if ( atBottom )
		return ComputeFooterStrip( SCREENHEIGHT, bandH );
	return ComputeNoticeStrip(( g_NoticeTop != NULL ) ? g_NoticeTop( ) : 0, bandY, bandH );
}

// [Doruk-Aksoy] The strip's band or its fill, as the style's picture or its gradient.
static void DrawStripPart( SkinPart part, int x, const NoticeStrip &strip, int w, float alpha )
{
	if ( DrawSkinPartPicture( part, x, strip.top, w, strip.height, alpha ))
		return;

	const SkinPartLook &look = GetSkinPart( part );
	for ( int row = 0; row < strip.height; ++row )
	{
		const PanelColor c = ComputePanelGradient( row, strip.height, look.top, look.bottom );
		screen->Dim( PalEntry( c.r, c.g, c.b ), ( c.a / 255.f ) * alpha, x, strip.top + row, w, 1 );
	}
}

// [rc4l] One strip: a dark band, a fill to `fraction` with its sheen, a hairline and centred text.
static void DrawStrip( const NoticeStrip &strip, const char *text, float fraction, SkinPart fillPart, float alpha, EColorRange colour )
{
	if ( strip.height <= 0 )
		return;

	const int w = SCREENWIDTH;
	DrawStripPart( SkinPart::StripBack, 0, strip, w, 1.f );

	const DownloadBarFill fill = ComputeDownloadBarFill( w, fraction, I_MSTime( ));
	if ( fill.fillW > 0 )
		DrawStripPart( fillPart, fill.fillX, strip, fill.fillW, alpha );
	if ( fill.sheenW > 0 )
		DrawSkinTint( SkinTint::StripSheen, fill.sheenX, strip.top, fill.sheenW, strip.height );
	if (( fill.fillW > 0 ) && ( fill.fillX + fill.fillW < w ))
		DrawSkinTint( SkinTint::StripHead, fill.fillX + fill.fillW - 2, strip.top, 2, strip.height );

	// [rc4l] A bright hairline along the edge facing the screen, as the header bar has.
	DrawSkinTint( SkinTint::StripEdge, 0, strip.hairline, w, 1 );

	FFont *font = SkinFont( );
	const int textW = font->StringWidth( text ) * CleanXfac_1;
	const int textH = font->GetHeight( ) * CleanYfac_1;
	screen->DrawText( font, colour, ( w - textW ) / 2, strip.top + ( strip.height - textH ) / 2, text,
		DTA_CleanNoMove_1, true, TAG_DONE );
}

void DrawJoinReadyNotice( bool afterMenus )
{
	// [rc4l] Drawn over EVERYTHING, menus included.
	//
	// It used to bail while a menu was up, on the reasoning that the browser's own footer carried the
	// transfer and anything else was the player doing something deliberate. That was wrong in the way
	// that matters: a player who wanders into the options menu mid-download loses the only readout
	// there is, and the browser then had to duplicate the same line in its footer to cover the one
	// case it did handle. One band, one place, always visible.
	//
	// WHICH PASS. D_Display offers this two moments: inside the level's 2D pass, and after the menu
	// has been drawn. Neither one alone works. Drawing after the menu is the only way to be on top of
	// it, but during ordinary play that point is past whatever actually commits 2D drawing -- the band
	// and the line are issued and never appear, which is precisely the bug this argument exists to
	// fix. So: menu up, draw after it; no menu, draw with the level.
	if ( afterMenus != ( menuactive != MENU_Off ))
		return;

	const FString progress = zx::waddownload::StatusLine( );
	const bool bReady = g_readyPending;

	if ( !bReady && progress.IsEmpty( ))
		return;

	// [rc4l] The same slot carries both states, because they are the same story: the thing you asked
	// for is on its way, and then it has arrived. Nothing about files or downloads in the ready
	// wording -- the transfer was our problem, and what the player cares about is the server.
	// [rc4l] The server's own name is deliberately NOT in this line. It is a name the server chose,
	// so it can be long, colourful or blank, and it pushed the one instruction in the sentence off
	// to the right where the eye reaches it last. The player knows which server they asked for --
	// they asked for it seconds ago -- and what they do not know is what to do about it.
	FString text;
	if ( bReady )
	{
		// [rc4l] The instruction has to match what is in front of the player. With a menu already
		// open, "Open the Menu" is telling them to do the thing they have done, and the jump they
		// are being promised happens on opening -- so it will not come while they sit there. Say
		// what will actually work from where they are.
		if ( g_readyIsHost )
			text = "Your game is ready - open the menu!";
		else
			text = "Server is ready to join - Open the Menu";
	}
	else
	{
		text = progress;
	}

	// Ready pulses hard, because it wants to be noticed and then acted on; progress holds steady.
	float alpha = 1.0f;
	if ( bReady )
	{
		const double phase = ( gametic % 46 ) / 46.0;
		alpha = 0.35f + 0.65f * static_cast<float>( fabs( 1.0 - 2.0 * phase ));
	}

	// [Doruk-Aksoy] Progress fills green from the left with a sweeping sheen; ready fills the strip and pulses gold.
	std::string file;
	long long received = 0, total = -1;
	const float fraction = bReady ? 1.f
		: ( waddownload::Progress( file, received, total ) ? ComputeDownloadFraction( received, total ) : 0.f );

	// [rc4l] The text is drawn OPAQUE, and the pulse lives in the band behind it and in the colour.
	EColorRange colour = SkinTextColor( SkinInk::Bright );
	if ( bReady )
		colour = SkinTextColor( (( gametic % 46 ) < 23 ) ? SkinInk::Heading : SkinInk::Bright );

	DrawStrip( PlaceStrip( false ), text, fraction, bReady ? SkinPart::StripReady : SkinPart::StripFill,
		alpha, colour );
}

void DrawStatusStrip( const char *text, float fraction, bool atBottom )
{
	DrawStrip( PlaceStrip( atBottom ), text, fraction, SkinPart::StripFill, 1.f, SkinTextColor( SkinInk::Bright ) );
}

} // namespace zx

// [rc4l] fua_ per the naming rule: ours, no upstream equivalent. The old browser's
// menu_join_selected_server used `restart -connect`; this one goes through the validated reload.
CCMD(fua_join_selected_server)
{
	zx::JoinSelectedServer();
}

// [rc4l] Old spelling, kept alive on purpose. The pre-MVP browser owned this CCMD, and removing a
// command is a breaking change for anyone who bound it -- so it survives its menu, as a second name
// for the one validated implementation above rather than the `restart -connect` duplicate it used to
// be. Nothing in the tree calls it; only a user's config would.
CCMD ( menu_join_selected_server )
{
	zx::JoinSelectedServer();
}
