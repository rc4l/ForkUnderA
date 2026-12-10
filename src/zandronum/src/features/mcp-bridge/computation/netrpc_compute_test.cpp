// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/mcp-bridge/computation/netrpc_compute.h"

#include <gtest/gtest.h>

using namespace zx::mcp;

TEST(ComputeNetRoleName, EachRoleAndAnUnknownOne)
{
	EXPECT_STREQ("single", ComputeNetRoleName(0));
	EXPECT_STREQ("skirmish", ComputeNetRoleName(1));
	EXPECT_STREQ("client", ComputeNetRoleName(2));
	EXPECT_STREQ("server", ComputeNetRoleName(3));
	EXPECT_STREQ("unknown", ComputeNetRoleName(4));
	EXPECT_STREQ("unknown", ComputeNetRoleName(-1));
}

TEST(ComputeConnectionStateName, FromDisconnectedToActive)
{
	EXPECT_STREQ("disconnected", ComputeConnectionStateName(0));
	EXPECT_STREQ("connecting", ComputeConnectionStateName(1));
	EXPECT_STREQ("authenticating", ComputeConnectionStateName(2));
	EXPECT_STREQ("requesting_snapshot", ComputeConnectionStateName(3));
	EXPECT_STREQ("receiving_snapshot", ComputeConnectionStateName(4));
	EXPECT_STREQ("active", ComputeConnectionStateName(5));
	EXPECT_STREQ("unknown", ComputeConnectionStateName(6));
	EXPECT_STREQ("unknown", ComputeConnectionStateName(-3));
}

TEST(ComputeClientSlotStateName, FromFreeToSpawned)
{
	EXPECT_STREQ("free", ComputeClientSlotStateName(0));
	EXPECT_STREQ("challenge", ComputeClientSlotStateName(1));
	EXPECT_STREQ("connected", ComputeClientSlotStateName(2));
	EXPECT_STREQ("authenticated_outdated_map", ComputeClientSlotStateName(3));
	EXPECT_STREQ("authenticated", ComputeClientSlotStateName(4));
	EXPECT_STREQ("spawned_needs_authentication", ComputeClientSlotStateName(5));
	EXPECT_STREQ("spawned", ComputeClientSlotStateName(6));
	EXPECT_STREQ("unknown", ComputeClientSlotStateName(7));
	EXPECT_STREQ("unknown", ComputeClientSlotStateName(-1));
}

TEST(ComputeNetClientJson, EveryFieldWithTheNameEscaped)
{
	NetClientRow r;
	r.player = 1;
	r.name = "a\"b";
	r.state = 6;
	r.ping = 48;
	r.lastServerTic = 700;
	r.clientTic = 690;
	r.spectating = true;
	EXPECT_EQ("{\"player\":1,\"name\":\"a\\\"b\",\"state\":\"spawned\",\"ping\":48,\"lastServerTic\":700,\"clientTic\":690,\"spectating\":true,\"bot\":false,\"account\":\"\"}",
		ComputeNetClientJson(r));
	r.spectating = false;
	r.bot = true;
	EXPECT_NE(std::string::npos, ComputeNetClientJson(r).find("\"spectating\":false,\"bot\":true"));
	r.account = "player-3f2a";
	EXPECT_NE(std::string::npos, ComputeNetClientJson(r).find("\"account\":\"player-3f2a\"}"));
}

TEST(ComputeWorldActorJson, PositionsToAThousandthAndEveryField)
{
	WorldActorRow r;
	r.netId = 12;
	r.cls = "DoomImp";
	r.x = 1.5;
	r.y = -2.25;
	r.z = 0.0005;
	r.prevX = 1;
	r.prevY = -2;
	r.prevZ = 0;
	r.radius = 20;
	r.height = 56.5;
	r.floorZ = -64;
	r.floorClip = 10;
	r.velX = 3;
	r.angle = 90;
	r.prevAngle = 90;
	r.health = 60;
	r.sprite = "TROOA";
	r.translation = (9u << 16) | 2;
	r.renderFlags = 0x8000;
	r.renderFlags2 = 3;
	r.alpha = 0.5;
	r.style = 0x01020301;
	r.flags = 0x40000;
	r.flags8 = 4;
	r.bounceFlags = 0x1000;
	EXPECT_EQ("{\"netid\":12,\"c\":\"DoomImp\",\"x\":1.500,\"y\":-2.250,\"z\":0.001,\"px\":1.000,\"py\":-2.000,\"pz\":0.000,\"rad\":20.000,\"hgt\":56.500,\"fz\":-64.000,\"clip\":10.000,\"vx\":3.000,\"vy\":0.000,\"vz\":0.000,\"angle\":90.000,\"health\":60,\"player\":-1,\"sx\":1.000,\"sy\":1.000,\"dsx\":1.000,\"dsy\":1.000,\"sprite\":\"TROOA\",\"tr\":589826,\"rf\":32768,\"rf2\":3,\"alpha\":0.500,\"style\":16909057,\"fl\":262144,\"fl8\":4,\"bounce\":4096}",
		ComputeWorldActorJson(r));
}

