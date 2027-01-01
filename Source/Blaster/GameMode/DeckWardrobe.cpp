#include "CommandDeck.h"
#include "WardrobePanel.h"
#include "Blaster/Character/BlasterCharacter.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/LODSyncComponent.h"
#include "Components/WidgetComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EngineUtils.h"
#include "Engine/TextRenderActor.h"
#include "Components/TextRenderComponent.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Text/STextBlock.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"

#define LOCTEXT_NAMESPACE "BlasterWardrobe"

namespace Wardrobe
{
	using S = FBlasterStyle;
	struct FRow
	{
		FText Title;
		S::FField Field;
		TArray<FText> Names;
	};
	const TArray<FText> Colors = {LOCTEXT("Original", "Original"),
		LOCTEXT("Charcoal", "Charcoal"),
		LOCTEXT("Slate", "Slate"),
		LOCTEXT("Ecru", "Ecru"),
		LOCTEXT("Sand", "Sand"),
		LOCTEXT("Olive", "Olive"),
		LOCTEXT("Teal", "Teal"),
		LOCTEXT("Wine", "Burgundy"),
		LOCTEXT("Clay", "Terracotta")};
	const FRow Rows[] = {
		{LOCTEXT("Character", "Character"), nullptr, {}},
		{LOCTEXT("Shirt", "Top"), &S::Shirt, {LOCTEXT("Original", "Original"),
			LOCTEXT("Tee", "T-shirt"),
			LOCTEXT("Sweatshirt", "Sweatshirt"),
			LOCTEXT("Tech", "Tech"),
			LOCTEXT("Hoodie", "Hoodie"),
			LOCTEXT("Loose", "Oversized"),
			LOCTEXT("Parka", "Parka"),
			LOCTEXT("Bomber", "Bomber"),
			LOCTEXT("Relaxed", "Relaxed")}},
		{LOCTEXT("TopColor", "Top color"), &S::Top, Colors},
		{LOCTEXT("Pants", "Bottoms"), &S::Pants, {LOCTEXT("Original", "Original"),
			LOCTEXT("Chinos", "Chinos"),
			LOCTEXT("Jeans", "Jeans"),
			LOCTEXT("Tech", "Tech"),
			LOCTEXT("Shorts", "Shorts"),
			FText::GetEmpty(),
			LOCTEXT("Cargo", "Cargo"),
			LOCTEXT("Formal", "Dress pants"),
			LOCTEXT("Relaxed", "Relaxed")}},
		{LOCTEXT("BottomColor", "Bottoms color"), &S::Bottom, Colors},
		{LOCTEXT("Footwear", "Shoes"), &S::Footwear, {LOCTEXT("Original", "Original"),
			LOCTEXT("Running", "Running shoes"),
			LOCTEXT("Loafers", "Loafers"),
			LOCTEXT("Tech", "Tech"),
			LOCTEXT("Street", "Street"),
			FText::GetEmpty(),
			LOCTEXT("Boots", "Boots"),
			LOCTEXT("Sneakers", "Sneakers"),
			LOCTEXT("Mules", "Mules")}},
		{LOCTEXT("ShoeColor", "Shoe color"), &S::Shoes, Colors},
		{LOCTEXT("Haircut", "Hairstyle"), &S::Haircut, {LOCTEXT("Original", "Original"),
			LOCTEXT("Slick", "Slicked back"),
			LOCTEXT("Curly", "Curly fade"),
			LOCTEXT("Braids", "Cornrows"),
			LOCTEXT("Ponytail", "Low ponytail"),
			LOCTEXT("Bob", "Tousled bob"),
			LOCTEXT("Bun", "Braided bun"),
			LOCTEXT("Buzz", "Buzz cut"),
			LOCTEXT("Waves", "Waves"),
			LOCTEXT("Afro", "Afro fade"),
			LOCTEXT("Pixie", "Pixie"),
			LOCTEXT("Wavy", "Wavy bob"),
			LOCTEXT("Messy", "Tousled"),
			LOCTEXT("Mohawk", "Faux hawk"),
			LOCTEXT("Short", "Short"),
			LOCTEXT("Quiff", "Quiff"),
			LOCTEXT("Pulled", "Pulled back"),
			LOCTEXT("Bangs", "Bangs"),
			LOCTEXT("Buns", "Double buns"),
			LOCTEXT("Receding", "Receding"),
			LOCTEXT("Coils", "Coils")}},
		{LOCTEXT("HairColor", "Hair color"), &S::Hair, {LOCTEXT("Original", "Original"),
			LOCTEXT("Black", "Black"),
			LOCTEXT("Brown", "Brown"),
			LOCTEXT("Chestnut", "Chestnut"),
			LOCTEXT("Copper", "Copper"),
			LOCTEXT("Blond", "Blond"),
			LOCTEXT("Silver", "Silver"),
			LOCTEXT("Shaved", "Shaved")}},
		{LOCTEXT("Eyes", "Eyes"), &S::Eyes, {LOCTEXT("Original", "Original"),
			LOCTEXT("Brown", "Brown"),
			LOCTEXT("Hazel", "Hazel"),
			LOCTEXT("Green", "Green"),
			LOCTEXT("Blue", "Blue"),
			LOCTEXT("Grey", "Gray")}},
		{LOCTEXT("Glasses", "Glasses"), &S::Glasses, {LOCTEXT("None", "None"),
			LOCTEXT("Square", "Square"),
			LOCTEXT("Round", "Round"),
			LOCTEXT("Azure", "Azure")}},
		{LOCTEXT("Facial", "Facial hair"), &S::Shave, {LOCTEXT("Original", "Original"),
			LOCTEXT("Mustache", "Mustache"),
			LOCTEXT("Beard", "Beard"),
			LOCTEXT("Shaved", "Shaved")}},
		{LOCTEXT("Hat", "Headwear"), &S::Hat, {LOCTEXT("None", "None"),
			LOCTEXT("Cap", "Cap"),
			LOCTEXT("Backwards", "Backwards cap"),
			LOCTEXT("Beanie", "Beanie")}},
		{LOCTEXT("HatColor", "Headwear color"), &S::HatColor, Colors},
	};
	constexpr int32 Count = UE_ARRAY_COUNT(Rows);
}

