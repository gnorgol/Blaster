#include "BlasterSkins.h"

#include "BlasterCharacter.h"
#include "Blaster/HUD/SaveGraphicsSetting.h"
#include "Animation/AnimInstance.h"
#include "Algo/Find.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/LODSyncComponent.h"
#include "Engine/SkeletalMesh.h"
#include "EngineUtils.h"
#include "GroomAsset.h"
#include "GroomBindingAsset.h"
#include "GroomComponent.h"
#include "HAL/PlatformMutex.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"

namespace
{
	// Keep the same save slot across map changes and respawns, even if another
	// local instance exits. The first instance retains the original profile.
	struct FLocalSkinProfile
	{
		FString Slot;
		int32 DefaultIndex = 0;
		TUniquePtr<UE::FPlatformSystemWideMutex> Lock;

		FLocalSkinProfile()
		{
			FString Base = TEXT("BlasterSkin");
#if WITH_DEV_AUTOMATION_TESTS
			if (FParse::Param(FCommandLine::Get(), TEXT("BlasterTestProfile"))) Base = TEXT("BlasterSkinAutomation");
#endif
#if PLATFORM_WINDOWS
			const uint32 Folder = GetTypeHash(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()).ToLower());
			for (int32 Index = 1; Index <= 32; ++Index)
			{
				Slot = Index == 1 ? Base : FString::Printf(TEXT("%s_%d"), *Base, Index);
				Lock = MakeUnique<UE::FPlatformSystemWideMutex>(FString::Printf(TEXT("%s_%08x"), *Slot, Folder));
				if (Lock->IsValid())
				{
					DefaultIndex = Index - 1;
					return;
				}
			}
			Slot = FString::Printf(TEXT("%s_Process_%u"), *Base, FPlatformProcess::GetCurrentProcessId());
#else
			Slot = Base;
#endif
		}
	};

	const FLocalSkinProfile& LocalSkinProfile()
	{
		static const FLocalSkinProfile Profile;
		return Profile;
	}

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

UBlasterSkinSave* UBlasterSkinSave::LoadProfile()
{
	if (UGameplayStatics::DoesSaveGameExist(LocalSkinProfile().Slot, 0))
	{
		if (auto* Save = Cast<UBlasterSkinSave>(UGameplayStatics::LoadGameFromSlot(LocalSkinProfile().Slot, 0))) return Save;
	}
	return NewObject<UBlasterSkinSave>();
}

FName UBlasterSkinSave::Read()
{
	return LoadProfile()->SelectedSkin;
}

FBlasterStyle UBlasterSkinSave::ReadStyle(FName Id)
{
	auto Style = LoadProfile()->Styles.FindRef(Id);
	Style.Migrate(Id);
	return Style.Fits(Id) ? Style : FBlasterStyle{};
}

bool UBlasterSkinSave::Write(FName Id, const FBlasterStyle& Style)
{
	if (Id.IsNone() || !Style.Fits(Id)) return false;
	auto* Save = LoadProfile();
	Save->SelectedSkin = Id;
	Save->Styles.Add(Id, Style);
	return UGameplayStatics::SaveGameToSlot(Save, LocalSkinProfile().Slot, 0);
}

void ABlasterCharacter::PawnClientRestart()
{
	Super::PawnClientRestart();
	// During seamless travel the local controller can restart the pawn before
	// its replicated PlayerState arrives. The server still validates the request.
	if (!IsLocallyControlled() || !Cast<APlayerController>(GetController())) return;
	const auto* Catalog = UBlasterSkinCatalog::LoadCatalog();
	if (!Catalog || Catalog->Skins.IsEmpty()) return;
	const FName Saved = UBlasterSkinSave::Read();
	const int32 DefaultIndex = LocalSkinProfile().DefaultIndex % Catalog->Skins.Num();
	const FName Id = Catalog->FindIndex(Saved) != INDEX_NONE ? Saved : Catalog->Skins[DefaultIndex].SkinId;
	ServerSelectSkin(Id, CanCustomize() ? UBlasterSkinSave::ReadStyle(Id) : FBlasterStyle{});
}

