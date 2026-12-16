#pragma once

#include "CoreMinimal.h"

namespace IslandWater
{
	/** Height of the sea surface (including waves when the Water plugin ocean is present). */
	PCGCABIN_API float GetWaterHeight(const UObject* WorldContext, const FVector& Location);
}
