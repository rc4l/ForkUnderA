// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "zx_globalheader.h"
#include "features/continue/zx_continue.h"

#include "doomtype.h"
#include "v_video.h"
#include "v_text.h"
#include "v_font.h"
#include "network.h"
#include "menu/menu.h"

#include "features/global-header/computation/globalheader_compute.h"
#include "features/global-header/computation/headerreach_compute.h"
#include "features/global-header/computation/headerstyle_compute.h"
#include "features/global-header/computation/menuaction_compute.h"
#include "features/net/zx_offline.h"   // [rc4l] OfflineLaunch
#include "features/global-header/computation/menuresume_compute.h"
#include "features/server-browser/browser.h"
#include "features/server-browser/zx_joinserver.h"
#include "features/server-browser/zx_menuchrome.h" // IsServerBrowserOpen: which tab is lit
#include "features/server-browser/computation/registrystatus_compute.h"
#include "features/server-browser/computation/tooltip_compute.h"
// The rounded-panel gradient the update notice, the link prompt and the browser's own chrome all
// share. The bar uses it too, so there is one look to adjust rather than four.
#include "features/updater/computation/promptpanel_compute.h"
// The focus orb and the curve it travels along, both shared with the server browser so the marker
// the player is following does not change shape halfway up the screen.
#include "features/menu-focus/zx_focusglow.h"
#include "features/server-browser/computation/glowtravel_compute.h"

#include "i_system.h"   // I_MSTime: the orb is timed in real milliseconds, not tics
#include "s_sound.h"
#include "c_console.h"
#include "gstrings.h"
#include "w_wad.h"
#include "textures/textures.h"

#include <cstddef>
#include <string>
#include <vector>

