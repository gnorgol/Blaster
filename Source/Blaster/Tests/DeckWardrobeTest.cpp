#include "CoreMinimal.h"
#if WITH_DEV_AUTOMATION_TESTS

#include "Blaster/GameMode/CommandDeck.h"
#include "Blaster/GameMode/WardrobePanel.h"
#include "Blaster/Character/BlasterCharacter.h"
#include "Blaster/HUD/MenuInGame.h"
#include "Blaster/HUD/SaveGraphicsSetting.h"
#include "Components/Button.h"
#include "Internationalization/Culture.h"
#include "Components/ComboBoxString.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/WidgetComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/SkeletalMeshComponent.h"
#include "EngineUtils.h"
#include "GroomComponent.h"
#include "GroomBindingAsset.h"
#include "GroomAsset.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "InputKeyEventArgs.h"
#include "Tests/AutomationCommon.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlasterHairQualityTest, "Blaster.Skins.HairQuality",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FBlasterHairQualityTest::RunTest(const FString& Parameters)
{
	if (!FParse::Param(FCommandLine::Get(), TEXT("BlasterTestProfile")) || !FApp::CanEverRender()) return true;
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* PC = World ? World->GetFirstPlayerController() : nullptr;
	auto* Pawn = PC ? Cast<ABlasterCharacter>(PC->GetPawn()) : nullptr;
	if (!TestNotNull(TEXT("Local player"), Pawn)) return false;
	auto* Subsystem = World->GetSubsystem<UBlasterGraphicsSubsystem>();
	const auto Id = Pawn->GetSkinId();
	const auto Style = Pawn->GetSkinStyle();
	Pawn->SetSkin(TEXT("Celeste"));
	auto* Class = LoadClass<UMenuInGame>(nullptr, TEXT("/Game/Blueprints/HUD/WBP_MenuInGame.WBP_MenuInGame_C"));
	auto* Menu = CreateWidget<UMenuInGame>(PC, Class);
	Menu->MenuSetup();
	Menu->GraphicSettingButton->OnClicked.Broadcast();
	auto* Picker = Cast<UComboBoxString>(Menu->GetWidgetFromName(TEXT("HairQualityComboBox")));
	if (TestNotNull(TEXT("Hair quality selector"), Picker))
	{
		const FString Lang = FInternationalization::Get().GetCurrentLanguage()->GetTwoLetterISOLanguageName();
		TestEqual(TEXT("Three hair quality options"), Picker->GetOptionCount(), 3);
		if (Lang == TEXT("en")) TestEqual(TEXT("Balanced in English"), Picker->GetOptionAtIndex(1), FString(TEXT("Balanced")));
		if (Lang == TEXT("fr")) TestEqual(TEXT("Balanced in French"), Picker->GetOptionAtIndex(1), FString(TEXT("Équilibré")));
		UE_LOG(LogTemp, Display, TEXT("Hair options %s: %s / %s / %s"), *Lang, *Picker->GetOptionAtIndex(0), *Picker->GetOptionAtIndex(1), *Picker->GetOptionAtIndex(2));
		for (int32 I : {0, 2, 1})
		{
			Picker->SetSelectedIndex(I);
			TestEqual(TEXT("Updates world"), int32(Subsystem->GetHairQuality()), I);
			TestEqual(TEXT("Saved preset"), int32(USaveGraphicsSetting::Load()->HairQuality), I);
			auto* Sync = Pawn->FindComponentByClass<ULODSyncComponent>();
			const auto* Hair = Sync->CustomLODMapping.Find("Hair");
			const TArray<int32> Expected = I == 0 ? TArray<int32>{3,5,7} : I == 2 ? TArray<int32>{0,1,3} : TArray<int32>{0,3,5};
			TestTrue(TEXT("Live hair detail"), Hair && Hair->Mapping == Expected);
		}
	}
	Pawn->SetSkin(Id,Style);
	if (FParse::Param(FCommandLine::Get(),TEXT("StudioShots")))
	{
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([]{
			FScreenshotRequest::RequestScreenshot(TEXT("HairGraphics.png"),true,false);
		},1.f));
	}
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Menu]{Menu->MenuTeardown();}, .6f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlasterStudioTest, "Blaster.Skins.Studio",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FBlasterStudioTest::RunTest(const FString& Parameters)
{
	if (!FParse::Param(FCommandLine::Get(), TEXT("BlasterTestProfile")))
	{
		AddInfo(TEXT("Use -BlasterTestProfile in CommandDeck to exercise the wardrobe without changing the user profile."));
		return true;
	}
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* PC = World ? World->GetFirstPlayerController() : nullptr;
	auto* Pawn = PC ? Cast<ABlasterCharacter>(PC->GetPawn()) : nullptr;
	if (!TestNotNull(TEXT("Local lobby pawn"), Pawn)) return false;
	TActorIterator<ACommandDeck> It(World);
	if (!TestTrue(TEXT("Run in CommandDeck"), !!It)) return false;
	auto* Deck = *It;
	auto* MenuClass = LoadClass<UMenuInGame>(nullptr, TEXT("/Game/Blueprints/HUD/WBP_MenuInGame.WBP_MenuInGame_C"));
	if (!TestNotNull(TEXT("Pause menu class"), MenuClass)) return false;
	auto* Menu = CreateWidget<UMenuInGame>(PC, MenuClass);
	Menu->MenuSetup();
	TestNull(TEXT("No selector on pause"), Menu->GetWidgetFromName(TEXT("SkinNext")));
	TestNull(TEXT("No wardrobe button on pause"), Menu->GetWidgetFromName(TEXT("EditSkin")));
	Menu->MenuTeardown();
	const bool Owned = Pawn->CanCustomize();
	if (FParse::Param(FCommandLine::Get(),TEXT("NoWardrobeDLC"))) TestFalse(TEXT("Locked profile"), Owned);
	auto After = [](float Delay, TFunction<void()> Callback)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand(MoveTemp(Callback), Delay));
	};
	auto Tap = [PC, After](FKey Key)
	{
		for (bool Down : {true,false})
		{
			After(.13f, [=]()
			{
				auto Device = IPlatformInputDeviceMapper::Get().GetDefaultInputDevice();
				PC->InputKey(FInputKeyEventArgs(nullptr, Device, Key, Down ? IE_Pressed : IE_Released,
					Down ? 1.f : 0.f, Key.IsGamepadKey(), FPlatformTime::Cycles64()));
			});
		}
	};
	auto Shot = [=](FString Label)
	{
		if (FParse::Param(FCommandLine::Get(),TEXT("StudioShots")))
			After(.9f,[Label](){ FScreenshotRequest::RequestScreenshot(Label + TEXT(".png"),false,false); });
	};
	FBlasterStyle Saved;
	Saved.Top = 3;
	const auto* Catalog = UBlasterSkinCatalog::LoadCatalog();
	for (const auto& Skin : Catalog->Skins) UBlasterSkinSave::Write(Skin.SkinId,Saved);
	UBlasterSkinSave::Write("Victor",Saved);
	Pawn->ServerSelectSkin("Victor",Saved);
	TestEqual(TEXT("Server checks saved style"), int32(Pawn->GetSkinStyle().Top), Owned ? 3 : 0);
	Pawn->SetActorLocation(FVector(204,-610,102));
	PC->SetControlRotation(FRotator(0,-90,0));
	Shot(TEXT("WardrobeDoor"));
	After(.5f,[=,this]()
	{
		FHitResult Hit;
		Pawn->SetActorLocation(FVector(204,-1320,104),true,&Hit);
		TestFalse(TEXT("Open access from bridge"),Hit.bBlockingHit);
		Pawn->SetActorLocation(FVector(84,-1560,120),true,&Hit);
		TestFalse(TEXT("Can reach centre of platform"),Hit.bBlockingHit);
	});
	Shot(TEXT("WardrobeRoom"));
	Tap(EKeys::E);
	After(.25f,[=,this]()
	{
		TestTrue(TEXT("Mannequin spawned"),Deck->Mannequin.IsValid());
		TestTrue(TEXT("Camera active"),Deck->FittingCamera.IsValid() && PC->GetViewTarget() == Deck->FittingCamera.Get());
	});
	Shot(TEXT("WardrobeLook"));
	if (FParse::Param(FCommandLine::Get(),TEXT("GroomShots")))
	{
		for (const auto& Skin : Catalog->Skins)
		{
			const FName Id = Skin.SkinId;
			After(.2f,[=](){
				Deck->SelectStyleRow(0);
				Deck->ChangeLook(Catalog->FindIndex(Id)-Deck->SkinIndex);
				Deck->bPortrait = true;
				Deck->PreviewYaw = 0.f;
				Deck->ShowLook(false);
			});
			After(.9f,[=,this](){
				auto* Model = Deck->Mannequin.Get();
				if (!TestNotNull(TEXT("Hair preview"), Model)) return;
				for (auto* Part : TInlineComponentArray<UGroomComponent*>(Model))
				{
					if (Part->GetFName() != TEXT("Hair") || !Part->GroomAsset) continue;
					const int32 Level = Part->GetForcedLOD();
					UE_LOG(LogTemp, Display, TEXT("PreviewHair %s level %d simulated %d"), *Id.ToString(), Level, Part->GroomAsset->IsSimulationEnable(0,0));
					TestEqual(Id.ToString() + TEXT(" close-up LOD"), Level, 0);
				}
			});
			Shot(TEXT("HairFront") + Id.ToString());
			After(.1f,[=](){ Deck->PreviewYaw = 95.f; });
			Shot(TEXT("HairSide") + Id.ToString());
			if (Id == TEXT("Celeste") || Id == TEXT("Tuya") || Id == TEXT("Ettore"))
			{
				auto* Graphics = World->GetSubsystem<UBlasterGraphicsSubsystem>();
				for (auto Quality : {EBlasterHairQuality::Performance, EBlasterHairQuality::Ultra})
				{
					After(.1f,[=](){ Graphics->SetHairQuality(Quality); });
					Shot((Quality == EBlasterHairQuality::Ultra ? TEXT("Ultra") : TEXT("Perf")) + Id.ToString());
				}
				After(.1f,[=](){ Graphics->SetHairQuality(EBlasterHairQuality::Balanced); });
			}
			After(.1f,[=](){ Deck->PreviewYaw = 0.f; });
		}
		After(.2f,[=](){
			Deck->ChangeLook(Catalog->FindIndex("Victor")-Deck->SkinIndex);
			Deck->bPortrait = false;
			Deck->ShowLook(false);
		});
	}
	if (Owned && FParse::Param(FCommandLine::Get(),TEXT("FacialShots")))
	{
		for (const auto& Skin : Catalog->Skins)
		{
			const FName Id = Skin.SkinId;
			After(.15f,[=]()
			{
				Deck->SelectStyleRow(0);
				Deck->ChangeLook(Catalog->FindIndex(Id)-Deck->SkinIndex);
			});
			After(.3f,[=](){ Deck->SelectStyleRow(11); });
			for (int32 Choice : {1,2,3,0})
			{
				Tap(EKeys::Right);
				Shot(FString::Printf(TEXT("FaceHair%s%d"),*Id.ToString(),Choice));
				After(.15f,[=,this]()
				{
					auto* Model = Deck->Mannequin.Get();
					if (!TestNotNull(TEXT("Facial model"),Model)) return;
					TestEqual(TEXT("Facial selection"),int32(Model->GetSkinStyle().Shave),Choice);
					const auto& Profile = Catalog->Skins[Catalog->FindIndex(Id)];
					const auto* Face = Profile.Meshes.Find(TEXT("Face"));
					int32 Checked = 0;
					for (auto* Part : TInlineComponentArray<UGroomComponent*>(Model))
					{
						const FName Key = Part->GetFName();
						if (Key != "Beard" && Key != "Mustache") continue;
						++Checked;
						const FString Case = Id.ToString() + TEXT(" ") + Key.ToString();
						const auto* Original = Profile.Grooms.Find(Key);
						if (!Choice)
						{
							TestTrue(Case + TEXT(" original restored"),Original && Original->Groom == Part->GroomAsset &&
								Original->Binding == Part->BindingAsset && Part->IsVisible() == bool(Original->Groom));
							continue;
						}
						const bool Visible = Choice == (Key == "Mustache" ? 1 : 2);
						TestEqual(Case + TEXT(" visibility"),Part->IsVisible(),Visible);
						if (!Visible) continue;
						auto* Fit = Part->BindingAsset.Get();
						TestTrue(Case + TEXT(" matched to face"),Face && Fit && Fit->GetTargetSkeletalMesh() == Face->Mesh &&
							Fit->GetGroom() && Fit->GetGroom() == Part->GroomAsset && Fit->GetName().EndsWith(TEXT("_S_Full")));
					}
					TestEqual(TEXT("Both facial components"),Checked,2);
				});
			}
		}
		After(.15f,[=]()
		{
			Deck->SelectStyleRow(0);
			Deck->ChangeLook(Catalog->FindIndex("Victor")-Deck->SkinIndex);
			Deck->SelectStyleRow(1);
			Deck->SelectStyleRow(0);
		});
	}
	if (Owned && FParse::Param(FCommandLine::Get(),TEXT("IrisShots")))
	{
		for (FName Id : {FName("Myles"), FName("Victor"), FName("Ada"), FName("Walter"), FName("Ettore"), FName("Celeste")})
		{
			After(.15f,[=]()
			{
				Deck->SelectStyleRow(0);
				Deck->ChangeLook(Catalog->FindIndex(Id)-Deck->SkinIndex);
			});
			After(.35f,[=](){ Deck->SelectStyleRow(9); });
			for (int32 I=0; I<6; ++I)
			{
				if (I) Tap(EKeys::Right);
				if (Id=="Myles" || Id=="Victor" || I==4)
					Shot(FString::Printf(TEXT("Iris%s%d"),*Id.ToString(),I));
				After(.1f,[=,this]()
				{
					TestEqual(TEXT("Iris preview choice"),int32(Deck->Draft.Eyes),I);
					TestTrue(TEXT("Detail camera"), Deck->bPortrait);
					auto* Model = Deck->Mannequin.Get();
					if (!TestNotNull(TEXT("Iris model"), Model)) return;
					TestEqual(TEXT("Iris model identity"),Model->GetSkinId(),Id);
					if (I != 4) return;
					int32 BlueEyes = 0;
					for (auto* Part : TInlineComponentArray<USkeletalMeshComponent*>(Model))
					{
						if (Part->GetFName() != TEXT("Face")) continue;
						for (int32 Slot = 0; Slot < Part->GetNumMaterials(); ++Slot)
						{
							auto* Mat = Cast<UMaterialInstanceDynamic>(Part->GetMaterial(Slot));
							if (!Mat) continue;
							FLinearColor Tint;
							float Brightness = 0.f, Hue = 0.f;
							if (Mat->GetVectorParameterValue(FName("BlasterIrisTint"),Tint))
							{
								if (Tint.A == 1.f && Tint.B > Tint.G && Tint.G > Tint.R) ++BlueEyes;
							}
							else if (Mat->GetScalarParameterValue(FName("IrisColor1U"),Hue) && Hue < .25f &&
								Mat->GetScalarParameterValue(FName("IrisBrightness"),Brightness) && Brightness > 1.f)
							{
								++BlueEyes;
							}
						}
					}
					TestTrue(Id.ToString() + TEXT(" has blue on both eyes"), BlueEyes >= 2);
				});
			}
			Tap(EKeys::Right);
			After(.1f,[=,this]()
			{
				TestEqual(TEXT("Restore authored eyes"), int32(Deck->Draft.Eyes), 0);
			});
		}
		After(.15f,[=]()
		{
			Deck->SelectStyleRow(0);
			Deck->ChangeLook(Catalog->FindIndex("Victor")-Deck->SkinIndex);
			Deck->SelectStyleRow(1);
			Deck->SelectStyleRow(0);
		});
	}
	auto CheckPicking = [=,this]()
	{
		if (!FApp::CanEverRender() || !Deck->FittingDisplay) return;
		for (FVector2D Local : {FVector2D(1020,60), FVector2D(80,970), FVector2D(800,970)})
		{
			const FVector Hit = Deck->FittingDisplay->GetComponentTransform().TransformPosition(FVector(0,540-Local.X,520-Local.Y));
			FVector2D Pixel;
			TestTrue(TEXT("Panel within viewport"),PC->ProjectWorldLocationToScreen(Hit,Pixel));
			int32 W=0, H=0;
			PC->GetViewportSize(W,H);
			TestTrue(TEXT("Button visible"),Pixel.X >= 0 && Pixel.X < W && Pixel.Y >= 0 && Pixel.Y < H);
			TestTrue(TEXT("Pointer matches rendered button"),Deck->PanelPoint(Pixel).Equals(Local,1.));
		}
	};
	After(.2f,[=,this]()
	{
		CheckPicking();
		if (auto* Camera = Deck->FittingCamera.Get())
			TestFalse(TEXT("No forced aspect ratio"),Camera->GetCameraComponent()->bConstrainAspectRatio != 0);
		if (!FApp::CanEverRender() || !TestTrue(TEXT("Console rendered"),Deck->Panel.IsValid())) return;
		using B = SWardrobePanel::EButton;
		if (!Owned)
		{
			const auto& Panel = *Deck->Panel;
			TestTrue(TEXT("No duplicate selector"), Panel.Pick({700,60}).Button == B::None);
			TestTrue(TEXT("Store button matches configuration"), Panel.Pick({540,747}).Button ==
				(ABlasterCharacter::WardrobeDlcAppId() > 0 ? B::Store : B::None));
			const int32 Original = Deck->SkinIndex;
			constexpr int32 PageSize = SWardrobePanel::PageSize;
			const int32 First = Original / PageSize * PageSize;
			const int32 Step = Catalog->Skins.Num() > PageSize ? 82 : 100;
			for (int32 I=0; I<PageSize && Catalog->Skins.IsValidIndex(First+I); ++I)
			{
				const auto Hit = Panel.Pick({276.+528*(I%2),155.+Step*(I/2)});
				TestTrue(TEXT("Grid selects the expected character"), Hit.Button == B::Skin && Hit.Index == First+I);
			}
			if (Catalog->Skins.Num() == 8)
			{
				Deck->ClickPanel({804.,465.});
				TestEqual(TEXT("Last skin directly accessible"), Deck->SkinIndex, 7);
				Deck->ChangeLook(Original-Deck->SkinIndex);
			}
			TArray<FString> Extra;
			for (int32 I=0; I<10; ++I) Extra.Add(FString::FromInt(I));
			auto Paged = SNew(SWardrobePanel);
			Paged->Refresh({}, {}, Extra, {}, 0, 0, false, false, false, false, true);
			TestEqual(TEXT("Next page"), Paged->Pick({960,480}).Index, 8);
			Paged->Refresh({}, {}, Extra, {}, 8, 0, false, false, false, false, true);
			TestEqual(TEXT("Last partial page"), Paged->Pick({804,155}).Index, 9);
			TestEqual(TEXT("Previous page"), Paged->Pick({120,480}).Index, 0);
			if (First+1 < Catalog->Skins.Num())
			{
				Deck->ClickPanel({Original == First ? 804. : 276.,177.});
				TestTrue(TEXT("Grid changes the preview"), Deck->SkinIndex != Original);
				Deck->ChangeLook(Original-Deck->SkinIndex);
			}
			return;
		}
		TestTrue(TEXT("DLC keeps the character selector"), Deck->Panel->Pick({1020,60}).Button == B::Next);
		Deck->ClickPanel({1020,60});
		TestTrue(TEXT("Click cycles character"),Deck->Mannequin.IsValid() && Deck->Mannequin->GetSkinId() != "Victor");
		Deck->ClickPanel({473,60});
		Deck->ClickPanel({774,155});
		TestTrue(TEXT("Face tab"), Deck->StyleRow == 7 && Deck->bPortrait);
		Deck->ClickPanel({250,155});
		Deck->ClickPanel({1020,250});
		TestEqual(TEXT("Click shirt"),int32(Deck->Draft.Shirt),1);
		Deck->ClickPanel({470,250});
		Deck->SelectStyleRow(0);
	});
	if (FApp::CanEverRender() && !FParse::Param(FCommandLine::Get(),TEXT("QuickPanel")))
	{
		for (int32 I=0; I<Catalog->Skins.Num(); ++I)
		{
			Tap(EKeys::Right);
			Shot(FString::Printf(TEXT("DeckFit%d"),I));
			After(.25f,[=,this]()
			{
				if (auto* Dummy = Deck->Mannequin.Get())
				{
					const double Left = Dummy->GetMesh()->GetSocketLocation(TEXT("foot_l")).Z;
					const double Right = Dummy->GetMesh()->GetSocketLocation(TEXT("foot_r")).Z;
					UE_LOG(LogTemp,Display,TEXT("Fitting %s feet %.2f %.2f"),*Dummy->GetSkinId().ToString(),Left,Right);
					TestTrue(TEXT("Both feet planted"), FMath::Min(Left, Right) >= 24 && FMath::Max(Left, Right) < 30 && FMath::Abs(Left - Right) < 5);
				}
			});
			Tap(EKeys::R);
			Shot(FString::Printf(TEXT("DeckPortrait%d"),I));
			After(.2f,[=,this]()
			{
				if (!Deck->Mannequin.IsValid() || !Deck->FittingCamera.IsValid()) return;
				const double Head = Deck->Mannequin->GetMesh()->GetSocketLocation(TEXT("head")).Z;
				TestTrue(TEXT("Portrait aligned to head"), FMath::Abs(Head-Deck->FittingCamera->GetActorLocation().Z) < 14.);
			});
			Tap(EKeys::R);
		}
	}
	Tap(EKeys::Gamepad_DPad_Right);
	After(.25f,[=,this]()
	{
		TestTrue(TEXT("Character selection is free"),Deck->Mannequin.IsValid() && Deck->Mannequin->GetSkinId() != "Victor");
		TestEqual(TEXT("Private preview"),Pawn->GetSkinId(),FName("Victor"));
	});
	Tap(EKeys::Gamepad_FaceButton_Right);
	After(.2f,[=,this]()
	{
		TestFalse(TEXT("Cancelled"),Deck->Mannequin.IsValid());
		TestFalse(TEXT("Cursor released"),PC->ShouldShowMouseCursor());
		TestEqual(TEXT("Cancel preserves selection"),UBlasterSkinSave::Read(),FName("Victor"));
		TestTrue(TEXT("Player controls restored"),PC->GetViewTarget()==Pawn && !PC->IsMoveInputIgnored() && !PC->IsLookInputIgnored());
	});
	Tap(EKeys::Gamepad_FaceButton_Left);
	Tap(EKeys::Gamepad_DPad_Down);
	Tap(EKeys::Right);
	After(.25f,[=,this]()
	{
		TestEqual(TEXT("Style row access"),Deck->StyleRow,Owned ? 1 : 0);
		TestEqual(TEXT("Shirt preview"),int32(Deck->Draft.Shirt),Owned ? 1 : 0);
	});
	if (Owned)
	{
		Tap(EKeys::Up);
		Tap(EKeys::Right);
		Tap(EKeys::Left);
		After(.2f,[=,this]()
		{
			TestEqual(TEXT("Draft restored when returning to Victor"), int32(Deck->Draft.Shirt), 1);
		});
		Tap(EKeys::Tab);
		After(.3f,[=,this]()
		{
			TestTrue(TEXT("Hair opens portrait view"), Deck->bPortrait);
			CheckPicking();
		});
		Shot(TEXT("WardrobeHair"));
		Tap(EKeys::Gamepad_DPad_Up);
		After(.2f,[=,this](){ TestTrue(TEXT("Keep the face tab"),Deck->StyleRow == 0 && Deck->bFaceTab); });
		Tap(EKeys::Tab);
		After(.3f,[=,this]()
		{
			TestFalse(TEXT("Clothes restore full length"), Deck->bPortrait);
		});
	}
	if (Owned)
	{
		Tap(EKeys::Gamepad_RightShoulder);
		After(.2f,[=,this](){ TestTrue(TEXT("RB opens face"),Deck->bFaceTab && Deck->bPortrait); });
		Shot(TEXT("WardrobePad"));
		Tap(EKeys::Gamepad_LeftShoulder);
	}
	Tap(EKeys::Gamepad_FaceButton_Top);
	After(.35f,[=,this]()
	{
		if (Deck->Mannequin.IsValid() && Deck->FittingCamera.IsValid() && FApp::CanEverRender())
		{
			const double Head = Deck->Mannequin->GetMesh()->GetSocketLocation(TEXT("head")).Z;
			TestTrue(TEXT("Face in frame"), FMath::Abs(Head-Deck->FittingCamera->GetActorLocation().Z) < 14.);
		}
	});
	Shot(TEXT("WardrobeZoom"));
	Tap(EKeys::C);
	Shot(TEXT("WardrobeFace"));
	Tap(EKeys::Gamepad_FaceButton_Bottom);
	After(.4f,[=,this]()
	{
		TestFalse(TEXT("Session closed"),Deck->FittingCamera.IsValid());
		TestEqual(TEXT("Skin committed"),Pawn->GetSkinId(),UBlasterSkinSave::Read());
		TestEqual(TEXT("Old paid colors preserved"),int32(UBlasterSkinSave::ReadStyle(Pawn->GetSkinId()).Top),3);
		TestEqual(TEXT("Shirt committed only with DLC"),int32(Pawn->GetSkinStyle().Shirt),Owned ? 1 : 0);
		TestTrue(TEXT("Profile choice"),(Pawn->GetSkinId()=="Victor")==Owned);
	});
	Tap(EKeys::Enter);
	After(.25f,[=,this]()
	{
		TestTrue(TEXT("Enter opens fitting without chat or immediate confirmation"), Deck->IsFitting(PC));
	});
	Tap(EKeys::Enter);
	After(.25f,[=,this]()
	{
		TestTrue(TEXT("Enter commits without opening chat"), PC->GetViewTarget() == Pawn && !PC->ShouldShowMouseCursor());
	});
	return true;
}
#endif