// [Doruk-Aksoy] A snapshot client's mirror is marked, so a reader can tell it from the legacy copy that holds the same id.
TEST(ComputeWorldActorJson, AMirrorIsMarked)
{
	WorldActorRow r;
	r.netId = 7;
	r.mirror = true;
	const std::string json = ComputeWorldActorJson(r);
	EXPECT_NE(std::string::npos, json.find(",\"mirror\":1}"));
}

// [Kaori-Chani] A dormant actor, an undrawn light among them, is marked, and an awake one is not.
TEST(ComputeWorldActorJson, ADormantActorIsMarked)
{
	WorldActorRow r;
	r.cls = "PointLight";
	EXPECT_EQ(std::string::npos, ComputeWorldActorJson(r).find("dormant"));
	r.dormant = true;
	r.mirror = true;
	EXPECT_NE(std::string::npos, ComputeWorldActorJson(r).find(",\"mirror\":1,\"dormant\":1}"));
}

// [Doruk-Aksoy] A light row lists its colour, sizes, type and spot, its spot pitch only where one is set, and any other row lists none.
TEST(ComputeWorldActorJson, ALightRowListsItsLight)
{
	WorldActorRow r;
	r.cls = "ZxCarrier";
	EXPECT_EQ(std::string::npos, ComputeWorldActorJson(r).find("light"));
	r.cls = "DynamicLight";
	r.light.set = true;
	r.light.red = 255; r.light.green = 16; r.light.blue = 0;
	r.light.size1 = 64; r.light.size2 = 32; r.light.type = 1;
	EXPECT_NE(std::string::npos, ComputeWorldActorJson(r).find(",\"light\":{\"r\":255,\"g\":16,\"b\":0,\"size1\":64,\"size2\":32,\"type\":1,\"spot\":0}}"));
	r.light.spot = true;
	r.light.spotPitchSet = true;
	r.light.spotPitch = 30;
	EXPECT_NE(std::string::npos, ComputeWorldActorJson(r).find("\"spot\":1,\"spitch\":30.000}}"));
}

// [rc4l] A row lists its script fields last, and only when it has them.
TEST(ComputeWorldActorJson, ScriptFieldsAreListedWhenPresent)
{
	WorldActorRow r;
	EXPECT_EQ(std::string::npos, ComputeWorldActorJson(r).find("script"));
	r.script = "{\"count\":[3]}";
	const std::string json = ComputeWorldActorJson(r), tail = ",\"script\":{\"count\":[3]}}";
	EXPECT_EQ(json.substr(json.size() - tail.size()), tail);
}

// [Doruk-Aksoy] Written members are listed last and only when asked for, each arg in order.
TEST(ComputeWorldActorJson, MembersAreListedWhenAskedFor)
{
	WorldActorRow r;
	EXPECT_EQ(std::string::npos, ComputeWorldActorJson(r).find("members"));
	r.members.set = true;
	r.members.speed = 9; r.members.friction = 0.5; r.members.maxStepHeight = 30; r.members.maxDropOffHeight = 40;
	r.members.special = 80; r.members.reactionTime = 3;
	for (int i = 0; i < 5; ++i) r.members.args[i] = i + 1;
	EXPECT_NE(std::string::npos, ComputeWorldActorJson(r).find(",\"members\":{\"speed\":9.000,\"friction\":0.500,\"step\":30.000,\"drop\":40.000,\"special\":80,\"react\":3,\"args\":[1,2,3,4,5]}}"));
}

// [Doruk-Aksoy] The angle a tic began at is listed only when it differs from the angle, as a mirror that never ticks can hold it.
TEST(ComputeWorldActorJson, APreviousAngleIsListedOnlyWhenItDiffers)
{
	WorldActorRow r;
	r.angle = 270;
	r.prevAngle = 270;
	EXPECT_EQ(std::string::npos, ComputeWorldActorJson(r).find("pang"));
	r.prevAngle = 0;
	EXPECT_NE(std::string::npos, ComputeWorldActorJson(r).find(",\"pang\":0.000"));
}