void ACommandDeck::StartFitting(APlayerController* PC)
{
	auto* Player = Cast<ABlasterCharacter>(PC->GetPawn());
	WardrobeCatalog = UBlasterSkinCatalog::LoadCatalog();
	const auto* Catalog = WardrobeCatalog.Get();
	if (!Player || !Catalog || Catalog->Skins.IsEmpty() || FittingCamera.IsValid()) return;

	// Spawn a non-replicating stand-in. Never move or reskin the real pawn during a fitting.
	const FTransform Pose(FRotator(0,74,0), FVector(84,-1560,110));
	auto* Model = GetWorld()->SpawnActorDeferred<ABlasterCharacter>(Player->GetClass(), Pose, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Model) return;
	Model->SetReplicates(false);
	Model->SetActorEnableCollision(false);
	Model->AutoPossessAI = EAutoPossessAI::Disabled;
	Model->FinishSpawning(Pose);
	Model->GetCharacterMovement()->DisableMovement();
	Model->SetActorTickEnabled(false);
	// The locomotion graph traces the world for foot IK. The hidden visitor can be
	// standing on this exact spot, so play the same idle without the ground traces.
	if (FittingIdle) Model->GetMesh()->PlayAnimation(FittingIdle, true);
	Model->Tags.Remove("Player");
	for (auto* Widget : TInlineComponentArray<UWidgetComponent*>(Model)) Widget->SetVisibility(false);

	auto* Camera = GetWorld()->SpawnActor<ACameraActor>(FVector(204,-1150,116), FRotator(0,-90,0));
	if (!Camera) { Model->Destroy(); return; }
	auto* Lens = Camera->GetCameraComponent();
	Lens->SetConstraintAspectRatio(false);
	Lens->bOverrideAspectRatioAxisConstraint = true;
	Lens->SetAspectRatioAxisConstraint(EAspectRatioAxisConstraint::AspectRatio_MaintainXFOV);
	FittingCamera = Camera;
	Mannequin = Model;
	Visitor = Player;
	FittingController = PC;
	UpdateFittingFov();
	bFitSaveError = false;
	bEnterToSave = false;
	bFaceTab = false;
	if (FApp::CanEverRender())
	{
		// Local to the fitting camera. The console remains a physical surface
		// in the room and never captures input from other visitors.
		Camera->SetActorHiddenInGame(false);
		FittingDisplay = NewObject<UWidgetComponent>(Camera);
		FittingDisplay->SetWidgetSpace(EWidgetSpace::World);
		FittingDisplay->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		FittingDisplay->SetCastShadow(false);
		FittingDisplay->SetBlendMode(EWidgetBlendMode::Opaque);
		FittingDisplay->SetBackgroundColor(FLinearColor(.002f,.009f,.024f));
		FittingDisplay->SetDrawSize(FVector2D(SWardrobePanel::Width,SWardrobePanel::Height));
		FittingDisplay->SetManuallyRedraw(true);
		FittingDisplay->SetSlateWidget(SAssignNew(Panel,SWardrobePanel));
		FittingDisplay->RegisterComponent();
	}
	Player->DisableInput(PC);
	SetFittingCursor(PC,!bPad);
	PC->SetIgnoreMoveInput(true);
	PC->SetIgnoreLookInput(true);
	Player->GetCharacterMovement()->StopMovementImmediately();
	PC->SetViewTarget(Camera);
	SkinIndex = FMath::Max(0,Catalog->FindIndex(Player->GetSkinId()));
	bCanStyle = Player->CanCustomize();
	Draft = bCanStyle ? UBlasterSkinSave::ReadStyle(Catalog->Skins[SkinIndex].SkinId) : FBlasterStyle{};
	StyleRow = 0;
	StickHeld = true;
	PreviewYaw = 0;
	bPortrait = false;
	FitMessageUntil = 0;
	ShowLook();
}

