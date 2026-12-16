#include "IslandWater.h"
#include "IslandStorySubsystem.h"
#include "WaterBodyActor.h"
#include "WaterBodyComponent.h"
#include "EngineUtils.h"
#include "Engine/World.h"

namespace IslandWater
{
	static TWeakObjectPtr<UWorld> CachedWorld;
	static TWeakObjectPtr<AWaterBody> CachedOcean;
	static bool bSearched = false;

	float GetWaterHeight(const UObject* WorldContext, const FVector& Location)
	{
		UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
		const UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(WorldContext);
		const float Fallback = Story ? Story->SeaLevel : -500.f;
		if (!World)
		{
			return Fallback;
		}
		if (CachedWorld.Get() != World)
		{
			CachedWorld = World;
			CachedOcean.Reset();
			bSearched = false;
		}
		if (!bSearched)
		{
			bSearched = true;
			for (TActorIterator<AWaterBody> It(World); It; ++It)
			{
				if (It->GetWaterBodyType() == EWaterBodyType::Ocean)
				{
					CachedOcean = *It;
					break;
				}
			}
		}
		if (AWaterBody* Ocean = CachedOcean.Get())
		{
			if (UWaterBodyComponent* Comp = Ocean->GetWaterBodyComponent())
			{
				FVector SurfaceLocation, Normal, Velocity;
				float Depth = 0.f;
				Comp->GetWaterSurfaceInfoAtLocation(Location, SurfaceLocation, Normal, Velocity, Depth, false);
				return (float)SurfaceLocation.Z;
			}
		}
		return Fallback;
	}
}