// [Doruk-Aksoy] A sprite offset and view angles are listed only when set, each pair or triple whole once any of it is.
TEST(ComputeWorldActorJson, ASpriteOffsetAndViewAnglesAreListedWhenSet)
{
	WorldActorRow r;
	EXPECT_EQ(std::string::npos, ComputeWorldActorJson(r).find("sox"));
	EXPECT_EQ(std::string::npos, ComputeWorldActorJson(r).find("vyaw"));
	r.spriteOffsetY = -6;
	r.viewRoll = 30;
	const std::string json = ComputeWorldActorJson(r);
	EXPECT_NE(std::string::npos, json.find(",\"sox\":0.000,\"soy\":-6.000"));
	EXPECT_NE(std::string::npos, json.find(",\"vyaw\":0.000,\"vpitch\":0.000,\"vroll\":30.000}"));
	r.spriteOffsetY = 0; r.spriteOffsetX = 2; r.viewRoll = 0; r.viewPitch = -5;
	EXPECT_NE(std::string::npos, ComputeWorldActorJson(r).find(",\"sox\":2.000,\"soy\":0.000,\"vyaw\":0.000,\"vpitch\":-5.000"));
	r.viewPitch = 0; r.viewYaw = 10;
	EXPECT_NE(std::string::npos, ComputeWorldActorJson(r).find(",\"vyaw\":10.000"));
	// [Doruk-Aksoy] SpriteAngle and SpriteRotation, the pair once either is set.
	EXPECT_EQ(std::string::npos, ComputeWorldActorJson(r).find("sang"));
	r.spriteRotation = 270;
	EXPECT_NE(std::string::npos, ComputeWorldActorJson(r).find(",\"sang\":0.000,\"srot\":270.000}"));
	r.spriteRotation = 0; r.spriteAngle = 90;
	EXPECT_NE(std::string::npos, ComputeWorldActorJson(r).find(",\"sang\":90.000,\"srot\":0.000}"));
	r.spriteAngle = 0;
	// [Doruk-Aksoy] VisibleAngles and VisiblePitch, all four once any is set.
	EXPECT_EQ(std::string::npos, ComputeWorldActorJson(r).find("vang0"));
	r.visibleStartAngle = -45;
	EXPECT_NE(std::string::npos, ComputeWorldActorJson(r).find(",\"vang0\":-45.000,\"vang1\":0.000,\"vpit0\":0.000,\"vpit1\":0.000"));
	r.visibleStartAngle = 0; r.visibleEndAngle = 45;
	EXPECT_NE(std::string::npos, ComputeWorldActorJson(r).find(",\"vang0\":0.000,\"vang1\":45.000,\"vpit0\":0.000,\"vpit1\":0.000"));
	r.visibleEndAngle = 0; r.visibleStartPitch = -10;
	EXPECT_NE(std::string::npos, ComputeWorldActorJson(r).find(",\"vang0\":0.000,\"vang1\":0.000,\"vpit0\":-10.000,\"vpit1\":0.000"));
	r.visibleStartPitch = 0; r.visibleEndPitch = 10;
	EXPECT_NE(std::string::npos, ComputeWorldActorJson(r).find(",\"vang0\":0.000,\"vang1\":0.000,\"vpit0\":0.000,\"vpit1\":10.000"));
}

// [Kaori-Chani] A material and a mask of its own uniform values are listed only when it has them.
TEST(ComputeWorldActorJson, AMaterialAndItsOwnUniformsAreListedWhenSet)
{
	WorldActorRow r;
	EXPECT_EQ(std::string::npos, ComputeWorldActorJson(r).find("\"mat\""));
	EXPECT_EQ(std::string::npos, ComputeWorldActorJson(r).find("\"uni\""));
	r.material = "zxglow";
	EXPECT_NE(std::string::npos, ComputeWorldActorJson(r).find(",\"mat\":\"zxglow\"}"));
	r.ownUniforms = 5;
	EXPECT_NE(std::string::npos, ComputeWorldActorJson(r).find(",\"mat\":\"zxglow\",\"uni\":5}"));
	r.material.clear();
	EXPECT_NE(std::string::npos, ComputeWorldActorJson(r).find(",\"uni\":5}"));
}

// [Doruk-Aksoy] What A_ChangeModel changed is listed only when the actor has any, its tabs and line breaks escaped.
TEST(ComputeWorldActorJson, ChangedModelsAreListedWhenSet)
{
	WorldActorRow r;
	EXPECT_EQ(std::string::npos, ComputeWorldActorJson(r).find("\"mdl\""));
	r.models = "ZXMDL1\nD\t\n";
	EXPECT_NE(std::string::npos, ComputeWorldActorJson(r).find(",\"mdl\":\"ZXMDL1\\nD\\t\\n\"}"));
}