void ACommandDeck::ChangeLook(int32 Step)
{
	const auto* Catalog = WardrobeCatalog.Get();
	if (!Mannequin.IsValid() || !Catalog || !Catalog->Skins.IsValidIndex(SkinIndex)) return;
	const auto& Row = Wardrobe::Rows[StyleRow];
	const FName Id = Catalog->Skins[SkinIndex].SkinId;
	if (!StyleRow)
	{
		const int32 N = Catalog->Skins.Num();
		SkinIndex = (SkinIndex + Step + N) % N;
		if (bCanStyle)
		{
			Drafts.Add(Id, Draft);
			const FName Next = Catalog->Skins[SkinIndex].SkinId;
			const FBlasterStyle* Prior = Drafts.Find(Next);
			Draft = Prior ? *Prior : UBlasterSkinSave::ReadStyle(Next);
		}
	}
	else if (!bCanStyle) return;
	else if (Row.Field)
	{
		const int32 N = Row.Names.Num();
		uint8& Value = Draft.*Row.Field;
		const bool Fitted = Row.Field == &FBlasterStyle::Shirt || Row.Field == &FBlasterStyle::Pants ||
			Row.Field == &FBlasterStyle::Footwear || Row.Field == &FBlasterStyle::Haircut;
		do { Value = (Value + Step + N) % N; }
		while (Fitted && !FBlasterStyle::Available(Id, Row.Field, Value));
		if (Row.Field == &FBlasterStyle::Haircut || Row.Field == &FBlasterStyle::Hair) Draft.Hat = 0;
		if (Row.Field == &FBlasterStyle::Haircut && Draft.Hair == 7) Draft.Hair = 0;
	}
	ShowLook();
}

void ACommandDeck::ChangeOutfit(bool Shuffle)
{
	if (!bCanStyle || !Mannequin.IsValid()) return;
	const FName Id = WardrobeCatalog->Skins[SkinIndex].SkinId;
	if (Shuffle)
	{
		Draft.ShuffleOutfit(Id);
		Draft.Top = FMath::RandRange(1,8);
		Draft.Bottom = FMath::RandRange(1,6);
		Draft.Shoes = FMath::RandRange(1,4);
	}
	else Draft = {};
	ShowLook();
}

