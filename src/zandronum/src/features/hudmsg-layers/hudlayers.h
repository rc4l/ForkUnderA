// [Doruk-Aksoy] HudMessage layers' glue: the engine's own numbers held to the computation's, see README.md.
#pragma once

#include "features/hudmsg-layers/computation/hudlayer_compute.h"
#include "g_shared/sbar.h"
#include "network.h"
#include "p_acs.h"

static_assert(HUDMSGLayer_OverHUD == zx::hudlayers::kLayerOverHud && HUDMSGLayer_UnderHUD == zx::hudlayers::kLayerUnderHud
	&& HUDMSGLayer_OverMap == zx::hudlayers::kLayerOverMap && HUDMSGLayer_FuaTop == zx::hudlayers::kLayerFuaTop
	&& NUM_HUDMSGLAYERS == zx::hudlayers::kLayerCount && HUDMSGLayer_Default == zx::hudlayers::kLayerDefault, "sbar.h's layers are the computation's");
static_assert(HUDMSG_LAYER_SHIFT == zx::hudlayers::kTypeLayerShift && HUDMSG_LAYER_MASK == zx::hudlayers::kTypeLayerMask, "p_acs.h's layer bits are the computation's");
static_assert(HUDMESSAGE_NET_LAYERSHIFT == zx::hudlayers::kNetLayerShift && HUDMESSAGE_NET_LAYERMASK == zx::hudlayers::kNetLayerMask, "network.h's layer bits are the computation's");