// [Kaori-Chani] A stencil colour and a gravity are listed only off their defaults, 0 and 1.
TEST(ComputeWorldActorJson, AStencilAndAGravityAreListedOffTheirDefaults)
{
	WorldActorRow r;
	EXPECT_EQ(std::string::npos, ComputeWorldActorJson(r).find("\"fill\""));
	EXPECT_EQ(std::string::npos, ComputeWorldActorJson(r).find("\"grav\""));
	r.stencil = 0xFF8000;
	r.gravity = 0.25;
	EXPECT_NE(std::string::npos,
		ComputeWorldActorJson(r).find(",\"fill\":16744448,\"grav\":0.250}"));
	r.stencil = 0;
	r.gravity = 0;
	EXPECT_NE(std::string::npos, ComputeWorldActorJson(r).find(",\"grav\":0.000}"));
}

// [Kaori-Chani] A roll is listed only off 0, in degrees.
// [Kaori-Chani] A host's stick count and a rider's ride are listed when set, after `dormant`.
TEST(ComputeWorldActorJson, ASticksCountAndARideAreListedWhenSet)
{
	WorldActorRow r;
	const std::string none = ComputeWorldActorJson(r);
	EXPECT_EQ(std::string::npos, none.find("stuck"));
	EXPECT_EQ(std::string::npos, none.find("rides"));
	r.dormant = true;
	r.stuck = 2;
	EXPECT_NE(std::string::npos, ComputeWorldActorJson(r).find(",\"dormant\":1,\"stuck\":2}"));
	r.stuck = 0;
	r.rides = true;
	EXPECT_NE(std::string::npos, ComputeWorldActorJson(r).find(",\"dormant\":1,\"rides\":1}"));
	r.stuck = 1;
	EXPECT_NE(std::string::npos, ComputeWorldActorJson(r).find(",\"stuck\":1,\"rides\":1}"));
}

// [Kaori-Chani] ThruBits groups are listed off 0, the top group's sign kept, and a tag where one is
// held, an empty one included, after `rides`.
TEST(ComputeWorldActorJson, AGroupAndATagAreListedWhenSet)
{
	WorldActorRow r;
	const std::string none = ComputeWorldActorJson(r);
	EXPECT_EQ(std::string::npos, none.find("thru"));
	EXPECT_EQ(std::string::npos, none.find("tag"));
	r.rides = true;
	r.thruBits = -2147483647;
	EXPECT_NE(std::string::npos,
		ComputeWorldActorJson(r).find(",\"rides\":1,\"thru\":-2147483647}"));
	r.thruBits = 0;
	r.hasTag = true;
	EXPECT_NE(std::string::npos, ComputeWorldActorJson(r).find(",\"rides\":1,\"tag\":\"\"}"));
	r.thruBits = 5;
	r.tag = "Gate \"Keeper\"";
	EXPECT_NE(std::string::npos,
		ComputeWorldActorJson(r).find(",\"thru\":5,\"tag\":\"Gate \\\"Keeper\\\"\"}"));
}

TEST(ComputeWorldActorJson, ARollIsListedOffZero)
{
	WorldActorRow r;
	EXPECT_EQ(std::string::npos, ComputeWorldActorJson(r).find("\"roll\""));
	r.roll = 45;
	EXPECT_NE(std::string::npos, ComputeWorldActorJson(r).find(",\"roll\":45.000}"));
}

// [Kaori-Chani] A view alpha is listed only where it is given and differs from the actor's alpha.
TEST(ComputeWorldActorJson, AViewAlphaIsListedOffTheAlpha)
{
	WorldActorRow r;
	r.alpha = 0.5;
	EXPECT_EQ(std::string::npos, ComputeWorldActorJson(r).find("\"valpha\""));
	r.alpha = 1;
	r.viewAlpha = 0.25;
	EXPECT_NE(std::string::npos, ComputeWorldActorJson(r).find(",\"valpha\":0.250}"));
	r.alpha = 0.25;
	EXPECT_EQ(std::string::npos, ComputeWorldActorJson(r).find("\"valpha\""));
}