void ACommandDeck::ShowLook(bool Apply)
{
	auto* Model = Mannequin.Get();
	if (!Model) return;
	const auto* Catalog = WardrobeCatalog.Get();
	if (Apply)
	{
		Model->SetSkin(Catalog->Skins[SkinIndex].SkinId, Draft);
		// Only the local mannequin stays at portrait detail during a fitting.
		if (auto* Sync = Model->FindComponentByClass<ULODSyncComponent>()) Sync->ForcedLOD = 0;
	}
	const double Half = Model->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	// The lobby mesh sits 6 cm lower than the capsule bottom in the raw idle.
	constexpr double PlatformTop = 14.;
	constexpr double IdleOffset = 6.;
	if (Apply) Model->SetActorLocation(FVector(84,-1560,Half + PlatformTop + IdleOffset));
	FrameFitting();
	WardrobeSign();
}

void ACommandDeck::FrameFitting()
{
	// Move the lens, leaving the actor and all groom bindings on the platform.
	const FVector Wide(204,-1150,116);
	FVector Lens = Wide;
	const bool bFocusOnEyes = bPortrait && Wardrobe::Rows[StyleRow].Field == &FBlasterStyle::Eyes;
	// Keep the panel in front of shoulders even when the model turns.
	const double Scale = bFocusOnEyes ? .078 : bPortrait ? .4 : 1.;
	if (bPortrait && Mannequin.IsValid())
	{
		const double Head = Mannequin->GetMesh()->GetSocketLocation(TEXT("head")).Z;
		Lens = bFocusOnEyes ? FVector(100,-1496,FMath::Clamp(Head - 3.,165.,198.))
			: FVector(123,-1422,FMath::Clamp(Head - 9., 159., 191.));
	}
	if (FittingCamera.IsValid()) FittingCamera->SetActorLocation(Lens);
	if (FittingDisplay)
	{
		FittingDisplay->SetWorldTransform(FTransform(FRotator(0,90,0), Lens + FVector(106,-467,0)*Scale, FVector(.201*Scale)));
	}
	// Preserve the apparent size and position of the physical control panel
	// in the close-up. The backing collision never moves.
	for (const auto& Piece : FittingBoard)
	{
		if (auto* Actor = Piece.Key.Get())
		{
			FTransform Pose = Piece.Value;
			if (bPortrait)
			{
				Pose.SetLocation(Lens + (Pose.GetLocation() - Wide) * Scale);
				Pose.SetScale3D(Pose.GetScale3D() * Scale);
			}
			Actor->SetActorTransform(Pose);
		}
	}
}

void ACommandDeck::EndFitting(bool Save)
{
	auto* Player = Visitor.Get();
	auto* PC = FittingController.Get();
	if (Save && Player && PC && Player == PC->GetPawn() && Mannequin.IsValid())
	{
		const FName Id = Mannequin->GetSkinId();
		const bool Owned = bCanStyle && Player->CanCustomize();
		// Changing a free character must not erase a saved premium outfit.
		if (!UBlasterSkinSave::Write(Id, Owned ? Draft : UBlasterSkinSave::ReadStyle(Id)))
		{
			bFitSaveError = true;
			RefreshPanel();
			return;
		}
		Player->ServerSelectSkin(Id, Owned ? Draft : FBlasterStyle{});
		FitMessageUntil = GetWorld()->GetTimeSeconds() + 2.;
	}
	if (PC)
	{
		SetFittingCursor(PC,false);
		if (Player && PC->GetPawn() == Player) Player->EnableInput(PC);
		PC->SetIgnoreMoveInput(false);
		PC->SetIgnoreLookInput(false);
		if (PC->GetViewTarget() == FittingCamera.Get() && PC->GetPawn()) PC->SetViewTarget(PC->GetPawn());
		for (auto Hidden : HiddenVisitors) PC->HiddenActors.Remove(Hidden.Get());
	}
	if (bPortrait) { bPortrait = false; FrameFitting(); }
	if (FittingDisplay) FittingDisplay->DestroyComponent();
	FittingDisplay = nullptr;
	Panel.Reset();
	bFitCursor = false;
	HiddenVisitors.Reset();
	Drafts.Reset();
	if (Mannequin.IsValid()) Mannequin->Destroy();
	if (FittingCamera.IsValid()) FittingCamera->Destroy();
	Mannequin.Reset();
	Visitor.Reset();
	FittingCamera.Reset();
	FittingController.Reset();
	WardrobeCatalog = nullptr;
}

