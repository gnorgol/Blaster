#include "BlasterMenuScreen.h"
#include "CommonInputSubsystem.h"
#include "Components/Button.h"
#include "Components/ComboBoxString.h"
#include "Components/InputKeySelector.h"
#include "Components/SizeBox.h"
#include "Engine/LocalPlayer.h"

namespace
{
	bool CanSelect(UWidget* Item)
	{
		if (!Item || !Item->GetCachedWidget().IsValid()) return false;
		for (UWidget* Parent = Item; Parent; Parent = Parent->GetParent())
		{
			if (!Parent->IsVisible() || !Parent->GetIsEnabled()) return false;
		}
		return true;
	}

	bool IsEditing(UWidget* Item)
	{
		if (const auto* Combo = Cast<UComboBoxString>(Item)) return Combo->IsOpen();
		if (const auto* Key = Cast<UInputKeySelector>(Item)) return Key->GetIsSelectingKey();
		return false;
	}
}

void UBlasterMenuScreen::AddRow(std::initializer_list<UWidget*> Items)
{
	FRow& Row = Rows.AddDefaulted_GetRef();
	for (UWidget* Item : Items)
	{
		if (Item) Row.Add(Item);
	}
}

void UBlasterMenuScreen::SetBackAction(UWidget* Button, UWidget* Opener)
{
	BackButton = Cast<UButton>(Button);
	ReturnFocus = Opener;
}

void UBlasterMenuScreen::RefreshNavigation()
{
	Rows.Reset();
	MinimumWidth = 1180.f;
	BackButton.Reset();
	ReturnFocus.Reset();
	CurrentPanel = ActivePanel();
	if (CurrentPanel.IsValid()) BuildNavigation(CurrentPanel.Get());
}

UWidget* UBlasterMenuScreen::FirstSelectable() const
{
	for (const FRow& Row : Rows)
	{
		for (auto Item : Row)
		{
			if (CanSelect(Item.Get())) return Item.Get();
		}
	}
	return nullptr;
}

UWidget* UBlasterMenuScreen::NativeGetDesiredFocusTarget() const
{
	if (CurrentPanel.Get() != ActivePanel()) return Super::NativeGetDesiredFocusTarget();

	// CommonUI asks again when changing input device. Preserve the current selection.
	UWidget* Focus = FocusedItem();
	return CanSelect(Focus) ? Focus : FirstSelectable();
}

UWidget* UBlasterMenuScreen::FocusedItem() const
{
	APlayerController* Player = GetOwningPlayer();
	if (!Player) return nullptr;
	for (const FRow& Row : Rows)
	{
		for (auto Item : Row)
		{
			if (Item.IsValid() && (Item->HasUserFocus(Player) || Item->HasUserFocusedDescendants(Player))) return Item.Get();
		}
	}
	return nullptr;
}

void UBlasterMenuScreen::UpdateHighlight(UButton* Button)
{
	if (Button == Highlight.Get()) return;
	if (Highlight.IsValid()) Highlight->SetStyle(OriginalStyle);
	Highlight = Button;
	if (Button)
	{
		// Keyboard, gamepad and mouse all use the same hover artwork.
		OriginalStyle = Button->GetStyle();
		FButtonStyle Selected = OriginalStyle;
		Selected.Normal = Selected.Hovered;
		Selected.NormalForeground = Selected.HoveredForeground;
		Button->SetStyle(Selected);
	}
}

void UBlasterMenuScreen::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	APlayerController* Player = GetOwningPlayer();
	if (IsDesignTime() || !Player || !SizeBox_0) return;

	const bool bChanged = CurrentPanel.Get() != ActivePanel();
	if (bChanged)
	{
		UWidget* Opener = ReturnFocus.Get();
		RefreshNavigation();
		UWidget* Target = CanSelect(Opener) ? Opener : FirstSelectable();
		if (Target && !Target->HasUserFocus(Player)) Target->SetUserFocus(Player);
	}

	// Keep the design height while allowing the canvas to fill wide screens.
	const FVector2D Size = Geometry.GetLocalSize();
	if ((bChanged || !Size.Equals(LastSize)) && Size.X > 0 && Size.Y > 0)
	{
		LastSize = Size;
		const double Scale = FMath::Max(1080.0 / Size.Y, MinimumWidth / Size.X);
		SizeBox_0->SetWidthOverride(Size.X * Scale);
		SizeBox_0->SetHeightOverride(Size.Y * Scale);
	}

	UWidget* Focus = FocusedItem();
	const UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(GetOwningLocalPlayer());
	if (Input && Input->GetCurrentInputType() == ECommonInputType::MouseAndKeyboard && !IsEditing(Focus))
	{
		for (const FRow& Row : Rows)
		{
			for (auto Item : Row)
			{
				if (Item.IsValid() && Item->IsHovered() && Item.Get() != Focus && CanSelect(Item.Get()))
				{
					Item->SetUserFocus(Player);
					Focus = Item.Get();
				}
			}
		}
	}
	UpdateHighlight(Cast<UButton>(Focus));
}