void ABlasterCharacter::SetSkin(FName Id, FBlasterStyle Style)
{
	if (!HasAuthority() || !Style.Fits(Id)) return;
	if (!SkinCatalog) SkinCatalog = UBlasterSkinCatalog::LoadCatalog();
	if (!SkinCatalog || SkinCatalog->FindIndex(Id) == INDEX_NONE) return;
	const bool bNewSkin = SkinId != Id;
	SkinId = Id;
	SkinStyle = Style;
	ForceNetUpdate();
	if (bNewSkin) OnRep_SkinId();
	else OnRep_SkinStyle();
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
		if (Part->GetFName() != TEXT("Face")) continue;
		if (const auto* Spec = Skin.Meshes.Find(Part->GetFName()))
		{
			Part->SetSkeletalMesh(Spec->Mesh, true);
			if (Skin.FaceAnimClass)
			{
				Part->SetAnimInstanceClass(Skin.FaceAnimClass);
			}
			ReplaceMaterials(Part, Spec->Materials);
		}
	}
	for (UGroomComponent* Hair : Grooms)
	{
		if (const auto* Spec = Skin.Grooms.Find(Hair->GetFName()))
		{
			Hair->SetGroomAsset(Spec->Groom, Spec->Binding);
			if (Hair->GetFName() == TEXT("Hair") && Spec->Groom)
			{
				// Add coverage at the scalp without thickening the tips.
				Hair->SetHairRootScale(SkinStyle.HairRootScale(SkinId));
			}
			ReplaceMaterials(Hair, Spec->Materials);
		}
	}

	AppliedOutfit = INDEX_NONE;
	AppliedHaircut = 0;
	AppliedShave = INDEX_NONE;
	OnRep_SkinStyle();
}

float FBlasterStyle::HairRootScale(FName Id) const
{
	if (!Haircut && Id == TEXT("Ettore")) return 2.25f;
	if (!Haircut && Id == TEXT("Victor")) return 1.38f;
	return 1.2f;
}

uint8 FBlasterStyle::DefaultTop(FName Id)
{
	if (Id == TEXT("Ettore") || Id == TEXT("Walter")) return 1;
	if (Id == TEXT("Myles")) return 2;
	if (Id == TEXT("Victor") || Id == TEXT("Ada")) return 3;
	if (Id == TEXT("Celeste")) return 4;
	if (Id == TEXT("Vivian")) return 7;
	if (Id == TEXT("Tuya")) return 6;
	return 0;
}

bool FBlasterStyle::UsesStreetWardrobe(FName Id)
{
	return Id == TEXT("Ada") || Id == TEXT("Celeste") || Id == TEXT("Vivian") || Id == TEXT("Tuya");
}

void FBlasterStyle::Migrate(FName Id)
{
	// Ada's former coil option is now her original full-detail groom.
	if (Id == TEXT("Ada") && Haircut == 20) Haircut = 0;
	if (!Outfit || Outfit > LastPiece) return;
	Shirt = Outfit;
	Pants = Outfit == 5 ? 1 : Outfit;
	if (!Footwear && Outfit != DefaultTop(Id)) Footwear = Outfit == 5 || Outfit == 2 ? 1 : Outfit;
	Outfit = 0;
}

bool FBlasterStyle::Available(FName Id, FField Field, uint8 Choice)
{
	if (!Choice) return true;
	if (!DefaultTop(Id)) return false;
	if (Field == &FBlasterStyle::Haircut)
	{
		if (Choice <= 6) return true;
		// Additional grooms are fitted and bound individually to each face.
		static const TMap<FName, TArray<uint8>> Profiles = {
			{TEXT("Victor"), {7, 8, 9, 12, 13, 15}},
			{TEXT("Ettore"), {7, 12, 13, 14, 15, 19}},
			{TEXT("Myles"), {7, 8, 12, 13, 14, 15}},
			{TEXT("Walter"), {7, 8, 9, 12, 14, 20}},
			{TEXT("Ada"), {9, 10, 11, 16, 17, 18}},
			{TEXT("Celeste"), {10, 11, 12, 16, 17, 18}},
			{TEXT("Vivian"), {10, 11, 13, 16, 17, 18}},
			{TEXT("Tuya"), {9, 10, 12, 16, 17, 18}}
		};
		const auto* Cuts = Profiles.Find(Id);
		return Cuts && Cuts->Contains(Choice);
	}
	if (Choice > LastPiece || (Choice == 5 && Field != &FBlasterStyle::Shirt)) return false;
	const bool bStreet = UsesStreetWardrobe(Id);
	return bStreet ? Choice != 1 && Choice != 2 && Choice != 5 : Choice != 4;
}