bool ACommandDeck::IsFitting(const APlayerController* PC) const
{
	return PC && FittingController.Get() == PC;
}

bool ACommandDeck::CancelFitting(APlayerController* PC)
{
	if (!IsFitting(PC)) return false;
	EndFitting(false);
	return true;
}

void ACommandDeck::SetFittingCursor(APlayerController* PC, bool Visible)
{
	if (bFitCursor == Visible) return;
	bFitCursor = Visible;
	if (Visible)
	{
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(Mode);
	}
	else PC->SetInputMode(FInputModeGameOnly());
	PC->SetShowMouseCursor(Visible);
}

void ACommandDeck::UpdateFittingFov()
{
	// Fit the same composition into the available viewport. Show more of the
	// cabin horizontally on ultrawide monitors and vertically on narrow windows.
	int32 W=0, H=0;
	FittingController->GetViewportSize(W,H);
	const float Ratio = H > 0 && W > 0 ? float(W)/H : 16.f/9.f;
	const float TanHalf = FMath::Tan(FMath::DegreesToRadians(29.5f)) * FMath::Max(1.f, Ratio/(16.f/9.f));
	FittingCamera->GetCameraComponent()->SetFieldOfView(2.f*FMath::RadiansToDegrees(FMath::Atan(TanHalf)));
}

void ACommandDeck::SelectStyleRow(int32 Row)
{
	if (!bCanStyle && Row) return;
	StyleRow = Row;
	if (Row)
	{
		bFaceTab = Row >= 7;
		bPortrait = bFaceTab;
	}
	FrameFitting();
	RefreshPanel();
}

FVector2D ACommandDeck::PanelPoint(FVector2D Pixel) const
{
	// The panel is parallel to the camera in both views. Project the two
	// corners directly, avoiding the integer pixel rounding of Deproject.
	if (!FittingDisplay || !FittingController.IsValid()) return {-1,-1};
	const FVector2D Size(SWardrobePanel::Width,SWardrobePanel::Height);
	const FVector Corner(0, Size.X*.5, Size.Y*.5);
	const FTransform& Pose = FittingDisplay->GetComponentTransform();
	FVector2D TopLeft, BottomRight;
	if (!FittingController->ProjectWorldLocationToScreen(Pose.TransformPosition(Corner),TopLeft) ||
		!FittingController->ProjectWorldLocationToScreen(Pose.TransformPosition(-Corner),BottomRight) ||
		BottomRight.X <= TopLeft.X || BottomRight.Y <= TopLeft.Y) return {-1,-1};
	return (Pixel-TopLeft)*Size/(BottomRight-TopLeft);
}

void ACommandDeck::ClickPanel(FVector2D LocalPoint)
{
	using B = SWardrobePanel::EButton;
	const auto Hit = Panel->Pick(LocalPoint);
	switch (Hit.Button)
	{
	case B::Save: EndFitting(true); break;
	case B::Cancel: EndFitting(false); break;
	case B::Outfit: SelectStyleRow(1); break;
	case B::Face: SelectStyleRow(7); break;
	case B::Store:
		if (!bCanStyle) ABlasterCharacter::OpenWardrobeStore();
		break;
	case B::Skin:
		SelectStyleRow(0);
		ChangeLook(Hit.Index-SkinIndex);
		break;
	case B::Select: SelectStyleRow(Hit.Index); break;
	case B::Previous:
	case B::Next:
		SelectStyleRow(Hit.Index);
		ChangeLook(Hit.Button == B::Previous ? -1 : 1);
		break;
	case B::TurnLeft:
	case B::TurnRight:
		PreviewYaw = FRotator::NormalizeAxis(PreviewYaw + (Hit.Button == B::TurnLeft ? -30.f : 30.f));
		ShowLook(false);
		break;
	case B::Zoom:
		bPortrait = !bPortrait;
		ShowLook(false);
		break;
	case B::Shuffle:
	case B::Reset:
		ChangeOutfit(Hit.Button == B::Shuffle);
		break;
	default: break;
	}
}

