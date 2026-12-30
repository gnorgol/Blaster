// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BlasterMenuScreen.h"
#include <CommonButtonBase.h>
#include <Components/CanvasPanel.h>
#include <Components/Slider.h>
#include "AnalogSlider.h"
#include "Components/CheckBox.h"
#include "UpscaleMode.h"
#include "DLSSLibrary.h"
#include "NISLibrary.h"
#include "StreamlineLibraryDLSSG.h"
#include "StreamlineLibraryReflex.h"
#include "Blaster/Character/BlasterSkins.h"
#include "MenuInGame.generated.h"




/**
 * 
 */
class UMultiplayerSessionsSubsystem;
class APlayerController;
class UCanvasPanel;
class UVerticalBox;
class UHorizontalBox;
class UButton;
class UInputMappingContext;
class ABlasterCharacter;
class ASlider;
class UTextBlock;
class UComboBoxString;
class UCheckBox;


UCLASS()
class BLASTER_API UMenuInGame : public UBlasterMenuScreen
{
	GENERATED_BODY()
friend class UKeyMappingButton;
public:
	void MenuSetup();

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ResumeButton;

	void BindGraphicUIEvents();
	UFUNCTION(BlueprintCallable)
	void UnbindGraphicUIEvents();
	UFUNCTION(BlueprintCallable)
	void MenuTeardown();


	UPROPERTY(BlueprintReadWrite, VisibleAnywhere, meta = (BindWidget))
	UButton* SettingButton;

	UPROPERTY(BlueprintReadWrite, VisibleAnywhere, meta = (BindWidget))
	UButton* GraphicSettingButton;

	UPROPERTY(BlueprintReadWrite, meta = (BindWidget))
	UCanvasPanel* MenuPanel;
	UPROPERTY(BlueprintReadWrite, meta = (BindWidget))
	UCanvasPanel* SettingPanel;
	UPROPERTY(BlueprintReadWrite, meta = (BindWidget))
	UCanvasPanel* GraphicSettingPanel;
	UPROPERTY(BlueprintReadWrite, meta = (BindWidget))
	UCanvasPanel* ContactMePanel;
	UPROPERTY(BlueprintReadWrite, meta = (BindWidget))
	UCanvasPanel* CreditsPanel;



protected:
	virtual bool Initialize() override;
	virtual UWidget* ActivePanel() const override;
	virtual void BuildNavigation(UWidget* Panel) override;

	UFUNCTION()
		void OnDestroySession(bool bWasSuccessful);
	UFUNCTION()
		void OnPlayerLeftGame();


private:
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
	virtual void NativeDestruct() override;
	void SetupSkinSelector();

	UFUNCTION()
	void OpenStudio();
	void BuildStudio();
	void ShowStylePage(bool bFace);
	bool bFacePage = false;
	UButton* OutfitTab = nullptr;
	UButton* FaceTab = nullptr;
	UButton* Shuffle = nullptr;
	class UBorder* OutfitLine = nullptr;
	class UBorder* FaceLine = nullptr;
	void RefreshStudio();
	void CloseStudio(bool bSave);
	void CaptureStudio();
	void UpdateStudioStatus();
	bool bWaitingForHair = false;

	UPROPERTY(Transient)
	TObjectPtr<UButton> EditSkinButton;
	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> Studio;
	UPROPERTY(Transient)
	TObjectPtr<class UImage> StudioView;
	UPROPERTY(Transient)
	TObjectPtr<class UTextureRenderTarget2D> StudioTarget;

	TWeakObjectPtr<class ASceneCapture2D> StudioCamera;
	TWeakObjectPtr<ABlasterCharacter> StudioPawn;
	FBlasterStyle Draft;
	float StudioYaw = 0.f;
	float CaptureDelay = 0.f;
	bool bPortrait = false;

	// Non-owning references to controls in the persistent WidgetTree.
	struct FStyleRow
	{
		uint8 FBlasterStyle::*Field;
		bool bFace;
		UTextBlock* Label;
		TArray<UButton*> Choices;
		TArray<class UBorder*> Markers;
		UTextBlock* Value;
	};
	TArray<FStyleRow> StyleRows;
	UTextBlock* StudioTitle = nullptr;
	UTextBlock* StudioStatus = nullptr;
	UTextBlock* ZoomLabel = nullptr;
	UButton* RotateLeft = nullptr;
	UButton* RotateRight = nullptr;
	UButton* Zoom = nullptr;
	UButton* RestoreStyle = nullptr;
	UButton* CancelStyle = nullptr;
	UButton* SaveStyle = nullptr;

	void StepSkin(int32 Direction);

	UFUNCTION()
	void PreviousSkin();

	UFUNCTION()
	void NextSkin();

	UPROPERTY(Transient)
	TObjectPtr<UButton> SkinPreviousButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> SkinNextButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SkinName;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SkinLine;

