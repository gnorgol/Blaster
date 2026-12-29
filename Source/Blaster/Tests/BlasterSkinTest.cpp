#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blaster/Character/BlasterCharacter.h"
#include "Blaster/Character/BlasterSkins.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "ReferenceSkeleton.h"
#include "Engine/Texture2D.h"
#include "Animation/AnimInstance.h"
#include "Engine/World.h"
#include "GroomComponent.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlasterSkinTest, "Blaster.Skins.SwitchAll",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FBlasterSkinTest::RunTest(const FString& Parameters)
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Catalog = UBlasterSkinCatalog::LoadCatalog();
	if (!TestNotNull(TEXT("Game world"), World) || !TestNotNull(TEXT("Skin catalog"), Catalog)) return false;
	if (!TestTrue(TEXT("Several playable skins"), Catalog->Skins.Num() >= 2)) return false;

	auto* Class = LoadClass<ABlasterCharacter>(nullptr, TEXT("/Game/Blueprints/Character/BP_Ettore.BP_Ettore_C"));
	if (!TestNotNull(TEXT("Playable Blueprint"), Class)) return false;
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto* Pawn = World->SpawnActor<ABlasterCharacter>(Class, FVector::ZeroVector, FRotator::ZeroRotator, Spawn);
	if (!TestNotNull(TEXT("Test character"), Pawn)) return false;

	const auto* Driver = Pawn->GetMesh()->GetSkeletalMeshAsset();
	TInlineComponentArray<USkeletalMeshComponent*> Meshes(Pawn);
	TInlineComponentArray<UGroomComponent*> Grooms(Pawn);
	TSet<FName> Ids;
	// Include the transition from a single outfit back to separate legs and shoes.
	for (int32 Pass = 0; Pass <= Catalog->Skins.Num(); ++Pass)
	{
		const auto& Skin = Catalog->Skins[Pass % Catalog->Skins.Num()];
		const FString Label = Skin.SkinId.ToString();
		if (Pass < Catalog->Skins.Num())
		{
			TestFalse(Label + TEXT(" has a unique ID"), Skin.SkinId.IsNone() || Ids.Contains(Skin.SkinId));
			Ids.Add(Skin.SkinId);
		}
		TestNotNull(Label + TEXT(" portrait"), Skin.Portrait.Get());
		// Victor's former 187.5 cm rig displaced both the head and the weapon hand.
		// Check the actual assembled mesh because changing Creator measurements alone
		// can leave a previously generated rig in place.
		if (Skin.SkinId == TEXT("Victor"))
		{
			const int32 ReferenceIndex = Catalog->FindIndex(TEXT("Ettore"));
			if (ReferenceIndex != INDEX_NONE)
			{
				const auto* Body = Skin.Meshes.Find(TEXT("Body"));
				const auto* Reference = Catalog->Skins[ReferenceIndex].Meshes.Find(TEXT("Body"));
				if (TestTrue(TEXT("Both body meshes present"), Body && Body->Mesh && Reference && Reference->Mesh))
				{
					const auto& Rig = Body->Mesh->GetRefSkeleton();
					const auto& Base = Reference->Mesh->GetRefSkeleton();
					for (FName Bone : { FName("head"), FName("hand_l"), FName("hand_r"), FName("foot_l"), FName("foot_r") })
					{
						const int32 A = Rig.FindBoneIndex(Bone);
						const int32 B = Base.FindBoneIndex(Bone);
						if (!TestTrue(Bone.ToString() + TEXT(" on both rigs"), A != INDEX_NONE && B != INDEX_NONE)) continue;
						const FVector Offset = Rig.GetBoneAbsoluteTransform(A).GetTranslation() - Base.GetBoneAbsoluteTransform(B).GetTranslation();
						TestTrue(Bone.ToString() + TEXT(" within 3 cm of reference"), Offset.Size() < 3.f);
					}
				}
			}
		}
		Pawn->SetSkin(Skin.SkinId);
		if (auto* Sync = Pawn->FindComponentByClass<ULODSyncComponent>())
		{
			TestEqual(Label + TEXT(" LOD count"), Sync->NumLODs, Skin.LODCount);
			const auto* HairLODs = Sync->CustomLODMapping.Find(TEXT("Hair"));
			if (Skin.LODCount == 3)
			{
				TestTrue(Label + TEXT(" optimized hair"), HairLODs && HairLODs->Mapping == TArray<int32>({3,5,7}));
			}
		}
		TestEqual(Label + TEXT(" applied"), Pawn->GetSkinId(), Skin.SkinId);
		TestTrue(Label + TEXT(" preserves driver"), Pawn->GetMesh()->GetSkeletalMeshAsset() == Driver);
		for (const auto& Pair : Skin.Meshes)
		{
			const auto* Found = Meshes.FindByPredicate([&Pair](const auto* Part) { return Part->GetFName() == Pair.Key; });
			const FString PartName = Label + TEXT(" ") + Pair.Key.ToString();
			if (!TestNotNull(PartName, Found)) continue;
			auto* Part = *Found;
			TestTrue(PartName + TEXT(" mesh"), Part->GetSkeletalMeshAsset() == Pair.Value.Mesh);
			if (Pair.Key == TEXT("Body") || Pair.Key == TEXT("Face"))
			{
				TestNotNull(PartName + TEXT(" animation"), Part->GetAnimInstance());
				if (Pair.Key == TEXT("Face"))
				{
					TestTrue(PartName + TEXT(" animation class"), Skin.FaceAnimClass && Part->GetAnimClass() == Skin.FaceAnimClass);
				}
			}
			else if (Pair.Value.Mesh)
			{
				TestTrue(PartName + TEXT(" follows body"), Part->LeaderPoseComponent.IsValid());
			}
		}
		for (const auto& Pair : Skin.Grooms)
		{
			const auto* Found = Grooms.FindByPredicate([&Pair](const auto* Hair) { return Hair->GetFName() == Pair.Key; });
			TestTrue(Label + TEXT(" ") + Pair.Key.ToString(), Found && (*Found)->GroomAsset == Pair.Value.Groom
				&& (*Found)->BindingAsset == Pair.Value.Binding);
		}
	}
	const FName Last = Pawn->GetSkinId();
	Pawn->SetSkin(TEXT("UnknownSkin"));
	TestEqual(TEXT("Invalid selection rejected"), Pawn->GetSkinId(), Last);
	Pawn->Destroy();
	return true;
}

#endif