void ACommandDeck::RefreshPanel()
{
	if (!Panel || !Mannequin.IsValid()) return;
	TArray<FString> Labels, Values, Profiles;
	TMap<int32, FLinearColor> Swatches;
	if (bCanStyle)
	{
		Labels.Add(Wardrobe::Rows[0].Title.ToString() + FString::Printf(TEXT("   %d / %d"), SkinIndex+1, WardrobeCatalog->Skins.Num()));
		Values.Add(WardrobeCatalog->Skins[SkinIndex].DisplayName.ToString());
		for (int32 I=1; I<Wardrobe::Count; ++I)
		{
			const auto& Row = Wardrobe::Rows[I];
			Labels.Add(Row.Title.ToString());
			const uint8 Value = Draft.*Row.Field;
			Values.Add(Row.Names[Value].ToString());
			if (Value && Row.Field == &FBlasterStyle::Eyes)
			{
				static const uint32 EyeColors[] = {0, 0x844324, 0xB28A40, 0x41996C, 0x4596E0, 0x99A8B5};
				Swatches.Add(I,FLinearColor::FromSRGBColor(FColor(0xff000000 | EyeColors[Value])));
			}
			if (Value && (Row.Field == &FBlasterStyle::Top || Row.Field == &FBlasterStyle::Bottom ||
				Row.Field == &FBlasterStyle::Shoes || Row.Field == &FBlasterStyle::HatColor))
				Swatches.Add(I,FBlasterStyle::Fabric(Value));
		}
	}
	else
	{
		for (const auto& Skin : WardrobeCatalog->Skins) Profiles.Add(Skin.DisplayName.ToString());
	}
	if (Panel->Refresh(Labels,Values,Profiles,Swatches,SkinIndex,StyleRow,bFaceTab,bPad,bPortrait,bFitSaveError,
		!bCanStyle && ABlasterCharacter::WardrobeDlcAppId() > 0))
	{
		Panel->Invalidate(EInvalidateWidgetReason::Paint);
		FittingDisplay->RequestRenderUpdate();
	}
}

