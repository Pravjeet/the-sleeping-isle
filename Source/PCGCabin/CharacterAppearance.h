#pragma once

#include "CoreMinimal.h"

class ACharacter;
class UChildActorComponent;

/**
 * Dresses a character in an assembled MetaHuman (or any actor Blueprint made of skeletal meshes).
 *
 * The character keeps its own mesh + Anim Blueprint as an invisible "driver"; the MetaHuman's body
 * parts follow it with Leader Pose, and its Face keeps its own Anim Blueprint (which copies the
 * body pose and drives the facial rig). MetaHuman bodies share bone names with the UE5 mannequin,
 * so every existing locomotion/sleep animation works unchanged.
 */
namespace IslandAppearance
{
	/** Returns the spawned child actor component, or nullptr if the class could not be loaded. */
	PCGCABIN_API UChildActorComponent* AttachMetaHuman(ACharacter* Owner, const FSoftClassPath& AppearanceClass);
}
