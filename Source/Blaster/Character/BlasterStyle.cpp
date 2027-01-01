#include "BlasterCharacter.h"

#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GroomComponent.h"
#include "GroomAsset.h"
#include "GroomBindingAsset.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ReferenceSkeleton.h"

namespace
{
	// sRGB samples. Index zero restores the authored materials, including prints.
	constexpr uint32 Fabrics[] = {0, 0x303138, 0x68717B, 0xDAD3C2, 0xB29573, 0x616849, 0x375469, 0x773B42, 0xAA593F};

	void DyeFabric(UMaterialInstanceDynamic* Mat, uint8 Choice)
	{
		const FLinearColor Color = FBlasterStyle::Fabric(Choice);
		Mat->SetVectorParameterValue(TEXT("C_color"), Color);
		Mat->SetVectorParameterValue(TEXT("B_diffuse_color_1"), Color * .62f);
		Mat->SetVectorParameterValue(TEXT("diffuse_color_1"), Color);
		Mat->SetVectorParameterValue(TEXT("diffuse_color_2"), Color * .74f);
		Mat->SetVectorParameterValue(TEXT("BlasterTint"), Color * 2.8f);
		Mat->SetScalarParameterValue(TEXT("BlasterTintWeight"), 1.f);
	}

	// Legacy MetaHumans sample a colour chart. New assemblies carry the
	// original colour in a baked texture, which may have no blue channel.
	struct FEye
	{
		float U, V, Saturation, Brightness;
		FLinearColor Multiply;
	};
	const FEye Eyes[] = {
		{.77f, .52f, .88f, 1.65f, {3.1f,1.05f,.38f}},
		{.56f, .68f, .94f, 2.45f, {5.4f,3.35f,.86f}},
		{.37f, .54f, 1.85f, 3.65f, {1.15f,5.1f,2.1f}},
		{.14f, .56f, 1.68f, 4.f, {.86f,3.95f,8.4f}},
		{.16f, .76f, .47f, 3.05f, {4.1f,4.7f,5.5f}}
	};

	void DyeEyes(UMaterialInstanceDynamic* Mat, uint8 Choice)
	{
		const auto& Eye = Eyes[Choice - 1];
		FLinearColor DefaultTint;
		if (Mat->GetVectorParameterValue(FName("BlasterIrisTint"), DefaultTint))
		{
			// Alpha 1 enables the tint in the baked iris branch only.
			Mat->SetVectorParameterValue(TEXT("BlasterIrisTint"), Eye.Multiply);
			return;
		}
		Mat->SetScalarParameterValue(TEXT("IrisColor1U"), Eye.U);
		Mat->SetScalarParameterValue(TEXT("IrisColor2U"), Eye.U);
		Mat->SetScalarParameterValue(TEXT("IrisColor1V"), Eye.V);
		Mat->SetScalarParameterValue(TEXT("IrisColor2V"), Eye.V*.82f);
		Mat->SetScalarParameterValue(TEXT("IrisSaturation"), Eye.Saturation);
		Mat->SetScalarParameterValue(TEXT("IrisBrightness"), Eye.Brightness);
	}

	// All detail levels share a tint, but their material slots can be in a different
	// order on each cut. Read the character's authored palette, never a preview MID.
	const UMaterialInterface* OriginalHairColor(const FBlasterSkinGroom& Spec)
	{
		const auto& Defaults = Spec.Groom->GetHairGroupsMaterials();
		for (int32 I = 0; I < FMath::Max(Spec.Materials.Num(), Defaults.Num()); ++I)
		{
			const auto* Material = Spec.Materials.IsValidIndex(I) && Spec.Materials[I] ? Spec.Materials[I].Get()
				: Defaults.IsValidIndex(I) ? Defaults[I].Material.Get() : nullptr;
			float Melanin;
			if (Material && Material->GetScalarParameterValue(FName("hairMelanin"), Melanin)) return Material;
		}
		return nullptr;
	}