void ACommandDeck::UpdateWardrobe(APlayerController* PC, bool Active, bool Use, int32 Direction)
{
	const FVector P = PC->GetPawn()->GetActorLocation();
	bByWardrobe = P.Y < -935 && P.Y > -1728 && FMath::Abs(P.X - 204.) < 350.;
	if (!FittingController.IsValid())
	{
		if (bByWardrobe && (Use || PC->WasInputKeyJustPressed(EKeys::Enter)) && Active && Instruments.Contains("FitAction")) StartFitting(PC);
		return;
	}
	if (!Active || !bByWardrobe || PC != FittingController.Get() || Visitor.Get() != PC->GetPawn() ||
		!Mannequin.IsValid() || !FittingCamera.IsValid() || PC->GetViewTarget() != FittingCamera.Get())
	{
		EndFitting(false);
		return;
	}
	// Rotate over several simulation steps. Teleporting 30 degrees on each
	// key press prevents longer grooms from following the head naturally.
	const float CurrentYaw = Mannequin->GetActorRotation().Yaw;
	const float Yaw = FMath::FixedTurn(CurrentYaw, 74.f + PreviewYaw, GetWorld()->GetDeltaSeconds() * 180.f);
	if (!FMath::IsNearlyZero(FMath::FindDeltaAngleDegrees(CurrentYaw,Yaw)))
		Mannequin->SetActorRotation(FRotator(0,Yaw,0));

	for (TActorIterator<ABlasterCharacter> It(GetWorld()); It; ++It)
	{
		if (*It != Mannequin.Get() && !PC->HiddenActors.Contains(*It))
		{
			PC->HiddenActors.Add(*It);
			HiddenVisitors.Add(*It);
		}
	}
	UpdateFittingFov();
	auto Key = [PC](FKey K){ return PC->WasInputKeyJustPressed(K); };
	if (Key(EKeys::F) || Key(EKeys::Gamepad_FaceButton_Right) || Key(EKeys::BackSpace)) { EndFitting(false); return; }
	// Chat uses Enter on release. Keep this camera active until the controller
	// has processed that release, and never confirm on the same press that opened it.
	if (Key(EKeys::Enter)) bEnterToSave = true;
	if (Use || Key(EKeys::Gamepad_FaceButton_Bottom) || (bEnterToSave && PC->WasInputKeyJustReleased(EKeys::Enter)))
	{
		EndFitting(true);
		return;
	}
	const float RightStick = PC->GetInputAnalogKeyState(EKeys::Gamepad_RightX);
	const bool PadLeft = Key(EKeys::Gamepad_LeftShoulder), PadRight = Key(EKeys::Gamepad_RightShoulder);
	const bool Mix = Key(EKeys::Gamepad_LeftThumbstick), Reset = Key(EKeys::Gamepad_RightThumbstick);
	const bool ScrollUp = Key(EKeys::MouseScrollUp), ScrollDown = Key(EKeys::MouseScrollDown);
	if (Key(EKeys::Gamepad_FaceButton_Top) || PadLeft || PadRight || Mix || Reset || FMath::Abs(RightStick) > .25f) bPad = true;
	if (Key(EKeys::P) || Key(EKeys::C) || Key(EKeys::V) || Key(EKeys::M) || Key(EKeys::Delete) || Key(EKeys::Tab) || ScrollUp || ScrollDown) bPad = false;
	SetFittingCursor(PC,!bPad);
	if (!bCanStyle && Panel && (Key(EKeys::P) || PadRight))
	{
		ABlasterCharacter::OpenWardrobeStore();
		return;
	}
	if (Panel)
	{
		float MouseX=0, MouseY=0;
		const FVector2D Local = bFitCursor && PC->GetMousePosition(MouseX,MouseY)
			? PanelPoint({MouseX,MouseY}) : FVector2D(-1,-1);
		const auto Hover = Panel->Pick(Local);
		if (Hover != Panel->Hover)
		{
			Panel->Hover = Hover;
			Panel->Invalidate(EInvalidateWidgetReason::Paint);
			FittingDisplay->RequestRenderUpdate();
		}
		if (Key(EKeys::LeftMouseButton))
		{
			ClickPanel(Local);
			return;
		}
	}
	if (bCanStyle)
	{
		if (PadLeft || PadRight || Key(EKeys::Tab)) SelectStyleRow(PadRight || (!PadLeft && !bFaceTab) ? 7 : 1);
		if (Key(EKeys::M) || Mix) ChangeOutfit(true);
		if (Key(EKeys::Delete) || Reset) ChangeOutfit(false);
	}
	int32 RowStep = int32(Key(EKeys::Down) || Key(EKeys::Gamepad_DPad_Down) || ScrollDown)
		- int32(Key(EKeys::Up) || Key(EKeys::Gamepad_DPad_Up) || ScrollUp);
	// Release the stick used to walk into the room before browsing.
	const float X = PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
	const float Y = PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftY);
	const double Now = GetWorld()->GetTimeSeconds();
	if (FMath::Max(FMath::Abs(X), FMath::Abs(Y)) < .35f)
	{
		StickHeld = false;
		NextStickStep = 0.;
	}
	else if (!StickHeld && Now >= NextStickStep && !Direction && !RowStep &&
		FMath::Max(FMath::Abs(X), FMath::Abs(Y)) > .65f)
	{
		if (FMath::Abs(Y) > FMath::Abs(X)) RowStep = Y > 0 ? -1 : 1;
		else Direction = X > 0 ? 1 : -1;
		NextStickStep = Now + (NextStickStep == 0. ? .45 : .24);
	}
	if (RowStep)
	{
		if (bCanStyle)
		{
			const int32 First = bFaceTab ? 7 : 1;
			const int32 Last = bFaceTab ? Wardrobe::Count-1 : 6;
			const int32 Next = StyleRow ? StyleRow + RowStep : (RowStep > 0 ? First : Last);
			SelectStyleRow(Next >= First && Next <= Last ? Next : 0);
		}
		else Direction = WardrobeCatalog->Skins.Num() > 2 ? RowStep*2 : RowStep;
	}
	if (Direction) ChangeLook(Direction);
	const float Turn = (int32(Key(EKeys::V)) - int32(Key(EKeys::C))) * 30.f +
		(FMath::Abs(RightStick) > .25f ? RightStick * 145.f * GetWorld()->GetDeltaSeconds() : 0.f);
	const bool Zoom = Key(EKeys::R) || Key(EKeys::Gamepad_FaceButton_Top);
	if (Turn || Zoom)
	{
		PreviewYaw = FRotator::NormalizeAxis(PreviewYaw + Turn);
		if (Zoom) bPortrait = !bPortrait;
		ShowLook(false);
	}
}

