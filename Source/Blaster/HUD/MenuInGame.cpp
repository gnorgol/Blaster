// Fill out your copyright notice in the Description page of Project Settings.


#include "MenuInGame.h"
#include "Blaster/GameMode/BlasterGameMode.h"
#include "Blaster/PlayerController/BlasterLobbyPlayerController.h"
#include "GameFramework/PlayerController.h"
#include "Components/Button.h"
#include "MultiplayerSessionsSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include <Blaster/Character/BlasterCharacter.h>
#include "InputMappingContext.h"
#include "Blaster/Input/InputMappingUtils.h"
#include "KeyMappingButton.h"
#include "Components/InputKeySelector.h"
#include <Components/TextBlock.h>
#include <Components/VerticalBox.h>
#include <Components/HorizontalBox.h>
#include <Components/ComboBoxString.h>
#include "Components/ScaleBox.h"
#include <Components/Slider.h>
#include "PlayerMappableKeySettings.h"
#include <EnhancedInputSubsystems.h>
#include <Blaster/PlayerController/SaveInputMapping.h>
#include <Blaster/PlayerController/SaveSensitivity.h>
#include <Kismet/GameplayStatics.h>
#define WIN32_LEAN_AND_MEAN
#define NOGDI
#define NOMINMAX
#include <windows.h>
#include "GameFramework/GameUserSettings.h"
#include <Engine/GameEngine.h>
#include "Kismet/KismetSystemLibrary.h"
#include "GenericPlatform/GenericApplication.h"
#include <SetupAPI.h>
#include "UpscaleMode.h"
#include "DLSSLibrary.h"
#include "NISLibrary.h"
#include "StreamlineLibraryDLSSG.h"
#include "SaveGraphicsSetting.h"
#include "Blueprint/WidgetTree.h"

namespace
{
	FText ExitButtonLabel(const APlayerController* PC)
	{
		if (PC && PC->IsA<ABlasterLobbyPlayerController>())
			return NSLOCTEXT("BlasterMenu", "Quit", "Quit game");
		if (PC && PC->GetNetMode() == NM_Client)
			return NSLOCTEXT("BlasterMenu", "Leave", "Leave match");
		return NSLOCTEXT("BlasterMenu", "Lobby", "Return to lobby");
	}
}

void UMenuInGame::MenuSetup()
{
    AddToViewport(10);
    SetVisibility(ESlateVisibility::Visible);
    SetIsFocusable(true);

    UWorld* World = GetWorld();
    if (World)
    {
        PlayerController = PlayerController == nullptr ? World->GetFirstPlayerController() : PlayerController;
        if (PlayerController)
        {
            FInputModeGameAndUI InputModeData;
            InputModeData.SetWidgetToFocus(TakeWidget());
            PlayerController->SetInputMode(InputModeData);
            PlayerController->bShowMouseCursor = true;
            BlasterCharacter = Cast<ABlasterCharacter>(GetOwningPlayerPawn());
            if (BlasterCharacter)
            {
                BlasterCharacter->bDisableGameplayInput = true;
            }
        }
    }
    if (auto* Label = Cast<UTextBlock>(GetWidgetFromName(TEXT("ReturnText"))))
    {
        Label->SetText(ExitButtonLabel(PlayerController));
    }
    if (ReturnMainMenuButton && !ReturnMainMenuButton->OnClicked.IsBound())
    {
        ReturnMainMenuButton->OnClicked.AddDynamic(this, &UMenuInGame::ReturnButtonClicked);
    }
    if (SettingButton && !SettingButton->OnClicked.IsBound())
    {
        SettingButton->OnClicked.AddDynamic(this, &UMenuInGame::SettingButtonClicked);
    }
    if (GraphicSettingButton && !GraphicSettingButton->OnClicked.IsBound())
    {
        GraphicSettingButton->OnClicked.AddDynamic(this, &UMenuInGame::GraphicSettingButtonClicked);
    }
    if (ContactMeButton && !ContactMeButton->OnClicked.IsBound())
    {
        ContactMeButton->OnClicked.AddDynamic(this, &UMenuInGame::ContactMeButtonClicked);
    }
    if (CreditsButton && !CreditsButton->OnClicked.IsBound())
    {
        CreditsButton->OnClicked.AddDynamic(this, &UMenuInGame::CreditsButtonClicked);
    }
    if (ResetDefaultButton && !ResetDefaultButton->OnClicked.IsBound())
    {
        ResetDefaultButton->OnClicked.AddDynamic(this, &UMenuInGame::ResetDefaultButtonClicked);
    }
    if (MouseSensitivitySlider && !MouseSensitivitySlider->OnValueChanged.IsBound())
    {
        MouseSensitivitySlider->OnValueChanged.AddDynamic(this, &UMenuInGame::OnMouseSensitivityValueChanged);
    }
    if (AimSensitivitySlider && !AimSensitivitySlider->OnValueChanged.IsBound())
    {
        AimSensitivitySlider->OnValueChanged.AddDynamic(this, &UMenuInGame::OnAimSensitivityValueChanged);
    }

	

    UGameInstance* GameInstance = GetGameInstance();
    if (GameInstance)
    {
        MultiplayerSessionsSubsystem = GameInstance->GetSubsystem<UMultiplayerSessionsSubsystem>();
    }
	//Activate widget
	UCommonActivatableWidget::ActivateWidget();
}

void UMenuInGame::BindGraphicUIEvents()
{
	if (QualityComboBox && !QualityComboBox->OnSelectionChanged.IsBound())
	{
		QualityComboBox->OnSelectionChanged.AddDynamic(this, &UMenuInGame::OnQualityComboBoxValueChanged);
	}
	if (DisplayModeComboBox && !DisplayModeComboBox->OnSelectionChanged.IsBound())
	{
		DisplayModeComboBox->OnSelectionChanged.AddDynamic(this, &UMenuInGame::OnDisplayModeComboBoxValueChanged);
	}
	if (DisplayResolutionComboBox && !DisplayResolutionComboBox->OnSelectionChanged.IsBound())
	{
		DisplayResolutionComboBox->OnSelectionChanged.AddDynamic(this, &UMenuInGame::OnDisplayResolutionComboBoxValueChanged);
	}
	if (DisplayMonitorComboBox && !DisplayMonitorComboBox->OnSelectionChanged.IsBound())
	{
		DisplayMonitorComboBox->OnSelectionChanged.AddDynamic(this, &UMenuInGame::OnDisplayMonitorComboBoxValueChanged);
	}
	for (UComboBoxString* Combo : {RayTracingComboBox, RayLightingComboBox})
	{
		Combo->OnSelectionChanged.AddUniqueDynamic(this, &ThisClass::OnRayTracingSelection);
	}
	for (UComboBoxString* Combo : {UpscalingModeComboBox, DLSSModeComboBox, NISModeComboBox, FrameGenerationComboBox,
		ReflexComboBox, DLSSPresetComboBox, ReconstructionComboBox, VibranceComboBox})
	{
		Combo->OnSelectionChanged.AddUniqueDynamic(this, &ThisClass::OnNvidiaSelection);
	}
	for (USlider* Slider : {NISSharpnessSlider, NISResolutionSlider, VibranceIntensitySlider, VibranceSaturationSlider})
	{
		Slider->OnValueChanged.AddUniqueDynamic(this, &ThisClass::OnGraphicsSlider);
		Slider->OnMouseCaptureEnd.AddUniqueDynamic(this, &ThisClass::SaveGraphicsSliders);
	}
}