namespace zx
{

namespace
{

// The space the bar's metrics are written in. Not the space they are DRAWN in: see HeaderVirtW.
const int HEADER_LAYOUT_W = 640;
const int HEADER_LAYOUT_H = 400;

const char *const kTabLabels[kHeaderTabCount] = { "Main Menu", "Play Online!", "Continue" };

// [rc4l] Continue is the only tab that comes and goes, so everything the bar does has to ask how
// many tabs there are rather than assume. It is last in the enum and drawn first on the bar; see
// globalheader_compute.h on why those two orders are allowed to differ.
int TabCount( )
{
	return Continue_IsShown( ) ? kHeaderTabCount : kHeaderTabCountNoContinue;
}

int PinnedIndex( )
{
	return Continue_IsShown( ) ? static_cast<int>( HeaderTab::Continue ) : -1;
}

// [Doruk-Aksoy] The bar's look, from the FUAHEADR lumps, and the fonts it names (NULL for SmallFont).
HeaderStyle g_Style = ComputeDefaultHeaderStyle( );
FFont *g_BarFont = NULL;
FFont *g_TipFont = NULL;

FFont *BarFont( )
{
	return ( g_BarFont != NULL ) ? g_BarFont : SmallFont;
}

FFont *TipFont( )
{
	return ( g_TipFont != NULL ) ? g_TipFont : SmallFont;
}

EColorRange FindColor( const std::string &name )
{
	return V_FindFontColor( FName( name.c_str( )));
}

PalEntry ToPal( const PanelColor &c )
{
	return PalEntry( static_cast<BYTE>( c.r ), static_cast<BYTE>( c.g ), static_cast<BYTE>( c.b ));
}

// [Doruk-Aksoy] A picture the style names, or NULL for none or one that is not loaded.
FTexture *Picture( const std::string &name )
{
	if ( name.empty( ))
		return NULL;

	const FTextureID id = TexMan.CheckForTexture( name.c_str( ), FTexture::TEX_MiscPatch );
	return id.isValid( ) ? TexMan[id] : NULL;
}

// [Doruk-Aksoy] A picture stretched over a rect of screen pixels, its own offsets ignored.
void DrawPicture( FTexture *tex, int x, int y, int w, int h, int alpha = int( FRACUNIT ))
{
	if (( tex == NULL ) || ( w <= 0 ) || ( h <= 0 ))
		return;

	screen->DrawTexture( tex, x, y, DTA_DestWidth, w, DTA_DestHeight, h, DTA_LeftOffset, 0, DTA_TopOffset, 0,
		DTA_Alpha, alpha, TAG_DONE );
}

bool IsDisconnectTab( int tab )
{
	return ( tab == static_cast<int>( HeaderTab::Continue )) && Continue_IsDisconnect( );
}

// [Doruk-Aksoy] The shipped metrics grown to the style's font and pictures and set to its zoom, worked out when the style loads.
HeaderMetrics g_StyledMetrics = ComputeStyledHeaderMetrics( g_Style, 0 );

HeaderMetrics StyledMetrics( )
{
	return g_StyledMetrics;
}

// [Doruk-Aksoy] The tallest label the bar can show, its font or any tab picture, Disconnect's included so the bar never changes height.
int TallestLabel( )
{
	int tallest = BarFont( )->GetHeight( );
	for ( int i = 0; i < kHeaderTabCount; ++i )
	{
		for ( int d = 0; d < 2; ++d )
		{
			FTexture *tex = Picture( ComputeHeaderTabSizingPicture( g_Style, i, d != 0 ));
			if (( tex != NULL ) && ( tex->GetScaledHeight( ) > tallest ))
				tallest = tex->GetScaledHeight( );
		}
	}
	return tallest;
}

// [Doruk-Aksoy] The Continue pill asks the feature for its word, so online it reads Disconnect as it acts.
const char *TabLabel( int tab )
{
	static FString s_Labels[kHeaderTabCount];

	const bool bContinue = ( tab == static_cast<int>( HeaderTab::Continue ));
	std::string label = ComputeHeaderTabLabel( g_Style, tab, bContinue && Continue_IsDisconnect( ),
		bContinue ? Continue_Label( ) : kTabLabels[tab] );

	// [Doruk-Aksoy] A label starting with $ is a LANGUAGE string, as everywhere else mods write text.
	const char *localized = ( label[0] == '$' ) ? GStrings[label.c_str( ) + 1] : NULL;
	s_Labels[tab] = ( localized != NULL ) ? localized : label.c_str( );
	return s_Labels[tab].GetChars( );
}

// Where the keyboard is on the bar, and whether the bar owns it at all. The LIT tab is not stored
// here -- that is asked of the world in CurrentTab() -- this is only the cursor while somebody is
// walking along the row before they press anything.
int  g_FocusTab = 0;
bool g_HasFocus = false;

// Whether the last menu session ended on the browser. See GlobalHeader_NoteMenusClosing.
bool g_ResumeBrowser = false;

// Hover, in tab index, and the pointer that produced it. Kept in screen pixels because that is what
// the events carry and the tooltip has to be placed against the real screen.
int g_HotTab = -1;
int g_PointerX = -1;
int g_PointerY = -1;

// [rc4l] Where the focus orb actually IS, as against where it belongs. The browser's marker travels
// between positions rather than teleporting, and the bar is the same marker, so it travels too:
// walking from a menu up onto the bar and along it should be one continuous gesture, not a cursor
// that blinks out in one place and reappears in another.
GlowTravel g_GlowTravel;
GlowPos    g_GlowAt;
bool       g_GlowPlaced = false;
int        g_GlowLastMs = 0;

//*****************************************************************************
//
// [rc4l] Virtual coordinates to screen pixels.
//
// The same conversion the server browser uses, including its short-circuit: when the surface is
// exactly the virtual size, DTA_Virtual* draws 1:1 and never calls VirtualToRealCoords, which is
// NOT identity at 640x400. Reproducing the shortcut is what keeps the pills attached to the text
// sitting on them under vid_scalemode 1.
// [rc4l] The virtual space to DRAW the bar in, sized so this screen's mapping comes out UNIFORM.
//
// The bar used to be drawn in a fixed 640x400 through VirtualToRealCoords, and that is the wrong
// tool for chrome. Virtual scaling fits a space to the window by stretching each axis into whatever
// is left of it, so on a wide window the pills came out squat and wide while the menu beside them
// kept its shape. That difference is not upstream's and not unavoidable: V_CalcCleanFacs
// deliberately forces CleanXfac and CleanYfac equal, and everything the stock menus draw goes
// through that one factor, which is exactly why none of it ever stretches.
//
// So the bar borrows the same factor. Asking for a virtual space of screen/(CleanXfac/2) makes
// VirtualToRealCoords scale by CleanXfac/2 on both axes with no centring at all, which is uniform by
// construction AND flush to the corner by construction. That second property replaced a pair of
// measured bias corrections that existed only to undo the centring afterwards.
//
// Half the Clean factor because the metrics are written in 640x400 and CleanXfac is for 320x200.
// zoomPercent is the dial: asking for FEWER virtual units across the same screen makes every unit
// cover more pixels, so the bar, its pills, their labels and the orb all grow together. Growing the
// metrics instead would have grown the pills and left everything drawn inside them behind.
int HeaderZoom( )
{
	const int z = StyledMetrics( ).zoomPercent;
	return ( z > 0 ) ? z : 100;
}

int HeaderVirtW( )
{
	const int fac = ( CleanXfac > 0 ) ? CleanXfac : 1;
	const int v = ( screen->GetWidth( ) * 200 ) / ( fac * HeaderZoom( ));
	return ( v > 0 ) ? v : HEADER_LAYOUT_W;
}

int HeaderVirtH( )
{
	const int fac = ( CleanYfac > 0 ) ? CleanYfac : 1;
	const int v = ( screen->GetHeight( ) * 200 ) / ( fac * HeaderZoom( ));
	return ( v > 0 ) ? v : HEADER_LAYOUT_H;
}

//*****************************************************************************
//
// Virtual coordinates to screen pixels.
//
// The engine's own arithmetic for the non-aspect branch of VirtualToRealCoords, repeated rather than
// approximated, so a pill and the label drawn on it can never land a pixel apart. Widths come from
// the mapped far edge minus the mapped near one, the way the engine does it, so integer truncation
// cannot open a seam between two rectangles that share a boundary.
void ToScreen( int vx, int vy, int vw, int vh, int &x, int &y, int &w, int &h )
{
	const int sw = screen->GetWidth( ), sh = screen->GetHeight( );
	const int vW = HeaderVirtW( ), vH = HeaderVirtH( );

	x = vx * sw / vW;
	y = vy * sh / vH;
	w = ( vx + vw ) * sw / vW - x;
	h = ( vy + vh ) * sh / vH - y;
}

int ToScreenX( int vx )
{
	int x, y, w, h;
	ToScreen( vx, 0, 0, 0, x, y, w, h );
	return x;
}

int ToScreenY( int vy )
{
	int x, y, w, h;
	ToScreen( 0, vy, 0, 0, x, y, w, h );
	return y;
}

// Screen pixels back to virtual, by inverting the mapping through two known points rather than
// reimplementing it. Two conversions that agree only on some aspect ratios is the bug this avoids.
int ToVirtualX( int px )
{
	const int at0 = ToScreenX( 0 );
	const int at100 = ToScreenX( 100 );
	if ( at100 == at0 )
		return 0;

	return (( px - at0 ) * 100 ) / ( at100 - at0 );
}

int ToVirtualY( int py )
{
	const int at0 = ToScreenY( 0 );
	const int at100 = ToScreenY( 100 );
	if ( at100 == at0 )
		return 0;

	return (( py - at0 ) * 100 ) / ( at100 - at0 );
}

//*****************************************************************************
//
// The measured width of every label, which is what the layout is built from.
void MeasureLabels( int *out )
{
	for ( int i = 0; i < TabCount( ); ++i )
	{
		FTexture *tex = Picture( ComputeHeaderTabSizingPicture( g_Style, i, IsDisconnectTab( i )));
		out[i] = ( tex != NULL ) ? tex->GetScaledWidth( ) : BarFont( )->StringWidth( TabLabel( i ));
	}
}

// [rc4l] Which tab is LIT, asked rather than remembered.
//
// The browser being open IS "Play Online" being current. A stored copy would be a second source of
// truth, and it goes stale the first time anything moves the player without driving the bar --
// Escape, a console command, a mod's own submenu all do exactly that.
HeaderTab CurrentTab( )
{
	return IsServerBrowserOpen( ) ? HeaderTab::PlayOnline : HeaderTab::MainMenu;
}

//*****************************************************************************
//
// [rc4l] What the registries have told us, folded into the three signals the verdict is made from.
//
// Any one registry answering is enough for proof, and any one still outstanding is enough to keep
// the answer at Checking, which is why these are ORs across the whole list rather than a look at
// the first entry.
HeaderReach Reach( )
{
	ReachIn in;

	// [rc4l] A launch that keeps off the network has no socket to ask with, and nothing to be told.
	in.offlineLaunch = net::OfflineLaunch( );
	if ( in.offlineLaunch )
		return ComputeHeaderReach( in );

	const unsigned int count = BROWSER_GetServerRegistryCount( );
	for ( unsigned int i = 0; i < count; ++i )
	{
		std::string host;
		int port = 0;
		RegistryStatus status = RegistryStatus::Pending;

		if ( !BROWSER_GetServerRegistryStatus( i, host, port, status ))
			continue;

		if ( status == RegistryStatus::Ok )
			in.anyRegistryAnswered = true;
		else if ( status == RegistryStatus::Pending )
			in.anyRegistryPending = true;
	}

	// A local address that is not loopback means there is a network attached, whether or not
	// anything on the far side of it has spoken to us. That is exactly the LAN-only case.
	const NETADDRESS_s local = NETWORK_GetLocalAddress( );
	in.haveLocalNetwork = ( local.abIP[0] != 0 ) && ( local.abIP[0] != 127 );

	return ComputeHeaderReach( in );
}

//*****************************************************************************
//
// [rc4l] One pill on the bar. The same oval as the browser's tabs, for the same reason: these
// switch what you are looking at, they are not another surface to put things on.
void DrawPill( int tab, const HeaderRect &r, const char *label, bool bLit, bool bHot, bool bFocused,
	ReachTint tint, bool bEnabled )
{
	const int left = ToScreenX( r.x );
	const int right = ToScreenX( r.x + r.w );
	const int top = ToScreenY( r.y );
	const int bottom = ToScreenY( r.y + r.h );

	const int w = right - left;
	const int h = bottom - top;
	if (( w <= 0 ) || ( h <= 0 ))
		return;

	const int radius = h / 2;

	// [rc4l] The keyboard cursor brightens the pill it is on, exactly as hovering does, and the orb
	// sits beside it. Both together, the way the browser's tabs read: the orb alone says WHERE the
	// cursor is, and the lift says WHICH TAB it is on, which are different questions when the pill
	// and the marker beside it are a few pixels apart.
	const bool bRaised = bHot || bFocused;

	// [Doruk-Aksoy] A pill with pictures draws them in three slices; one without draws the gradient.
	const HeaderPillLook *art = ComputeHeaderPillPictures( g_Style, bLit, bRaised );
	FTexture *middle = ( art != NULL ) ? Picture( art->middle ) : NULL;
	if ( middle != NULL )
	{
		FTexture *capL = Picture( art->left );
		FTexture *capR = Picture( art->right );
		const HeaderSlices s = ComputeHeaderPillSlices( HeaderRect( left, top, w, h ),
			capL ? capL->GetScaledWidth( ) : 0, capL ? capL->GetScaledHeight( ) : 0,
			capR ? capR->GetScaledWidth( ) : 0, capR ? capR->GetScaledHeight( ) : 0 );

		DrawPicture( capL, s.left.x, s.left.y, s.left.w, s.left.h );
		DrawPicture( middle, s.middle.x, s.middle.y, s.middle.w, s.middle.h );
		DrawPicture( capR, s.right.x, s.right.y, s.right.w, s.right.h );
	}
	else
	{
		PanelColor topCol, botCol;
		ComputeHeaderPillColors( g_Style, bLit, bRaised, tint, topCol, botCol );

		for ( int row = 0; row < h; ++row )
		{
			const int inset = ComputeRoundedInset( row, h, radius );
			const int rowW = w - 2 * inset;
			if ( rowW <= 0 )
				continue;

			const PanelColor c = ComputePanelGradient( row, h, topCol, botCol );
			screen->Dim( PalEntry( c.r, c.g, c.b ), c.a / 255.f, left + inset, top + row, rowW, 1 );
		}
	}

	// [Doruk-Aksoy] A tab picture replaces the label, centred in the box its base picture sized, half faded while the tab cannot be used.
	const bool bDisconnect = IsDisconnectTab( tab );
	FTexture *pic = Picture( ComputeHeaderTabPicture( g_Style, tab, bDisconnect, bLit, bRaised ));
	FTexture *sizing = Picture( ComputeHeaderTabSizingPicture( g_Style, tab, bDisconnect ));
	if (( pic != NULL ) && ( sizing != NULL ))
	{
		const int pw = sizing->GetScaledWidth( );
		const int ph = sizing->GetScaledHeight( );
		const int px = r.x + ( r.w - pw ) / 2;
		const int py = r.y + ( r.h - ph ) / 2;
		int sx, sy, sw, sh;
		ToScreen( px, py, pw, ph, sx, sy, sw, sh );
		DrawPicture( pic, sx, sy, sw, sh, bEnabled ? int( FRACUNIT ) : int( FRACUNIT / 2 ));
		return;
	}

	// Biased to match the pill under it: DTA_Virtual* runs the raw mapping, so the label has to be
	// handed coordinates already pulled the same way ToScreen pulls the rect.
	FFont *font = BarFont( );
	const int textX = r.x + ( r.w / 2 ) - ( font->StringWidth( label ) / 2 );
	const int textY = r.y + ( r.h - font->GetHeight( )) / 2 + 1;
	const EColorRange textCol = FindColor( ComputeHeaderPillTextColor( g_Style, bLit, bRaised, bEnabled ));

	screen->DrawText( font, textCol, textX, textY, label,
		DTA_VirtualWidth, HeaderVirtW( ), DTA_VirtualHeight, HeaderVirtH( ),
		DTA_KeepRatio, true, TAG_DONE );
}

//*****************************************************************************
//
// [rc4l] The hover tooltip, laid out and drawn in virtual space the same way the browser's is.
void DrawTooltip( const char *text )
{
	const std::vector<std::string> lines = TooltipLines( text );
	if ( lines.empty( ))
		return;

	FFont *font = TipFont( );
	const int padX = 5;
	const int padY = 3;
	const int lineH = font->GetHeight( ) + 1;

	int widest = 0;
	for ( size_t i = 0; i < lines.size( ); ++i )
	{
		const int lw = font->StringWidth( lines[i].c_str( ));
		if ( lw > widest )
			widest = lw;
	}

	const int boxW = widest + 2 * padX;
	const int boxH = static_cast<int>( lines.size( )) * lineH + 2 * padY;

	const TooltipBox box = ComputeTooltipPlacement( ToVirtualX( g_PointerX ),
		ToVirtualY( g_PointerY ), boxW, boxH, HeaderVirtW( ), HeaderVirtH( ), 10, 3 );

	const int left = ToScreenX( box.x );
	const int top = ToScreenY( box.y );
	const int right = ToScreenX( box.x + box.w );
	const int bottom = ToScreenY( box.y + box.h );

	screen->Dim( ToPal( g_Style.tipBack ), g_Style.tipBack.a / 255.f, left, top, right - left, bottom - top );

	const PalEntry edge = ToPal( g_Style.tipEdge );
	const float edgeA = g_Style.tipEdge.a / 255.f;
	screen->Dim( edge, edgeA, left, top, right - left, 1 );
	screen->Dim( edge, edgeA, left, bottom - 1, right - left, 1 );
	screen->Dim( edge, edgeA, left, top, 1, bottom - top );
	screen->Dim( edge, edgeA, right - 1, top, 1, bottom - top );

	const EColorRange titleCol = FindColor( g_Style.tipTitle );
	const EColorRange textCol = FindColor( g_Style.tipText );

	// Same bias as the box it sits in, for the same reason as the pill labels.
	const int textX = box.x + padX;
	int y = box.y + padY;
	for ( size_t i = 0; i < lines.size( ); ++i )
	{
		screen->DrawText( font, ( i == 0 ) ? titleCol : textCol, textX, y,
			lines[i].c_str( ), DTA_VirtualWidth, HeaderVirtW( ), DTA_VirtualHeight, HeaderVirtH( ),
			DTA_KeepRatio, true, TAG_DONE );
		y += lineH;
	}
}

//*****************************************************************************
//
// [rc4l] The focus orb, in the margin to the left of the focused pill.
//
// Beside the pill rather than around it, and the same offset the browser uses beside its own tabs,
// so the marker keeps its relationship to whatever it is marking as the player moves between the
// two. Drawn last, over the pills, because it is the answer to "where am I" and being half buried
// under the thing it points at is how a marker gets missed.
void DrawFocusOrb( const HeaderMetrics &m, const int *widths )
{
	// [rc4l] Drawn ONLY while the bar holds the arrows -- it is the keyboard cursor, not a permanent
	// "you are here" marker. Left on when unfocused it reads as stale: pressing Up lands focus on a tab
	// that was already wearing the orb, so nothing visibly changes and it is not clear the arrows now
	// belong to the bar. Off when unfocused, it snaps on at the focused tab the instant Up reaches the
	// bar -- which is exactly the change the player needs to see.
	if ( !g_HasFocus )
	{
		g_GlowPlaced = false; // next appearance snaps to the focused tab, not slid in from a stale spot
		return;
	}

	const int lit = g_FocusTab;

	const HeaderRect r = HeaderTabRect( m, widths, TabCount( ), lit, PinnedIndex( ) );
	// From the metrics, not a literal, so the padding that has to hold this orb is checked against
	// the same number the orb is drawn at.
	const GlowPos want( r.x - m.glowInset, r.y + r.h / 2 );

	// The first placement snaps. There is nowhere to have travelled from, and sliding in from a
	// position left over from the last time the bar had focus would be a lie about where it had been.
	if ( !g_GlowPlaced )
	{
		g_GlowAt = want;
		g_GlowTravel = BeginGlowTravel( want, want );
		g_GlowLastMs = static_cast<int>( I_MSTime( ));
		g_GlowPlaced = true;
	}
	else
	{
		const int now = static_cast<int>( I_MSTime( ));
		const int delta = now - g_GlowLastMs;
		g_GlowLastMs = now;

		// Set out again whenever the destination has moved, from wherever the orb has actually got
		// to. Passing the CURRENT point is what makes a change of mind mid-flight continue smoothly
		// instead of snapping back to where the last journey began.
		if (( g_GlowTravel.to.x != want.x ) || ( g_GlowTravel.to.y != want.y ))
			g_GlowTravel = BeginGlowTravel( g_GlowAt, want );

		g_GlowTravel = StepGlowTravel( g_GlowTravel, delta );
		g_GlowAt = GlowTravelPoint( g_GlowTravel );
	}

	// The bar's own scale: how many real pixels 100 of its virtual units cover. Measured over a long
	// span for the reason the browser measures it that way, see the note at its DrawFocusGlow.
	const int span = ToScreenX( 100 ) - ToScreenX( 0 );

	zx::DrawFocusGlow( ToScreenX( g_GlowAt.x ), ToScreenY( g_GlowAt.y ), span );
}

// [rc4l] Move the keyboard cursor along the bar, and SAY SO.
//
// The bar was silent while every other menu in the engine clicks, so walking onto it felt like the
// keyboard had stopped working. Only when the cursor actually moves: the ends of the bar clamp
// rather than wrap, and a sound on a keypress that changed nothing is a worse lie than silence.
bool StepFocus( int step )
{
	const int next = StepHeaderTabPinned( g_FocusTab, TabCount( ), PinnedIndex( ), step );
	if ( next == g_FocusTab )
		return true;   // consumed, the bar still owns the key; there is simply nowhere further to go

	g_FocusTab = next;
	S_Sound( CHAN_VOICE | CHAN_UI, "menu/cursor", snd_menuvolume, ATTN_NONE );
	return true;
}

// [rc4l] The shipped metrics, with the bar's width filled in so the row of tabs can centre on it.
// Asked for in one place because the drawing and the two mouse handlers all have to be looking at
// the same row; a hit test built from a left-aligned copy would be a click that lands nowhere.
HeaderMetrics Metrics( )
{
	HeaderMetrics m = StyledMetrics( );
	m.barW = HeaderVirtW( );
	return m;
}

// What the hovered tab should say. Play Online's tooltip is its verdict, because the colour raises
// the question and the tooltip is where the answer belongs.
const char *TooltipFor( int tab, HeaderReach reach )
{
	if ( tab == static_cast<int>( HeaderTab::PlayOnline ))
		return HeaderReachTooltip( reach );

	if ( tab == static_cast<int>( HeaderTab::Continue ))
		return Continue_Tooltip( );

	return "Single player, options and everything else";
}

} // namespace

//*****************************************************************************
//
bool GlobalHeader_IsShown( )
{
	// [rc4l] Hidden on the JOIN FLOW and nowhere else: the menus a spectator gets for joining the
	// match they are already connected to. Those belong to the game rather than to choosing what to
	// play, and a Main Menu / Play Online strip over them turned backing out into a loop.
	//
	// NAMED, not inferred from "is there a netgame". The first attempt did that, and it took the bar
	// away from every menu in an online session including the main menu, which is still the main menu
	// whatever else is going on. Asked in ONE place so the drawing, the arrows and the pointer cannot
	// disagree about whether the bar exists: an invisible bar that still swallows Up is worse than a
	// visible one that misbehaves.
	// [Doruk-Aksoy] A mod that hid the bar puts its tabs in its own menus instead (GlobalHeader_RunMenuAction).
	if ( !g_Style.visible )
		return false;

	const DMenu *menu = DMenu::CurrentMenu;
	if ( menu == NULL )
		return true;

	if ( !menu->IsKindOf( RUNTIME_CLASS( DOptionMenu )))
		return true;

	const FOptionMenuDescriptor *desc =
		static_cast<const DOptionMenu *>( menu )->GetDescriptor( );
	if ( desc == NULL )
		return true;

	// All three, because the flow walks between them: the plain join, the team picker, and the class
	// picker it can lead to. Showing the bar on one of the three would put the loop back for exactly
	// the players who reached the game a slightly different way.
	static const char *const kJoinFlow[] = {
		"ZA_JoinMenu", "ZA_JoinTeamMenu", "ZA_SelectClassMenu",
	};

	for ( size_t i = 0; i < ( sizeof kJoinFlow / sizeof kJoinFlow[0] ); ++i )
	{
		if ( desc->mMenuName == FName( kJoinFlow[i] ))
			return false;
	}

	return true;
}

void GlobalHeader_Draw( )
{
	if ( !GlobalHeader_IsShown( ))
	{
		// Nothing drawn, so nothing may be holding the arrows either.
		g_HasFocus = false;
		return;
	}

	// [rc4l] Which section the player is looking at, remembered every frame, so that opening the
	// menus again can put them back where they were.
	//
	// OBSERVED rather than hooked onto the teardown, which is where two attempts at this went wrong.
	// DMenu::Close moves CurrentMenu to the parent BEFORE it reaches M_ClearMenus, so a hook there
	// asks what is open once nothing is; and switching tabs replaces the menu without closing
	// anything at all, so a hook there never fires and the answer goes stale in the other direction.
	// The last frame that had a menu on it cannot be wrong about which menu that was.
	g_ResumeBrowser = ( CurrentTab( ) == HeaderTab::PlayOnline );

	const HeaderMetrics m = Metrics( );

	int widths[kHeaderTabCount];
	MeasureLabels( widths );

	// The bar's own surface: a gradient running dark at the bottom, so the menu below it reads as
	// being under something rather than merely starting lower down.
	const int barTop = ToScreenY( 0 );
	const int barBottom = ToScreenY( m.barH );
	const int barH = barBottom - barTop;

	// [Doruk-Aksoy] The bar's picture, tiled at the bar's height or stretched across it, replaces the gradient.
	FTexture *barPic = Picture( g_Style.barPicture );
	if (( barPic != NULL ) && g_Style.barTile )
	{
		const int tileW = ComputeHeaderTileWidth( barPic->GetScaledWidth( ), barPic->GetScaledHeight( ), barH );
		for ( int x = 0; x < screen->GetWidth( ); x += tileW )
			DrawPicture( barPic, x, barTop, tileW, barH );
	}
	else if ( barPic != NULL )
	{
		DrawPicture( barPic, 0, barTop, screen->GetWidth( ), barH );
	}
	else
	{
		for ( int row = 0; row < barH; ++row )
		{
			const PanelColor c = ComputePanelGradient( row, barH, g_Style.barTop, g_Style.barBottom );
			screen->Dim( PalEntry( c.r, c.g, c.b ), c.a / 255.f, 0, barTop + row, screen->GetWidth( ), 1 );
		}
	}

	// A bright hairline along the bottom edge. The bar is the thing people are meant to notice, and
	// an edge is what makes a surface look like one rather than a darker patch of screen.
	screen->Dim( ToPal( g_Style.edge ), g_Style.edge.a / 255.f, 0, barBottom - 1, screen->GetWidth( ), 1 );

	const HeaderReach reach = Reach( );
	const int lit = static_cast<int>( CurrentTab( ));

	for ( int i = 0; i < TabCount( ); ++i )
	{
		const bool bOnline = ( i == static_cast<int>( HeaderTab::PlayOnline ));
		const ReachTint tint = bOnline ? HeaderReachTint( reach ) : ReachTint::Neutral;
		const bool bEnabled = !bOnline || PlayOnlineSelectable( reach );

		DrawPill( i, HeaderTabRect( m, widths, TabCount( ), i, PinnedIndex( ) ), TabLabel( i ), ( i == lit ),
			( i == g_HotTab ), ( g_HasFocus && ( i == g_FocusTab )), tint, bEnabled );
	}

	DrawFocusOrb( m, widths );

	if ( g_HotTab >= 0 )
		DrawTooltip( TooltipFor( g_HotTab, reach ));
}

//*****************************************************************************
//
int GlobalHeader_ScreenBottom( )
{
	// Real pixels, not virtual: the callers are drawing chrome of their own against the bar's edge,
	// and they work in the screen's own coordinates rather than ours.
	return g_Style.visible ? ToScreenY( StyledMetrics( ).barH ) : 0;
}

//*****************************************************************************
//
int GlobalHeader_MenuOffsetY( )
{
	return ComputeStyledMenuClearance( g_Style, StyledMetrics( ));
}

void GlobalHeader_ShiftMenusDown( )
{
	const int off = GlobalHeader_MenuOffsetY( );
	if ( off == 0 )
		return;

	TMap<FName, FMenuDescriptor *>::Iterator it( MenuDescriptors );
	TMap<FName, FMenuDescriptor *>::Pair *pair;

	while ( it.NextPair( pair ))
	{
		FMenuDescriptor *desc = pair->Value;
		if ( desc == NULL )
			continue;

		if ( desc->mType == MDESC_ListMenu )
		{
			FListMenuDescriptor *ld = static_cast<FListMenuDescriptor *>( desc );
			ld->mYpos += off;

			// The items carry their own absolute y, so moving the descriptor alone would move the
			// caret and leave every row where it was.
			for ( unsigned i = 0; i < ld->mItems.Size( ); ++i )
				ld->mItems[i]->OffsetPositionY( off );
		}
		else if ( desc->mType == MDESC_OptionsMenu )
		{
			FOptionMenuDescriptor *od = static_cast<FOptionMenuDescriptor *>( desc );

			// [rc4l] mPosition carries two meanings in one int, and they move opposite ways.
			//
			// Positive is a literal y. Zero or negative means "work it out from the title", and the
			// drawer NEGATES it to get there -- so making an auto-positioned menu start lower means
			// subtracting, not adding. Getting this backwards moves the title menus UP, into the
			// exact overlap the shift exists to prevent.
			if ( od->mPosition > 0 )
				od->mPosition += off;
			else
				od->mPosition -= off;
		}
	}
}

namespace
{

// [Doruk-Aksoy] A font the style names, or NULL for SmallFont when it names none or one that is not loaded.
FFont *LoadStyleFont( const std::string &name )
{
	if ( name.empty( ))
		return NULL;

	FFont *font = V_GetFont( name.c_str( ));
	if ( font == NULL )
		Printf( TEXTCOLOR_RED "FUAHEADR: no font named '%s'; the bar uses SmallFont.\n", name.c_str( ));
	return font;
}

// [Doruk-Aksoy] A text colour name TEXTCOLO does not know falls back to the shipped one, out loud.
void CheckStyleColor( std::string &name, const std::string &fallback )
{
	if (( FindColor( name ) != CR_UNTRANSLATED ) || ( stricmp( name.c_str( ), "Untranslated" ) == 0 ))
		return;

	Printf( TEXTCOLOR_RED "FUAHEADR: no text colour named '%s'; using '%s'.\n", name.c_str( ), fallback.c_str( ));
	name = fallback;
}

// [Doruk-Aksoy] A picture name no texture answers to is dropped, out loud, so the bar draws what it would without it.
void CheckStylePicture( std::string &name )
{
	if ( name.empty( ) || ( Picture( name ) != NULL ))
		return;

	Printf( TEXTCOLOR_RED "FUAHEADR: no picture named '%s'; it is not drawn.\n", name.c_str( ));
	name.clear( );
}

} // namespace

void GlobalHeader_LoadStyle( )
{
	const HeaderStyle defaults = ComputeDefaultHeaderStyle( );
	HeaderStyle style = defaults;

	// [Doruk-Aksoy] Every FUAHEADR in load order, each over the last, and a malformed one is skipped whole.
	int lastLump = 0;
	int lump;
	while (( lump = Wads.FindLump( "FUAHEADR", &lastLump )) != -1 )
	{
		FMemLump data = Wads.ReadLump( lump );
		const char *mem = static_cast<const char *>( data.GetMem( ));
		const std::string text = ( mem != NULL ) ? std::string( mem, Wads.LumpLength( lump )) : std::string( );

		HeaderStyleError err;
		if ( !ComputeApplyHeaderStyle( text, style, err ))
		{
			Printf( TEXTCOLOR_RED "%s, line %d: %s; this FUAHEADR is ignored.\n",
				Wads.GetLumpFullPath( lump ).GetChars( ), err.line, err.message.c_str( ));
		}
	}

	std::string *const names[] = { &style.normal.text, &style.hot.text, &style.lit.text,
		&style.disabledText, &style.tipTitle, &style.tipText };
	const std::string *const fallbacks[] = { &defaults.normal.text, &defaults.hot.text, &defaults.lit.text,
		&defaults.disabledText, &defaults.tipTitle, &defaults.tipText };
	for ( size_t i = 0; i < ( sizeof names / sizeof names[0] ); ++i )
		CheckStyleColor( *names[i], *fallbacks[i] );

	std::string *const pictures[] = { &style.barPicture,
		&style.normal.left, &style.normal.middle, &style.normal.right,
		&style.hot.left, &style.hot.middle, &style.hot.right,
		&style.lit.left, &style.lit.middle, &style.lit.right,
		&style.pictures[0].base, &style.pictures[0].hot, &style.pictures[0].lit,
		&style.pictures[1].base, &style.pictures[1].hot, &style.pictures[1].lit,
		&style.pictures[2].base, &style.pictures[2].hot, &style.pictures[2].lit,
		&style.disconnectPicture };
	for ( size_t i = 0; i < ( sizeof pictures / sizeof pictures[0] ); ++i )
		CheckStylePicture( *pictures[i] );

	g_BarFont = LoadStyleFont( style.font );
	g_TipFont = LoadStyleFont( style.tipFont );
	g_Style = style;
	g_StyledMetrics = ComputeStyledHeaderMetrics( g_Style, TallestLabel( ));
}

void GlobalHeader_AddMenuItems( )
{
	FMenuDescriptor **found = MenuDescriptors.CheckKey( NAME_Mainmenu );
	if ( found == NULL || *found == NULL || ( *found )->mType != MDESC_ListMenu )
		return;

	FListMenuDescriptor *desc = static_cast<FListMenuDescriptor *>( *found );
	std::vector<MenuRowInfo> items;
	for ( unsigned i = 0; i < desc->mItems.Size( ); ++i )
	{
		const FName action = desc->mItems[i]->GetAction( NULL );
		items.push_back({ desc->mItems[i]->GetY( ), action != NAME_None, ComputeMenuActionFromName( action.GetChars( )) });
	}

	const std::vector<MenuSlot> slots = ComputeHeaderMenuSlots( g_Style.visible, items, desc->mLinespacing );
	if ( slots.empty( ))
		return;

	std::string used;
	for ( int c = 'a'; c <= 'z'; ++c )
		for ( unsigned i = 0; i < desc->mItems.Size( ); ++i )
			if ( desc->mItems[i]->CheckHotkey( c ))
				used += static_cast<char>( c );

	// [Doruk-Aksoy] The added items line up with the menu's first row.
	int x = desc->mXpos;
	for ( size_t i = 0; i < items.size( ); ++i )
	{
		if ( items[i].row )
		{
			x = desc->mItems[i]->GetX( );
			break;
		}
	}

	TArray<FListMenuItem *> laid;
	int continueIndex = -1;
	for ( const MenuSlot &slot : slots )
	{
		if ( slot.source >= 0 )
		{
			FListMenuItem *item = desc->mItems[slot.source];
			item->OffsetPositionY( slot.y - item->GetY( ));
			laid.Push( item );
			continue;
		}

		const int tab = ( slot.added == MenuAction::PlayOnline ) ? static_cast<int>( HeaderTab::PlayOnline ) : static_cast<int>( HeaderTab::Continue );
		const bool bDisconnect = ( slot.added == MenuAction::Disconnect );
		const std::string label = ComputeHeaderTabLabel( g_Style, tab, bDisconnect, bDisconnect ? "Disconnect" : kTabLabels[tab] );
		const char *shown = ( label[0] == '$' ) ? GStrings[label.c_str( ) + 1] : NULL;
		const int hotkey = ComputeFreeHotkey(( shown != NULL ) ? shown : label.c_str( ), used.c_str( ));
		if ( hotkey != 0 )
			used += static_cast<char>( hotkey );

		if ( slot.added == MenuAction::Continue )
			continueIndex = int( laid.Size( ));
		const char *name = ( slot.added == MenuAction::PlayOnline ) ? "fua_PlayOnline" : ( bDisconnect ? "fua_Disconnect" : "fua_Continue" );
		laid.Push( new FListMenuItemText( x, slot.y, desc->mLinespacing, hotkey, label.c_str( ), desc->mFont,
			desc->mFontColor, desc->mFontColor2, FName( name )));
	}

	// [Doruk-Aksoy] Clear keeps the items alive, and the cursor starts on Continue, moved down by the drawer while it is hidden.
	desc->mItems.Clear( );
	for ( unsigned i = 0; i < laid.Size( ); ++i )
		desc->mItems.Push( laid[i] );
	if ( desc->mSelectedItem >= 0 )
		desc->mSelectedItem = continueIndex;
}

bool GlobalHeader_RunMenuAction( const char *menuName )
{
	const MenuAction action = ComputeMenuActionFromName( menuName );
	if ( action == MenuAction::None )
		return false;

	// [Doruk-Aksoy] Refused out loud, as the bar refuses Play Online in an offline launch, and Continue when it is not there.
	const bool bAvailable = ( action == MenuAction::PlayOnline )
		? PlayOnlineSelectable( Reach( ))
		: ComputeMenuActionShown( action, Continue_IsShown( ), Continue_IsDisconnect( ));
	if ( !bAvailable )
	{
		S_Sound( CHAN_VOICE | CHAN_UI, "menu/invalid", snd_menuvolume, ATTN_NONE );
		return true;
	}

	if ( action == MenuAction::PlayOnline )
		M_SetMenu( FName( "ZA_Browser" ), -1 );
	else
		Continue_Activate( );
	return true;
}

bool GlobalHeader_HidesMenuItem( const char *actionName )
{
	return !ComputeMenuActionShown( ComputeMenuActionFromName( actionName ), Continue_IsShown( ), Continue_IsDisconnect( ));
}

bool GlobalHeader_HasFocus( )
{
	return g_HasFocus;
}

void GlobalHeader_TakeFocus( )
{
	// A bar that is not there cannot hold the arrows. Without this, Up off the top row of an in-game
	// menu would hand them to something invisible and the menu would stop responding.
	if ( !GlobalHeader_IsShown( ))
		return;

	// Land on the tab that is lit. Arriving anywhere else would mean the cursor appears somewhere
	// the player was not already looking.
	g_FocusTab = static_cast<int>( CurrentTab( ));
	g_HasFocus = true;
}

void GlobalHeader_ReleaseFocus( )
{
	g_HasFocus = false;
}

//*****************************************************************************
//
bool GlobalHeader_ResumeBrowser( )
{
	// [rc4l] "Come back to the section you were in" means nothing where there are no sections to be
	// in. Without this the redirect still fired during an online session, which is the loop the bar
	// was hidden to stop: Escape closed the menu, the next Escape reopened it on the browser, and
	// leaving took as many presses as it took to walk back out.
	if ( !GlobalHeader_IsShown( ))
		return false;

	MenuResumeIn in;
	in.lastShown = g_ResumeBrowser ? MenuSection::Browser : MenuSection::MainMenu;

	// joinReady is deliberately NOT read here. It is a one-shot the caller consumes, and asking for
	// it twice is the bug that made Escape open the main menu over a browser it had just opened.
	in.joinReady = false;

	return ( ComputeMenuToOpen( in ) == MenuSection::Browser );
}

//*****************************************************************************
//
bool GlobalHeader_NavLeft( )
{
	if ( !g_HasFocus )
		return false;

	return StepFocus( -1 );
}

bool GlobalHeader_NavRight( )
{
	if ( !g_HasFocus )
		return false;

	return StepFocus( +1 );
}

bool GlobalHeader_NavDown( )
{
	if ( !g_HasFocus )
		return false;

	// Down leaves the bar and hands the arrows back to whatever is under it.
	g_HasFocus = false;
	return true;
}

//*****************************************************************************
//
namespace
{

// [rc4l] Go where a tab leads, or do nothing if we are already there.
//
// Re-opening the menu you are already in would rebuild it under the player and throw away where
// they were in it, which is a real cost for a keypress that was meant to do nothing.
bool GoToTab( int tab )
{
	if ( tab == static_cast<int>( CurrentTab( )))
		return false;

	const bool bOnline = ( tab == static_cast<int>( HeaderTab::PlayOnline ));

	if ( bOnline && !PlayOnlineSelectable( Reach( )))
		return false;

	// [rc4l] TORN DOWN FIRST, so the tab we are arriving at is not a CHILD of the tab we are leaving.
	//
	// M_SetMenu hangs the new menu off whatever is open at the time, and the bar is a switch between
	// siblings rather than a step deeper into anything. Parenting them is what made Escape on the
	// main menu land on the browser: the browser was its parent, so backing out of one WAS arriving
	// at the other. Nothing was reopening it, which is why every attempt to fix this by deciding what
	// to OPEN missed -- the menu had never been closed.
	// And opened WITHOUT the redirect, because we already know where we are going. Left on, it would
	// reopen the section we just closed and the tab actually clicked would be stacked on top of that
	// instead, which is the same parenting bug one step further along.
	M_ClearMenus( );
	M_StartControlPanel( false, false );

	if ( bOnline )
		M_SetMenu( "ZA_Browser", -1 );
	else
		M_SetMenu( NAME_Mainmenu, -1 );

	return true;
}

// [rc4l] Pressing a tab, by whichever route, and SAYING SO. One place, so the keyboard and the
// pointer cannot come to mean different things or make different noises.
//
// What it returns is whether the press was CONSUMED, which is not the same as whether it went
// anywhere. A refused press still has to be consumed, because the menu under the bar is listening to
// the same Enter: letting one through is how Enter on the bar used to start a new game.
bool PressTab( int tab, bool bDropFocus )
{
	// [rc4l] Continue is a button, not a place. It is never "where you are", so the already-here
	// branch below would never fire for it, and it must act before that branch reads CurrentTab and
	// decides it is somewhere to go. No confirmation: the decision was made when the button chose to
	// exist, and asking again is a second decision about the same thing.
	if ( tab == static_cast<int>( HeaderTab::Continue ))
	{
		if ( bDropFocus )
			g_HasFocus = false;

		S_Sound( CHAN_VOICE | CHAN_UI, "menu/choose", snd_menuvolume, ATTN_NONE );
		Continue_Activate( );
		return true;
	}

	if ( tab == static_cast<int>( CurrentTab( )))
	{
		// Already here, so there is nothing to open and the useful thing left is to get out of the
		// way. A player pressing Enter on the tab they are already on is asking to be let into the
		// menu under it, which is exactly what Down does, so the two now agree. Re-opening the menu
		// would rebuild it underneath them and throw away where they had got to in it.
		if ( bDropFocus )
			g_HasFocus = false;

		S_Sound( CHAN_VOICE | CHAN_UI, "menu/cursor", snd_menuvolume, ATTN_NONE );
		return true;
	}

	if ( GoToTab( tab ))
	{
		S_Sound( CHAN_VOICE | CHAN_UI, "menu/choose", snd_menuvolume, ATTN_NONE );
		return true;
	}

	// [rc4l] Somewhere we cannot go, Play Online in an offline launch, refused out loud rather than in silence.
	S_Sound( CHAN_VOICE | CHAN_UI, "menu/invalid", snd_menuvolume, ATTN_NONE );
	return true;
}

} // namespace

bool GlobalHeader_Activate( )
{
	if ( !g_HasFocus )
		return false;

	return PressTab( g_FocusTab, true );
}

//*****************************************************************************
//
bool GlobalHeader_MouseMove( int screenX, int screenY )
{
	if ( !GlobalHeader_IsShown( ))
		return false;

	g_PointerX = screenX;
	g_PointerY = screenY;

	const HeaderMetrics m = Metrics( );
	int widths[kHeaderTabCount];
	MeasureLabels( widths );

	const int vx = ToVirtualX( screenX );
	const int vy = ToVirtualY( screenY );

	g_HotTab = HeaderTabAtPoint( m, widths, TabCount( ), vx, vy, PinnedIndex( ) );

	// The bar swallows the move over its whole surface, pill or not, so the menu underneath does not
	// highlight a row the pointer is nowhere near.
	return HeaderBarContains( m, vy );
}

bool GlobalHeader_MouseClick( int screenX, int screenY )
{
	if ( !GlobalHeader_IsShown( ))
		return false;

	const HeaderMetrics m = Metrics( );
	int widths[kHeaderTabCount];
	MeasureLabels( widths );

	const int vx = ToVirtualX( screenX );
	const int vy = ToVirtualY( screenY );

	if ( !HeaderBarContains( m, vy ))
		return false;

	const int tab = HeaderTabAtPoint( m, widths, TabCount( ), vx, vy, PinnedIndex( ) );
	if ( tab >= 0 )
	{
		// The pointer parks the keyboard cursor where it clicked, WITHOUT claiming the arrows. A
		// mouse user who clicks Play Online wants to be in the browser, not left holding a bar
		// that swallows the first arrow key they press once they get there. Which is also why the
		// click never drops focus: it never took any.
		g_FocusTab = tab;
		PressTab( tab, false );
	}

	// Consumed either way: a click on the bar's background is still a click on the bar.
	return true;
}

} // namespace zx

// [rc4l] The server browser's menu below the bar asks it where its bottom is and whether it has the keyboard.
static const zx::MenuChrome g_GlobalHeaderChrome = { zx::GlobalHeader_ScreenBottom, zx::GlobalHeader_HasFocus };
static const bool g_bGlobalHeaderChromeInstalled = ( zx::SetMenuChrome( &g_GlobalHeaderChrome ), true );

// [Doruk-Aksoy] The download bar sits under the bar while it is drawn, which is while a menu is up and the bar is shown.
static int GlobalHeader_NoticeTop( )
{
	return (( menuactive != MENU_Off ) && zx::GlobalHeader_IsShown( )) ? zx::GlobalHeader_ScreenBottom( ) : 0;
}
static const bool g_bGlobalHeaderNoticeInstalled = ( zx::SetNoticeTop( &GlobalHeader_NoticeTop ), true );