// The original distance-field font on the signs only contains Latin glyphs.
// Slate provides the same fallback fonts as the interactive panel.
void ACommandDeck::BuildWardrobeSigns()
{
	if (!FApp::CanEverRender()) return;
	for (TActorIterator<ATextRenderActor> It(GetWorld()); It; ++It)
	{
		auto* Text = It->GetTextRender();
		const FString Original = Text->Text.ToString();
		const bool Board = It->ActorHasTag("FittingBoard");
		const bool Direction = Original == TEXT("<   VESTIAIRE");
		if (!Board && !Direction && Original != TEXT("VESTIAIRE")) continue;
		FName Key = Direction ? TEXT("FitDirection") : TEXT("FitHeading");
		if (Board)
		{
			for (FName Tag : It->Tags)
				if (Tag != "FittingBoard" && Tag.ToString().StartsWith(TEXT("Fit"))) Key = Tag;
		}
		Text->SetText(FText::GetEmpty());
		if (Key == TEXT("FitNext2")) continue;
		auto* Line = NewObject<UWidgetComponent>(*It);
		Line->SetupAttachment(Text);
		Line->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Line->SetCastShadow(false);
		Line->SetBlendMode(EWidgetBlendMode::Transparent);
		Line->SetManuallyRedraw(true);
		Line->SetDrawSize(FVector2D(1024,120));
		const float Scale = (Board ? 182.f : 386.f) / 1024.f;
		Line->SetRelativeScale3D(FVector(Scale));
		const int32 Size = FMath::RoundToInt(Text->WorldSize / Scale * .68f);
		FSignLine& Label = WardrobeLines.Add(Key);
		Label.Display = Line;
		Line->SetSlateWidget(SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
			[ SAssignNew(Label.Caption, STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold",Size))
			  .ColorAndOpacity(FLinearColor::FromSRGBColor(Text->TextRenderColor)) ]);
		Line->RegisterComponent();
	}
}

void ACommandDeck::WardrobeSign()
{
	if (Mannequin.IsValid())
	{
		RefreshPanel();
		return;
	}
	auto Show = [this](FName Key, FString Value)
	{
		auto* Line = WardrobeLines.Find(Key);
		if (!Line || !Line->Display.IsValid() || Line->LastText == Value) return;
		Line->LastText = MoveTemp(Value);
		Line->Caption->SetText(FText::FromString(Line->LastText));
		Line->Display->RequestRenderUpdate();
	};
	const FString Title = LOCTEXT("Wardrobe", "Wardrobe").ToString().ToUpper();
	Show("FitHeading", Title);
	Show("FitDirection", TEXT("<   ") + Title);
	Show("FitTitle", Title);
	Show("FitPrev2", LOCTEXT("Characters", "Characters").ToString());
	Show("FitPrev", LOCTEXT("Clothes", "Clothing and accessories").ToString());
	Show("FitRow", GetWorld()->GetTimeSeconds() < FitMessageUntil ? LOCTEXT("Saved", "Outfit saved").ToString() :
		bByWardrobe ? (bPad ? TEXT("[X]   ") : TEXT("[E]   ")) + LOCTEXT("Change", "Change outfit").ToString() : LOCTEXT("Enter", "Step inside").ToString());
	Show("FitNext", LOCTEXT("Private", "Private fitting").ToString());
	Show("FitHelp", LOCTEXT("Free", "Free characters").ToString());
	Show("FitTools", LOCTEXT("Styles", "Styles / Steam DLC").ToString());
	Show("FitAction", TEXT("ORION"));
}

#undef LOCTEXT_NAMESPACE