	void CopyHairColor(UMaterialInstanceDynamic* Target, const UMaterialInterface* Source)
	{
		// Copy pigmentation and highlights only. Textures, opacity and card layout
		// must stay with the selected groom.
		static const FName Scalars[] = {
			TEXT("hairMelanin"), TEXT("hairRedness"), TEXT("WhiteAmount"), TEXT("MelaninVariationFine"), TEXT("MelaninVariationRough"),
			TEXT("Ombre"), TEXT("OmbreShift"), TEXT("OmbreContrast"), TEXT("OmbreIntensity"), TEXT("OmbreMelanin"), TEXT("OmbreRedness"),
			TEXT("Highlights"), TEXT("HighlightsVariationNumber"), TEXT("HighlightsBlending"), TEXT("HighlightsRootDistance"),
			TEXT("HighlightsIntensity"), TEXT("HighlightsMelanin"), TEXT("HighlightsRedness")
		};
		static const FName Tints[] = { TEXT("hairDye"), TEXT("OmbrehairDye"), TEXT("HighlightshairDye") };
		for (FName Parameter : Scalars)
		{
			float Value;
			if (Source->GetScalarParameterValue(Parameter, Value)) Target->SetScalarParameterValue(Parameter, Value);
		}
		for (FName Parameter : Tints)
		{
			FLinearColor Value;
			if (Source->GetVectorParameterValue(Parameter, Value)) Target->SetVectorParameterValue(Parameter, Value);
		}
	}

	void DyeHair(UMaterialInstanceDynamic* Mat, uint8 Choice, bool bFacial)
	{
		static constexpr float Melanin[] = {.96f, .61f, .41f, .39f, .18f, .24f};
		Mat->SetScalarParameterValue(TEXT("hairMelanin"), FMath::Min(1.f, Melanin[Choice - 1] + (bFacial ? .17f : 0.f)));
		Mat->SetScalarParameterValue(TEXT("hairRedness"), Choice == 4 ? .74f : .17f);
		Mat->SetScalarParameterValue(TEXT("WhiteAmount"), Choice == 6 ? .94f : 0.f);
		static const FLinearColor Dye[] = {
			{.56f,.55f,.52f}, {.74f,.52f,.39f}, {.83f,.53f,.36f}, {.49f,.225f,.117f}, {.96f,.71f,.4f}, {.78f,.8f,.84f}
		};
		Mat->SetVectorParameterValue(TEXT("hairDye"), Dye[Choice - 1]);
	}
}

bool FBlasterStyle::IsValid() const
{
	return Top < UE_ARRAY_COUNT(Fabrics) && Bottom < UE_ARRAY_COUNT(Fabrics) && Shoes < UE_ARRAY_COUNT(Fabrics)
		&& Hair <= 7 && Eyes <= 5 && Shave <= 3 && Glasses <= 3
		&& Haircut <= LastHaircut && Outfit == 0 && Shirt <= LastPiece && Pants <= LastPiece && Footwear <= LastPiece && Hat <= 3 && HatColor < UE_ARRAY_COUNT(Fabrics);
}

FLinearColor FBlasterStyle::Fabric(uint8 Index)
{
	return FLinearColor::FromSRGBColor(FColor(0xff000000 | Fabrics[Index]));
}

