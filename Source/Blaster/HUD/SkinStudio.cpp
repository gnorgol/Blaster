#include "MenuInGame.h"

#include "SkinOptionButton.h"
#include "Blaster/Character/BlasterCharacter.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/TextBlock.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GroomComponent.h"
#include "GroomBindingAsset.h"

namespace
{
	FLinearColor StudioColor(uint32 RGB)
	{
		return FLinearColor::FromSRGBColor(FColor(0xff000000 | RGB));
	}

	const FLinearColor Accent = StudioColor(0x74E0C0);
	const FLinearColor Muted = StudioColor(0xB1C0CF);
	const FLinearColor Ink = StudioColor(0x0C121A);

	void PlaceStudio(UCanvasPanel* Parent, UWidget* Widget, float X, float Y, float W, float H)
	{
		auto* Cell = Parent->AddChildToCanvas(Widget);
		Cell->SetPosition({X, Y});
		Cell->SetSize({W, H});
	}
}

void UMenuInGame::BuildStudio()
{
	Studio = WidgetTree->ConstructWidget<UCanvasPanel>();
	Studio->SetVisibility(ESlateVisibility::Collapsed);
	auto* Layer = MenuPanel->AddChildToCanvas(Studio);
	Layer->SetAnchors(FAnchors(0, 0, 1, 1));
	Layer->SetOffsets(FMargin(0));
	Layer->SetZOrder(100);
	auto* Back = WidgetTree->ConstructWidget<UBorder>();
	Back->SetBrush(FSlateColorBrush(Ink));
	auto* Fill = Studio->AddChildToCanvas(Back);
	Fill->SetAnchors(FAnchors(0, 0, 1, 1));
	Fill->SetOffsets(FMargin(0));
	auto* Page = WidgetTree->ConstructWidget<UCanvasPanel>();
	auto* Center = Studio->AddChildToCanvas(Page);
	Center->SetAnchors(FAnchors(.5f, .5f));
	Center->SetAlignment({.5f,.5f});
	Center->SetPosition({0,0});
	Center->SetSize({1140, 960});

	auto Box = [&](float X, float Y, float W, float H, FLinearColor Color)
	{
		auto* Block = WidgetTree->ConstructWidget<UBorder>();
		Block->SetBrush(FSlateColorBrush(Color));
		Block->SetVisibility(ESlateVisibility::HitTestInvisible);
		PlaceStudio(Page, Block, X,Y,W,H);
		return Block;
	};
	auto Text = [this](const TCHAR* Caption, int32 Size, FLinearColor Color)
	{
		auto* Label = WidgetTree->ConstructWidget<UTextBlock>();
		FSlateFontInfo Font = Label->GetFont();
		Font.Size = Size;
		Label->SetFont(Font);
		Label->SetText(FText::FromString(Caption));
		Label->SetColorAndOpacity(Color);
		Label->SetVisibility(ESlateVisibility::HitTestInvisible);
		return Label;
	};
	auto Button = [&](FName Id, const TCHAR* Caption, float X, float Y, float W, float H,
		TFunction<void()> Action, FLinearColor Normal, FLinearColor Foreground = FLinearColor::White)
	{
		auto* Control = WidgetTree->ConstructWidget<USkinOptionButton>(USkinOptionButton::StaticClass(), Id);
		FButtonStyle Look;
		Look.SetNormal(FSlateColorBrush(Normal))
			.SetHovered(FSlateColorBrush(FMath::Lerp(Normal, FLinearColor::White, .12f)))
			.SetPressed(FSlateColorBrush(Accent))
			.SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0,2,0,0));
		Control->SetStyle(Look);
		Control->SetContent(Text(Caption, W < 80.f ? 13 : 15, Foreground));
		Control->Bind(MoveTemp(Action));
		PlaceStudio(Page, Control, X,Y,W,H);
		return Control;
	};

	const FLinearColor Panel = StudioColor(0x151F2B);
	const FLinearColor Neutral = StudioColor(0x293747);
	Box(0, 0, 7, 73, Accent);
	PlaceStudio(Page, Text(TEXT("VESTIAIRE"), 13, Accent), 26, 0, 330, 25);
	StudioTitle = Text(TEXT(""), 30, FLinearColor::White);
	PlaceStudio(Page, StudioTitle, 24, 21, 429, 60);
	Box(0, 98, 480, 746, Panel);
	StudioView = WidgetTree->ConstructWidget<UImage>();
	PlaceStudio(Page, StudioView, 0,98,480,746);
	RotateLeft = Button(TEXT("StudioLeft"), TEXT("<"), 0, 856, 80, 66, [this]{ StudioYaw -= 30; CaptureStudio(); }, Neutral);
	RotateRight = Button(TEXT("StudioRight"), TEXT(">"), 400, 856, 80, 66, [this]{ StudioYaw += 30; CaptureStudio(); }, Neutral);
	Zoom = Button(TEXT("StudioZoom"), TEXT("Voir le visage"), 92, 856, 296, 66, [this]
	{
		bPortrait = !bPortrait;
		ZoomLabel->SetText(FText::FromString(bPortrait ? TEXT("Voir la tenue") : TEXT("Voir le visage")));
		CaptureStudio();
	}, Neutral);
	ZoomLabel = CastChecked<UTextBlock>(Zoom->GetContent());

	Box(510, 98, 630, 746, Panel);
	OutfitTab = Button(TEXT("StudioClothes"), TEXT("VÊTEMENTS"), 510,0,281,73, [this]{ ShowStylePage(false); }, Neutral);
	FaceTab = Button(TEXT("StudioFace"), TEXT("VISAGE ET ACCESSOIRES"), 801,0,339,73, [this]{ ShowStylePage(true); }, Neutral);
	OutfitLine = Box(510, 73, 281, 5, Accent);
	FaceLine = Box(801, 73, 339, 5, Accent);
	Shuffle = Button(TEXT("StudioShuffle"), TEXT("Mélanger les vêtements et les couleurs"),539,756,572,61,[this]
	{
		const FName Id = SkinOptions->Skins[SkinIndex].SkinId;
		Draft.ShuffleOutfit(Id);
		Draft.Top = FMath::RandRange(1,8);
		Draft.Bottom = FMath::RandRange(1,6);
		Draft.Shoes = FMath::RandRange(1,4);
		RefreshStudio();
	}, Neutral);

	bool bSecondPage = false;
	auto Options = [&](const TCHAR* Id, const TCHAR* Label, uint8 FBlasterStyle::*Field, float Y,
		const TArray<FString>& Names, const TArray<FLinearColor>& Colors)
	{
		auto& Row = StyleRows.AddDefaulted_GetRef();
		Row.Field = Field;
		Row.bFace = bSecondPage;
		Row.Label = Text(Label, 16, FLinearColor::White);
		PlaceStudio(Page, Row.Label,539,Y,275,30);
		Row.Value = Text(TEXT(""), 14, Muted);
		Row.Value->SetJustification(ETextJustify::Right);
		PlaceStudio(Page, Row.Value, 805,Y+2,306,30);
		const float W = (580.f / (Colors.IsEmpty() ? Names.Num() : 9)) - 8;
		for (int32 I = 0; I < Names.Num(); ++I)
		{
			const float X = 539 + I*(W + 8);
			const FString Key = FString::Printf(TEXT("Style%s%d"),Id,I);
			const bool bSwatch = Colors.IsValidIndex(I) && I > 0;
			auto* Pick = Button(*Key, bSwatch ? TEXT("") : *Names[I], X,Y+34,W,45,
				[this, Field, I]
				{
					Draft.*Field = I;
					if (Field == &FBlasterStyle::Hair || Field == &FBlasterStyle::Haircut) Draft.Hat = 0;
					if (Field == &FBlasterStyle::Haircut && Draft.Hair == 7) Draft.Hair = 0;
					RefreshStudio();
				}, bSwatch ? Colors[I] : Neutral);
			Pick->SetToolTipText(FText::FromString(Names[I]));
			Row.Choices.Add(Pick);
			Row.Markers.Add(Box(X,Y+83,W,4,Accent));
		}
	};

	TArray<FLinearColor> Cloth;
	for (uint8 I = 0; I < 9; ++I) Cloth.Add(FBlasterStyle::Fabric(I));
	const TArray<FString> Colors = {TEXT("Orig."), TEXT("Anthracite"), TEXT("Ardoise"), TEXT("Écru"),
		TEXT("Sable"), TEXT("Olive"), TEXT("Bleu pétrole"), TEXT("Bordeaux"), TEXT("Terre cuite")};
	Options(TEXT("Shirt"), TEXT("Haut"), &FBlasterStyle::Shirt, 109,
		{TEXT("Orig."),TEXT("T-shirt"),TEXT("Sweat"),TEXT("Tech"),TEXT("Hoodie"),TEXT("Ample"),
			TEXT("Parka"),TEXT("Bomber"),TEXT("Relax")}, {});
	Options(TEXT("Top"), TEXT("Couleur du haut"), &FBlasterStyle::Top, 207, Colors, Cloth);
	Options(TEXT("Pants"), TEXT("Bas"), &FBlasterStyle::Pants, 319,
		{TEXT("Orig."),TEXT("Chino"),TEXT("Jean"),TEXT("Tech"),TEXT("Short"),TEXT(""),
			TEXT("Cargo"),TEXT("Habillé"),TEXT("Relax")}, {});
	Options(TEXT("Bottom"), TEXT("Couleur du bas"), &FBlasterStyle::Bottom, 417, Colors, Cloth);
	Options(TEXT("Footwear"), TEXT("Chaussures"), &FBlasterStyle::Footwear, 529,
		{TEXT("Orig."),TEXT("Running"),TEXT("Mocassins"),TEXT("Tech"),TEXT("Street"),TEXT(""),
			TEXT("Bottes"),TEXT("Baskets"),TEXT("Mules")}, {});
	Options(TEXT("Shoes"), TEXT("Teinte des chaussures"), &FBlasterStyle::Shoes, 627, Colors, Cloth);
	bSecondPage = true;
	Options(TEXT("Cut"), TEXT("Coiffure"), &FBlasterStyle::Haircut, 106,
		{TEXT("Orig."), TEXT("Plaqué"), TEXT("Bouclé"), TEXT("Nattes"), TEXT("Queue"), TEXT("Carré"), TEXT("Chignon"),
			TEXT("Brosse"), TEXT("Vagues"), TEXT("Afro"), TEXT("Pixie"), TEXT("Ondulé"), TEXT("Ébouriffé"), TEXT("Crête"),
			TEXT("Court"), TEXT("Banane"), TEXT("Tiré"), TEXT("Frange"), TEXT("Duo"), TEXT("Reculé"), TEXT("Spirales")}, {});
	Options(TEXT("Hair"), TEXT("Teinte des cheveux"), &FBlasterStyle::Hair, 258,
		{TEXT("Orig."),TEXT("Noir"),TEXT("Brun"),TEXT("Châtain"),TEXT("Cuivré"),TEXT("Blond"),TEXT("Argent"),TEXT("Rasé")},
		{Ink, StudioColor(0x211F20),StudioColor(0x51392D),StudioColor(0x855737),StudioColor(0xB65C32),StudioColor(0xDBB781),StudioColor(0xC6C7CC)});
	Options(TEXT("Eyes"), TEXT("Yeux"), &FBlasterStyle::Eyes, 352,
		{TEXT("Orig."),TEXT("Brun"),TEXT("Noisette"),TEXT("Vert"),TEXT("Bleu"),TEXT("Gris")},
		{Ink, StudioColor(0x643F2B),StudioColor(0xAE8347),StudioColor(0x668D79),StudioColor(0x548AB6),StudioColor(0x9DAAB2)});
	Options(TEXT("Glasses"), TEXT("Lunettes"), &FBlasterStyle::Glasses, 446,
		{TEXT("Aucune"),TEXT("Carrées"),TEXT("Rondes"),TEXT("Azur")}, {});
	Options(TEXT("Shave"), TEXT("Pilosité"), &FBlasterStyle::Shave, 540,
		{TEXT("Origine"),TEXT("Moustache"),TEXT("Barbe"),TEXT("Rasé")}, {});

	Options(TEXT("Hat"), TEXT("Couvre-chef"), &FBlasterStyle::Hat, 634,
		{TEXT("Aucun"),TEXT("Casquette"),TEXT("À l’envers"),TEXT("Bonnet")}, {});
	Options(TEXT("HatColor"), TEXT("Teinte du couvre-chef"), &FBlasterStyle::HatColor, 728, Colors, Cloth);

	RestoreStyle = Button(TEXT("StudioReset"), TEXT("Réinitialiser"), 510,856,183,66,[this]{ Draft = {}; RefreshStudio(); }, Neutral);
	CancelStyle = Button(TEXT("StudioCancel"), TEXT("Annuler"), 705,856,176,66,[this]{ CloseStudio(false); }, Neutral);
	SaveStyle = Button(TEXT("StudioSave"), TEXT("ENREGISTRER"), 893,856,247,66,[this]{ CloseStudio(true); }, Accent, Ink);
	StudioStatus = Text(TEXT(""), 13, Muted);
	PlaceStudio(Page, StudioStatus, 510,935,630,25);
}

