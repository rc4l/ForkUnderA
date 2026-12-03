#include "hudlayer_compute.h"

namespace zx { namespace hudlayers {

int ComputeHudLayer(int layer)
{
	return (layer >= 0 && layer < kLayerCount) ? layer : kLayerDefault;
}

int ComputeHudLayerOfType(unsigned type)
{
	return ComputeHudLayer((int)((type & kTypeLayerMask) >> kTypeLayerShift));
}

unsigned ComputeHudNetLayerBits(unsigned type)
{
	// [Doruk-Aksoy] An unknown layer goes as the default, where shifting its bits whole spilled them into the visibility bits beside.
	return ((unsigned)ComputeHudLayerOfType(type) << kNetLayerShift) & kNetLayerMask;
}

int ComputeHudLayerOfNetType(unsigned netType)
{
	return ComputeHudLayer((int)((netType & kNetLayerMask) >> kNetLayerShift));
}

}} // namespace zx::hudlayers