void ABlasterCharacter::OnRep_SkinStyle()
{
	if (!SkinCatalog || GetNetMode() == NM_DedicatedServer) return;
	const int32 Index = SkinCatalog->FindIndex(SkinId);
	if (Index == INDEX_NONE) return;
	const auto& Skin = SkinCatalog->Skins[Index];
	const FBlasterStyle& Style = SkinStyle;
	if (!Style.Fits(SkinId)) return;
	RefreshOutfit(Skin, Style);

	// Always start from the catalog or original mesh, never stack a preview on another MID.
	// Reuse a part's current instances across successive swatch clicks.
	auto GetInstance = [this](UMeshComponent* Part, int32 I, UMaterialInterface* Base)
	{
		auto* Current = Cast<UMaterialInstanceDynamic>(Part->GetMaterial(I));
		if (Current && Current->GetOuter() == this && Current->Parent == Base) return Current;
		return UMaterialInstanceDynamic::Create(Base, this);
	};
	TInlineComponentArray<USkeletalMeshComponent*> Meshes(this);
	for (auto* Part : Meshes)
	{
		const FName Key = Part->GetFName();
		const auto* Spec = ActiveMeshes.Find(Key);
		if (!Spec || !Spec->Mesh || Part->GetSkeletalMeshAsset() != Spec->Mesh) continue;
		const bool bFace = Key == TEXT("Face");
		if (bFace)
		{
			ApplyEyewear(Part, Style.Glasses);
			ApplyHeadwear(Part, Style);
		}
		else if (Key != TEXT("Torso") && Key != TEXT("Legs") && Key != TEXT("Feet")) continue;

		TMap<UMaterialInterface*, UMaterialInstanceDynamic*> Instances;
		const auto& Slots = Spec->Mesh->GetMaterials();
		for (int32 I = 0; I < Slots.Num(); ++I)
		{
			UMaterialInterface* Base = Spec->Materials.IsValidIndex(I) && Spec->Materials[I] ?
				Spec->Materials[I].Get() : Slots[I].MaterialInterface.Get();
			if (!Base) continue;
			uint8 Choice = Style.Eyes;
			if (bFace)
			{
				const FString Name = Base->GetName();
				if (!Name.StartsWith(TEXT("MI_EyeRefractive_")) && !Name.StartsWith(TEXT("MI_EyeL_")) &&
					!Name.StartsWith(TEXT("MI_EyeR_"))) continue;
			}
			else
			{
				// Some outfits combine three garments in Torso and repeat the slots for each LOD.
				const FString Name = Slots[I].MaterialSlotName.ToString();
				if (Name == TEXT("ExposedSkin") || Name.Contains(TEXT("_Bag")) || Name.Contains(TEXT("Sport_Shirt")) || Name.Contains(TEXT("Survivor_Tshirt"))) continue;
				if (Key == TEXT("Feet") || Name.Contains(TEXT("Shoe")) || Name.Contains(TEXT("Boot")) || Name.Contains(TEXT("Slipper"))) Choice = Style.Shoes;
				else if (Key == TEXT("Legs") || Name.Contains(TEXT("Pant")) || Name.Contains(TEXT("Short"))) Choice = Style.Bottom;
				else Choice = Style.Top;
			}
			if (Choice)
			{
				auto*& Instance = Instances.FindOrAdd(Base);
				if (!Instance)
				{
					Instance = GetInstance(Part, I, Base);
					if (bFace) DyeEyes(Instance, Choice);
					else DyeFabric(Instance, Choice);
				}
				Base = Instance;
			}
			if (Part->GetMaterial(I) != Base) Part->SetMaterial(I, Base);
		}
	}

	TInlineComponentArray<UGroomComponent*> Grooms(this);
	for (auto* Part : Grooms)
	{
		const FName Key = Part->GetFName();
		const auto* Spec = Skin.Grooms.Find(Key);
		if (!Spec) continue;
		const bool Facial = Key == TEXT("Beard") || Key == TEXT("Mustache");
		if (Facial && AppliedShave != Style.Shave)
		{
			// A catalog slot can be empty, or contain barely visible stubble.
			// Explicit styles are fitted to this face independently of the original.
			const bool Requested = Style.Shave == (Key == TEXT("Mustache") ? 1 : 2);
			auto* Binding = Spec->Binding.Get();
			auto* Groom = Spec->Groom.Get();
			if (Requested)
			{
				const FString Path = FString::Printf(TEXT("/Game/Characters/Skins/Studio/Hair/GB_%s_%s_S_Full"),
					*Skin.SkinId.ToString(), *Key.ToString());
				auto* Fit = LoadObject<UGroomBindingAsset>(nullptr,*Path);
				const auto* Face = Skin.Meshes.Find(TEXT("Face"));
				if (Fit && Fit->GetGroom() && Face && Fit->GetTargetSkeletalMesh() == Face->Mesh)
				{
					Groom = Fit->GetGroom();
					Binding = Fit;
				}
			}
			if (Part->BindingAsset != Binding || Part->GroomAsset != Groom)
			{
				Part->SetGroomAsset(nullptr,nullptr);
				Part->EmptyOverrideMaterials();
				Part->SetGroomAsset(Groom,Binding);
			}
			Part->SetVisibility(Groom && (!Style.Shave || Requested));
		}
		if (!Part->GroomAsset) continue;
		if (Key == TEXT("Hair"))
		{
			if (AppliedHaircut != Style.Haircut)
			{
				static const TCHAR* Cuts[] = { TEXT(""), TEXT("S_SlickBack"), TEXT("S_CurlyFade"),
					TEXT("S_Cornrows"), TEXT("S_LowPonytail"), TEXT("M_BobMessy"), TEXT("S_UpdoBraids"),
					TEXT("S_BuzzCut"), TEXT("S_360Waves"), TEXT("S_AfroFade"), TEXT("S_Pixie"),
					TEXT("M_BobCurly"), TEXT("S_Messy"), TEXT("M_FauxMohawk"), TEXT("S_Casual"),
					TEXT("S_SweptUp"), TEXT("S_PulledBack"), TEXT("M_BobBangs"), TEXT("S_UpdoBuns"),
					TEXT("S_RecedeMessy"), TEXT("S_Coil") };
				static_assert(UE_ARRAY_COUNT(Cuts) == FBlasterStyle::LastHaircut + 1);
				auto* Binding = Spec->Binding.Get();
				auto* Groom = Spec->Groom.Get();
				if (Style.Haircut)
				{
					const FString Package = FString::Printf(TEXT("/Game/Characters/Skins/Studio/Hair/GB_%s_%s"),
						*Skin.SkinId.ToString(), Cuts[Style.Haircut]);
					auto* Fit = LoadObject<UGroomBindingAsset>(nullptr, *Package);
					const auto* Face = Skin.Meshes.Find(TEXT("Face"));
					if (Fit && Fit->GetGroom() && Face && Fit->GetTargetSkeletalMesh() == Face->Mesh)
					{
						Groom = Fit->GetGroom();
						Binding = Fit;
					}
				}
				Part->SetGroomAsset(nullptr, nullptr);
				Part->EmptyOverrideMaterials();
				Part->SetGroomAsset(Groom, Binding);
				Part->SetHairRootScale(Style.HairRootScale(SkinId));
				AppliedHaircut = Style.Haircut;
				AppliedHairTint = INDEX_NONE;
			}
			Part->SetVisibility(!Style.Hat && Style.Hair != 7);
		}
		else if (!Facial && Key != TEXT("Eyebrows")) continue;
		TMap<UMaterialInterface*, UMaterialInstanceDynamic*> Instances;
		// Creator grooms supply their own cards and texture layout. Overrides from the
		// catalog belong to the original cut and can leave unrelated cards transparent.
		const bool bCustomHair = Key == TEXT("Hair") && Part->GroomAsset && Part->GroomAsset != Spec->Groom;
		if (bCustomHair)
		{
			if (AppliedHairTint == Style.Hair) continue;
			// A manual dye must not inherit ombre or highlights from the natural shade.
			if (AppliedHairTint == 0) Part->EmptyOverrideMaterials();
			AppliedHairTint = Style.Hair;
		}
		const bool CustomFacial = Facial && Part->GroomAsset != Spec->Groom;
		const bool UseGroomMaterials = bCustomHair || CustomFacial;
		const auto* Source = CustomFacial ? Skin.Grooms.Find(TEXT("Hair")) : Spec;
		const auto* Natural = UseGroomMaterials && Source && Source->Groom && (Style.Hair == 0 || Style.Hair == 7)
			? OriginalHairColor(*Source) : nullptr;
		const int32 NumSlots = UseGroomMaterials ? Part->GroomAsset->GetHairGroupsMaterials().Num() : Spec->Materials.Num();
		for (int32 I = 0; I < NumSlots; ++I)
		{
			UMaterialInterface* Base = UseGroomMaterials ? Part->GroomAsset->GetHairGroupsMaterials()[I].Material.Get() : Spec->Materials[I].Get();
			if (!Base) continue;
			if (Natural || (Style.Hair && Style.Hair < 7))
			{
				auto*& Instance = Instances.FindOrAdd(Base);
				if (!Instance)
				{
					Instance = GetInstance(Part, I, Base);
					if (Natural) CopyHairColor(Instance, Natural);
					else DyeHair(Instance, Style.Hair, Key != TEXT("Hair"));
				}
				Base = Instance;
			}
			if (Part->GetMaterial(I) != Base) Part->SetMaterial(I, Base);
		}
	}
	AppliedShave = Style.Shave;
}