void UMenuInGame::OpenStudio()
{
	auto* Pawn = Cast<ABlasterCharacter>(GetOwningPlayerPawn());
	if (!Pawn || !SkinOptions || !SkinOptions->Skins.IsValidIndex(SkinIndex)) return;
	if (!Studio) BuildStudio();
	if (StudioCamera.IsValid()) return;

	const auto& Skin = SkinOptions->Skins[SkinIndex];
	StudioPawn = Pawn;
	StudioTitle->SetText(Skin.DisplayName);
	Draft = UBlasterSkinSave::ReadStyle(Skin.SkinId);
	StudioYaw = 0;
	bPortrait = false;
	bFacePage = false;
	ZoomLabel->SetText(FText::FromString(TEXT("Voir le visage")));
	StudioCamera = GetWorld()->SpawnActor<ASceneCapture2D>();
	if (!StudioCamera.IsValid()) return;
	StudioTarget = NewObject<UTextureRenderTarget2D>(this);
	StudioTarget->RenderTargetFormat = RTF_RGBA8_SRGB;
	StudioTarget->ClearColor = FLinearColor::Black;
	StudioTarget->InitAutoFormat(640, 994);
	auto* Camera = StudioCamera->GetCaptureComponent2D();
	Camera->TextureTarget = StudioTarget;
	Camera->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
	Camera->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	Camera->bCaptureEveryFrame = false;
	Camera->bCaptureOnMovement = false;
	Camera->bAlwaysPersistRenderingState = true;
	Camera->ShowFlags.SetAtmosphere(false);
	Camera->ShowFlags.SetFog(false);
	Camera->ShowFlags.SetMotionBlur(false);
	Camera->FOVAngle = 40.f;
	// Keep dark fabrics and faces legible against a backlit lobby without
	// changing world lights or the player's main view.
	auto& Grade = Camera->PostProcessSettings;
	Grade.bOverride_ColorOffset = true;
	Grade.ColorOffset = FVector4(.005, .009, .014, 0);
	Grade.bOverride_ColorGamma = true;
	Grade.ColorGamma = FVector4(1, 1, 1, 1.24);
	Grade.bOverride_ColorGain = true;
	Grade.ColorGain = FVector4(1, 1, 1, .84);
	FSlateBrush Brush;
	Brush.SetResourceObject(StudioTarget);
	Brush.DrawAs = ESlateBrushDrawType::Image;
	StudioView->SetBrush(Brush);
	Studio->SetVisibility(ESlateVisibility::Visible);
	RefreshStudio();
	OutfitTab->SetUserFocus(GetOwningPlayer());
}