	UPROPERTY(Transient)
	TObjectPtr<class UImage> SkinPortrait;

	UPROPERTY(Transient)
	TObjectPtr<class UBlasterSkinCatalog> SkinOptions;

	int32 SkinIndex = INDEX_NONE;


	UPROPERTY(meta = (BindWidget))
		 UButton* ReturnMainMenuButton;




	UPROPERTY(meta = (BindWidget))
		UButton* ContactMeButton;
	UPROPERTY(meta = (BindWidget))
	UButton* CreditsButton;
	UPROPERTY(meta = (BindWidget))
		UButton* ResetDefaultButton;

	UPROPERTY(meta = (BindWidget))
		UAnalogSlider* MouseSensitivitySlider;
	UPROPERTY(meta = (BindWidget))
		UAnalogSlider* AimSensitivitySlider;
	UPROPERTY(meta = (BindWidget))
		UTextBlock* ValueMouseSensitivityText;
	UPROPERTY(meta = (BindWidget))
		UTextBlock* ValueAimSensitivityText;
		


	UPROPERTY(meta = (BindWidget))
	USlider* NISSharpnessSlider;
	UPROPERTY(meta = (BindWidget))
	USlider* NISResolutionSlider;
	UPROPERTY(meta = (BindWidget))
	UTextBlock* NISResolutionValue;

	UPROPERTY(meta = (BindWidget))
	UTextBlock* ValueNISSharpnessText;

	UPROPERTY(meta = (BindWidget))
	UTextBlock* UpscalingModeWarningText;


	UFUNCTION()
		void ReturnButtonClicked();
	UFUNCTION()
		void SettingButtonClicked();
	UFUNCTION()
		void GraphicSettingButtonClicked();
		void UpdateDisplayResolutionComboBox();
	UFUNCTION()
		void ResetDefaultButtonClicked();
	UFUNCTION()
		void ContactMeButtonClicked();
	UFUNCTION()
		void CreditsButtonClicked();
	UFUNCTION()
		void OnMouseSensitivityValueChanged(float Value);
	UFUNCTION()
		void OnAimSensitivityValueChanged(float Value);
	UFUNCTION()
		void OnQualityComboBoxValueChanged(FString Value, ESelectInfo::Type SelectionType);
	UFUNCTION()
		void OnDisplayModeComboBoxValueChanged(FString Value, ESelectInfo::Type SelectionType);
	UFUNCTION()
		void OnDisplayResolutionComboBoxValueChanged(FString Value, ESelectInfo::Type SelectionType);
	UFUNCTION()
		void OnDisplayMonitorComboBoxValueChanged(FString Value, ESelectInfo::Type SelectionType);
	UPROPERTY(Transient)
	TObjectPtr<class USaveGraphicsSetting> Graphics;
	TArray<EUpscaleMode> Upscalers;
	TArray<UDLSSMode> DLSSModes;
	TArray<UNISMode> NISModes;
	TArray<EStreamlineDLSSGMode> GenerationModes;
	TArray<EStreamlineReflexMode> ReflexModes;
	bool bUpdatingGraphics = false;
	bool bSlidersDirty = false;

	void PopulateNvidiaSettings();
	void UpdateNvidiaRows();
	void UpdateRayTracingRows();
	void UpdateSliderLabels();

	UFUNCTION()
	void OnRayTracingSelection(FString Value, ESelectInfo::Type SelectionType);
	UFUNCTION()
	void OnNvidiaSelection(FString Value, ESelectInfo::Type SelectionType);
	UFUNCTION()
	void OnGraphicsSlider(float Value);
	UFUNCTION()
	void SaveGraphicsSliders();

	UPROPERTY(meta = (BindWidget))
	UComboBoxString* RayTracingComboBox;
	UPROPERTY(meta = (BindWidget))
	UComboBoxString* RayLightingComboBox;
	UPROPERTY(meta = (BindWidget))
	UComboBoxString* FrameGenerationComboBox;
	UPROPERTY(meta = (BindWidget))
	UComboBoxString* DLSSPresetComboBox;
	UPROPERTY(meta = (BindWidget))
	UComboBoxString* ReconstructionComboBox;
	UPROPERTY(meta = (BindWidget))
	UComboBoxString* ReflexComboBox;
	UPROPERTY(meta = (BindWidget))
	UComboBoxString* VibranceComboBox;
	UPROPERTY(meta = (BindWidget))
	USlider* VibranceIntensitySlider;
	UPROPERTY(meta = (BindWidget))
	UTextBlock* VibranceIntensityValue;
	UPROPERTY(meta = (BindWidget))
	USlider* VibranceSaturationSlider;
	UPROPERTY(meta = (BindWidget))
	UTextBlock* VibranceSaturationValue;

	UPROPERTY()
		UMultiplayerSessionsSubsystem* MultiplayerSessionsSubsystem;

	UPROPERTY()
		APlayerController* PlayerController;