void ABlasterCharacter::ApplyEyewear(USkeletalMeshComponent* Face, uint8 Model)
{
	if (!Model)
	{
		Eyewear->EmptyOverrideMaterials();
		Eyewear->SetStaticMesh(nullptr);
		return;
	}
	const auto& Rig = Face->GetSkeletalMeshAsset()->GetRefSkeleton();
	const int32 Head = Rig.FindBoneIndex(TEXT("head"));
	const int32 Left = Rig.FindBoneIndex(TEXT("FACIAL_L_Eye"));
	const int32 Right = Rig.FindBoneIndex(TEXT("FACIAL_R_Eye"));
	if (Head == INDEX_NONE || Left == INDEX_NONE || Right == INDEX_NONE) return;
	const FVector Center = (Rig.GetBoneAbsoluteTransform(Left).GetLocation() + Rig.GetBoneAbsoluteTransform(Right).GetLocation()) * .5;
	auto* GlassesMesh = LoadObject<UStaticMesh>(nullptr, Model == 2 ?
		TEXT("/Game/Characters/Skins/Studio/SM_Round.SM_Round") : TEXT("/Game/Characters/Skins/Studio/SM_Angular.SM_Angular"));
	if (!GlassesMesh) return;
	if (Eyewear->GetAttachParent() != Face)
	{
		Eyewear->AttachToComponent(Face, FAttachmentTransformRules::KeepRelativeTransform, TEXT("head"));
	}
	Eyewear->SetRelativeTransform(FTransform(Center) * Rig.GetBoneAbsoluteTransform(Head).Inverse());
	Eyewear->EmptyOverrideMaterials();
	Eyewear->SetStaticMesh(GlassesMesh);
	if (Model == 2 || Model == 3)
	{
		if (auto* Frame = Eyewear->CreateDynamicMaterialInstance(0))
			Frame->SetVectorParameterValue(TEXT("Color"), Model == 2 ? FLinearColor(.29f,.135f,.055f) : FLinearColor(.16f,.19f,.22f));
		if (Model == 3)
		{
			if (auto* Lens = Eyewear->CreateDynamicMaterialInstance(1))
				Lens->SetVectorParameterValue(TEXT("Color"), FLinearColor(.05f,.24f,.36f));
		}
	}
}