void UMenuInGame::UnbindGraphicUIEvents()
{
	if (QualityComboBox && QualityComboBox->OnSelectionChanged.IsBound())
	{
		QualityComboBox->OnSelectionChanged.RemoveDynamic(this, &UMenuInGame::OnQualityComboBoxValueChanged);
	}
	if (DisplayModeComboBox && DisplayModeComboBox->OnSelectionChanged.IsBound())
	{
		DisplayModeComboBox->OnSelectionChanged.RemoveDynamic(this, &UMenuInGame::OnDisplayModeComboBoxValueChanged);
	}
	if (DisplayResolutionComboBox && DisplayResolutionComboBox->OnSelectionChanged.IsBound())
	{
		DisplayResolutionComboBox->OnSelectionChanged.RemoveDynamic(this, &UMenuInGame::OnDisplayResolutionComboBoxValueChanged);
	}
	if (DisplayMonitorComboBox && DisplayMonitorComboBox->OnSelectionChanged.IsBound())
	{
		DisplayMonitorComboBox->OnSelectionChanged.RemoveDynamic(this, &UMenuInGame::OnDisplayMonitorComboBoxValueChanged);
	}
	SaveGraphicsSliders();
	for (UComboBoxString* Combo : {RayTracingComboBox, RayLightingComboBox})
	{
		Combo->OnSelectionChanged.RemoveDynamic(this, &ThisClass::OnRayTracingSelection);
	}
	for (UComboBoxString* Combo : {UpscalingModeComboBox, DLSSModeComboBox, NISModeComboBox, FrameGenerationComboBox,
		ReflexComboBox, DLSSPresetComboBox, ReconstructionComboBox, VibranceComboBox})
	{
		Combo->OnSelectionChanged.RemoveDynamic(this, &ThisClass::OnNvidiaSelection);
	}
	for (USlider* Slider : {NISSharpnessSlider, NISResolutionSlider, VibranceIntensitySlider, VibranceSaturationSlider})
	{
		Slider->OnValueChanged.RemoveDynamic(this, &ThisClass::OnGraphicsSlider);
		Slider->OnMouseCaptureEnd.RemoveDynamic(this, &ThisClass::SaveGraphicsSliders);
	}
}

void UMenuInGame::MenuTeardown()
{
	UnbindGraphicUIEvents();
	DeactivateWidget();
	RemoveFromParent();
	UWorld* World = GetWorld();

	if (World)
	{
		PlayerController = PlayerController == nullptr ? World->GetFirstPlayerController() : PlayerController;
		if (PlayerController)
		{
			FInputModeGameOnly InputModeData;
			PlayerController->SetInputMode(InputModeData);
			PlayerController->bShowMouseCursor = false;
			ABlasterCharacter* BlastCharacter = Cast<ABlasterCharacter>(GetOwningPlayerPawn());
			if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer());
				Subsystem && BlastCharacter && BlastCharacter->BlastCharacterMappingContext)
			{
				USaveInputMapping* SaveGameInstance = Cast<USaveInputMapping>(UGameplayStatics::CreateSaveGameObject(USaveInputMapping::StaticClass()));

				SaveGameInstance = Cast<USaveInputMapping>(UGameplayStatics::LoadGameFromSlot(TEXT("BlasterInputMapping"), 0));

				if (SaveGameInstance && !SaveGameInstance->EnhancedActionMappings.IsEmpty())
				{
					//No need to save the mapping context, it is already saved in the save game instance
					BlasterInput::ReplaceMappings(*BlastCharacter->BlastCharacterMappingContext, SaveGameInstance->EnhancedActionMappings);

				}
				else
				{
					//Save the mapping context
					SaveGameInstance = Cast<USaveInputMapping>(UGameplayStatics::CreateSaveGameObject(USaveInputMapping::StaticClass()));
					SaveGameInstance->EnhancedActionMappings = BlastCharacter->BlastCharacterMappingContext->GetMappings();
					Subsystem->AddMappingContext(BlastCharacter->BlastCharacterMappingContext, 0);

				}
			}
			
			if (BlastCharacter)
			{
				BlastCharacter->bDisableGameplayInput = false;
			}
		}
	}
	if (ReturnMainMenuButton && ReturnMainMenuButton->OnClicked.IsBound())
	{
		ReturnMainMenuButton->OnClicked.RemoveDynamic(this, &UMenuInGame::ReturnButtonClicked);
	}
	if (SettingButton && SettingButton->OnClicked.IsBound())
	{
		SettingButton->OnClicked.RemoveDynamic(this, &UMenuInGame::SettingButtonClicked);
	}
	ShowMenuPanel(ESlateVisibility::Visible);
	ShowSettingPanel(ESlateVisibility::Hidden);
	ShowContactMePanel(ESlateVisibility::Hidden);
	ShowCreditsPanel(ESlateVisibility::Hidden);
	ShowGraphicSettingPanel(ESlateVisibility::Hidden);

	if (MultiplayerSessionsSubsystem && MultiplayerSessionsSubsystem->MultiplayerOnDestroySessionComplete.IsAlreadyBound(this, &UMenuInGame::OnDestroySession))
	{
		MultiplayerSessionsSubsystem->MultiplayerOnDestroySessionComplete.RemoveDynamic(this, &UMenuInGame::OnDestroySession);
	}

}

bool UMenuInGame::Initialize()
{
	if (!Super::Initialize())
	{
		return false;
	}
	BuildHairQualityRow();
	if (ResumeButton)
	{
		ResumeButton->OnClicked.AddUniqueDynamic(this, &ThisClass::MenuTeardown);
	}
	return true;
}

void UMenuInGame::OnDestroySession(bool bWasSuccessful)
{
	// A direct IP join may not have a named online session to destroy.
	MenuTeardown();
	if (PlayerController) PlayerController->ClientReturnToMainMenuWithTextReason(FText());
}

void UMenuInGame::OnPlayerLeftGame()
{
	if (MultiplayerSessionsSubsystem)
	{
		MultiplayerSessionsSubsystem->MultiplayerOnDestroySessionComplete.AddUniqueDynamic(this, &ThisClass::OnDestroySession);
		MultiplayerSessionsSubsystem->DestroySession();
	}
	else OnDestroySession(false);
}

void UMenuInGame::ReturnButtonClicked()
{
	if (!PlayerController) return;
	if (PlayerController->IsA<ABlasterLobbyPlayerController>())
	{
		UKismetSystemLibrary::QuitGame(this, PlayerController, EQuitPreference::Quit, false);
		return;
	}

	UWorld* World = GetWorld();
	if (World->GetNetMode() != NM_Client)
	{
		MenuTeardown();
		if (World->GetNetMode() == NM_Standalone)
		{
			UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/CommandDeck"));
			return;
		}
		auto* GM = World->GetAuthGameMode<ABlasterGameMode>();
		if (!GM || !GM->ReturnCrewToDeck()) MenuSetup();
		return;
	}

	if (auto* Player = Cast<ABlasterCharacter>(GetOwningPlayerPawn()))
	{
		ReturnMainMenuButton->SetIsEnabled(false);
		Player->OnLeftGame.AddUniqueDynamic(this, &ThisClass::OnPlayerLeftGame);
		Player->ServerLeaveGame();
	}
	else OnPlayerLeftGame();
}