uint8 FBlasterStyle::Selected(FName Id, FField Field) const
{
	if (this->*Field) return this->*Field;
	const uint8 Original = DefaultTop(Id);
	if (Field == &FBlasterStyle::Footwear)
	{
		if (Id == TEXT("Walter")) return 2;
		if (Id == TEXT("Myles")) return 1;
	}
	return Original;
}

bool FBlasterStyle::Fits(FName Id) const
{
	return IsValid() && Available(Id,&FBlasterStyle::Shirt,Shirt)
		&& Available(Id,&FBlasterStyle::Pants,Pants)
		&& Available(Id,&FBlasterStyle::Footwear,Footwear)
		&& Available(Id,&FBlasterStyle::Haircut,Haircut);
}

void FBlasterStyle::ShuffleOutfit(FName Id)
{
	for (FField Field : {&FBlasterStyle::Shirt, &FBlasterStyle::Pants, &FBlasterStyle::Footwear})
	{
		TArray<uint8, TInlineAllocator<LastPiece>> Pieces;
		for (uint8 I=1; I<=LastPiece; ++I)
			if (Available(Id,Field,I) && I != Selected(Id,Field)) Pieces.Add(I);
		if (Pieces.Num()) this->*Field = Pieces[FMath::RandHelper(Pieces.Num())];
	}
}