// [Kaori-Chani] Only a row with a blend flag lists its pitch and what its looks blend from.
TEST(ComputeWorldActorJson, ABlendFlaggedRowListsWhereItsLooksStart)
{
	WorldActorRow r;
	r.pitch = -10;
	r.fromAngle = 80;
	EXPECT_EQ(std::string::npos, ComputeWorldActorJson(r).find("\"from\""));
	EXPECT_EQ(std::string::npos, ComputeWorldActorJson(r).find("\"pitch\""));
	r.hasFrom = true;
	r.fromPitch = -5;
	r.fromRoll = -20;
	r.fromScaleX = 1.5;
	r.fromScaleY = 0.5;
	r.fromAlpha = 0.75;
	EXPECT_NE(std::string::npos, ComputeWorldActorJson(r).find(",\"pitch\":-10.000,\"from\":"
		"{\"angle\":80.000,\"pitch\":-5.000,\"roll\":-20.000,\"sx\":1.500,\"sy\":0.500,"
		"\"alpha\":0.750}}"));
}

// [Doruk-Aksoy] Seen 2026-11-26: at legacy suppression 3 a client's 163 mirrors listed none, its world.actors walking only the thinking stat lists.
TEST(ComputeListsMirror, AMirrorWithNoLegacyActorIsListed)
{
	EXPECT_TRUE(ComputeListsMirror(false, false));
}

// [Doruk-Aksoy] Where a legacy copy holds the id (levels 1-2) only a request for every mirror lists it too, so an id lists once by default.
TEST(ComputeListsMirror, BesideALegacyCopyOnlyWhenEveryMirrorIsAskedFor)
{
	EXPECT_FALSE(ComputeListsMirror(true, false));
	EXPECT_TRUE(ComputeListsMirror(true, true));
	EXPECT_TRUE(ComputeListsMirror(false, true));
}

TEST(ComputeSectorStateJson, HeightsLightColoursWithoutAlphaAndFlats)
{
	SectorStateRow r;
	r.index = 3;
	r.floor = 8;
	r.ceiling = 128.25;
	r.light = 160;
	r.color = 0xff112233u;
	r.fade = 0x00405060u;
	r.desaturation = 12;
	r.floorTex = "FLOOR4_8";
	r.ceilingTex = "CEIL3_5";
	r.gravity = 0.5;
	r.friction = 0.90625;
	r.special = 1024;
	r.reflectFloor = 0.25;
	r.xScaleFloor = 2;
	r.yScaleCeiling = 0.5;
	r.angleFloor = 90;
	r.damageAmount = -2;
	r.damageInterval = 8;
	r.damageLeak = 5;
	r.damageFlags = 128;
	r.damageType = "Fire";
	r.glowFloorColor = 0xff0000u;
	r.glowFloorHeight = 48;
	r.glowCeilingColor = 0xffffffffu;
	r.fogDensity = 96;
	EXPECT_EQ("{\"i\":3,\"floor\":8.000,\"ceiling\":128.250,\"light\":160,\"color\":1122867,\"fade\":4214880,\"desat\":12,\"floorTex\":\"FLOOR4_8\",\"ceilingTex\":\"CEIL3_5\","
		"\"gravity\":0.500,\"friction\":0.906,\"special\":1024,\"reflect\":[0.250,0.000],\"scale\":[2.000,0.000,0.000,0.500],\"rotation\":[90.000,0.000],"
		"\"damage\":[-2,8,5,128],\"damageType\":\"Fire\",\"glow\":[16711680,48.000,4294967295,0.000],\"fogDensity\":96,\"health\":[0,0,0],\"lights\":[]}",
		ComputeSectorStateJson(r));
}

// [rc4l] A sector under a 3D floor lists its own top and each floor's, which a client must renew when a plane moves.
TEST(ComputeSectorStateJson, ALightListGivesEachEntrysHeight)
{
	SectorStateRow r;
	r.lightTops = { 192, 64.5 };
	const std::string json = ComputeSectorStateJson(r);
	EXPECT_NE(std::string::npos, json.find(",\"lights\":[192.000,64.500]}"));
}

TEST(ComputeSideStateJson, TexturesLightAndFlags)
{
	SideStateRow r;
	r.index = 7;
	r.top = "STARTAN2";
	r.mid = "-";
	r.bottom = "SW1BRCOM";
	r.light = -16;
	r.flags = 5;
	EXPECT_EQ("{\"i\":7,\"top\":\"STARTAN2\",\"mid\":\"-\",\"bottom\":\"SW1BRCOM\",\"light\":-16,\"flags\":5}", ComputeSideStateJson(r));
}