void UMenuInGame::SettingButtonClicked()
{
	ResetDefaultButton->SetIsEnabled(IsValid(BlasterCharacter));
	ShowMenuPanel(ESlateVisibility::Hidden);
	ShowSettingPanel(ESlateVisibility::Visible);
	int32 index = 0;

	if (BlasterCharacter)
	{
		for (const FEnhancedActionKeyMapping Mapping : BlasterCharacter->BlastCharacterMappingContext->GetMappings())
		{
			UKeyMappingButton* KeyMappingButton = CreateWidget<UKeyMappingButton>(this, KeyMappingButtonClass);
			if (KeyMappingButton)
			{
				UPlayerMappableKeySettings* PlayerMappableKeySettings = Mapping.GetPlayerMappableKeySettings();
				if (PlayerMappableKeySettings)
				{
					FText ActionName = Mapping.GetPlayerMappableKeySettings()->DisplayName;
					KeyMappingButton->InputKey1->SetSelectedKey(Mapping.Key);
					KeyMappingButton->KeyLabelText->SetText(ActionName);
					SettingBox->AddChild(KeyMappingButton);
					KeyMappingButton->KeyIndex = index;
				}

			}
			index++;

		}
		float MouseSensitivity = BlasterCharacter->GetSensitivity();
		float AimSensitivity = BlasterCharacter->GetAimSensitivity();
		if (MouseSensitivitySlider)
		{
			MouseSensitivitySlider->SetValue(MouseSensitivity);
		}
		if (AimSensitivitySlider)
		{
			AimSensitivitySlider->SetValue(AimSensitivity);
		}
		//Set Value Text
		if (ValueMouseSensitivityText)
		{
			ValueMouseSensitivityText->SetText(FText::AsNumber(MouseSensitivity));
		}
		if (ValueAimSensitivityText)
		{
			ValueAimSensitivityText->SetText(FText::AsNumber(AimSensitivity));
		}
		
	}
	
}

void UMenuInGame::GraphicSettingButtonClicked()
{
	UnbindGraphicUIEvents();
	ShowMenuPanel(ESlateVisibility::Hidden);
	ShowGraphicSettingPanel(ESlateVisibility::Visible);
	// The indices match the engine's scalability levels, independently of the display language.
	QualityComboBox->ClearOptions();
	QualityComboBox->AddOption(NSLOCTEXT("InGameMenu", "QualityLow", "Low").ToString());
	QualityComboBox->AddOption(NSLOCTEXT("InGameMenu", "QualityMedium", "Medium").ToString());
	QualityComboBox->AddOption(NSLOCTEXT("InGameMenu", "QualityHigh", "High").ToString());
	QualityComboBox->AddOption(NSLOCTEXT("InGameMenu", "QualityEpic", "Epic").ToString());
	QualityComboBox->SetSelectedIndex(UGameUserSettings::GetGameUserSettings()->ScalabilityQuality.GetSingleQualityLevel());

	DisplayModeComboBox->ClearOptions();
	DisplayModeComboBox->AddOption(NSLOCTEXT("InGameMenu", "BorderlessMode", "Windowed Fullscreen").ToString());
	DisplayModeComboBox->AddOption(NSLOCTEXT("InGameMenu", "WindowMode", "Windowed").ToString());
	const bool bWindowed = UGameUserSettings::GetGameUserSettings()->GetFullscreenMode() == EWindowMode::Windowed;
	DisplayModeComboBox->SetSelectedIndex(bWindowed ? 1 : 0);
	DisplayResolutionComboBox->SetIsEnabled(bWindowed);
	//Set Display Resolution
	UpdateDisplayResolutionComboBox();
	//Set Display Monitor
	if (DisplayMonitorComboBox)
	{
		
		FDisplayMetrics DisplayMetrics;
		FSlateApplication::Get().GetDisplayMetrics(DisplayMetrics);
		DisplayMonitorComboBox->ClearOptions();
		const FVector2D WindowPosition = GEngine->GameViewport->GetWindow()->GetPositionInScreen();
		int32 CurrentMonitor = INDEX_NONE;
		int32 PrimaryMonitor = 0;
		for (int32 Index = 0; Index < DisplayMetrics.MonitorInfo.Num(); ++Index)
		{
			const FMonitorInfo& Monitor = DisplayMetrics.MonitorInfo[Index];
			DisplayMonitorComboBox->AddOption(Monitor.Name);
			if (Monitor.bIsPrimary)
			{
				PrimaryMonitor = Index;
			}
			if (IsWindowOnMonitor(WindowPosition, Monitor))
			{
				CurrentMonitor = Index;
			}
		}
		const bool bHasMonitor = !DisplayMetrics.MonitorInfo.IsEmpty();
		DisplayMonitorComboBox->SetIsEnabled(bHasMonitor);
		if (bHasMonitor)
		{
			DisplayMonitorComboBox->SetSelectedIndex(CurrentMonitor == INDEX_NONE ? PrimaryMonitor : CurrentMonitor);
		}
		else
		{
			DisplayMonitorComboBox->AddOption(NSLOCTEXT("InGameMenu", "NoMonitor", "Unavailable").ToString());
			DisplayMonitorComboBox->SetSelectedIndex(0);
		}
		//Get real name of the monitor
		//GUID MonitorClassGuid = { 0x4d36e96e, 0xe325, 0x11ce, {0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18} };
		//HDEVINFO hDevInfo = SetupDiGetClassDevs(&MonitorClassGuid, NULL, NULL, DIGCF_PRESENT);
		////int32 MonitorCount = -1;
		//if (hDevInfo != INVALID_HANDLE_VALUE)
		//{
		//	
		//	SP_DEVINFO_DATA DeviceInfoData;
		//	DeviceInfoData.cbSize = sizeof(SP_DEVINFO_DATA);
		//	for (DWORD i = 0;SetupDiEnumDeviceInfo(hDevInfo, i, &DeviceInfoData); i++)
		//	{
		//		//MonitorCount++;
		//		DWORD DataT;
		//		LPTSTR buffer = NULL;
		//		DWORD buffersize = 0;

		//		while (!SetupDiGetDeviceRegistryProperty(
		//			hDevInfo,
		//			&DeviceInfoData,
		//			SPDRP_FRIENDLYNAME,
		//			&DataT,
		//			(PBYTE)buffer,
		//			buffersize,
		//			&buffersize))
		//		{
		//			if (GetLastError() == ERROR_INSUFFICIENT_BUFFER)
		//			{
		//				if (buffer) LocalFree(buffer);
		//				buffer = (LPTSTR)LocalAlloc(LPTR, buffersize * 2);
		//			}
		//			else
		//			{
		//				break;
		//			}
		//		}
		//		if (buffer)
		//		{
		//			FRegexPattern Pattern(TEXT("\\((.*)\\)"));
		//			FRegexMatcher Matcher(Pattern, buffer);
		//			if (Matcher.FindNext())
		//			{
		//				FString MonitorName = Matcher.GetCaptureGroup(1);
		//				DisplayMonitorComboBox->AddOption(MonitorName);
		//				UE_LOG(LogTemp, Warning, TEXT("Monitor Name: %s"), *MonitorName);
		//			}
		//			else
		//			{
		//				DisplayMonitorComboBox->AddOption(buffer);
		//			}
		//			//DisplayList.Add(DisplayMetrics.MonitorInfo[MonitorCount].Name);
		//			//DisplayMonitorComboBox->AddOption(buffer);

		//			GEngine->AddOnScreenDebugMessage(-1, 25.f, FColor::Green, FString::Printf(TEXT("Monitor Name: %s"), *FString(buffer)));
		//			GEngine->AddOnScreenDebugMessage(-1, 25.f, FColor::Red, FString::Printf(TEXT("Monitor Name: %s"), *DisplayMetrics.MonitorInfo[i].Name));
		//			//GEngine->AddOnScreenDebugMessage(-1, 25.f, FColor::Red, FString::Printf(TEXT("i = %d"), MonitorCount));
		//			if (DisplayMetrics.MonitorInfo[i].bIsPrimary)
		//			{
		//				UE_LOG(LogTemp, Warning, TEXT("Primary Monitor Name: %s"), *DisplayMetrics.MonitorInfo[i].Name);
		//				DisplayMonitorComboBox->SetSelectedIndex(i);
		//			}
		//			LocalFree(buffer);
		//		}
		//	}
		//	SetupDiDestroyDeviceInfoList(hDevInfo);

		//}
	}
	PopulateNvidiaSettings();
	if (HairQualityComboBox)
	{
		// Combo boxes store strings. Resolve them in the current language every time the page opens.
		TGuardValue<bool> Updating(bUpdatingGraphics, true);
		HairQualityComboBox->ClearOptions();
		HairQualityComboBox->AddOption(NSLOCTEXT("BlasterMenu", "HairPerformance", "Performance").ToString());
		HairQualityComboBox->AddOption(NSLOCTEXT("BlasterMenu", "HairBalanced", "Balanced").ToString());
		HairQualityComboBox->AddOption(NSLOCTEXT("BlasterMenu", "HairUltra", "Ultra").ToString());
		HairQualityComboBox->SetSelectedIndex(int32(Graphics->HairQuality));
	}
	BindGraphicUIEvents();

}