void UMenuInGame::ShowStylePage(bool bFace)
{
	bFacePage = bFace;
	bPortrait = bFace;
	ZoomLabel->SetText(FText::FromString(bPortrait ? TEXT("Voir la tenue") : TEXT("Voir le visage")));
	RefreshStudio();
}

void UMenuInGame::RefreshStudio()
{
	if (!StudioPawn.IsValid()) return;
	const auto& Skin = SkinOptions->Skins[SkinIndex];
	const auto HasGroom = [&Skin](FName Name)
	{
		const auto* Spec = Skin.Grooms.Find(Name);
		return Spec && Spec->Groom != nullptr;
	};
	const bool bBeard = HasGroom(TEXT("Beard"));
	const bool bMustache = HasGroom(TEXT("Mustache"));
	OutfitLine->SetVisibility(bFacePage ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	FaceLine->SetVisibility(!bFacePage ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	Shuffle->SetVisibility(bFacePage ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	const auto Id = Skin.SkinId;
	const bool bModular = FBlasterStyle::DefaultTop(Id)!=0;
	for (const auto& Row : StyleRows)
	{
		const bool bShown = Row.bFace == bFacePage;
		const bool bShave = Row.Field == &FBlasterStyle::Shave;
		const bool bPiece = Row.Field == &FBlasterStyle::Shirt || Row.Field == &FBlasterStyle::Pants || Row.Field == &FBlasterStyle::Footwear;
		const bool bCuts = Row.Field == &FBlasterStyle::Haircut;
		const bool bHatDye = Row.Field == &FBlasterStyle::HatColor;
		Row.Label->SetVisibility(bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		Row.Value->SetVisibility(bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		const int32 Selection = bPiece ? Draft.Selected(Id,Row.Field) : Draft.*Row.Field;
		FText Value = Row.Choices[Selection]->GetToolTipText();
		if (!Selection && Row.Field != &FBlasterStyle::Glasses && Row.Field != &FBlasterStyle::Hat)
			Value = FText::FromString(TEXT("Origine"));
		if (Row.Field == &FBlasterStyle::Haircut)
		{
			static const TCHAR* Descriptions[] = { TEXT("Origine"), TEXT("Plaqué en arrière"), TEXT("Dégradé bouclé"),
				TEXT("Nattes collées"), TEXT("Queue basse"), TEXT("Carré décoiffé"), TEXT("Chignon tressé"),
				TEXT("Coupe militaire"), TEXT("Vagues 360"), TEXT("Dégradé afro"), TEXT("Coupe pixie"), TEXT("Carré bouclé"),
				TEXT("Court ébouriffé"), TEXT("Crête souple"), TEXT("Court naturel"), TEXT("Volume sur le dessus"),
				TEXT("Cheveux tirés en arrière"), TEXT("Carré à frange"), TEXT("Double chignon"), TEXT("Tempes dégagées"), TEXT("Boucles serrées") };
			static_assert(UE_ARRAY_COUNT(Descriptions)==FBlasterStyle::LastHaircut+1);
			Value = FText::FromString(Draft.Hair == 7 ? TEXT("Rasé") : Descriptions[Selection]);
		}
		if (bShave && !bBeard && !bMustache) Value = FText::FromString(TEXT("Sans pilosité"));
		if (bHatDye && !Draft.Hat) Value = FText::FromString(TEXT("Choisis un couvre-chef"));
		Row.Value->SetText(Value);

		TArray<int32, TInlineAllocator<9>> Visible;
		for (int32 I = 0; I < Row.Choices.Num(); ++I)
		{
			bool bAvailable = bShown;
			if (bPiece || bCuts)
				bAvailable &= (bCuts || !bModular || I != 0) && FBlasterStyle::Available(Id,Row.Field,I);
			if (bShave) bAvailable &= (bBeard || bMustache) && (I == 0 || I == 3 || (bBeard && bMustache));
			if (bHatDye && !Draft.Hat) bAvailable = false;
			if (bAvailable) Visible.Add(I);
			Row.Choices[I]->SetVisibility(bAvailable ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
			Row.Markers[I]->SetVisibility(bAvailable && Selection == I ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		}
		if (bPiece || bCuts || bShave)
		{
			for (int32 N = 0; N < Visible.Num(); ++N)
			{
				const int32 FirstRow = bCuts ? (Visible.Num() + 1) / 2 : Visible.Num();
				const bool bLower = N >= FirstRow;
				const float W = 580.f / (bLower ? Visible.Num() - FirstRow : FirstRow);
				const float X = 539.f + (bLower ? N - FirstRow : N) * W;
				for (UWidget* Item : {static_cast<UWidget*>(Row.Choices[Visible[N]]), static_cast<UWidget*>(Row.Markers[Visible[N]])})
				{
					auto* Cell = CastChecked<UCanvasPanelSlot>(Item->Slot);
					const float Y = bCuts ? (Item == Row.Choices[Visible[N]] ? 140.f : 189.f) + (bLower ? 54.f : 0.f) : Cell->GetPosition().Y;
					Cell->SetPosition({X, Y});
					Cell->SetSize({W - 8, Cell->GetSize().Y});
				}
			}
		}
	}
	RefreshNavigation();
	UpdateStudioStatus();
	StudioPawn->PreviewStyle(Draft);
	CaptureStudio();
}

void UMenuInGame::UpdateStudioStatus()
{
	StudioStatus->SetText(FText::FromString(bFacePage && Draft.Hat ?
		TEXT("La coiffure est masquée sous le couvre-chef.") :
		TEXT("Les changements restent privés jusqu’à l’enregistrement.")));
}

void UMenuInGame::CaptureStudio()
{
	if (!StudioCamera.IsValid() || !StudioPawn.IsValid()) return;
	auto* Pawn = StudioPawn.Get();
	auto* Camera = StudioCamera->GetCaptureComponent2D();
	Camera->ClearShowOnlyComponents();
	TInlineComponentArray<UPrimitiveComponent*> Parts(Pawn);
	for (auto* Part : Parts)
	{
		// Keep the last complete frame during the first editor build of a binding.
		if (const auto* Hair = Cast<UGroomComponent>(Part); Hair && Hair->GetFName()==TEXT("Hair")
			&& Hair->IsVisible() && Hair->BindingAsset && Hair->BindingAsset->IsCompiling())
		{
			StudioStatus->SetText(FText::FromString(TEXT("Préparation de la coiffure…")));
			CaptureDelay = .1f;
			bWaitingForHair = true;
			return;
		}
		if ((Part->IsA<USkeletalMeshComponent>() && Part != Pawn->GetMesh() && SkinOptions->Skins[SkinIndex].Meshes.Contains(Part->GetFName())) ||
			Part->IsA<UGroomComponent>() || Part->GetFName() == TEXT("SkinGlasses") || Part->GetFName() == TEXT("SkinHat"))
			Camera->ShowOnlyComponent(Part);
	}
	if (bWaitingForHair)
	{
		bWaitingForHair = false;
		UpdateStudioStatus();
	}
	const FVector Center = bPortrait ? Pawn->GetMesh()->GetSocketLocation(TEXT("head")) + FVector(0,0,-1) : Pawn->GetActorLocation() - FVector(0,0,7);
	const FVector Front = FRotator(0,StudioYaw,0).RotateVector(Pawn->GetActorForwardVector());
	StudioCamera->SetActorLocationAndRotation(Center + Front * (bPortrait ? 53.0 : 201.0), (-Front).Rotation());
	Camera->CaptureSceneDeferred();
	CaptureDelay = 1.f / 15.f;
}

void UMenuInGame::CloseStudio(bool bSave)
{
	if (!Studio || !Studio->IsVisible()) return;
	if (bSave && StudioPawn.IsValid() && StudioPawn.Get() == GetOwningPlayerPawn())
	{
		const FName Id = SkinOptions->Skins[SkinIndex].SkinId;
		if (!UBlasterSkinSave::Write(Id, Draft))
		{
			StudioStatus->SetText(FText::FromString(TEXT("Échec de la sauvegarde. Réessaie ou annule.")));
			return;
		}
		StudioPawn->ServerSelectSkin(Id, Draft);
	}
	if (StudioPawn.IsValid()) StudioPawn->EndStylePreview();
	StudioPawn.Reset();
	Studio->SetVisibility(ESlateVisibility::Collapsed);
	if (StudioCamera.IsValid()) StudioCamera->Destroy();
	StudioCamera.Reset();
	StudioView->SetBrush(FSlateBrush());
	StudioTarget = nullptr;
}

void UMenuInGame::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	if (!Studio || !Studio->IsVisible()) return;
	if (!StudioPawn.IsValid() || StudioPawn.Get() != GetOwningPlayerPawn() || !StudioCamera.IsValid())
	{
		CloseStudio(false);
		return;
	}
	CaptureDelay -= DeltaTime;
	if (CaptureDelay <= 0.f) CaptureStudio();
}

void UMenuInGame::NativeDestruct()
{
	CloseStudio(false);
	Super::NativeDestruct();
}
