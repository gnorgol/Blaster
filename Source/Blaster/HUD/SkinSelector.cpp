#include "MenuInGame.h"

#include "Blaster/Character/BlasterCharacter.h"
#include "Blaster/Character/BlasterSkins.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Engine/Texture2D.h"

void UMenuInGame::SetupSkinSelector()
{
	if (!MenuPanel) return;
	SkinOptions = UBlasterSkinCatalog::LoadCatalog();
	if (!SkinOptions || SkinOptions->Skins.IsEmpty()) return;

	if (!SkinName)
	{
		auto* Panel = WidgetTree->ConstructWidget<UCanvasPanel>();
		auto* SlotOnMenu = MenuPanel->AddChildToCanvas(Panel);
		SlotOnMenu->SetAnchors(FAnchors(1.f, .5f));
		SlotOnMenu->SetAlignment(FVector2D(1, 0));
		SlotOnMenu->SetPosition(FVector2D(-40, -450));
		SlotOnMenu->SetSize(FVector2D(360, 498));

		auto Place = [Panel](UWidget* Item, float X, float Y, float Width, float Height)
		{
			auto* ItemSlot = Panel->AddChildToCanvas(Item);
			ItemSlot->SetPosition(FVector2D(X, Y));
			ItemSlot->SetSize(FVector2D(Width, Height));
		};
		auto MakeText = [this](const FText& Text, int32 Size)
		{
			auto* Label = WidgetTree->ConstructWidget<UTextBlock>();
			auto* Reference = Cast<UTextBlock>(GetWidgetFromName(TEXT("ResumeText")));
			FSlateFontInfo Font = Reference ? Reference->GetFont() : Label->GetFont();
			Font.Size = Size;
			Label->SetFont(Font);
			Label->SetText(Text);
			Label->SetJustification(ETextJustify::Center);
			Label->SetVisibility(ESlateVisibility::HitTestInvisible);
			return Label;
		};
		auto* Backdrop = WidgetTree->ConstructWidget<UBorder>();
		Backdrop->SetBrushColor(FLinearColor(.008f, .013f, .024f, .94f));
		Place(Backdrop, 0, 0, 360, 498);
		SkinPortrait = WidgetTree->ConstructWidget<UImage>();
		SkinPortrait->SetVisibility(ESlateVisibility::HitTestInvisible);
		Place(SkinPortrait, 0, 0, 360, 240);
		auto* Title = MakeText(NSLOCTEXT("Blaster", "SkinSelector", "SKIN"), 16);
		Title->SetColorAndOpacity(FLinearColor(.64f, .72f, .8f));
		Place(Title, 0, 257, 360, 30);

		auto MakeArrow = [this, &Place, &MakeText](float X, const TCHAR* Glyph, FName Name)
		{
			auto* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
			if (ResumeButton) Button->SetStyle(ResumeButton->GetStyle());
			Button->SetContent(MakeText(FText::FromString(Glyph), 23));
			Place(Button, X, 296, 55, 58);
			return Button;
		};
		SkinPreviousButton = MakeArrow(16, TEXT("<"), TEXT("SkinPrevious"));
		SkinNextButton = MakeArrow(289, TEXT(">"), TEXT("SkinNext"));
		SkinPreviousButton->OnClicked.AddDynamic(this, &ThisClass::PreviousSkin);
		SkinNextButton->OnClicked.AddDynamic(this, &ThisClass::NextSkin);
		SkinName = MakeText(FText::GetEmpty(), 21);
		auto* NameBox = WidgetTree->ConstructWidget<UScaleBox>();
		NameBox->SetStretch(EStretch::ScaleToFit);
		NameBox->SetStretchDirection(EStretchDirection::DownOnly);
		NameBox->SetContent(SkinName);
		Place(NameBox, 72, 303, 216, 44);
		SkinLine = MakeText(FText::GetEmpty(), 14);
		SkinLine->SetColorAndOpacity(FLinearColor(.74f, .8f, .9f));
		SkinLine->SetWrapTextAt(330.f);
		Place(SkinLine, 15, 364, 330, 54);
		EditSkinButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("EditSkin"));
		if (ResumeButton) EditSkinButton->SetStyle(ResumeButton->GetStyle());
		EditSkinButton->SetContent(MakeText(NSLOCTEXT("Blaster", "Customize", "PERSONNALISER"), 17));
		Place(EditSkinButton, 16, 423, 328, 58);
		EditSkinButton->OnClicked.AddDynamic(this, &ThisClass::OpenStudio);
	}

	SkinIndex = FMath::Max(0, SkinOptions->FindIndex(UBlasterSkinSave::Read()));
	StepSkin(0);
}

void UMenuInGame::PreviousSkin()
{
	StepSkin(-1);
}

void UMenuInGame::NextSkin()
{
	StepSkin(1);
}

void UMenuInGame::StepSkin(int32 Direction)
{
	if (!SkinOptions || SkinOptions->Skins.IsEmpty()) return;
	const int32 Count = SkinOptions->Skins.Num();
	SkinIndex = (SkinIndex + Direction + Count) % Count;
	const FBlasterSkin& Selection = SkinOptions->Skins[SkinIndex];
	SkinPortrait->SetBrushFromTexture(Selection.Portrait);
	SkinName->SetText(Selection.DisplayName);
	SkinName->SetColorAndOpacity(Selection.Accent);
	SkinLine->SetText(Selection.Catchphrase);

	if (Direction == 0) return;
	const FBlasterStyle Style = UBlasterSkinSave::ReadStyle(Selection.SkinId);
	if (!UBlasterSkinSave::Write(Selection.SkinId, Style))
	{
		UE_LOG(LogTemp, Warning, TEXT("Failed to save selected Blaster skin"));
	}
	if (auto* Character = Cast<ABlasterCharacter>(GetOwningPlayerPawn()))
	{
		Character->ServerSelectSkin(Selection.SkinId, Style);
	}
}