// [Doruk-Aksoy] Offsets come only when asked, top, middle then bottom, x then y.
TEST(ComputeSideStateJson, OffsetsWhenAsked)
{
	SideStateRow r;
	r.offsets = true;
	const double offs[6] = { 1, 2, 3.5, -4, 0, 64 };
	for (int k = 0; k < 6; k++)
		r.partOffsets[k] = offs[k];
	const std::string json = ComputeSideStateJson(r);
	EXPECT_NE(std::string::npos, json.find(",\"offsets\":[1.000,2.000,3.500,-4.000,0.000,64.000]}")) << json;
}

// [Doruk-Aksoy] And a sector's, floor x and y then the ceiling's.
TEST(ComputeSectorStateJson, OffsetsWhenAsked)
{
	SectorStateRow r;
	EXPECT_EQ(std::string::npos, ComputeSectorStateJson(r).find("offsets"));
	r.offsets = true;
	r.planeOffsets[0] = -32;
	r.planeOffsets[3] = 16;
	EXPECT_NE(std::string::npos, ComputeSectorStateJson(r).find(",\"lights\":[],\"offsets\":[-32.000,0.000,0.000,16.000]}"));
}

TEST(ComputeLineStateJson, AlphaAndFlags)
{
	LineStateRow r;
	r.index = 31;
	r.alpha = 0.75;
	r.flags = 0x01000002;
	EXPECT_EQ("{\"i\":31,\"alpha\":0.750,\"flags\":16777218,\"automapStyle\":0,\"mapped\":0,\"health\":0}", ComputeLineStateJson(r));
	r.automapStyle = 7;
	r.mapped = true;
	EXPECT_EQ("{\"i\":31,\"alpha\":0.750,\"flags\":16777218,\"automapStyle\":7,\"mapped\":1,\"health\":0}", ComputeLineStateJson(r));
}

TEST(ComputePlayerStateJson, CountsWeaponAndInventorySortedByClass)
{
	PlayerStateRow r;
	r.index = 1;
	r.health = 100;
	r.armor = 50;
	r.frags = 2;
	r.kills = 3;
	r.items = 4;
	r.secrets = 5;
	r.weapon = "Pistol";
	r.inventory = { { "Shell", 20 }, { "Clip", 50 } };
	EXPECT_EQ("{\"i\":1,\"health\":100,\"armor\":50,\"frags\":2,\"kills\":3,\"items\":4,\"secrets\":5,\"weapon\":\"Pistol\",\"inventory\":[[\"Clip\",50],[\"Shell\",20]]}",
		ComputePlayerStateJson(r));
	r.inventory.clear();
	EXPECT_EQ("{\"i\":1,\"health\":100,\"armor\":50,\"frags\":2,\"kills\":3,\"items\":4,\"secrets\":5,\"weapon\":\"Pistol\",\"inventory\":[]}", ComputePlayerStateJson(r));
}

TEST(ComputeLevelStateJson, GravityAirSkiesAndCounts)
{
	LevelStateRow r;
	r.gravity = 400;
	r.airControl = 0.25;
	r.skySpeed1 = 1;
	r.skySpeed2 = -0.5;
	r.foundSecrets = 1;
	r.totalSecrets = 2;
	r.foundItems = 3;
	r.totalItems = 4;
	r.killedMonsters = 5;
	r.totalMonsters = 6;
	EXPECT_EQ("{\"gravity\":400.000,\"aircontrol\":0.250,\"skyspeed\":[1.000,-0.500],\"secrets\":[1,2],\"items\":[3,4],\"monsters\":[5,6]}", ComputeLevelStateJson(r));
}

TEST(ComputePageRange, ClampedToWhatExists)
{
	int b = -1, e = -1;
	ComputePageRange(10, 2, 3, b, e);
	EXPECT_EQ(2, b); EXPECT_EQ(5, e);
	ComputePageRange(10, 8, 5, b, e);
	EXPECT_EQ(8, b); EXPECT_EQ(10, e);
	ComputePageRange(10, -4, 3, b, e);
	EXPECT_EQ(0, b); EXPECT_EQ(3, e);
	ComputePageRange(10, 20, 3, b, e);
	EXPECT_EQ(10, b); EXPECT_EQ(10, e);
	ComputePageRange(10, 4, -1, b, e);
	EXPECT_EQ(4, b); EXPECT_EQ(10, e);
	ComputePageRange(-2, 0, 5, b, e);
	EXPECT_EQ(0, b); EXPECT_EQ(0, e);
}

