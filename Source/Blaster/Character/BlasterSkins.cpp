#include "BlasterSkins.h"

#include "BlasterCharacter.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/LODSyncComponent.h"
#include "Engine/SkeletalMesh.h"
#include "EngineUtils.h"
#include "GroomAsset.h"
#include "GroomBindingAsset.h"
#include "GroomComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"

namespace
{
	const FString SkinSlot(TEXT("BlasterSkin"));

	void ReplaceMaterials(UMeshComponent* Component, const TArray<TObjectPtr<UMaterialInterface>>& Materials)
	{
		Component->EmptyOverrideMaterials();
		for (int32 Index = 0; Index < Materials.Num(); ++Index)
		{
			Component->SetMaterial(Index, Materials[Index]);
		}
	}
}

UBlasterSkinCatalog* UBlasterSkinCatalog::LoadCatalog()
{
	return LoadObject<UBlasterSkinCatalog>(nullptr, TEXT("/Game/Characters/Skins/DA_BlasterSkins.DA_BlasterSkins"));
}

int32 UBlasterSkinCatalog::FindIndex(FName Id) const
{
	return Skins.IndexOfByPredicate([Id](const FBlasterSkin& Skin) { return Skin.SkinId == Id; });
}

FName UBlasterSkinCatalog::ChooseBotSkin(UWorld* World) const
{
	if (Skins.IsEmpty()) return NAME_None;

	TArray<int32> Counts;
	Counts.SetNumZeroed(Skins.Num());
	for (TActorIterator<ABlasterCharacter> It(World); It; ++It)
	{
		if (!It->GetController()) continue;
		const int32 Index = FindIndex(It->GetSkinId());
		if (Index != INDEX_NONE) ++Counts[Index];
	}

	const int32 Minimum = FMath::Min(Counts);
	TArray<int32> Candidates;
	for (int32 Index = 0; Index < Counts.Num(); ++Index)
	{
		if (Counts[Index] == Minimum) Candidates.Add(Index);
	}
	return Skins[Candidates[FMath::RandHelper(Candidates.Num())]].SkinId;
}

FName UBlasterSkinSave::Read()
{
	if (UGameplayStatics::DoesSaveGameExist(SkinSlot, 0))
	{
		if (const auto* Save = Cast<UBlasterSkinSave>(UGameplayStatics::LoadGameFromSlot(SkinSlot, 0)))
		{
			return Save->SelectedSkin;
		}
	}
	return NAME_None;
}

bool UBlasterSkinSave::Write(FName Id)
{
	auto* Save = NewObject<UBlasterSkinSave>();
	Save->SelectedSkin = Id;
	return UGameplayStatics::SaveGameToSlot(Save, SkinSlot, 0);
}

void ABlasterCharacter::PawnClientRestart()
{
	Super::PawnClientRestart();
	if (!IsLocallyControlled() || !IsPlayerControlled()) return;
	const auto* Catalog = UBlasterSkinCatalog::LoadCatalog();
	if (!Catalog || Catalog->Skins.IsEmpty()) return;
	const FName Saved = UBlasterSkinSave::Read();
	ServerSelectSkin(Catalog->FindIndex(Saved) != INDEX_NONE ? Saved : Catalog->Skins[0].SkinId);
}

void ABlasterCharacter::ServerSelectSkin_Implementation(FName Id)
{
	if (IsPlayerControlled()) SetSkin(Id);
}

void ABlasterCharacter::SetSkin(FName Id)
{
	if (!HasAuthority() || Id == SkinId) return;
	if (!SkinCatalog) SkinCatalog = UBlasterSkinCatalog::LoadCatalog();
	if (!SkinCatalog || SkinCatalog->FindIndex(Id) == INDEX_NONE) return;
	SkinId = Id;
	ForceNetUpdate();
	OnRep_SkinId();
}

void ABlasterCharacter::OnRep_SkinId()
{
	if (HasActorBegunPlay()) ApplySkin();
}

void ABlasterCharacter::ApplySkin()
{
	if (!SkinCatalog || SkinId.IsNone() || GetNetMode() == NM_DedicatedServer) return;
	const int32 Index = SkinCatalog->FindIndex(SkinId);
	if (Index == INDEX_NONE) return;
	const FBlasterSkin& Skin = SkinCatalog->Skins[Index];

	// Detach the old face bindings before changing the underlying face geometry.
	TInlineComponentArray<UGroomComponent*> Grooms(this);
	for (UGroomComponent* Hair : Grooms)
	{
		if (Skin.Grooms.Contains(Hair->GetFName())) Hair->SetGroomAsset(nullptr, nullptr);
	}

	TInlineComponentArray<USkeletalMeshComponent*> Meshes(this);
	for (USkeletalMeshComponent* Part : Meshes)
	{
		if (Part == GetMesh()) continue;
		if (const auto* Spec = Skin.Meshes.Find(Part->GetFName()))
		{
			Part->SetSkeletalMesh(Spec->Mesh, true);
			if (Part->GetFName() == TEXT("Face") && Skin.FaceAnimClass)
			{
				Part->SetAnimInstanceClass(Skin.FaceAnimClass);
			}
			ReplaceMaterials(Part, Spec->Materials);
		}
	}
	// A Creator outfit occupies Torso alone. Rebuild the bone maps when
	// switching back to separate trousers and shoes after those slots were empty.
	const auto* Body = Meshes.FindByPredicate([](const auto* Part) { return Part->GetFName() == TEXT("Body"); });
	if (Body)
	{
		for (USkeletalMeshComponent* Part : Meshes)
		{
			const FName Name = Part->GetFName();
			if (Name == TEXT("Torso") || Name == TEXT("Legs") || Name == TEXT("Feet"))
			{
				Part->SetLeaderPoseComponent(Part->GetSkeletalMeshAsset() ? *Body : nullptr, true);
			}
		}
	}

	for (UGroomComponent* Hair : Grooms)
	{
		if (const auto* Spec = Skin.Grooms.Find(Hair->GetFName()))
		{
			Hair->SetGroomAsset(Spec->Groom, Spec->Binding);
			ReplaceMaterials(Hair, Spec->Materials);
		}
	}

	// Medium Creator assemblies strip face LODs, but keep the original
	// numbering on hair and clothing. Mirror the generated Blueprint mappings.
	if (auto* Sync = FindComponentByClass<ULODSyncComponent>())
	{
		// Keep the playable Blueprint's fixed LOD for legacy strand grooms:
		// their intermediate hair cards are absent at gameplay distance.
		Sync->ForcedLOD = Skin.LODMapping.Contains(TEXT("Hair")) ? -1 : 0;
		Sync->NumLODs = Skin.LODCount;
		Sync->CustomLODMapping = Skin.LODMapping;
		Sync->RefreshSyncComponents();
	}
}