FNavigationReply UBlasterMenuScreen::NativeOnNavigation(const FGeometry& Geometry, const FNavigationEvent& Event, const FNavigationReply& DefaultReply)
{
	UWidget* Focus = FocusedItem();
	if (IsEditing(Focus) || Rows.IsEmpty()) return DefaultReply;

	// Use Slate's own repeat timing for the D-pad and analog stick. Skip options
	// hidden or disabled by the current display mode, bot settings or capacity.
	int32 Y = Rows.IndexOfByPredicate([Focus](const FRow& Row) { return Row.Contains(Focus); });
	if (Y == INDEX_NONE)
	{
		if (UWidget* First = NativeGetDesiredFocusTarget()) return FNavigationReply::Explicit(First->GetCachedWidget());
		return FNavigationReply::Stop();
	}
	// On device changes CommonUI may have queued SetFocus on the already focused
	// item. That delayed request would undo the first navigation event next frame.
	if (ULocalPlayer* LocalPlayer = GetOwningLocalPlayer())
	{
		FReply& Pending = LocalPlayer->GetSlateOperations();
		if (Pending.ShouldSetUserFocus() && Pending.GetUserFocusRecepient() == Focus->GetCachedWidget())
		{
			Pending.CancelFocusRequest();
		}
	}

	int32 X = Rows[Y].IndexOfByKey(Focus);
	const EUINavigation Dir = Event.GetNavigationType();
	const int32 Step = (Dir == EUINavigation::Up || Dir == EUINavigation::Left || Dir == EUINavigation::Previous) ? -1 : 1;
	const bool bHorizontal = Dir == EUINavigation::Left || Dir == EUINavigation::Right;
	const bool bTab = Dir == EUINavigation::Previous || Dir == EUINavigation::Next;
	if (bHorizontal || bTab) X += Step;
	else Y += Step;

	for (; Rows.IsValidIndex(Y); Y += Step)
	{
		const FRow& Row = Rows[Y];
		const int32 Start = bHorizontal || bTab ? X : FMath::Min(X, Row.Num() - 1);
		for (int32 I = Start; Row.IsValidIndex(I); I += (bHorizontal || bTab ? Step : 1))
		{
			if (CanSelect(Row[I].Get())) return FNavigationReply::Explicit(Row[I]->GetCachedWidget());
		}
		if (bHorizontal) break;
		if (bTab && Rows.IsValidIndex(Y + Step)) X = Step > 0 ? 0 : Rows[Y + Step].Num() - 1;
	}
	return FNavigationReply::Stop();
}

FReply UBlasterMenuScreen::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (BackButton.IsValid() && (Event.GetKey() == EKeys::Gamepad_FaceButton_Right || Event.GetKey() == EKeys::Virtual_Gamepad_Back.GetVirtualKey()))
	{
		if (UWidget* Focus = FocusedItem(); IsEditing(Focus))
		{
			if (auto* Key = Cast<UInputKeySelector>(Focus))
			{
				// A keyboard-only selector ignores gamepad releases. Losing focus cancels capture.
				SetUserFocus(GetOwningPlayer());
				Key->SetUserFocus(GetOwningPlayer());
				return FReply::Handled();
			}
			return Super::NativeOnPreviewKeyDown(Geometry, Event);
		}
		if (!Event.IsRepeat() && CanSelect(BackButton.Get())) BackButton->OnClicked.Broadcast();
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

void UBlasterMenuScreen::NativeDestruct()
{
	UpdateHighlight(nullptr);
	CurrentPanel.Reset();
	Rows.Reset();
	ReturnFocus.Reset();
	Super::NativeDestruct();
}