TEST(ComputeSortActorRows, ByNetworkIdKeepingTiesInOrder)
{
	std::vector<WorldActorRow> rows(4);
	rows[0].netId = 9; rows[1].netId = 2; rows[2].netId = 0; rows[2].cls = "first"; rows[3].netId = 0; rows[3].cls = "second";
	ComputeSortActorRows(rows);
	EXPECT_EQ(0u, rows[0].netId);
	EXPECT_EQ("first", rows[0].cls);
	EXPECT_EQ("second", rows[1].cls);
	EXPECT_EQ(2u, rows[2].netId);
	EXPECT_EQ(9u, rows[3].netId);
}

TEST(ComputeIntListJson, AKeyAndItsNumbers)
{
	const int64_t values[] = { 0, -3, 16777215, 4294967296LL };
	EXPECT_EQ("\"remap\":[0,-3,16777215,4294967296]", ComputeIntListJson("remap", values, 4));
	EXPECT_EQ("\"none\":[]", ComputeIntListJson("none", values, 0));
}

TEST(ComputeParticleRowJson, PlaceToAThousandthAndStepsToAMillionth)
{
	ParticleRow row;
	row.x = 1.5; row.y = -2; row.z = 40.25;
	row.alpha = 0.5f; row.fadestep = 1.f / 35; row.size = 64; row.sizestep = -1.f / 255;
	row.ttl = 35; row.color = 0xFF8000; row.bright = true;
	EXPECT_EQ("{\"x\":1.500,\"y\":-2.000,\"z\":40.250,\"alpha\":0.500000,\"fadestep\":0.028571,\"size\":64.000000,\"sizestep\":-0.003922,"
		"\"ttl\":35,\"color\":16744448,\"bright\":1}", ComputeParticleRowJson(row));
	row.bright = false;
	EXPECT_NE(std::string::npos, ComputeParticleRowJson(row).find("\"bright\":0"));
}

TEST(ComputeQuakeRowJson, EveryFieldWithFractionsToAThousandth)
{
	QuakeRow row;
	row.netId = 9; row.countdown = 30; row.countdownStart = 70; row.flags = 0x241; row.highpoint = 20; row.miniCount = 0; row.damage = 5;
	row.intensity[0] = 2; row.intensity[1] = 1.5; row.waveSpeed[2] = 0.25;
	row.falloff = 128; row.rollIntensity = 3; row.rollWave = 1.5;
	row.damageRadius = 256; row.tremorRadius = 640; row.damageMultiplier = 1; row.thrustMultiplier = 0.5;
	EXPECT_EQ("{\"netid\":9,\"countdown\":30,\"start\":70,\"flags\":577,\"intensity\":[2.000,1.500,0.000],\"wave\":[0.000,0.000,0.250],"
		"\"falloff\":128.000,\"highpoint\":20,\"minicount\":0,\"roll\":3.000,\"rollwave\":1.500,\"damrad\":256.000,\"tremrad\":640.000,"
		"\"damagemul\":1.000,\"thrustmul\":0.500,\"damage\":5}", ComputeQuakeRowJson(row));
}

TEST(ComputeCameraTexRowJson, TheTextureItsFieldOfViewAndItsCamera)
{
	CameraTexRow row;
	row.texture = "ZXCAMTEX"; row.fov = 90; row.netId = 70;
	EXPECT_EQ("{\"texture\":\"ZXCAMTEX\",\"fov\":90,\"netid\":70}", ComputeCameraTexRowJson(row));
	row.mirror = true;
	EXPECT_EQ("{\"texture\":\"ZXCAMTEX\",\"fov\":90,\"netid\":70,\"mirror\":1}",
		ComputeCameraTexRowJson(row));
}

TEST(ComputeThinkerCountJson, TheClassAndItsCount)
{
	ThinkerCountRow row;
	row.cls = "Strobe"; row.count = 2;
	EXPECT_EQ("{\"class\":\"Strobe\",\"count\":2}", ComputeThinkerCountJson(row));
}

TEST(ComputeSkyboxJson, NoneThenItsClassAndTidThenAMirror)
{
	SkyboxRow row;
	EXPECT_EQ("null", ComputeSkyboxJson(row));
	row.present = true; row.cls = "SkyViewpoint"; row.tid = 5;
	EXPECT_EQ("{\"class\":\"SkyViewpoint\",\"tid\":5}", ComputeSkyboxJson(row));
	row.mirror = true;
	EXPECT_EQ("{\"class\":\"SkyViewpoint\",\"tid\":5,\"mirror\":1}", ComputeSkyboxJson(row));
}

