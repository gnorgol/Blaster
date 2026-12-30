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
#include "EngineUtils.h"
#include "GroomComponent.h"
#include "GroomAsset.h"
#include "GroomBindingAsset.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Blaster/HUD/MenuInGame.h"
#include "Components/Button.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "UnrealClient.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#if WITH_EDITOR
#include "Rendering/SkeletalMeshModel.h"
#include "Rendering/SkeletalMeshLODModel.h"

// A detached collar vertex once stretched five triangles all the way to the feet.
static bool HasStretchedCloth(const USkeletalMesh& Mesh)
{
	constexpr float MaxEdgeCm = 60.f;
	for (const auto& Level : Mesh.GetImportedModel()->LODModels)
	{
		for (const auto& Section : Level.Sections)
		{
			for (uint32 I=0; I<Section.NumTriangles; ++I)
			{
				const auto* Indices = &Level.IndexBuffer[Section.BaseIndex + 3*I];
				auto Point = [&](int32 N) { return Section.SoftVertices[Indices[N]-Section.BaseVertexIndex].Position; };
				for (int32 N=0; N<3; ++N)
					if ((Point(N) - Point((N+1)%3)).SizeSquared() > FMath::Square(MaxEdgeCm)) return true;
			}
		}
	}
	return false;
}
#endif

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
			if (Pair.Key == TEXT("Face") || Pair.Key == TEXT("Body") || !FBlasterStyle::DefaultTop(Skin.SkinId))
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
		FBlasterStyle Style;
		Style.Top = 7;
		Style.Bottom = 6;
		Style.Shoes = 5;
		Style.Hair = 7;
		Style.Eyes = 3;
		Style.Shave = 3;
		Style.Glasses = 2;
		Pawn->SetSkin(Skin.SkinId, Style);
		auto* Glasses = FindObject<UStaticMeshComponent>(Pawn, TEXT("SkinGlasses"));
		TestTrue(Label + TEXT(" eyewear fitted"), Glasses && Glasses->GetStaticMesh()
			&& Glasses->GetAttachSocketName() == TEXT("head") && !Glasses->IsCollisionEnabled());
		for (auto* Part : Meshes)
		{
			if (Part->GetFName() == TEXT("Torso") && Part->GetSkeletalMeshAsset())
				TestTrue(Label + TEXT(" fabric customized"), IsValid(Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0))));
		}
		for (auto* Part : Grooms)
		{
			if (Part->GetFName() == TEXT("Hair")) TestFalse(Label + TEXT(" hidden hair"), Part->IsVisible());
		}
		Style.Top = 255;
		Pawn->SetSkin(Skin.SkinId, Style);
		TestEqual(Label + TEXT(" invalid palette rejected"), Pawn->GetSkinStyle().Top, uint8(7));
		Pawn->SetSkin(Skin.SkinId);
		TestTrue(Label + TEXT(" eyewear removed"), Glasses && !Glasses->GetStaticMesh());
		for (auto* Part : Grooms)
		{
			if (Part->GetFName() == TEXT("Hair")) TestTrue(Label + TEXT(" hair restored"), Part->IsVisible());
		}
		const auto* Top = Meshes.FindByPredicate([](auto* Part){ return Part->GetFName() == TEXT("Torso"); });
		const auto* Feet = Meshes.FindByPredicate([](auto* Part){ return Part->GetFName() == TEXT("Feet"); });
		const auto* Face = Meshes.FindByPredicate([](auto* Part){ return Part->GetFName() == TEXT("Face"); });
		if (!Top || !Face || !Feet || !FBlasterStyle::DefaultTop(Skin.SkinId)) continue;
		auto* OriginalFace = (*Face)->GetSkeletalMeshAsset();
		auto* OriginalTop = (*Top)->GetSkeletalMeshAsset();
		FBlasterStyle Legacy;
		Legacy.Outfit = 7;
		Legacy.Migrate(Skin.SkinId);
		TestTrue(Label + TEXT(" legacy save becomes separate pieces"), Legacy.Fits(Skin.SkinId)
			&& Legacy.Shirt==7 && Legacy.Pants==7 && Legacy.Footwear==7 && !Legacy.Outfit);
		FBlasterStyle Random;
		Random.ShuffleOutfit(Skin.SkinId);
		TestTrue(Label + TEXT(" shuffle selects a different compatible outfit"),
			Random.Fits(Skin.SkinId) && Random.Shirt != FBlasterStyle::DefaultTop(Skin.SkinId));
		FBlasterStyle Invalid;
		Invalid.Haircut = FBlasterStyle::LastHaircut + 1;
		Pawn->SetSkin(Skin.SkinId, Invalid);
		TestEqual(Label + TEXT(" invalid haircut rejected"), Pawn->GetSkinStyle().Haircut, uint8(0));
		const auto* Hair = Grooms.FindByPredicate([](auto* Part){ return Part->GetFName() == TEXT("Hair"); });
		if (Hair)
		{
			auto* OriginalBinding = (*Hair)->BindingAsset.Get();
			const auto* Natural = (*Hair)->GetMaterial(0);
			if (!TestNotNull(Label + TEXT(" original hair material"), Natural)) return false;
			for (uint8 Cut = 1; Cut <= FBlasterStyle::LastHaircut; ++Cut)
			{
				FBlasterStyle Change;
				Change.Haircut = Cut;
				if (!Change.Fits(Skin.SkinId))
				{
					const uint8 Previous = Pawn->GetSkinStyle().Haircut;
					Pawn->SetSkin(Skin.SkinId,Change);
					TestEqual(Label + TEXT(" rejects a cut without a binding"), Pawn->GetSkinStyle().Haircut, Previous);
					continue;
				}
				Pawn->SetSkin(Skin.SkinId, Change);
				auto* Binding = (*Hair)->BindingAsset.Get();
				TestTrue(Label + FString::Printf(TEXT(" haircut %d fitted to face"), Cut),
					Binding && Binding != OriginalBinding && Binding->GetTargetSkeletalMesh() == OriginalFace
					&& Binding->GetName().StartsWith(TEXT("GB_")+Label+TEXT("_"))
					&& Binding->GetGroom() == (*Hair)->GroomAsset);
				// Return from a manual dye on the same cut, including cards and distant LODs.
				Change.Hair = 5;
				Pawn->SetSkin(Skin.SkinId, Change);
				auto* Dyed = (*Hair)->GetMaterial(0);
				float Melanin;
				TestTrue(Label + TEXT(" blond dye"), Dyed && Dyed->GetScalarParameterValue(FName("hairMelanin"), Melanin)
					&& FMath::IsNearlyEqual(Melanin, .18f));
				Change.Hair = 0;
				Pawn->SetSkin(Skin.SkinId, Change);
				const auto& Slots = (*Hair)->GroomAsset->GetHairGroupsMaterials();
				for (int32 I = 0; I < Slots.Num(); ++I)
				{
					if (!Slots[I].Material) continue;
					const FString Case = FString::Printf(TEXT("%s cut %d slot %d "), *Label, Cut, I);
					const auto* Material = (*Hair)->GetMaterial(I);
					const auto* Instance = Cast<UMaterialInstanceDynamic>(Material);
					TestTrue(Case + TEXT(" retains cut textures"), Instance && Instance->Parent == Slots[I].Material);
					if (!Material) continue;
					for (FName Key : {FName("hairMelanin"), FName("hairRedness"), FName("WhiteAmount"), FName("Ombre"), FName("Highlights")})
					{
						float Expected, Actual;
						TestTrue(Case + Key.ToString(), Natural->GetScalarParameterValue(Key, Expected)
							&& Material->GetScalarParameterValue(Key, Actual) && FMath::IsNearlyEqual(Expected, Actual));
					}
					FLinearColor Expected, Actual;
					TestTrue(Case + TEXT(" natural tint"), Natural->GetVectorParameterValue(FName("hairDye"), Expected)
						&& Material->GetVectorParameterValue(FName("hairDye"), Actual) && Expected.Equals(Actual));
				}
			}
			Pawn->SetSkin(Skin.SkinId);
			TestTrue(Label + TEXT(" original haircut restored"), (*Hair)->BindingAsset == OriginalBinding);
		}
		else AddError(Label + TEXT(" missing hair component"));
		const auto* Body = Meshes.FindByPredicate([](auto* Part){ return Part->GetFName()==TEXT("Body"); });
		const auto* Legs = Meshes.FindByPredicate([](auto* Part){ return Part->GetFName()==TEXT("Legs"); });
		if (!Body || !Legs) { AddError(Label + TEXT(" body or legs missing")); continue; }
		auto* OriginalBody = (*Body)->GetSkeletalMeshAsset();
		USkeletalMeshComponent* Parts[] = {*Top, *Legs, *Feet};
		FBlasterStyle::FField Fields[] = {&FBlasterStyle::Shirt, &FBlasterStyle::Pants, &FBlasterStyle::Footwear};
		FBlasterStyle Change;
		Change.Hat = 1;
		for (int32 Slot=0; Slot<3; ++Slot)
		{
			for (uint8 Choice=1; Choice<=FBlasterStyle::LastPiece; ++Choice)
			{
				auto Candidate = Change;
				Candidate.*Fields[Slot] = Choice;
				auto* Other = Parts[(Slot+1)%3]->GetSkeletalMeshAsset();
				Pawn->SetSkin(Skin.SkinId,Candidate);
				if (Candidate.Fits(Skin.SkinId)) Change = Candidate;
				TestEqual(Label + TEXT(" validates piece"), Pawn->GetSkinStyle().*Fields[Slot], Change.*Fields[Slot]);
				TestTrue(Label + TEXT(" keeps body and face"), (*Body)->GetSkeletalMeshAsset()==OriginalBody && (*Face)->GetSkeletalMeshAsset()==OriginalFace);
				TestTrue(Label + TEXT(" other piece unchanged"), Parts[(Slot+1)%3]->GetSkeletalMeshAsset()==Other);
				auto* Piece = Parts[Slot]->GetSkeletalMeshAsset();
				const auto Name = FString::Printf(TEXT("SK_%s_%d_%d"),*Label,Slot,Change.Selected(Skin.SkinId,Fields[Slot]));
				TestTrue(Name, Piece && Piece->GetName()==Name && Piece->GetLODNum()==3 && Parts[Slot]->LeaderPoseComponent.Get()==*Body);
#if WITH_EDITOR
				if (Piece && Candidate.Fits(Skin.SkinId)) TestFalse(Name + TEXT(" stretched cloth"), HasStretchedCloth(*Piece));
#endif
			}
		}
		auto* Hat = FindObject<UStaticMeshComponent>(Pawn, TEXT("SkinHat"));
		TestTrue(Label + TEXT(" cap fitted"), Hat && Hat->GetStaticMesh() && Hat->GetAttachParent() == *Face);
		Pawn->SetSkin(Skin.SkinId);
		TestTrue(Label + TEXT(" original outfit restored"), (*Top)->GetSkeletalMeshAsset() == OriginalTop);
	}
	const FName Last = Pawn->GetSkinId();
	Pawn->SetSkin(TEXT("UnknownSkin"));
	TestEqual(TEXT("Invalid selection rejected"), Pawn->GetSkinId(), Last);
	Pawn->Destroy();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlasterStudioTest, "Blaster.Skins.Studio",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FBlasterStudioTest::RunTest(const FString& Parameters)
{
	// Exercise the real pause menu only with a disposable profile, never a player's save.
	if (!FParse::Param(FCommandLine::Get(), TEXT("BlasterTestProfile")))
	{
		AddInfo(TEXT("Use -BlasterTestProfile in Lobby to exercise the save buttons."));
		return true;
	}
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* PC = World ? World->GetFirstPlayerController() : nullptr;
	auto* Pawn = PC ? Cast<ABlasterCharacter>(PC->GetPawn()) : nullptr;
	if (!TestNotNull(TEXT("Local lobby pawn"), Pawn)) return false;
	auto* MenuClass = LoadClass<UMenuInGame>(nullptr, TEXT("/Game/Blueprints/HUD/WBP_MenuInGame.WBP_MenuInGame_C"));
	if (!TestNotNull(TEXT("Pause menu class"), MenuClass)) return false;
	FBlasterStyle Other;
	Other.Shoes = 5;
	UBlasterSkinSave::Write(TEXT("Celeste"),Other);
	UBlasterSkinSave::Write(TEXT("Victor"),{});
	Pawn->SetSkin(TEXT("Victor"));
	auto* Menu = CreateWidget<UMenuInGame>(PC,MenuClass);
	Menu->MenuSetup();
	const auto Click = [this,Menu](const TCHAR* Name)
	{
		auto* Button = Cast<UButton>(Menu->GetWidgetFromName(Name));
		if (TestNotNull(Name, Button)) Button->OnClicked.Broadcast();
	};
	const auto HairReady = [Pawn]{
		TInlineComponentArray<UGroomComponent*> Parts(Pawn);
		for (auto* Part : Parts)
			if (Part->GetFName()==TEXT("Hair") && Part->BindingAsset && Part->BindingAsset->IsCompiling()) return false;
		return true;
	};
	Click(TEXT("EditSkin"));
	Click(TEXT("StyleShirt7"));
	Click(TEXT("StylePants2"));
	Click(TEXT("StyleFootwear6"));
	Click(TEXT("StyleTop7"));
	Click(TEXT("StyleBottom2"));
	Click(TEXT("StyleShoes3"));
	Click(TEXT("StudioFace"));
	Click(TEXT("StyleCut9"));
	Click(TEXT("StyleHair5"));
	Click(TEXT("StyleEyes4"));
	Click(TEXT("StyleGlasses2"));
	Click(TEXT("StyleShave3"));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand(HairReady));
	TestEqual(TEXT("Draft remains local"), Pawn->GetSkinStyle().Top, uint8(0));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([]{
		FScreenshotRequest::RequestScreenshot(TEXT("SkinStudio.png"),true,false);
	}, 3.f));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Click]{
		Click(TEXT("StudioClothes"));
	}, .6f));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([]{
		FScreenshotRequest::RequestScreenshot(TEXT("SkinClose.png"),true,false);
	}, 2.f));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([=,this]{
		Click(TEXT("StudioCancel"));
		TestEqual(TEXT("Cancel restores outfit"), Pawn->GetSkinStyle().Shirt, uint8(0));
		TestEqual(TEXT("Cancel discards changes"), UBlasterSkinSave::ReadStyle(TEXT("Victor")).Top, uint8(0));
		Click(TEXT("EditSkin"));
		Click(TEXT("StudioShuffle"));
		Click(TEXT("StyleTop8"));
		Click(TEXT("StudioReset"));
		Click(TEXT("StyleShirt5"));
		Click(TEXT("StylePants6"));
		Click(TEXT("StyleFootwear2"));
		Click(TEXT("StudioFace"));
		Click(TEXT("StyleGlasses1"));
		Click(TEXT("StyleCut8"));
		Click(TEXT("StyleHair4"));
		Click(TEXT("StyleHat3"));
		Click(TEXT("StyleHatColor5"));
		Click(TEXT("StudioSave"));
		TestEqual(TEXT("Reset restores shirt"), Pawn->GetSkinStyle().Top, uint8(0));
		TestEqual(TEXT("Equipped glasses"), Pawn->GetSkinStyle().Glasses, uint8(1));
		Click(TEXT("SkinNext"));
		TestEqual(TEXT("Other profile preserved"), Pawn->GetSkinStyle().Shoes, uint8(5));
		Click(TEXT("SkinPrevious"));
		TestEqual(TEXT("Style restored on switch"), Pawn->GetSkinStyle().Hair, uint8(4));
		Click(TEXT("EditSkin"));
		TestEqual(TEXT("Saved hoodie"), Pawn->GetSkinStyle().Shirt, uint8(5));
		TestEqual(TEXT("Saved cargo"), Pawn->GetSkinStyle().Pants, uint8(6));
		TestEqual(TEXT("Saved loafers"), Pawn->GetSkinStyle().Footwear, uint8(2));
		TestEqual(TEXT("Saved haircut"), Pawn->GetSkinStyle().Haircut, uint8(8));
		TestEqual(TEXT("Saved hat"), Pawn->GetSkinStyle().Hat, uint8(3));
		Click(TEXT("StudioFace"));
	}, .6f));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([]{
		FScreenshotRequest::RequestScreenshot(TEXT("SkinSquare.png"),true,false);
	}, 2.f));
	if (FParse::Param(FCommandLine::Get(), TEXT("StudioShots")))
	{
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Click]{Click(TEXT("StudioCancel"));}, .8f));
		for (int32 I = 0; I < 18; ++I)
		{
			ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Click,I,Pawn]{
				Click(TEXT("SkinNext"));
				Click(TEXT("EditSkin"));
				Click(TEXT("StudioReset"));
				const int32 Index = (I % 6 + I / 6 * 2) % 3;
				Click(*FString::Printf(TEXT("StyleShirt%d"), 6 + Index));
				Click(*FString::Printf(TEXT("StylePants%d"), 6 + (Index+1)%3));
				Click(*FString::Printf(TEXT("StyleFootwear%d"), 6 + (Index+2)%3));
				if (I >= 12)
				{
					const int32 Shirts[] = {4,1,2,1,8,5};
					const int32 Pants[] = {4,2,3,1,4,7};
					const int32 Shoes[] = {6,1,2,7,8,3};
					Click(*FString::Printf(TEXT("StyleShirt%d"),Shirts[I-12]));
					Click(*FString::Printf(TEXT("StylePants%d"),Pants[I-12]));
					Click(*FString::Printf(TEXT("StyleFootwear%d"),Shoes[I-12]));
				}
				else if (I >= 6)
				{
					Click(TEXT("StyleTop6"));
					Click(TEXT("StyleBottom5"));
					Click(TEXT("StyleShoes8"));
					Click(TEXT("StudioLeft"));
				}
				Click(TEXT("StudioFace"));
				const int32 Cuts[] = {17,12,15,13,20,8,18,14,7,12,11,9,10,9,14,15,16,12};
				Click(*FString::Printf(TEXT("StyleCut%d"), Cuts[I]));
				Click(TEXT("StudioClothes"));
			}, .6f));
			ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand(HairReady));
			ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn,I]{
				FScreenshotRequest::RequestScreenshot(Pawn->GetSkinId().ToString()+(I < 6 ? TEXT("Outfit.png") : I<12 ? TEXT("Alt.png") : TEXT("Mixed.png")),true,false);
			}, 1.8f));
			ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Click,I]{
				Click(TEXT("StudioFace"));
				if (I >= 6 && I < 12) Click(TEXT("StyleHair4"));
				if (I < 6) Click(TEXT("StudioRight"));
			}, .8f));
			ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn,I]{
				FScreenshotRequest::RequestScreenshot(Pawn->GetSkinId().ToString()+(I < 6 ? TEXT("Cut.png") : I<12 ? TEXT("CutAlt.png") : TEXT("CutMixed.png")),true,false);
			}, 1.8f));
			ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Click]{Click(TEXT("StudioCancel"));}, .8f));
		}
	}
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Click]{
		// In the short run the studio remains open on Victor.
		if (!FParse::Param(FCommandLine::Get(), TEXT("StudioShots")))
		{
			Click(TEXT("StudioClothes"));
			Click(TEXT("StyleShirt2"));
			Click(TEXT("StudioFace"));
			Click(TEXT("StudioRight"));
		}
	}, .6f));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([]{
		if (!FParse::Param(FCommandLine::Get(), TEXT("StudioShots")))
			FScreenshotRequest::RequestScreenshot(TEXT("SkinSweat.png"),true,false);
	}, 1.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Click]{
		if (!FParse::Param(FCommandLine::Get(), TEXT("StudioShots"))) Click(TEXT("StudioCancel"));
	}, .6f));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([]{
		FScreenshotRequest::RequestScreenshot(TEXT("SkinSelector.png"),true,false);
	}, .5f));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Menu]{Menu->MenuTeardown();}, .6f));
	return true;
}

