#pragma once

#include "Widgets/SLeafWidget.h"
#include "Rendering/DrawElements.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"

#define LOCTEXT_NAMESPACE "BlasterWardrobe"

// Drawn into the console's world-space render target. Painting and picking
// share the same rectangles, including in the portrait camera.
class SWardrobePanel final : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SWardrobePanel) {}
	SLATE_END_ARGS()
	void Construct(const FArguments&) {}

	enum class EButton { None, Select, Previous, Next, Outfit, Face, Shuffle, Reset, TurnLeft, TurnRight, Zoom, Cancel, Save, Skin, Store };
	struct FAction
	{
		EButton Button = EButton::None;
		int32 Index = INDEX_NONE;
		bool operator==(const FAction&) const = default;
	};

	static constexpr int32 PageSize = 8;
	static constexpr double Width = 1080., Height = 1040.;
	FVector2D ComputeDesiredSize(float) const override { return {Width,Height}; }

	struct FCell
	{
		FSlateRect Rect;
		FAction Action;
		FLinearColor Background;
		FLinearColor Ink;
		FString Text;
		int32 Font;
		bool operator==(const FCell&) const = default;
	};
	TArray<FCell> Cells;
	FAction Hover;

	FAction Pick(FVector2D Point) const
	{
		for (const auto& Cell : Cells)
		{
			if (Cell.Action.Button != EButton::None && Cell.Rect.ContainsPoint(Point)) return Cell.Action;
		}
		return {};
	}

	// All dimensions are local to the panel, independent of resolution and DPI.
	bool Refresh(const TArray<FString>& Labels, const TArray<FString>& Values,
		const TArray<FString>& Profiles, const TMap<int32,FLinearColor>& Swatches, int32 Skin, int32 Row, bool Face, bool Pad, bool Portrait, bool Error, bool HasStore)
	{
		const FLinearColor Navy(.003f,.012f,.027f), Strip(.012f,.041f,.073f), Tab(.022f,.082f,.127f);
		const FLinearColor Aqua(.14f,.81f,.94f), White(.9f,.96f,1), Soft(.48f,.72f,.84f), Gold(1,.57f,.13f);
		TArray<FCell> Next;
		auto Cell = [&](float X, float Y, float W, float H, FString Caption, int32 Size,
			FLinearColor BG, FLinearColor Text, EButton Button = EButton::None, int32 Index = INDEX_NONE)
		{
			Next.Add({FSlateRect(X,Y,X+W,Y+H), {Button,Index}, BG, Text, MoveTemp(Caption), Size});
		};
		auto Choice = [&](int32 I, int32 Y, int32 H)
		{
			const bool Selected = I == Row;
			const FLinearColor BG = Selected ? Aqua : Strip;
			const FLinearColor Ink = Selected ? Navy : White;
			Cell(16,Y,12,H,TEXT(""),1,Selected ? Gold : Tab,Ink);
			Cell(28,Y,400,H,Labels[I],I ? 26 : 29,BG,Selected ? Navy : Soft,EButton::Select,I);
			Cell(432,Y,88,H,TEXT("<"),32,Selected ? Gold : Tab,Selected ? Navy : Aqua,EButton::Previous,I);
			const int32 Inset = Swatches.Contains(I) ? 78 : 0;
			if (Inset) Cell(524,Y,Inset,H,TEXT(""),1,BG,Ink,EButton::Next,I);
			Cell(524+Inset,Y,448-Inset,H,Values[I],I ? 27 : 32,BG,Ink,EButton::Next,I);
			if (const auto* Color = Swatches.Find(I))
			{
				Cell(542,Y+H/2-22,44,44,TEXT(""),1,Ink,Ink);
				Cell(545,Y+H/2-19,38,38,TEXT(""),1,*Color,Ink);
			}
			Cell(976,Y,88,H,TEXT(">"),32,Selected ? Gold : Tab,Selected ? Navy : Aqua,EButton::Next,I);
		};
		if (Profiles.IsEmpty())
		{
			Choice(0,14,92);
			const FString Outfit = LOCTEXT("Outfit", "Outfit").ToString().ToUpper();
			const FString FaceTab = LOCTEXT("Face", "Face").ToString().ToUpper();
			Cell(16,119,520,76,(Pad ? TEXT("LB     ") : Face ? TEXT("Tab    ") : TEXT("")) + Outfit,28,Face ? Tab : Aqua,Face ? Soft : Navy,EButton::Outfit);
			Cell(544,119,520,76,FaceTab + (Pad ? TEXT("     RB") : Face ? TEXT("") : TEXT("    Tab")),28,Face ? Aqua : Tab,Face ? Navy : Soft,EButton::Face);
			const int32 N = Face ? 7 : 6;
			const int32 Step = 546 / N;
			for (int32 I=0; I<N; ++I) Choice((Face ? 7 : 1) + I,207 + I*Step,Step-5);
			Cell(16,758,520,74,(Pad ? TEXT("L3   ") : TEXT("M   ")) + LOCTEXT("Shuffle", "Shuffle").ToString(),25,Strip,White,EButton::Shuffle);
			const FString ResetKey = Pad ? TEXT("R3") : LOCTEXT("Delete", "Del").ToString();
			Cell(544,758,520,74,ResetKey + TEXT("   ") + LOCTEXT("Reset", "Reset").ToString(),25,Strip,White,EButton::Reset);
		}
		else
		{
			const int32 Count = Profiles.Num();
			const int32 Start = Skin / PageSize * PageSize;
			const bool Paged = Count > PageSize;
			Cell(16,14,868,90,LOCTEXT("Choose", "Choose your character").ToString(),34,Navy,White);
			Cell(888,14,176,90,FString::Printf(TEXT("%d / %d"),Skin+1,Count),28,Tab,Aqua);
			// Reserve a navigation row only when the catalogue spans multiple pages.
			const int32 Step = Paged ? 82 : 100;
			for (int32 I=0; I<PageSize && Profiles.IsValidIndex(Start+I); ++I)
			{
				const bool Active = Start+I == Skin;
				Cell(16+(I%2)*528,116+(I/2)*Step,520,Step-7,Profiles[Start+I],30,
					Active ? Aqua : Strip,Active ? Navy : White,EButton::Skin,Start+I);
			}
			if (Paged)
			{
				const int32 Prev = Start ? Start-PageSize : (Count-1)/PageSize*PageSize;
				const int32 More = Start+PageSize < Count ? Start+PageSize : 0;
				Cell(16,447,224,66,TEXT("<"),30,Tab,Aqua,EButton::Skin,Prev);
				Cell(246,447,588,66,FString::Printf(TEXT("%d - %d  /  %d"),Start+1,FMath::Min(Start+PageSize,Count),Count),25,Strip,White);
				Cell(840,447,224,66,TEXT(">"),30,Tab,Aqua,EButton::Skin,More);
			}
			Cell(16,530,1048,290,TEXT(""),1,Strip,White);
			Cell(16,530,1048,6,TEXT(""),1,Aqua,Navy);
			Cell(40,552,1000,68,LOCTEXT("DLC", "Customization DLC").ToString(),32,Strip,White);
			Cell(40,620,1000,60,LOCTEXT("Details", "Clothes, hairstyles and accessories").ToString(),26,Strip,Soft);
			if (HasStore)
			{
				Cell(120,700,840,94,(Pad ? TEXT("[RB]   ") : TEXT("[P]   ")) + LOCTEXT("View", "View DLC on Steam").ToString(),
					29,Aqua,Navy,EButton::Store);
			}
			else Cell(40,700,1000,94,LOCTEXT("Unavailable", "DLC unavailable").ToString(),26,Strip,Soft);
		}
		const FString Turn = Pad ? LOCTEXT("Stick", "Right stick").ToString() : LOCTEXT("Turn", "Rotate").ToString();
		Cell(16,844,235,76,(Pad ? TEXT("<  ") : TEXT("C  < ")) + Turn,22,Tab,White,EButton::TurnLeft);
		Cell(255,844,235,76,Turn + (Pad ? TEXT("  >") : TEXT(" >  V")),22,Tab,White,EButton::TurnRight);
		const FString Prefix = Pad ? TEXT("Y    ") : TEXT("R    ");
		Cell(498,844,566,76,Prefix + (Portrait ? LOCTEXT("Full", "Full body") : LOCTEXT("Zoom", "Zoom in on face")).ToString(),26,Tab,White,EButton::Zoom);
		Cell(16,932,440,94,(Pad ? TEXT("B   ") : TEXT("F   ")) + LOCTEXT("Cancel", "Cancel").ToString(),29,Strip,White,EButton::Cancel);
		const FString Save = Error ? LOCTEXT("Failed", "Save failed").ToString() : (Pad ? TEXT("A   ") : TEXT("E   ")) + LOCTEXT("Save", "Save").ToString();
		Cell(464,932,600,94,Save,29,Gold,Navy,EButton::Save);
		if (Next == Cells) return false;
		Cells = MoveTemp(Next);
		return true;
	}

	int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out,
		int32 Layer, const FWidgetStyle&, bool) const override
	{
		const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		for (const FCell& Cell : Cells)
		{
			const auto& Rect = Cell.Rect;
			const FVector2f Size(Rect.Right-Rect.Left,Rect.Bottom-Rect.Top);
			const FVector2f P(Rect.Left,Rect.Top);
			const bool Hot = Hover.Button != EButton::None && Cell.Action == Hover;
			FSlateDrawElement::MakeBox(Out,Layer,G.ToPaintGeometry(Size,FSlateLayoutTransform(P)),
				FCoreStyle::Get().GetBrush("WhiteBrush"),ESlateDrawEffect::None, Hot ? FLinearColor(.91f,.97f,1.) : Cell.Background);
			if (Cell.Text.IsEmpty()) continue;
			auto Font = FCoreStyle::GetDefaultFontStyle("Bold",Cell.Font);
			FVector2f Extent(Measure->Measure(Cell.Text,Font));
			if (Extent.X > Size.X-20)
			{
				Font.Size = FMath::Max(12.f,FMath::FloorToFloat(Font.Size*(Size.X-20)/Extent.X));
				Extent = FVector2f(Measure->Measure(Cell.Text,Font));
			}
			FSlateDrawElement::MakeText(Out,Layer+1,G.ToPaintGeometry(Extent,FSlateLayoutTransform(P+(Size-Extent)*.5f)),
				Cell.Text,Font,ESlateDrawEffect::None,Hot ? FLinearColor(.005f,.025f,.04f) : Cell.Ink);
		}
		return Layer+1;
	}
};

#undef LOCTEXT_NAMESPACE
