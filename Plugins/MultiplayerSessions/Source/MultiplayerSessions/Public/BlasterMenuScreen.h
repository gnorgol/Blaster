#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "BlasterMenuScreen.generated.h"

class UButton;
class USizeBox;

/** Shared full-screen layout and Slate focus for the front end and pause menu. */
UCLASS(Abstract)
class MULTIPLAYERSESSIONS_API UBlasterMenuScreen : public UCommonActivatableWidget
{
	GENERATED_BODY()

protected:
	virtual UWidget* ActivePanel() const PURE_VIRTUAL(UBlasterMenuScreen::ActivePanel, return nullptr;);
	virtual void BuildNavigation(UWidget* Panel) PURE_VIRTUAL(UBlasterMenuScreen::BuildNavigation, );
	void AddRow(std::initializer_list<UWidget*> Items);
	void SetBackAction(UWidget* Button, UWidget* Opener = nullptr);
	void RefreshNavigation();
	float MinimumWidth = 1180.f;

	virtual UWidget* NativeGetDesiredFocusTarget() const override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
	virtual void NativeDestruct() override;
	virtual FNavigationReply NativeOnNavigation(const FGeometry& Geometry, const FNavigationEvent& Event, const FNavigationReply& DefaultReply) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	using FRow = TArray<TWeakObjectPtr<UWidget>, TInlineAllocator<3>>;
	TArray<FRow> Rows;
	TWeakObjectPtr<UWidget> CurrentPanel;
	TWeakObjectPtr<UWidget> ReturnFocus;
	TWeakObjectPtr<UButton> BackButton;
	TWeakObjectPtr<UButton> Highlight;
	FButtonStyle OriginalStyle;
	FVector2D LastSize = FVector2D::ZeroVector;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USizeBox> SizeBox_0;

	UWidget* FirstSelectable() const;
	UWidget* FocusedItem() const;
	void UpdateHighlight(UButton* Button);
};