// Run on a loopback listen server and client using -BlasterTestProfile -StudioNetwork.
// The host acknowledges the client selection with a style-only change.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlasterStyleNetworkTest, "Blaster.Skins.Network",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FBlasterStyleNetworkTest::RunTest(const FString& Parameters)
{
	if (!FParse::Param(FCommandLine::Get(), TEXT("StudioNetwork")) ||
		!FParse::Param(FCommandLine::Get(), TEXT("BlasterTestProfile")))
	{
		AddInfo(TEXT("Requires two lobby processes with -BlasterTestProfile -StudioNetwork."));
		return true;
	}

	const double End = FPlatformTime::Seconds() + 100.;
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, End, Sent = false]() mutable
	{
		if (FPlatformTime::Seconds() > End)
		{
			AddError(TEXT("Timed out waiting for the peer appearance"));
			return true;
		}
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		if (!World || World->GetNetMode() == NM_Standalone) return false;
		const bool Host = World->GetNetMode() == NM_ListenServer;
		auto* PC = World->GetFirstPlayerController();
		auto* Local = PC ? Cast<ABlasterCharacter>(PC->GetPawn()) : nullptr;
		if (!Local || !Local->IsLocallyControlled()) return false;
		FBlasterStyle Look;
		Look.Glasses = Host ? 2 : 3;
		Look.Top = Host ? 5 : 6;
		Look.Shirt = Host ? 6 : 8;
		Look.Pants = Host ? 2 : 4;
		Look.Footwear = Host ? 3 : 7;
		Look.Haircut = Host ? 8 : 20;
		Look.Hat = Host ? 3 : 1;
		if (!Sent)
		{
			Local->ServerSelectSkin(Host ? TEXT("Victor") : TEXT("Ada"), Look);
			Sent = true;
			return false;
		}
		// During initial loads a client can spend several seconds building the
		// remote materials. Do not disconnect until it acknowledges the new tint.
		const bool bAwaitingAck = Host && Local->GetSkinStyle().Top == 8;
		if (!bAwaitingAck && Local->GetSkinStyle().Top != Look.Top) return false;
		for (TActorIterator<ABlasterCharacter> It(World); It; ++It)
		{
			if (*It == Local || It->GetSkinId() != (Host ? TEXT("Ada") : TEXT("Victor"))) continue;
			if (bAwaitingAck) return It->GetSkinStyle().Top == 7;
			if (It->GetSkinStyle().Top != (Host ? 6 : 8) || It->GetSkinStyle().Glasses != (Host ? 3 : 2)) continue;
			TestEqual(TEXT("Peer shirt"), It->GetSkinStyle().Shirt, uint8(Host ? 8 : 6));
			TestEqual(TEXT("Peer haircut"), It->GetSkinStyle().Haircut, uint8(Host ? 20 : 8));
			TestEqual(TEXT("Peer pants"), It->GetSkinStyle().Pants, uint8(Host ? 4 : 2));
			TestEqual(TEXT("Peer shoes"), It->GetSkinStyle().Footwear, uint8(Host ? 7 : 3));
			auto* Hat = FindObject<UStaticMeshComponent>(*It, TEXT("SkinHat"));
			TestTrue(TEXT("Peer hat applied"), Hat && Hat->GetStaticMesh());
			auto* Frames = FindObject<UStaticMeshComponent>(*It, TEXT("SkinGlasses"));
			TestTrue(TEXT("Peer glasses applied"), Frames && Frames->GetStaticMesh());
			if (Host)
			{
				Look.Top = 8;
				Local->ServerSelectSkin(TEXT("Victor"), Look);
				return false;
			}
			Look.Top = 7;
			Local->ServerSelectSkin(TEXT("Ada"), Look);
			return true;
		}
		return false;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([]{}, 2.f));
	return true;
}

#endif