void UMenuInGame::UpdateDisplayResolutionComboBox()
{
	if (DisplayResolutionComboBox)
	{
		FIntPoint CurrentDisplayResolution = UGameUserSettings::GetGameUserSettings()->GetScreenResolution();
		FString CurrentDisplayResolutionString = FString::Printf(TEXT("%d x %d"), CurrentDisplayResolution.X, CurrentDisplayResolution.Y);
		TArray<FIntPoint> Resolutions;
		UKismetSystemLibrary::GetSupportedFullscreenResolutions(Resolutions);
		DisplayResolutionComboBox->ClearOptions();
		for (auto It = Resolutions.rbegin(); It != Resolutions.rend(); ++It)
		{
			FIntPoint Resolution = *It;
			FString ResolutionString = FString::Printf(TEXT("%d x %d"), Resolution.X, Resolution.Y);
			DisplayResolutionComboBox->AddOption(ResolutionString);
		}
		DisplayResolutionComboBox->SetSelectedOption(CurrentDisplayResolutionString);
	}
}

void UMenuInGame::ResetDefaultButtonClicked()
{
	if (!IsValid(BlasterCharacter))
	{
		return;
	}
	int32 index = 0;
	if (BlasterCharacter)
	{
		//Detect if the keyborad is an AZERTY keyboard or a QWERTY keyboard
		switch (PRIMARYLANGID(HIWORD(GetKeyboardLayout(0))))
		{
		case LANG_FRENCH:
			BlasterInput::ReplaceMappings(*BlasterCharacter->BlastCharacterMappingContext, BlasterCharacter->BlastCharacterMappingContextAZERTY->GetMappings());
			break;
		case LANG_ENGLISH:
			BlasterInput::ReplaceMappings(*BlasterCharacter->BlastCharacterMappingContext, BlasterCharacter->BlastCharacterMappingContextQWERTY->GetMappings());
			break;
		default:
			BlasterInput::ReplaceMappings(*BlasterCharacter->BlastCharacterMappingContext, BlasterCharacter->BlastCharacterMappingContextQWERTY->GetMappings());
			break;
		}
		//Set slider to default sensitivity
		if (MouseSensitivitySlider)
		{
			MouseSensitivitySlider->SetValue(BlasterCharacter->GetDefaultSensitivity());
			ValueMouseSensitivityText->SetText(FText::AsNumber(MouseSensitivitySlider->GetValue()));
		}
		if (AimSensitivitySlider)
		{
			AimSensitivitySlider->SetValue(BlasterCharacter->GetDefaultAimSensitivity());
			ValueAimSensitivityText->SetText(FText::AsNumber(AimSensitivitySlider->GetValue()));
		}

	}
	if (SettingBox)
	{
		SettingBox->ClearChildren();
	}
	for (const FEnhancedActionKeyMapping Mapping : BlasterCharacter->BlastCharacterMappingContext->GetMappings())
	{
		UKeyMappingButton* KeyMappingButton = CreateWidget<UKeyMappingButton>(this, KeyMappingButtonClass);
		if (KeyMappingButton)
		{
			UPlayerMappableKeySettings* PlayerMappableKeySettings = Mapping.GetPlayerMappableKeySettings();
			if (PlayerMappableKeySettings)
			{
				FText ActionName = Mapping.GetPlayerMappableKeySettings()->DisplayName;
				KeyMappingButton->InputKey1->SetSelectedKey(Mapping.Key);
				KeyMappingButton->KeyLabelText->SetText(ActionName);
				SettingBox->AddChild(KeyMappingButton);
				KeyMappingButton->KeyIndex = index;
			}

		}
		index++;
	}



	RefreshNavigation();
	//Save the mapping context
	USaveInputMapping* SaveGameInstance = Cast<USaveInputMapping>(UGameplayStatics::CreateSaveGameObject(USaveInputMapping::StaticClass()));
	SaveGameInstance->EnhancedActionMappings = BlasterCharacter->BlastCharacterMappingContext->GetMappings();
	UGameplayStatics::SaveGameToSlot(SaveGameInstance, TEXT("BlasterInputMapping"), 0);
}

void UMenuInGame::ContactMeButtonClicked()
{
	ShowMenuPanel(ESlateVisibility::Hidden);
	ShowContactMePanel(ESlateVisibility::Visible);

	//Set focus on the contact me panel

}

void UMenuInGame::CreditsButtonClicked()
{
	ShowMenuPanel(ESlateVisibility::Hidden);
	ShowCreditsPanel(ESlateVisibility::Visible);

	//Set focus on the credits panel
}

void UMenuInGame::OnMouseSensitivityValueChanged(float Value)
{
	if (BlasterCharacter)
	{
		BlasterCharacter->SetSensitivity(Value);
		if (ValueMouseSensitivityText)
		{
			ValueMouseSensitivityText->SetText(FText::AsNumber(Value));
		}
		//Save the sensitivity
		USaveSensitivity* SaveGameInstance = Cast<USaveSensitivity>(UGameplayStatics::CreateSaveGameObject(USaveSensitivity::StaticClass()));
		SaveGameInstance->MouseSensitivity = Value;
		SaveGameInstance->AimSensitivity = BlasterCharacter->GetAimSensitivity();
		UGameplayStatics::SaveGameToSlot(SaveGameInstance, TEXT("BlasterSensitivity"), 0);
	}
}

void UMenuInGame::OnAimSensitivityValueChanged(float Value)
{
	if (BlasterCharacter)
	{
		BlasterCharacter->SetAimSensitivity(Value);
		if (ValueAimSensitivityText)
		{
			ValueAimSensitivityText->SetText(FText::AsNumber(Value));
		}
		//Save the sensitivity
		USaveSensitivity* SaveGameInstance = Cast<USaveSensitivity>(UGameplayStatics::CreateSaveGameObject(USaveSensitivity::StaticClass()));
		SaveGameInstance->AimSensitivity = Value;
		SaveGameInstance->MouseSensitivity = BlasterCharacter->GetSensitivity();
		UGameplayStatics::SaveGameToSlot(SaveGameInstance, TEXT("BlasterSensitivity"), 0);
	}
}

void UMenuInGame::BuildHairQualityRow()
{
	if (HairQualityComboBox || !QualityComboBox) return;
	auto* Reference = Cast<UHorizontalBox>(QualityComboBox->GetParent());
	auto* List = Reference ? Cast<UVerticalBox>(Reference->GetParent()) : nullptr;
	auto* Title = Reference ? Cast<UTextBlock>(Reference->GetChildAt(0)) : nullptr;
	if (!List || !Title) return;

	// Use the same slot sizing and theme as the existing quality row, before Slate builds the list.
	auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
	auto* Label = WidgetTree->ConstructWidget<UTextBlock>();
	Label->SetFont(Title->GetFont());
	Label->SetColorAndOpacity(Title->GetColorAndOpacity());
	Label->SetText(NSLOCTEXT("BlasterMenu", "HairQuality", "Hair quality"));
	Row->AddChild(Label, Title->Slot);
	HairQualityComboBox = NewObject<UComboBoxString>(WidgetTree, UComboBoxString::StaticClass(),
		TEXT("HairQualityComboBox"), RF_Transient, QualityComboBox);
	HairQualityComboBox->Slot = nullptr;
	HairQualityComboBox->OnSelectionChanged.Clear();
	HairQualityComboBox->OnSelectionChanged.AddDynamic(this, &ThisClass::OnHairQualityChanged);
	Row->AddChild(HairQualityComboBox, QualityComboBox->Slot);
	List->InsertChildAt(List->GetChildIndex(Reference) + 1, Row, Reference->Slot);
}