// [Kaori-Chani] A sector with a ceiling skybox and none on its floor, then the picker's two bits.
TEST(ComputeSectorSkyboxJson, ItsSkyboxesThenItsBits)
{
	SectorSkyboxRow row;
	row.index = 3;
	row.ceiling.present = true; row.ceiling.cls = "SkyViewpoint"; row.ceiling.tid = 5;
	EXPECT_EQ("{\"index\":3,\"ceiling\":{\"class\":\"SkyViewpoint\",\"tid\":5},"
		"\"floor\":null,\"noceiling\":0,\"nofloor\":0}", ComputeSectorSkyboxJson(row));
	row.ceiling = SkyboxRow();
	row.noCeiling = true; row.noFloor = true;
	EXPECT_EQ("{\"index\":3,\"ceiling\":null,\"floor\":null,\"noceiling\":1,\"nofloor\":1}",
		ComputeSectorSkyboxJson(row));
}

TEST(ComputePSpriteLayerJson, EveryFieldWithFractionsToAThousandth)
{
	PSpriteLayerRow row;
	row.layer = -2; row.owner = "ZxGun"; row.offset = 7; row.sprite = "PISG"; row.frame = 1; row.tics = 4; row.flags = 0x80f; row.translation = 589824; row.pawnOwned = true;
	row.sx = 12.5; row.sy = 32; row.scaleX = 1.5; row.scaleY = 0.25; row.rotation = -30; row.pivotX = 0.5; row.pivotY = 1; row.alpha = 0.75;
	EXPECT_EQ("{\"layer\":-2,\"owner\":\"ZxGun\",\"offset\":7,\"sprite\":\"PISG\",\"frame\":1,\"tics\":4,\"sx\":12.500,\"sy\":32.000,"
		"\"scalex\":1.500,\"scaley\":0.250,\"rotation\":-30.000,\"pivotx\":0.500,\"pivoty\":1.000,\"alpha\":0.750,\"flags\":2063,\"translation\":589824,\"pawn\":true}",
		ComputePSpriteLayerJson(row));
}

TEST(ComputeScriptObjectsJson, ListsEachObjectWithFieldsByIndex)
{
	std::vector<ScriptObjectRow> rows(3);
	rows[0].index = 0; rows[0].cls = "Lib"; rows[0].script = "";
	rows[1].index = 1; rows[1].cls = "ModHandler"; rows[1].script = "{\"ticks\":[70]}";
	rows[2].index = 2; rows[2].cls = "Other\"Q"; rows[2].script = "{}";
	EXPECT_EQ("\"objects\":[{\"i\":1,\"c\":\"ModHandler\",\"script\":{\"ticks\":[70]}},{\"i\":2,\"c\":\"Other\\\"Q\",\"script\":{}}]", ComputeScriptObjectsJson(rows));
	EXPECT_EQ("\"objects\":[]", ComputeScriptObjectsJson({}));
}

TEST(ComputeHudJson, ListsEachQuadOrTheScriptsAlone)
{
	std::vector<HudQuadRow> rows(2);
	rows[0].material = "STBAR"; rows[0].x = 0; rows[0].y = 688; rows[0].w = 1280; rows[0].h = 32; rows[0].kind = 0; rows[0].blend = 0;
	rows[1].material = ""; rows[1].x = 10.5; rows[1].y = 20; rows[1].w = 4; rows[1].h = 2; rows[1].r = 1; rows[1].g = 0; rows[1].b = 0.5; rows[1].a = 0.25; rows[1].translation = 3; rows[1].kind = 1; rows[1].blend = 2; rows[1].script = true;
	const std::string second = "{\"m\":\"\",\"x\":10.500,\"y\":20.000,\"w\":4.000,\"h\":2.000,\"r\":1.000,\"g\":0.000,\"b\":0.500,\"a\":0.250,\"t\":3,\"k\":1,\"bl\":2,\"s\":1}";
	EXPECT_EQ("{\"w\":1280,\"h\":720,\"recorded\":true,\"quads\":[" + second + "],\"count\":1}", ComputeHudJson(1280, 720, true, rows, true));
	const std::string all = ComputeHudJson(1280, 720, true, rows, false);
	EXPECT_EQ(0u, all.find("{\"w\":1280,\"h\":720,\"recorded\":true,\"quads\":[{\"m\":\"STBAR\",\"x\":0.000,\"y\":688.000,\"w\":1280.000,\"h\":32.000,"));
	EXPECT_NE(std::string::npos, all.find("," + second + "],\"count\":2}"));
	EXPECT_EQ("{\"w\":640,\"h\":480,\"recorded\":false,\"quads\":[],\"count\":0}", ComputeHudJson(640, 480, false, {}, false));
}
