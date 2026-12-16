#include "CharacterAppearance.h"

#include "Components/ChildActorComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"

UChildActorComponent* IslandAppearance::AttachMetaHuman(ACharacter* Owner, const FSoftClassPath& AppearanceClass)
{
	if (!Owner || !AppearanceClass.IsValid())
	{
		return nullptr;
	}
	UClass* Class = AppearanceClass.TryLoadClass<AActor>();
	if (!Class)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: appearance %s not found, keeping the default mesh"), *Owner->GetName(), *AppearanceClass.ToString());
		return nullptr;
	}

	USkeletalMeshComponent* Driver = Owner->GetMesh();
	UChildActorComponent* Child = NewObject<UChildActorComponent>(Owner, TEXT("MetaHumanAppearance"));
	Child->SetupAttachment(Driver);
	Child->RegisterComponent();
	Child->SetChildActorClass(Class);
	AActor* Look = Child->GetChildActor();
	if (!Look)
	{
		Child->DestroyComponent();
		return nullptr;
	}
	Look->SetActorEnableCollision(false);

	TArray<USkeletalMeshComponent*> Parts;
	Look->GetComponents(Parts);
	for (USkeletalMeshComponent* Part : Parts)
	{
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCastShadow(true);
		// The face runs its own Anim Blueprint (copies the body pose and evaluates the facial rig).
		if (Part->GetFName() == TEXT("Face"))
		{
			continue;
		}
		Part->SetLeaderPoseComponent(Driver);
	}

	// Hide the mannequin but keep it animating, since the MetaHuman follows its pose.
	Driver->SetVisibility(false, false);
	Driver->SetCastShadow(false);
	Driver->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	return Child;
}