void UMenuInGame::OnHairQualityChanged(FString Value, ESelectInfo::Type SelectionType)
{
	if (!Graphics || bUpdatingGraphics || !HairQualityComboBox) return;
	const int32 Index = HairQualityComboBox->FindOptionIndex(Value);
	if (Index < 0 || Index > int32(EBlasterHairQuality::Ultra) || Index == int32(Graphics->HairQuality)) return;
	Graphics->HairQuality = static_cast<EBlasterHairQuality>(Index);
	if (auto* Subsystem = GetWorld()->GetSubsystem<UBlasterGraphicsSubsystem>())
	{
		Subsystem->SetHairQuality(Graphics->HairQuality);
	}
	Graphics->Save();
}

void UMenuInGame::OnQualityComboBoxValueChanged(FString Value, ESelectInfo::Type SelectionType)
{
	const int32 Quality = QualityComboBox->FindOptionIndex(Value);
	if (Quality != INDEX_NONE)
	{
		UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
		Settings->ScalabilityQuality.SetFromSingleQualityLevel(Quality);
		Settings->ApplySettings(true);
		if (Graphics)
		{
			Graphics->ApplyUpscaling(GetWorld());
			if (auto* Subsystem = GetWorld()->GetSubsystem<UBlasterGraphicsSubsystem>())
				Subsystem->SetHairQuality(Graphics->HairQuality);
			UpdateRayTracingRows();
		}
	}
}

void UMenuInGame::OnDisplayModeComboBoxValueChanged(FString Value, ESelectInfo::Type SelectionType)
{
	const int32 Index = DisplayModeComboBox->FindOptionIndex(Value);
	UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
	if (Index == INDEX_NONE || !Settings)
	{
		return;
	}

	const bool bWindowed = Index == 1;
	DisplayResolutionComboBox->SetIsEnabled(bWindowed);
	if (bWindowed)
	{
		Settings->SetScreenResolution(Settings->GetDesktopResolution() / 2);
	}
	Settings->SetFullscreenMode(bWindowed ? EWindowMode::Windowed : EWindowMode::WindowedFullscreen);
	Settings->ApplyResolutionSettings(false);
	Settings->ApplySettings(false);
	UpdateDisplayResolutionComboBox();
	if (Graphics) Graphics->ApplyUpscaling(GetWorld());
}

bool UMenuInGame::IsWindowOnMonitor(FVector2D WindowPosition, FMonitorInfo MonitorInfo)
{
	// Assurez-vous que le point est à l'intérieur de la zone de travail du moniteur, inclusivement
	return WindowPosition.X >= MonitorInfo.WorkArea.Left && WindowPosition.X < MonitorInfo.WorkArea.Right &&
		WindowPosition.Y >= MonitorInfo.WorkArea.Top && WindowPosition.Y < MonitorInfo.WorkArea.Bottom;
}