void ABlasterCharacter::ApplyHeadwear(USkeletalMeshComponent* Face, const FBlasterStyle& Style)
{
	if (!Style.Hat)
	{
		Headwear->SetStaticMesh(nullptr);
		return;
	}
	const auto& Rig = Face->GetSkeletalMeshAsset()->GetRefSkeleton();
	const int32 Head = Rig.FindBoneIndex(TEXT("head"));
	const int32 Left = Rig.FindBoneIndex(TEXT("FACIAL_L_Eye"));
	const int32 Right = Rig.FindBoneIndex(TEXT("FACIAL_R_Eye"));
	if (Head == INDEX_NONE || Left == INDEX_NONE || Right == INDEX_NONE) return;
	const FVector Center = (Rig.GetBoneAbsoluteTransform(Left).GetLocation() + Rig.GetBoneAbsoluteTransform(Right).GetLocation()) * .5;
	auto* HatMesh = LoadObject<UStaticMesh>(nullptr, Style.Hat == 3 ?
		TEXT("/Game/Characters/Skins/Studio/SM_FoldBeanie.SM_FoldBeanie") : TEXT("/Game/Characters/Skins/Studio/SM_FieldCap.SM_FieldCap"));
	if (!HatMesh) return;
	if (Headwear->GetAttachParent() != Face)
		Headwear->AttachToComponent(Face, FAttachmentTransformRules::KeepRelativeTransform, TEXT("head"));
	const bool bSmall = SkinId == TEXT("Ada") || SkinId == TEXT("Celeste");
	const FVector Scale = bSmall ? FVector(.93,.94,.98) : FVector::OneVector;
	const FVector Offset(0,bSmall ? -7.1 : -7.65,Style.Hat == 2 ? 1.65 : 0.);
	const FTransform Fit(FRotator(0,Style.Hat == 2 ? 180 : 0,0), Center + Offset, Scale);
	Headwear->SetRelativeTransform(Fit * Rig.GetBoneAbsoluteTransform(Head).Inverse());
	Headwear->SetStaticMesh(HatMesh);
	if (Style.HatColor)
	{
		if (auto* Dye = Headwear->CreateDynamicMaterialInstance(0))
			Dye->SetVectorParameterValue(TEXT("Color"), FBlasterStyle::Fabric(Style.HatColor));
	}
	else Headwear->EmptyOverrideMaterials();
}