void ABlasterCharacter::RefreshOutfit(const FBlasterSkin& Skin, const FBlasterStyle& Style)
{
	const FName Id = Skin.SkinId;
	const uint8 Choices[] = {Style.Selected(Id,&FBlasterStyle::Shirt), Style.Selected(Id,&FBlasterStyle::Pants),
		Style.Selected(Id,&FBlasterStyle::Footwear)};
	const int32 Key = Choices[0] | (Choices[1]<<4) | (Choices[2]<<8);
	const bool bClothesChanged = AppliedOutfit != Key;
	if (!bClothesChanged && AppliedShave == Style.Shave && (AppliedHaircut != 0) == (Style.Haircut != 0)) return;

	static const FName Names[] = {TEXT("Torso"), TEXT("Legs"), TEXT("Feet")};
	if (bClothesChanged)
	{
		AppliedOutfit = Key;
		ActiveMeshes = Skin.Meshes;
		bool bComplete = Choices[0] != 0;
		FBlasterSkinMesh Pieces[3];
		for (int32 I=0; bComplete && I<3; ++I)
		{
			const FString Path = FString::Printf(TEXT("/Game/Characters/Skins/Studio/Pieces/%s/SK_%s_%d_%d"),
				*Id.ToString(),*Id.ToString(),I,Choices[I]);
			Pieces[I].Mesh = LoadObject<USkeletalMesh>(nullptr,*Path);
			bComplete = Pieces[I].Mesh != nullptr;
		}
		if (bComplete)
			for (int32 I=0; I<3; ++I) ActiveMeshes.Add(Names[I],Pieces[I]);

		TInlineComponentArray<USkeletalMeshComponent*> Meshes(this);
		USkeletalMeshComponent* Leader = nullptr;
		for (auto* Part : Meshes)
		{
			const FName Name = Part->GetFName();
			if (Part == GetMesh() || Name == TEXT("Face")) continue;
			if (const auto* Spec = ActiveMeshes.Find(Name))
			{
				if (Name == TEXT("Body")) Leader = Part;
				if (Part->GetSkeletalMeshAsset() != Spec->Mesh)
				{
					if (Name != TEXT("Body")) Part->SetLeaderPoseComponent(nullptr);
					Part->SetSkeletalMesh(Spec->Mesh,true);
				}
				ReplaceMaterials(Part, Spec->Materials);
			}
		}
		if (Leader && Leader->GetSkeletalMeshAsset())
		{
			// Keep the character's own mesh driving animation, sockets and the face.
			// Only the skin exposed by each garment is drawn, with this person's skin shader.
			for (int32 LOD=0; LOD<Leader->GetSkeletalMeshAsset()->GetLODNum(); ++LOD)
			{
				if (bComplete) Leader->ShowMaterialSection(0,0,false,LOD);
				else Leader->ShowAllMaterialSections(LOD);
			}
			for (auto* Part : Meshes)
			{
				if (!Part->GetSkeletalMeshAsset() || !Algo::Find(Names,Part->GetFName())) continue;
				if (Part->LeaderPoseComponent.Get()!=Leader) Part->SetLeaderPoseComponent(Leader,true);
				const int32 SkinSlotIndex = Part->GetMaterialIndex(TEXT("ExposedSkin"));
				if (bComplete && SkinSlotIndex!=INDEX_NONE) Part->SetMaterial(SkinSlotIndex,Leader->GetMaterial(0));
			}
		}
		bModularClothes = bComplete;
	}
	if (auto* Sync = FindComponentByClass<ULODSyncComponent>())
	{
		auto Mapping = Skin.LODMapping;
		if (Skin.LODCount == 3 && (Style.Shave == 1 || Style.Shave == 2))
		{
			Mapping.FindOrAdd(Style.Shave == 1 ? TEXT("Mustache") : TEXT("Beard")).Mapping = {0,3,5};
		}
		if (bModularClothes)
			for (auto Name : Names)
				Mapping.FindOrAdd(Name).Mapping = Skin.LODCount == 3 ? TArray<int32>{0,1,2} : TArray<int32>{0,0,0,1,1,1,2,2};
		Sync->ForcedLOD = Skin.LODMapping.Contains(TEXT("Hair")) ? -1 : 0;
		Sync->NumLODs = Skin.LODCount;
		Sync->CustomLODMapping = MoveTemp(Mapping);
		RefreshHairQuality();
	}
}

void ABlasterCharacter::RefreshHairQuality()
{
	auto* Sync = FindComponentByClass<ULODSyncComponent>();
	if (!Sync || !SkinCatalog || SkinId.IsNone()) return;
	const auto* Graphics = GetWorld()->GetSubsystem<UBlasterGraphicsSubsystem>();
	const auto Quality = Graphics ? Graphics->GetHairQuality() : EBlasterHairQuality::Balanced;
	const int32 Index = SkinCatalog->FindIndex(SkinId);
	if (Index == INDEX_NONE) return;
	const auto* Detail = SkinCatalog->Skins[Index].LODMapping.Find(TEXT("Hair"));
	// Preserve card-only imports. A full Creator binding starts at strand level 0.
	const bool bStrands = SkinStyle.Haircut || (Detail && !Detail->Mapping.IsEmpty() && Detail->Mapping[0] == 0);
	if (Sync->NumLODs == 3 && bStrands)
	{
		auto& Hair = Sync->CustomLODMapping.FindOrAdd(TEXT("Hair")).Mapping;
		switch (Quality)
		{
		case EBlasterHairQuality::Performance: Hair = {3,5,7}; break;
		case EBlasterHairQuality::Ultra: Hair = {0,1,3}; break;
		default: Hair = {0,3,5}; break;
		}
	}
	else if (SkinId == TEXT("Ettore") || SkinId == TEXT("Myles"))
	{
		auto& Hair = Sync->CustomLODMapping.FindOrAdd(TEXT("Hair")).Mapping;
		// Legacy Ettore and Myles have no visible cards. Their second strand
		// level is the lightest safe option, even on the performance preset.
		Hair.Init(Quality == EBlasterHairQuality::Performance ? 1 : 0, FMath::Max(1, Sync->NumLODs));
	}
	Sync->RefreshSyncComponents();
}