void UMenuInGame::ShowDLSSModeBox(bool bShow)
{
	if (DLSSModeBox)
	{
		DLSSModeBox->SetVisibility(bShow ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
}

void UMenuInGame::ShowNISModeBox(bool bShow)
{
	if (NISModeBox)
	{
		NISModeBox->SetVisibility(bShow ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	if (NISSharpnessBox)
	{
		NISSharpnessBox->SetVisibility(bShow ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
}

FString UMenuInGame::GetDisplayNameForDLSSMode(UDLSSMode DLSSMode)
{
	switch (DLSSMode)
	{
	case UDLSSMode::Off:
		return DLSSOffText;
		break;
	case UDLSSMode::Auto:
		return DLSSAutoText;
		break;
	case UDLSSMode::DLAA:
		return DLSSDLAAText;
		break;
	case UDLSSMode::UltraQuality:
		return DLSSUltraQualityText;
		break;
	case UDLSSMode::Quality:
		return DLSSQualityText;
		break;
	case UDLSSMode::Balanced:
		return DLSSBalancedText;
		break;
	case UDLSSMode::Performance:
		return DLSSPerformanceText;
		break;
	case UDLSSMode::UltraPerformance:
		return DLSSUltraPerformanceText;
		break;
	default:
		return TEXT("Unknown");
		break;
	}
}

FString UMenuInGame::GetDisplayNameForNISMode(UNISMode NISMode)
{
	switch (NISMode)
	{
	case UNISMode::Off:
		return NISOffText;
		break;
	case UNISMode::UltraQuality:
		return NISUltraQualityText;
		break;
	case UNISMode::Quality:
		return NISQualityText;
		break;
	case UNISMode::Balanced:
		return NISBalancedText;
		break;
	case UNISMode::Performance:
		return NISPerformanceText;
		break;
	case UNISMode::Custom:
		return NISCustomText;
		break;
	default:
		return TEXT("Unknown");
		break;
	}
}

FString UMenuInGame::GetDisplayNameForUpscaleMode(EUpscaleMode UpscaleMode)
{
	switch (UpscaleMode)
	{
	case EUpscaleMode::EUM_Default:
		return UpscaleDefaultText;
		break;
	case EUpscaleMode::EUM_DLSS:
		return UpscaleDLSSText;
		break;
	case EUpscaleMode::EUM_ImageScaling:
		return UpscaleNISText;
		break;
	case EUpscaleMode::EUM_Max:
		return TEXT("Max");
		break;
	default:
		return TEXT("Unknown");
		break;
	}
}

void UMenuInGame::OnDisplayResolutionComboBoxValueChanged(FString Value, ESelectInfo::Type SelectionType)
{

		//Get game user settings
		UGameUserSettings* GameUserSettings = UGameUserSettings::GetGameUserSettings();
		if (GameUserSettings)
		{
			FString XString;
			FString YString;
			Value.Split(" x ", &XString, &YString);
			int32 X = FCString::Atoi(*XString);
			int32 Y = FCString::Atoi(*YString);
			FIntPoint Resolution = FIntPoint(X, Y);
			GameUserSettings->SetScreenResolution(Resolution);
			GameUserSettings->ApplyResolutionSettings(false);
			if (Graphics) Graphics->ApplyUpscaling(GetWorld());
		}
	
}

void UMenuInGame::OnDisplayMonitorComboBoxValueChanged(FString Value, ESelectInfo::Type SelectionType)
{

		FDisplayMetrics DisplayMetrics;
		FSlateApplication::Get().GetDisplayMetrics(DisplayMetrics);

		// Check if the monitor index is within the valid range
		if (DisplayMetrics.MonitorInfo.IsValidIndex(0))
		{
			// Get the monitor index
			int32 MonitorIndex = 0;
			for (int32 Index = 0; Index < DisplayMetrics.MonitorInfo.Num(); Index++)
			{
			   if (DisplayMetrics.MonitorInfo[Index].Name == Value)
			   {
				   MonitorIndex = Index;
					break;
			   }
			}

			// Get the window position
			FVector2D WindowPosition = FVector2D(DisplayMetrics.MonitorInfo[MonitorIndex].WorkArea.Left, DisplayMetrics.MonitorInfo[MonitorIndex].WorkArea.Top);

			// Move the window to the monitor
			GEngine->GameViewport->GetWindow()->MoveWindowTo(WindowPosition);
			// Set to the current Display Mode
			EWindowMode::Type DisplayMode = UGameUserSettings::GetGameUserSettings()->GetFullscreenMode();

			//Switch DisplayModeComboBox
			switch (DisplayModeComboBox->GetSelectedIndex())
			{
			case 0:
			{
				DisplayMode = EWindowMode::WindowedFullscreen;
				UGameUserSettings* UserSettings = GEngine->GetGameUserSettings();
				if (UserSettings)
				{
					// Définir la résolution souhaitée et le mode plein écran fenêtré
					//UserSettings->SetScreenResolution(FIntPoint(1707, 1067));
					UserSettings->SetFullscreenMode(EWindowMode::Windowed);

					// Appliquer les changements
					UserSettings->ApplySettings(false);

				}
				break;
			}
			case 1:
				DisplayMode = EWindowMode::Windowed;
				break;
			}

		// Get the window size
	   // FVector2D WindowSize = FVector2D(DisplayMetrics.MonitorInfo[MonitorIndex].WorkArea.Right - DisplayMetrics.MonitorInfo[MonitorIndex].WorkArea.Left, DisplayMetrics.MonitorInfo[MonitorIndex].WorkArea.Bottom - DisplayMetrics.MonitorInfo[MonitorIndex].WorkArea.Top);
	


		FVector2D WindowSize = FVector2D(DisplayMetrics.MonitorInfo[MonitorIndex].NativeWidth, DisplayMetrics.MonitorInfo[MonitorIndex].NativeHeight);
		// Resize the window
		//GEngine->GameViewport->GetWindow()->Resize(WindowSize);

		//GEngine->AddOnScreenDebugMessage(-1, 25.f, FColor::Red, FString::Printf(TEXT("Window Size: %f x %f"), WindowSize.X, WindowSize.Y));

		UGameUserSettings::GetGameUserSettings()->SetFullscreenMode(DisplayMode);


		//GEngine->AddOnScreenDebugMessage(-1, 25.f, FColor::Red, FString::Printf(TEXT("Display Mode: %d"), DisplayMode));


		//// Apply the settings
		UGameUserSettings::GetGameUserSettings()->ApplySettings(false);
		UGameUserSettings::GetGameUserSettings()->ApplyResolutionSettings(false);

		UpdateDisplayResolutionComboBox();

		}
	
}

namespace
{
	constexpr int32 DLSSPresets[] = {0, 11, 13, 12};

	FString GenerationName(EStreamlineDLSSGMode Mode)
	{
		switch (Mode)
		{
		case EStreamlineDLSSGMode::Auto: return TEXT("Auto");
		case EStreamlineDLSSGMode::OnDynamic: return NSLOCTEXT("BlasterNvidia", "Dynamic", "Dynamic").ToString();
		case EStreamlineDLSSGMode::On2X: return TEXT("2x");
		case EStreamlineDLSSGMode::On3X: return TEXT("3x");
		case EStreamlineDLSSGMode::On4X: return TEXT("4x");
		case EStreamlineDLSSGMode::On5X: return TEXT("5x");
		case EStreamlineDLSSGMode::On6X: return TEXT("6x");
		default: return NSLOCTEXT("BlasterNvidia", "Off", "Off").ToString();
		}
	}
}

void UMenuInGame::PopulateNvidiaSettings()
{
	Graphics = USaveGraphicsSetting::Load();
	const FString Off = NSLOCTEXT("BlasterNvidia", "Off", "Off").ToString();
	const FString On = NSLOCTEXT("BlasterNvidia", "On", "On").ToString();

	Upscalers = {EUpscaleMode::EUM_Default};
	if (UDLSSLibrary::IsDLSSSupported()) Upscalers.Add(EUpscaleMode::EUM_DLSS);
	if (UNISLibrary::IsNISSupported()) Upscalers.Add(EUpscaleMode::EUM_ImageScaling);
	UpscalingModeComboBox->ClearOptions();
	for (auto Mode : Upscalers) UpscalingModeComboBox->AddOption(GetDisplayNameForUpscaleMode(Mode));
	UpscalingModeComboBox->SetSelectedIndex(Upscalers.IndexOfByKey(Graphics->CurrentUpscaleMode));

	DLSSModes = UDLSSLibrary::GetSupportedDLSSModes();
	DLSSModes.Remove(UDLSSMode::Off);
	DLSSModes.Remove(UDLSSMode::Auto);
	if (UDLSSLibrary::IsDLSSSupported()) DLSSModes.Insert(UDLSSMode::Auto, 0);
	DLSSModeComboBox->ClearOptions();
	for (auto Mode : DLSSModes) DLSSModeComboBox->AddOption(GetDisplayNameForDLSSMode(Mode));
	DLSSModeComboBox->SetSelectedIndex(DLSSModes.IndexOfByKey(Graphics->SuperResolution));

	NISModes = UNISLibrary::GetSupportedNISModes();
	NISModes.Remove(UNISMode::Off);
	NISModeComboBox->ClearOptions();
	for (auto Mode : NISModes) NISModeComboBox->AddOption(GetDisplayNameForNISMode(Mode));
	NISModeComboBox->SetSelectedIndex(NISModes.IndexOfByKey(Graphics->CurrentNISMode));

	GenerationModes = UStreamlineLibraryDLSSG::GetSupportedDLSSGModes();
	FrameGenerationComboBox->ClearOptions();
	for (auto Mode : GenerationModes) FrameGenerationComboBox->AddOption(GenerationName(Mode));
	FrameGenerationComboBox->SetSelectedIndex(GenerationModes.IndexOfByKey(Graphics->FrameGeneration));
	NvidiaFrameGenerationBox->SetVisibility(GenerationModes.Num() > 1 && USaveGraphicsSetting::CanGenerateFrames()
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);

	ReflexComboBox->GetParent()->SetVisibility(UStreamlineLibraryReflex::IsReflexSupported() ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	DLSSPresetComboBox->ClearOptions();
	DLSSPresetComboBox->AddOption(NSLOCTEXT("BlasterDLSSModel", "Automatic", "Automatic (recommended)").ToString());
	DLSSPresetComboBox->AddOption(NSLOCTEXT("BlasterDLSSModel", "Quality", "Quality, Balanced and DLAA (K)").ToString());
	DLSSPresetComboBox->AddOption(NSLOCTEXT("BlasterDLSSModel", "Performance", "Performance (M)").ToString());
	DLSSPresetComboBox->AddOption(NSLOCTEXT("BlasterDLSSModel", "Ultra", "Ultra Performance (L)").ToString());
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(DLSSPresets); ++Index)
	{
		if (Graphics->ModelPreset == DLSSPresets[Index]) DLSSPresetComboBox->SetSelectedIndex(Index);
	}

	VibranceComboBox->GetParent()->SetVisibility(USaveGraphicsSetting::CanUseVibrance()
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	VibranceComboBox->ClearOptions();
	VibranceComboBox->AddOption(Off);
	VibranceComboBox->AddOption(On);
	VibranceComboBox->SetSelectedIndex(Graphics->bVibrance ? 1 : 0);
	VibranceIntensitySlider->SetValue(Graphics->VibranceIntensity);
	VibranceSaturationSlider->SetValue(Graphics->VibranceSaturation);
	NISSharpnessSlider->SetValue(Graphics->NISSharpness);
	NISResolutionSlider->SetValue(Graphics->NISResolution);
	UpdateSliderLabels();
	UpdateRayTracingRows();
	UpdateNvidiaRows();
}

void UMenuInGame::UpdateRayTracingRows()
{
	TGuardValue<bool> Updating(bUpdatingGraphics, true);
	const FString Unsupported = NSLOCTEXT("BlasterRayTracing", "Unsupported", "Unsupported").ToString();
	const bool bSupported = USaveGraphicsSetting::SupportsRayTracing();
	const bool bAvailable = bSupported && USaveGraphicsSetting::HasLumenLighting();
	const bool bActive = bAvailable && Graphics->bHardwareRayTracing;
	const bool bLumenReflections = USaveGraphicsSetting::HasLumenReflections();
	// At medium quality only GI uses Lumen. Do not offer two identical reflection modes.
	const int32 Options = bAvailable ? (bLumenReflections ? 3 : 2) : 1;
	if (RayTracingComboBox->GetOptionCount() != Options)
	{
		RayTracingComboBox->ClearOptions();
		RayTracingComboBox->SetIsEnabled(bAvailable);
		if (!bAvailable)
		{
			RayTracingComboBox->AddOption(bSupported
				? NSLOCTEXT("BlasterRayTracing", "NeedsMedium", "Requires Medium quality or higher").ToString() : Unsupported);
		}
		else if (bLumenReflections)
		{
			RayTracingComboBox->AddOption(NSLOCTEXT("BlasterReflectionMode", "Screen", "Off - Screen space (SSR)").ToString());
			RayTracingComboBox->AddOption(NSLOCTEXT("BlasterReflectionMode", "Software", "Off - Software Lumen").ToString());
			RayTracingComboBox->AddOption(NSLOCTEXT("BlasterReflectionMode", "Hardware", "On - Hardware Lumen").ToString());
		}
		else
		{
			RayTracingComboBox->AddOption(NSLOCTEXT("BlasterNvidia", "Off", "Off").ToString());
			RayTracingComboBox->AddOption(NSLOCTEXT("BlasterNvidia", "On", "On").ToString());
		}
	}
	const int32 OffIndex = bAvailable && bLumenReflections && !Graphics->bScreenSpaceReflections ? 1 : 0;
	RayTracingComboBox->SetSelectedIndex(bActive ? Options - 1 : OffIndex);

	RayLightingComboBox->GetParent()->SetVisibility(bActive ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	const bool bHitShaders = bActive && USaveGraphicsSetting::SupportsHitLighting();
	const bool bDetailed = bHitShaders && USaveGraphicsSetting::IsHitLightingAllowed();
	RayLightingComboBox->ClearOptions();
	RayLightingComboBox->SetIsEnabled(bDetailed);
	if (bDetailed)
	{
		RayLightingComboBox->AddOption(NSLOCTEXT("BlasterRayTracing", "Surface", "Performance").ToString());
		RayLightingComboBox->AddOption(NSLOCTEXT("BlasterRayTracing", "Reflections", "Detailed reflections").ToString());
		RayLightingComboBox->AddOption(NSLOCTEXT("BlasterRayTracing", "Full", "Detailed lighting and reflections").ToString());
	}
	else
	{
		RayLightingComboBox->AddOption(bHitShaders
			? NSLOCTEXT("BlasterRayTracing", "NeedsEpic", "Performance (details require Epic)").ToString()
			: NSLOCTEXT("BlasterRayTracing", "Surface", "Performance").ToString());
	}
	RayLightingComboBox->SetSelectedIndex(bDetailed ? static_cast<int32>(Graphics->RayLighting) : 0);

	const bool bRR = bActive && USaveGraphicsSetting::CanReconstruct();
	ReconstructionComboBox->ClearOptions();
	ReconstructionComboBox->SetIsEnabled(bRR);
	if (bRR)
	{
		ReconstructionComboBox->AddOption(NSLOCTEXT("BlasterNvidia", "Off", "Off").ToString());
		ReconstructionComboBox->AddOption(NSLOCTEXT("BlasterNvidia", "On", "On").ToString());
	}
	else
	{
		ReconstructionComboBox->AddOption(bActive ? Unsupported : NSLOCTEXT("BlasterNvidia", "NeedsRT", "Requires ray tracing").ToString());
	}
	ReconstructionComboBox->SetSelectedIndex(bRR && Graphics->bRayReconstruction ? 1 : 0);
}

void UMenuInGame::OnRayTracingSelection(FString Value, ESelectInfo::Type SelectionType)
{
	if (!Graphics || bUpdatingGraphics || !RayTracingComboBox->GetIsEnabled()) return;
	const int32 Index = RayTracingComboBox->GetSelectedIndex();
	if (Index == INDEX_NONE) return;
	const bool bEnable = Index == RayTracingComboBox->GetOptionCount() - 1;
	const bool bSSR = !bEnable && USaveGraphicsSetting::HasLumenReflections() ? Index == 0 : Graphics->bScreenSpaceReflections;
	if (Graphics->bHardwareRayTracing != bEnable || Graphics->bScreenSpaceReflections != bSSR)
	{
		Graphics->bHardwareRayTracing = bEnable;
		Graphics->bScreenSpaceReflections = bSSR;
		// Restore Ray Reconstruction when both DLSS and hardware ray tracing are active again.
		Graphics->ApplyUpscaling(GetWorld());
		UpdateRayTracingRows();
	}
	else if (RayLightingComboBox->GetIsEnabled() && RayLightingComboBox->GetSelectedIndex() != INDEX_NONE)
	{
		Graphics->RayLighting = static_cast<EBlasterRayLighting>(RayLightingComboBox->GetSelectedIndex());
		Graphics->ApplyRayTracing();
	}
	Graphics->Save();
}

void UMenuInGame::UpdateNvidiaRows()
{
	TGuardValue<bool> Updating(bUpdatingGraphics, true);
	const bool bDLSS = Graphics->CurrentUpscaleMode == EUpscaleMode::EUM_DLSS;
	ShowDLSSModeBox(bDLSS);
	const bool bNIS = Graphics->CurrentUpscaleMode == EUpscaleMode::EUM_ImageScaling;
	ShowNISModeBox(bNIS);
	NISResolutionSlider->GetParent()->SetVisibility(bNIS && Graphics->CurrentNISMode == UNISMode::Custom
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	DLSSPresetComboBox->GetParent()->SetVisibility(bDLSS ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	ReconstructionComboBox->GetParent()->SetVisibility(bDLSS
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	for (USlider* Slider : {VibranceIntensitySlider, VibranceSaturationSlider})
	{
		Slider->GetParent()->SetVisibility(Graphics->bVibrance && USaveGraphicsSetting::CanUseVibrance() ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}

	// Frame generation requires Reflex, but Boost stays optional.
	const bool bFG = USaveGraphicsSetting::CanGenerateFrames() && Graphics->FrameGeneration != EStreamlineDLSSGMode::Off;
	TArray<EStreamlineReflexMode> Supported = UStreamlineLibraryReflex::GetSupportedReflexModes();
	if (bFG) Supported.Remove(EStreamlineReflexMode::Off);
	if (Supported != ReflexModes)
	{
		ReflexModes = MoveTemp(Supported);
		ReflexComboBox->ClearOptions();
		for (auto Mode : ReflexModes)
		{
			if (Mode == EStreamlineReflexMode::Off) ReflexComboBox->AddOption(NSLOCTEXT("BlasterNvidia", "Off", "Off").ToString());
			else if (Mode == EStreamlineReflexMode::Enabled) ReflexComboBox->AddOption(NSLOCTEXT("BlasterNvidia", "On", "On").ToString());
			else ReflexComboBox->AddOption(NSLOCTEXT("BlasterNvidia", "Boost", "On + Boost").ToString());
		}
	}
	ReflexComboBox->SetSelectedIndex(ReflexModes.IndexOfByKey(Graphics->Reflex));
	UpscalingModeWarningText->SetText(bFG ? NSLOCTEXT("BlasterNvidia", "RequiresReflex", "Frame Generation requires Reflex.") : FText::GetEmpty());
}

void UMenuInGame::OnNvidiaSelection(FString Value, ESelectInfo::Type SelectionType)
{
	if (!Graphics || bUpdatingGraphics) return;
	const auto PreviousUpscaler = Graphics->CurrentUpscaleMode;
	const auto PreviousDLSS = Graphics->SuperResolution;
	const auto PreviousNIS = Graphics->CurrentNISMode;
	const auto PreviousModel = Graphics->ModelPreset;
	const bool bPreviousRR = Graphics->bRayReconstruction;
	auto ReadChoice = [](const UComboBoxString* Combo, const auto& Modes, auto& Selected)
	{
		const int32 Index = Combo->GetSelectedIndex();
		if (Modes.IsValidIndex(Index)) Selected = Modes[Index];
	};
	ReadChoice(UpscalingModeComboBox, Upscalers, Graphics->CurrentUpscaleMode);
	ReadChoice(DLSSModeComboBox, DLSSModes, Graphics->SuperResolution);
	ReadChoice(NISModeComboBox, NISModes, Graphics->CurrentNISMode);
	ReadChoice(FrameGenerationComboBox, GenerationModes, Graphics->FrameGeneration);
	ReadChoice(ReflexComboBox, ReflexModes, Graphics->Reflex);
	const int32 Index = DLSSPresetComboBox->GetSelectedIndex();
	if (Index >= 0 && Index < UE_ARRAY_COUNT(DLSSPresets)) Graphics->ModelPreset = DLSSPresets[Index];
	if (ReconstructionComboBox->GetIsEnabled()) Graphics->bRayReconstruction = ReconstructionComboBox->GetSelectedIndex() == 1;
	Graphics->bVibrance = VibranceComboBox->GetSelectedIndex() == 1;
	Graphics->ValidateModes();
	if (Graphics->CurrentUpscaleMode != PreviousUpscaler || Graphics->SuperResolution != PreviousDLSS ||
		Graphics->CurrentNISMode != PreviousNIS || Graphics->ModelPreset != PreviousModel || Graphics->bRayReconstruction != bPreviousRR)
	{
		Graphics->ApplyUpscaling(GetWorld());
	}
	else
	{
		Graphics->ApplyStreamline();
	}
	UpdateNvidiaRows();
	Graphics->Save();
	bSlidersDirty = false;
}

void UMenuInGame::UpdateSliderLabels()
{
	NISResolutionValue->SetText(FText::AsNumber(Graphics->NISResolution));
	ValueNISSharpnessText->SetText(FText::AsNumber(Graphics->NISSharpness));
	VibranceIntensityValue->SetText(FText::AsNumber(Graphics->VibranceIntensity));
	VibranceSaturationValue->SetText(FText::AsNumber(Graphics->VibranceSaturation));
}

void UMenuInGame::OnGraphicsSlider(float Value)
{
	if (!Graphics) return;
	Graphics->NISResolution = FMath::RoundToFloat(NISResolutionSlider->GetValue());
	Graphics->NISSharpness = FMath::RoundToFloat(NISSharpnessSlider->GetValue());
	Graphics->VibranceIntensity = FMath::RoundToFloat(VibranceIntensitySlider->GetValue());
	Graphics->VibranceSaturation = FMath::RoundToFloat(VibranceSaturationSlider->GetValue());
	Graphics->ApplySliders();
	UpdateSliderLabels();
	bSlidersDirty = true;
}

void UMenuInGame::SaveGraphicsSliders()
{
	if (Graphics && bSlidersDirty)
	{
		Graphics->Save();
		bSlidersDirty = false;
	}
}

void UMenuInGame::ClearSettingBox()
{
	if (SettingBox)
	{
		SettingBox->ClearChildren();
	}
	
}

void UMenuInGame::ShowMenuPanel(ESlateVisibility bShow)
{
	if (MenuPanel)
	{
		MenuPanel->SetVisibility(bShow);
	}	
}

void UMenuInGame::ShowSettingPanel(ESlateVisibility bShow)
{
	if (SettingPanel)
	{
		SettingPanel->SetVisibility(bShow);
	}
	if (bShow == ESlateVisibility::Hidden)
	{
		ClearSettingBox();
	}
}

void UMenuInGame::ShowContactMePanel(ESlateVisibility bShow)
{
	if (ContactMePanel)
	{
		ContactMePanel->SetVisibility(bShow);
	}
}

void UMenuInGame::ShowCreditsPanel(ESlateVisibility bShow)
{
	if (CreditsPanel)
	{
		CreditsPanel->SetVisibility(bShow);
	}

}

void UMenuInGame::ShowGraphicSettingPanel(ESlateVisibility bShow)
{
	if (GraphicSettingPanel)
	{
		GraphicSettingPanel->SetVisibility(bShow);
	}
}

UWidget* UMenuInGame::ActivePanel() const
{
	if (SettingPanel && SettingPanel->IsVisible()) return SettingPanel;
	if (GraphicSettingPanel && GraphicSettingPanel->IsVisible()) return GraphicSettingPanel;
	if (ContactMePanel && ContactMePanel->IsVisible()) return ContactMePanel;
	if (CreditsPanel && CreditsPanel->IsVisible()) return CreditsPanel;
	return MenuPanel;
}

void UMenuInGame::BuildNavigation(UWidget* Panel)
{
	if (Panel == SettingPanel)
	{
		AddRow({MouseSensitivitySlider});
		AddRow({AimSensitivitySlider});
		for (UWidget* Child : SettingBox->GetAllChildren())
		{
			if (auto* Row = Cast<UKeyMappingButton>(Child)) AddRow({Row->InputKey1});
		}
		UWidget* Back = GetWidgetFromName(TEXT("ReturnButton"));
		AddRow({Back, ResetDefaultButton});
		SetBackAction(Back, SettingButton);
	}
	else if (Panel == GraphicSettingPanel)
	{
		AddRow({QualityComboBox});
		AddRow({HairQualityComboBox.Get()});
		AddRow({RayTracingComboBox});
		AddRow({RayLightingComboBox});
		AddRow({DisplayModeComboBox});
		AddRow({DisplayResolutionComboBox});
		AddRow({DisplayMonitorComboBox});
		AddRow({UpscalingModeComboBox});
		AddRow({DLSSModeComboBox});
		AddRow({DLSSPresetComboBox});
		AddRow({ReconstructionComboBox});
		AddRow({NISModeComboBox});
		AddRow({NISResolutionSlider});
		AddRow({NISSharpnessSlider});
		AddRow({FrameGenerationComboBox});
		AddRow({ReflexComboBox});
		AddRow({VibranceComboBox});
		AddRow({VibranceIntensitySlider});
		AddRow({VibranceSaturationSlider});
		UWidget* Back = GetWidgetFromName(TEXT("ReturnFromGraphicSettingButton"));
		AddRow({Back});
		SetBackAction(Back, GraphicSettingButton);
	}
	else if (Panel == ContactMePanel)
	{
		AddRow({LinkedinLogoButton});
		AddRow({GetWidgetFromName(TEXT("GitHubLogoButton"))});
		UWidget* Back = GetWidgetFromName(TEXT("ReturnButton_1"));
		AddRow({Back});
		SetBackAction(Back, ContactMeButton);
	}
	else if (Panel == CreditsPanel)
	{
		AddRow({DeadghostInteractiveEpicGamesLogoButton});
		AddRow({GetWidgetFromName(TEXT("AdiaEntertainmentEpicGamesLogoButton"))});
		AddRow({GetWidgetFromName(TEXT("KyryloSibiriakovEpicGamesLogoButton"))});
		AddRow({GetWidgetFromName(TEXT("MetahumansEpicGamesLogoButton")), GetWidgetFromName(TEXT("MixamoLogoButton"))});
		UWidget* Back = GetWidgetFromName(TEXT("ReturnButton_2"));
		AddRow({Back});
		SetBackAction(Back, CreditsButton);
	}
	else
	{
		AddRow({ResumeButton});
		AddRow({SettingButton});
		AddRow({GraphicSettingButton});
		AddRow({ContactMeButton});
		AddRow({CreditsButton});
		AddRow({ReturnMainMenuButton});
		SetBackAction(ResumeButton);
	}
}