	UPROPERTY(meta = (BindWidget))
		UVerticalBox* SettingBox;
	UPROPERTY(meta = (BindWidget))
		UComboBoxString* QualityComboBox;
	UPROPERTY(meta = (BindWidget))
		UComboBoxString* DisplayModeComboBox;
	UPROPERTY(meta = (BindWidget))
		UComboBoxString* DisplayResolutionComboBox;
	UPROPERTY(meta = (BindWidget))
		UComboBoxString* DisplayMonitorComboBox;
	UPROPERTY(meta = (BindWidget))
		UComboBoxString* UpscalingModeComboBox;
	UPROPERTY(meta = (BindWidget))
		UComboBoxString* DLSSModeComboBox;
	UPROPERTY(meta = (BindWidget))
		UComboBoxString* NISModeComboBox;
	UPROPERTY(meta = (BindWidget))
		UHorizontalBox* DLSSModeBox;
	UPROPERTY(meta = (BindWidget))
		UHorizontalBox* NISModeBox;
	UPROPERTY(meta = (BindWidget))
		UHorizontalBox* NISSharpnessBox;
	UPROPERTY(meta = (BindWidget))
	UHorizontalBox* NvidiaFrameGenerationBox;
	UPROPERTY(meta = (BindWidget))
	UButton* LinkedinLogoButton;
	UPROPERTY(meta = (BindWidget))
	UButton* DeadghostInteractiveEpicGamesLogoButton;

	void ClearSettingBox();

	UFUNCTION(BlueprintCallable)
		void ShowMenuPanel(ESlateVisibility bShow);
	UFUNCTION(BlueprintCallable)
		void ShowSettingPanel(ESlateVisibility bShow);
	UFUNCTION(BlueprintCallable)
	void ShowContactMePanel(ESlateVisibility bShow);
	UFUNCTION(BlueprintCallable)
	void ShowCreditsPanel(ESlateVisibility bShow);
	UFUNCTION(BlueprintCallable)
	void ShowGraphicSettingPanel(ESlateVisibility bShow);

	UPROPERTY(EditAnywhere, Category = HUD)
		TSubclassOf<class UUserWidget> KeyMappingButtonClass;

	UPROPERTY()
		ABlasterCharacter* BlasterCharacter;

	UPROPERTY()
	TArray<FString> DisplayList;

	bool IsWindowOnMonitor(FVector2D WindowPosition, FMonitorInfo MonitorInfo);

	void ShowDLSSModeBox(bool bShow);
	void ShowNISModeBox(bool bShow);

	FString GetDisplayNameForDLSSMode(UDLSSMode DLSSMode);

	FString GetDisplayNameForNISMode(UNISMode NISMode);

	FString GetDisplayNameForUpscaleMode(EUpscaleMode UpscaleMode);


	//Text DlssMode
	const FString DLSSOffText = NSLOCTEXT("DLSS", "DLSSOff", "Off").ToString();
	const FString DLSSAutoText = NSLOCTEXT("DLSS", "DLSSAuto", "Auto").ToString();
	const FString DLSSQualityText = NSLOCTEXT("DLSS", "DLSSQuality", "Quality").ToString();
	const FString DLSSUltraQualityText = NSLOCTEXT("DLSS", "DLSSUltraQuality", "Ultra Quality").ToString();
	const FString DLSSPerformanceText = NSLOCTEXT("DLSS", "DLSSPerformance", "Performance").ToString();
	const FString DLSSUltraPerformanceText = NSLOCTEXT("DLSS", "DLSSUltraPerformance", "Ultra Performance").ToString();
	const FString DLSSBalancedText = NSLOCTEXT("DLSS", "DLSSBalanced", "Balanced").ToString();
	const FString DLSSDLAAText = NSLOCTEXT("DLSS", "DLSSDLAA", "DLAA").ToString();

	//Text NISMode
	const FString NISOffText = NSLOCTEXT("NIS", "NISOff", "Off").ToString();
	const FString NISUltraQualityText = NSLOCTEXT("NIS", "NISUltraQuality", "Ultra Quality").ToString();
	const FString NISQualityText = NSLOCTEXT("NIS", "NISQuality", "Quality").ToString();
	const FString NISPerformanceText = NSLOCTEXT("NIS", "NISPerformance", "Performance").ToString();
	const FString NISBalancedText = NSLOCTEXT("NIS", "NISBalanced", "Balanced").ToString();
	const FString NISCustomText = NSLOCTEXT("NIS", "NISCustome", "Custom").ToString();

	//Text UpscaleMode
	const FString UpscaleDefaultText = NSLOCTEXT("Upscale", "UpscaleDefault", "Default").ToString();
	const FString UpscaleDLSSText = NSLOCTEXT("Upscale", "UpscaleDLSS", "DLSS").ToString();
	const FString UpscaleNISText = NSLOCTEXT("Upscale", "UpscaleNIS", "Image Scaling").ToString();
};
