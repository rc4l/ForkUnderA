// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The bridge's netgame reads as JSON: net.state (this instance's side of a netgame) and world.actors (the synced actors by network id), so two instances' worlds can be compared.

#ifndef ZX_NETRPC_COMPUTE_H
#define ZX_NETRPC_COMPUTE_H

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace zx { namespace mcp {

// [rc4l] NETWORK_GetState()'s role by name: single, skirmish (single-player multiplayer), client, server.
const char *ComputeNetRoleName(int netState);

// [rc4l] A client's CONNECTIONSTATE_e by name, from disconnected to active.
const char *ComputeConnectionStateName(int state);

// [rc4l] A server's CLIENTSTATE_e for one slot by name, from free to spawned.
const char *ComputeClientSlotStateName(int state);

// [rc4l] One client as the server holds it: its player, name, slot state, ping, the last server tic it said it saw and its own tic.
struct NetClientRow
{
	int player = -1;
	std::string name;
	int state = 0;
	int ping = 0;
	long long lastServerTic = 0;
	long long clientTic = 0;
	bool spectating = false;
	bool bot = false;
	std::string account;   // [rc4l] the account it proved at join (features/identity), empty before
};

std::string ComputeNetClientJson(const NetClientRow &row);

// [rc4l] One actor as this instance holds it, positions in map units and the angle in degrees.
struct WorldActorRow
{
	unsigned netId = 0;
	std::string cls;
	double x = 0, y = 0, z = 0;
	double prevX = 0, prevY = 0, prevZ = 0;   // [rc4l] where it was when its last tic began, the start of what the renderer interpolates
	double radius = 0, height = 0;   // [Doruk-Aksoy] its collision box, which a script can resize
	double floorZ = 0;   // [Doruk-Aksoy] the floor it stands on as this instance worked it out, which a client can hold lower than its server
	double floorClip = 0; // [rc4l] how far it sinks into a TERRAIN floor, which a server sends for a small splash
	double velX = 0, velY = 0, velZ = 0;
	double angle = 0;
	double prevAngle = 0;   // [Doruk-Aksoy] its angle when its last tic began, which the renderer turns from, listed only when it differs from angle
	int health = 0;
	int player = -1;     // [rc4l] the player whose pawn it is, or -1
	double scaleX = 1, scaleY = 1;   // [rc4l] its sprite's scale, which a player's skin sets on their body
	double drawnScaleX = 1, drawnScaleY = 1;   // [rc4l] the scale it is drawn at, which for a player's pawn is their skin's (P_CheckPlayerSprite)
	std::string sprite;  // [rc4l] the sprite and frame it shows, as "TROOA"
	unsigned translation = 0;   // [Doruk-Aksoy] its colour translation, type << 16 | index, as a server sends it
	uint32_t renderFlags = 0, renderFlags2 = 0;   // [Doruk-Aksoy] its render words, which a snapshot client's mirror draws by
	double alpha = 1;   // [Doruk-Aksoy] its alpha, which DEHACKED's flag codepointers change
	uint32_t style = 0, flags = 0, flags8 = 0, bounceFlags = 0;   // [Doruk-Aksoy] its render style as a DWORD, its first and MBF21 flag words and its bounce flags
	bool mirror = false;   // [Doruk-Aksoy] a snapshot client's mirror, listed under its snapshot id
	bool dormant = false;   // [Kaori-Chani] MF2_DORMANT, a light's undrawn, listed when set
	std::string script;   // [rc4l] its script fields as a JSON object, listed when asked for and its class has any
	// [Kaori-Chani] How many sticks it carries and whether it rides a host, sticky's chain as a
	// projectile mirror's stop reads it, each listed when set.
	int stuck = 0;
	bool rides = false;
	// [Kaori-Chani] Its ThruBits groups, listed off 0, and the name tag it holds, listed where it
	// holds its own or its class's.
	int thruBits = 0;
	bool hasTag = false;
	std::string tag;
	double spriteOffsetX = 0, spriteOffsetY = 0;   // [Doruk-Aksoy] A_SpriteOffset's shift, listed only when set
	double viewYaw = 0, viewPitch = 0, viewRoll = 0;   // [Doruk-Aksoy] its view angles in degrees, listed only when set
	double spriteAngle = 0, spriteRotation = 0;   // [Doruk-Aksoy] its SpriteAngle and SpriteRotation in degrees, listed only when set
	double visibleStartAngle = 0, visibleEndAngle = 0, visibleStartPitch = 0, visibleEndPitch = 0;   // [Doruk-Aksoy] its VisibleAngles and VisiblePitch in degrees, listed only when set
	std::string material;   // [Kaori-Chani] its fua_Material's name, listed only when it has one
	std::string models;   // [Doruk-Aksoy] what A_ChangeModel and the model flag actions changed, as features/change-model's text, listed only when set
	unsigned ownUniforms = 0;   // [Kaori-Chani] its own uniform values' mask, listed when set
	unsigned stencil = 0;   // [Kaori-Chani] its stencil colour's rgb, listed when not 0
	double gravity = 1;   // [Kaori-Chani] its gravity factor, listed when not 1
	double roll = 0;   // [Kaori-Chani] its sprite roll in signed degrees, listed when not 0
	double viewAlpha = -1;   // [Kaori-Chani] its alpha in this client's own view, listed off alpha
	bool hasFrom = false;   // [Kaori-Chani] it has a blend flag, so its pitch and `from` are listed
	double pitch = 0;   // [Kaori-Chani] its pitch in signed degrees
	// [Kaori-Chani] What its angle, pitch, roll, drawn scale and view alpha blend from this tic.
	double fromAngle = 0, fromPitch = 0, fromRoll = 0;
	double fromScaleX = 1, fromScaleY = 1, fromAlpha = 1;
	// [Doruk-Aksoy] A dynamic light's colour, its two sizes, its type and its spot, with the pitch it keeps where one is set, listed for a light alone.
	struct Light
	{
		bool set = false;
		int red = 0, green = 0, blue = 0, size1 = 0, size2 = 0, type = 0;
		bool spot = false, spotPitchSet = false;
		double spotPitch = 0;
	} light;
	// [Doruk-Aksoy] Members a { } block writes and a server sends with no other row field, listed when asked for.
	struct Members
	{
		bool set = false;
		double speed = 0, friction = 0, maxStepHeight = 0, maxDropOffHeight = 0;
		int special = 0, reactionTime = 0;
		int args[5] = { 0, 0, 0, 0, 0 };
	} members;
};

std::string ComputeWorldActorJson(const WorldActorRow &row);

// [rc4l] A script object world.actors lists beside the actors: its index among the objects a snapshot names, its class, and its script fields as a JSON object.
struct ScriptObjectRow
{
	unsigned index = 0;
	std::string cls;
	std::string script;
};

// [rc4l] The objects as world.actors' "objects" member, those without script fields left out.
std::string ComputeScriptObjectsJson(const std::vector<ScriptObjectRow> &rows);

// [rc4l] One quad of the recorded HUD as ui.hud lists it: its texture's name (empty for a fill), its screen rectangle, colour and alpha, translation, record kind, blend, and whether a script's ui code drew it.
struct HudQuadRow
{
	std::string material;
	double x = 0, y = 0, w = 0, h = 0;
	double r = 1, g = 1, b = 1, a = 1;
	int translation = 0, kind = 0, blend = 0;
	bool script = false;
};

// [rc4l] ui.hud's answer: the screen's size, whether a HUD is recorded, and its quads in draw order, the script's alone when onlyScript.
std::string ComputeHudJson(int screenW, int screenH, bool recorded, const std::vector<HudQuadRow> &rows, bool onlyScript);

// [rc4l] Rows in network id order, so two instances list the same actors in the same order whatever their thinker lists hold.
void ComputeSortActorRows(std::vector<WorldActorRow> &rows);

// [Doruk-Aksoy] Whether a snapshot client lists a mirror: always when asked for every mirror, else only where no legacy actor holds its id (level 3), so each id lists once.
bool ComputeListsMirror(bool idHasLegacy, bool allMirrors);

// [rc4l] One sector's look as a netgame syncs it: plane heights at its sound origin, light, colour and fade, and its flats' names.
struct SectorStateRow
{
	int index = 0;
	double floor = 0, ceiling = 0;
	int light = 0;
	unsigned color = 0, fade = 0;   // [rc4l] PalEntry values, rgb only
	int desaturation = 0;
	std::string floorTex, ceilingTex;
	// [rc4l] What else only a server writes of it (features/net-replication's families).
	double gravity = 0, friction = 0;
	int special = 0;
	double reflectFloor = 0, reflectCeiling = 0;
	double xScaleFloor = 0, yScaleFloor = 0, xScaleCeiling = 0, yScaleCeiling = 0;
	double angleFloor = 0, angleCeiling = 0;   // [rc4l] degrees
	// [Doruk-Aksoy] features/sector-damage: the sector's own damage, amount, interval, leak and flags, and its type's name.
	int damageAmount = 0, damageInterval = 0, damageLeak = 0;
	unsigned damageFlags = 0;
	std::string damageType;
	// [Doruk-Aksoy] features/sector-glow: each plane's own glow, floor colour and height then the ceiling's.
	unsigned glowFloorColor = 0, glowCeilingColor = 0;
	double glowFloorHeight = 0, glowCeilingHeight = 0;
	int fogDensity = 0;	// [Doruk-Aksoy] features/fog-density: the sector's own, halved
	int healthFloor = 0, healthCeiling = 0, health3d = 0;	// [Doruk-Aksoy] features/destructible: each part's health
	// [rc4l] Each light list entry's plane height at the sector's centre, which the list copies and only a recalculation renews.
	std::vector<double> lightTops;
	// [Doruk-Aksoy] Asked for (offsets): the floor's x and y texture offsets, then the ceiling's, which a scroller moves on each machine's own clock.
	bool offsets = false;
	double planeOffsets[4] = { 0, 0, 0, 0 };
};

std::string ComputeSectorStateJson(const SectorStateRow &row);

// [rc4l] One sidedef's look: its three textures' names, its own light and its flags.
struct SideStateRow
{
	int index = 0;
	std::string top, mid, bottom;
	int light = 0;
	unsigned flags = 0;
	// [Doruk-Aksoy] Asked for (offsets): the top's, middle's and bottom's x then y texture offsets.
	bool offsets = false;
	double partOffsets[6] = { 0, 0, 0, 0, 0, 0 };
};

std::string ComputeSideStateJson(const SideStateRow &row);

// [rc4l] One line's server-written look: its translucency and the flags clients move and draw by.
struct LineStateRow
{
	int index = 0;
	double alpha = 0;
	unsigned flags = 0;
	int automapStyle = 0;	// [Doruk-Aksoy] Line_SetAutomapStyle's
	bool mapped = false;	// [Doruk-Aksoy] this instance's own ML_MAPPED, which no other machine shares
	int health = 0;	// [Doruk-Aksoy] features/destructible
};

std::string ComputeLineStateJson(const LineStateRow &row);

// [rc4l] One player as a netgame sends it: the counts and weapon every client is sent, and the health, armor and inventory its owner is.
struct PlayerStateRow
{
	int index = 0;
	int health = 0, armor = 0;
	int frags = 0, kills = 0, items = 0, secrets = 0;
	std::string weapon;
	std::vector<std::pair<std::string, int>> inventory;   // [rc4l] each item's class and amount, in any order
};

// [rc4l] A player's world.playerstate row, its inventory sorted by class so two instances list it alike.
std::string ComputePlayerStateJson(PlayerStateRow row);

// [rc4l] The level's state every client is sent: its gravity, air control, sky scroll speeds and counts.
struct LevelStateRow
{
	double gravity = 0, airControl = 0, skySpeed1 = 0, skySpeed2 = 0;
	int totalSecrets = 0, foundSecrets = 0, totalItems = 0, foundItems = 0, totalMonsters = 0, killedMonsters = 0;
};

std::string ComputeLevelStateJson(const LevelStateRow &row);

// [Doruk-Aksoy] One live particle: where it is in map units, its alpha, fade, size and size step, the tics it has left, its 0xRRGGBB and whether it is fullbright.
struct ParticleRow
{
	double x = 0, y = 0, z = 0;
	double alpha = 0, fadestep = 0, size = 0, sizestep = 0;
	int ttl = 0;
	unsigned color = 0;
	bool bright = false;
};

// [Doruk-Aksoy] A particle's world.particles row; the alpha and steps to a millionth, which a float holds.
std::string ComputeParticleRowJson(const ParticleRow &row);

// [Doruk-Aksoy] One running earthquake (features/quake): its centre's net id, clock, flags, intensities, wave speeds, falloff, high point,
// roll, radii, multipliers and damage.
struct QuakeRow
{
	unsigned netId = 0;
	int countdown = 0, countdownStart = 0, flags = 0, highpoint = 0, miniCount = 0, damage = 0;
	double intensity[3] = { 0, 0, 0 }, waveSpeed[3] = { 0, 0, 0 };
	double falloff = 0, rollIntensity = 0, rollWave = 0;
	double damageRadius = 0, tremorRadius = 0, damageMultiplier = 0, thrustMultiplier = 0;
};

// [Doruk-Aksoy] A quake's world.quakes row, its fractions to a thousandth.
std::string ComputeQuakeRowJson(const QuakeRow &row);

// [Kaori-Chani] One camera texture (SetCameraToTexture): its texture's name, its field of view,
// and its camera's net id, which may be a snapshot mirror's.
struct CameraTexRow
{
	std::string texture;
	int fov = 0;
	unsigned netId = 0;
	bool mirror = false;
};

// [Kaori-Chani] A camera texture's world.cameratextures row, `"mirror":1` only for a mirror.
std::string ComputeCameraTexRowJson(const CameraTexRow &row);

// [Kaori-Chani] How many live thinkers one class has, by its type name.
struct ThinkerCountRow
{
	std::string cls;
	int count = 0;
};

// [Kaori-Chani] A class's world.thinkers row.
std::string ComputeThinkerCountJson(const ThinkerCountRow &row);

// [Kaori-Chani] A skybox the level or a sector points at: whether there is one, its class and tid,
// and whether it is a snapshot mirror.
struct SkyboxRow
{
	bool present = false;
	std::string cls;
	int tid = 0;
	bool mirror = false;
};

// [Kaori-Chani] A skybox's world.skybox value, null for none and `"mirror":1` only for a mirror.
std::string ComputeSkyboxJson(const SkyboxRow &row);

// [Kaori-Chani] One sector's skyboxes: its ceiling's and floor's, and the two bits a SkyPicker
// with no viewpoint sets so the sector ignores the level's default.
struct SectorSkyboxRow
{
	int index = 0;
	SkyboxRow ceiling;
	SkyboxRow floor;
	bool noCeiling = false;
	bool noFloor = false;
};

// [Kaori-Chani] A sector's world.skybox value: its index, both skyboxes and both bits as 0 or 1.
std::string ComputeSectorSkyboxJson(const SectorSkyboxRow &row);

// [Doruk-Aksoy] One of a player's weapon layers: its id, its state as owner class and offset, sprite and frame, tics left, offset, scale, turn, pivot, alpha, PSPF flags, translation and whether the player's own states made it.
struct PSpriteLayerRow
{
	int layer = 0, offset = -1, frame = 0, tics = 0, flags = 0, translation = 0;
	bool pawnOwned = false;
	std::string owner, sprite;
	double sx = 0, sy = 0, scaleX = 1, scaleY = 1, rotation = 0, pivotX = 0, pivotY = 0, alpha = 1;
};

// [Doruk-Aksoy] A layer's player.layers row, its fractions to a thousandth.
std::string ComputePSpriteLayerJson(const PSpriteLayerRow &row);

// [Doruk-Aksoy] `"key":[v0,v1,...]`, a JSON member of `count` whole numbers.
std::string ComputeIntListJson(const char *key, const int64_t *values, int count);

// [rc4l] The page [first, first + count) of total rows a paged read covers, clamped to what exists.
void ComputePageRange(int total, long first, long count, int &begin, int &end);

}} // namespace zx::mcp

#endif // ZX_NETRPC_COMPUTE_H
