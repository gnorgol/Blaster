// Fill out your copyright notice in the Description page of Project Settings.


#include "MenuInGame.h"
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
        if (MultiplayerSessionsSubsystem && !MultiplayerSessionsSubsystem->MultiplayerOnDestroySessionComplete.IsAlreadyBound(this, &UMenuInGame::OnDestroySession))
        {
            MultiplayerSessionsSubsystem->MultiplayerOnDestroySessionComplete.AddDynamic(this, &UMenuInGame::OnDestroySession);
        }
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
	if (UpscalingModeComboBox && !UpscalingModeComboBox->OnSelectionChanged.IsBound())
	{
		UpscalingModeComboBox->OnSelectionChanged.AddDynamic(this, &UMenuInGame::OnUpscalingModeComboBoxValueChanged);
	}
	if (DLSSModeComboBox && !DLSSModeComboBox->OnSelectionChanged.IsBound())
	{
		DLSSModeComboBox->OnSelectionChanged.AddDynamic(this, &UMenuInGame::OnDLSSModeComboBoxValueChanged);
	}
	if (NISModeComboBox && !NISModeComboBox->OnSelectionChanged.IsBound())
	{
		NISModeComboBox->OnSelectionChanged.AddDynamic(this, &UMenuInGame::OnNISModeComboBoxValueChanged);
	}
	if (NISSharpnessSlider && !NISSharpnessSlider->OnValueChanged.IsBound())
	{
		NISSharpnessSlider->OnValueChanged.AddDynamic(this, &UMenuInGame::OnNISSharpnessSliderValueChanged);
	}
	if (NISSharpnessSlider && !NISSharpnessSlider->OnMouseCaptureEnd.IsBound())
	{
		NISSharpnessSlider->OnMouseCaptureEnd.AddDynamic(this, &UMenuInGame::OnNISSharpnessSliderMouseEnd);
	}
	if (DLSSFGCheckBox && !DLSSFGCheckBox->OnCheckStateChanged.IsBound())
	{
		DLSSFGCheckBox->OnCheckStateChanged.AddDynamic(this, &UMenuInGame::OnDLSSFGCheckBoxChanged);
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
	if (UpscalingModeComboBox && UpscalingModeComboBox->OnSelectionChanged.IsBound())
	{
		UpscalingModeComboBox->OnSelectionChanged.RemoveDynamic(this, &UMenuInGame::OnUpscalingModeComboBoxValueChanged);
	}
	if (DLSSModeComboBox && DLSSModeComboBox->OnSelectionChanged.IsBound())
	{
		DLSSModeComboBox->OnSelectionChanged.RemoveDynamic(this, &UMenuInGame::OnDLSSModeComboBoxValueChanged);
	}
	if (NISModeComboBox && NISModeComboBox->OnSelectionChanged.IsBound())
	{
		NISModeComboBox->OnSelectionChanged.RemoveDynamic(this, &UMenuInGame::OnNISModeComboBoxValueChanged);
	}
	if (NISSharpnessSlider && NISSharpnessSlider->OnValueChanged.IsBound())
	{
		NISSharpnessSlider->OnValueChanged.RemoveDynamic(this, &UMenuInGame::OnNISSharpnessSliderValueChanged);
	}
	if (NISSharpnessSlider && NISSharpnessSlider->OnMouseCaptureEnd.IsBound())
	{
		NISSharpnessSlider->OnMouseCaptureEnd.RemoveDynamic(this, &UMenuInGame::OnNISSharpnessSliderMouseEnd);
	}
	if (DLSSFGCheckBox && DLSSFGCheckBox->OnCheckStateChanged.IsBound())
	{
		DLSSFGCheckBox->OnCheckStateChanged.RemoveDynamic(this, &UMenuInGame::OnDLSSFGCheckBoxChanged);
	}
}

void UMenuInGame::MenuTeardown()
{
	UnbindGraphicUIEvents();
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
	if (ResumeButton)
	{
		ResumeButton->OnClicked.AddUniqueDynamic(this, &ThisClass::MenuTeardown);
	}
	return true;
}

void UMenuInGame::OnDestroySession(bool bWasSuccessful)
{
	if (!bWasSuccessful)
	{
		ReturnMainMenuButton->SetIsEnabled(true);
		return;
	}
	UWorld* World = GetWorld();
	if (World)
	{
		AGameModeBase* GameMode = World->GetAuthGameMode<AGameModeBase>();
		if (GameMode)
		{
			GameMode->ReturnToMainMenuHost();
		}
		else
		{
			PlayerController = PlayerController == nullptr ? World->GetFirstPlayerController() : PlayerController;
			if (PlayerController)
			{
				PlayerController->ClientReturnToMainMenuWithTextReason(FText());
			}
		}
	}
}

void UMenuInGame::OnPlayerLeftGame()
{
	if (MultiplayerSessionsSubsystem)
	{
		MultiplayerSessionsSubsystem->DestroySession();
	}
}


void UMenuInGame::ReturnButtonClicked()
{
	ReturnMainMenuButton->SetIsEnabled(false);

	UWorld* World = GetWorld();
	if (World)
	{
		APlayerController* FirstPlayerController = World->GetFirstPlayerController();

		if (BlasterCharacter)
		{
			BlasterCharacter->OnLeftGame.AddDynamic(this, &UMenuInGame::OnPlayerLeftGame);
			BlasterCharacter->ServerLeaveGame();			
		}
		else
		{
			ReturnMainMenuButton->SetIsEnabled(true);
		}
		
	}
	else
	{
		ReturnMainMenuButton->SetIsEnabled(true);
	}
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
	//Set Upscaling Mode
	
	//Set DLSS Mode
	if (DLSSModeComboBox)
	{

			TArray<UDLSSMode> DLSSModes = UDLSSLibrary::GetSupportedDLSSModes();

			UDLSSMode CurrentDLSSMode = UDLSSLibrary::GetDLSSMode();


			DLSSModeComboBox->ClearOptions();
			for (UDLSSMode DLSSMode : DLSSModes)
			{
					
				FString DLSSModeName = GetDisplayNameForDLSSMode(DLSSMode);
				DLSSModeComboBox->AddOption(DLSSModeName);

				if (DLSSMode == CurrentDLSSMode)
				{
					DLSSModeComboBox->SetSelectedOption(DLSSModeName);
				}
				
			}
		
	}

	//Set NIS Mode
	if (NISModeComboBox)
	{
		TArray<UNISMode> NISModes = UNISLibrary::GetSupportedNISModes();

		TArray<UNISMode> CurrentNISMode = UNISLibrary::GetSupportedNISModes();
		NISModeComboBox->ClearOptions();
		UNISMode DefaultNISMode = UNISLibrary::GetDefaultNISMode();

		//for (int32 Index = 0; Index < NISModes.Num() - 1; Index++) // -1 to remove the Custom mode
		//{
		//	UNISMode NISMode = NISModes[Index];

		//	//FString NISModeName = EnumPtr->GetDisplayNameTextByIndex(static_cast<int32>(NISMode)).ToString();
		//	//FString NISModeName = EnumPtr->GetDisplayNameTextByValue(static_cast<int64>(NISMode)).ToString();
		//	FText NISModeNameText;
		//	TEnumAsByte<UNISMode> EnumVar = NISMode;
		//	UEnum::GetDisplayValueAsText(EnumVar, NISModeNameText);
		//	FString NISModeName = NISModeNameText.ToString();
		//		
		//	NISModeComboBox->AddOption(NISModeName);
		//	if (NISMode == DefaultNISMode)
		//	{
		//		NISModeComboBox->SetSelectedOption(NISModeName);
		//	}
		//	
		//}
		for (UNISMode NISMode : NISModes)
		{
			if (NISMode == UNISMode::Custom)
			{
				break;

			}
			FString NISModeName = GetDisplayNameForNISMode(NISMode);
			NISModeComboBox->AddOption(NISModeName);
			if (NISMode == DefaultNISMode)
			{
				NISModeComboBox->SetSelectedOption(NISModeName);
			}
		}

		USaveGraphicsSetting* SaveGameInstance = Cast<USaveGraphicsSetting>(UGameplayStatics::LoadGameFromSlot(TEXT("BlasterGraphicsSetting"), 0));
		if (SaveGameInstance && SaveGameInstance->CurrentNISMode != UNISMode::Custom)
		{
			UNISMode SaveNISMode = SaveGameInstance->CurrentNISMode;
            //FString SaveNISModeString = EnumPtr->GetDisplayNameTextByValue(static_cast<int64>(SaveNISMode)).ToString();
			FString SaveNISModeString = GetDisplayNameForNISMode(SaveNISMode);
            NISModeComboBox->SetSelectedOption(SaveNISModeString);
			float NISSharpness = SaveGameInstance->NISSharpness;
			if (NISSharpnessSlider)
			{
				NISSharpnessSlider->SetValue(NISSharpness);
			}
			if (ValueNISSharpnessText)
			{
				ValueNISSharpnessText->SetText(FText::AsNumber(NISSharpness));
			}

		}

	}
	//Set DLSS Frame Generation
	if (NvidiaFrameGenerationBox && UStreamlineLibraryDLSSG::IsDLSSGSupported())
	{
		bool bDLSSGEnabled = UStreamlineLibraryDLSSG::GetDLSSGMode() != EStreamlineDLSSGMode::Off;
		DLSSFGCheckBox->SetIsChecked(bDLSSGEnabled);
		NvidiaFrameGenerationBox->SetVisibility(ESlateVisibility::Visible);

	}
	else
	{
		NvidiaFrameGenerationBox->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (UpscalingModeComboBox)
	{
		TArray<EUpscaleMode> UpscaleModes = GetUpscaleModes();

		if (UpscalingModeComboBox->GetOptionCount() == 0)
		{
			for (EUpscaleMode UpscaleMode : UpscaleModes)
			{
				if (UpscaleMode == EUpscaleMode::EUM_Max)
				{
					break;
				}
				FString UpscaleModeName = GetDisplayNameForUpscaleMode(UpscaleMode);
				UpscalingModeComboBox->AddOption(UpscaleModeName);

			}

		}
		USaveGraphicsSetting* SaveGameInstance = Cast<USaveGraphicsSetting>(UGameplayStatics::LoadGameFromSlot(TEXT("BlasterGraphicsSetting"), 0));
		if (SaveGameInstance)
		{

			CurrentUpscaleMode = SaveGameInstance->CurrentUpscaleMode;
			FString CurrentUpscaleModeString = GetDisplayNameForUpscaleMode(CurrentUpscaleMode);
			UpscalingModeComboBox->SetSelectedOption(CurrentUpscaleModeString);
		}
		else
		{
			CurrentUpscaleMode = EUpscaleMode::EUM_Default;
			FString CurrentUpscaleModeString = GetDisplayNameForUpscaleMode(CurrentUpscaleMode);
			UpscalingModeComboBox->SetSelectedOption(CurrentUpscaleModeString);
		}
		switch (CurrentUpscaleMode)
		{
		case EUpscaleMode::EUM_Default:
			SetUpscaleDefault();
			ShowDLSSModeBox(false);
			ShowNISModeBox(false);
			break;
		case EUpscaleMode::EUM_DLSS:
			SetUpscaleDLSS();
			if (UDLSSLibrary::IsDLSSSupported())
			{
				ShowDLSSModeBox(true);
			}
			else
			{
				SetWarningText(DLSSWarningText);
			}
			ShowNISModeBox(false);
			break;
		case EUpscaleMode::EUM_ImageScaling:
			SetUpscaleNIS();
			ShowDLSSModeBox(false);
			if (UNISLibrary::IsNISSupported())
			{
				ShowNISModeBox(true);
			}
			else
			{
				SetWarningText(NISWarningText);
			}
			break;
		default:
			break;
		}


	}

	//Set focus on the quality combobox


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

void UMenuInGame::OnQualityComboBoxValueChanged(FString Value, ESelectInfo::Type SelectionType)
{
	const int32 Quality = QualityComboBox->FindOptionIndex(Value);
	if (Quality != INDEX_NONE)
	{
		UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
		Settings->ScalabilityQuality.SetFromSingleQualityLevel(Quality);
		Settings->ApplySettings(true);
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
}

bool UMenuInGame::IsWindowOnMonitor(FVector2D WindowPosition, FMonitorInfo MonitorInfo)
{
	// Assurez-vous que le point est à l'intérieur de la zone de travail du moniteur, inclusivement
	return WindowPosition.X >= MonitorInfo.WorkArea.Left && WindowPosition.X < MonitorInfo.WorkArea.Right &&
		WindowPosition.Y >= MonitorInfo.WorkArea.Top && WindowPosition.Y < MonitorInfo.WorkArea.Bottom;
}

void UMenuInGame::SetUpscaleDefault()
{
	//Set dlss mode to off
	if (DLSSModeComboBox)
	{
		DLSSModeComboBox->SetIsEnabled(false);
	}
	SetDLSSMode(UDLSSMode::Off);
	UNISLibrary::SetNISMode(UNISMode::Off);
	UNISLibrary::SetNISSharpness(0.0f);
	//execute console command r.ScreenPercentage = 100
	if (GEngine)
	{
		GEngine->Exec(GetWorld(), TEXT("r.ScreenPercentage 100"));
	}
}

void UMenuInGame::SetUpscaleDLSS()
{
	//Set dlss mode to auto
	if (DLSSModeComboBox)
	{
		DLSSModeComboBox->SetIsEnabled(true);
	}
	//Cuurent DLSS Mode
	FString CurrentDLSSModeString = DLSSModeComboBox->GetSelectedOption();
	UDLSSMode CurrentDLSSMode = GetDLSSModeFromDisplayName(CurrentDLSSModeString);
	SetDLSSMode(CurrentDLSSMode);
	
	UNISLibrary::SetNISMode(UNISMode::Off);
	UNISLibrary::SetNISSharpness(0.0f);

	//Set Anti Aliasing to TSR r.AntiAliasingMethod 4
	if (GEngine)
	{
		GEngine->Exec(GetWorld(), TEXT("r.AntiAliasingMethod 4"));
	}
	

}
void UMenuInGame::SetUpscaleNIS()
{
	//Set dlss mode to offv
	if (DLSSModeComboBox)
	{
		DLSSModeComboBox->SetIsEnabled(false);
	}
	SetDLSSMode(UDLSSMode::Off);
	//TO DO Get current upscale mode NIS
	

	UNISLibrary::SetNISMode(UNISMode::Balanced);
	UNISLibrary::SetNISSharpness(0.0f);
	//execute console command r.ScreenPercentage = 100
	if (GEngine)
	{
		GEngine->Exec(GetWorld(), TEXT("r.ScreenPercentage 100"));
	}

}



void UMenuInGame::SetDLSSMode(UDLSSMode DLSSMode)
{
	bool isDLSSModeEnabled = DLSSMode != UDLSSMode::Off;
	bool isDLSSModeSupported;
	float OptimalScreenPercentage;
	bool bIsFixedScreenPercentage;
	float MinScreenPercentage;
	float MaxScreenPercentage;
	float OptimalSharpness;
	FVector2D WindowSize = GEngine->GameViewport->GetWindow()->GetClientSizeInScreen();


	UDLSSLibrary::EnableDLSS(isDLSSModeEnabled);
	UDLSSLibrary::GetDLSSModeInformation(DLSSMode, WindowSize, isDLSSModeSupported , OptimalScreenPercentage, bIsFixedScreenPercentage, MinScreenPercentage, MaxScreenPercentage, OptimalSharpness);
	
	UDLSSLibrary::SetDLSSMode(this, DLSSMode);
	//build string r.ScreenPercentage = optimalScreenPercentage
	FString CommandeScreenPercentageString = FString::Printf(TEXT("r.ScreenPercentage = %f"), OptimalScreenPercentage);
	//Execute console command
	if (GEngine)
	{
		GEngine->Exec(GetWorld(), *CommandeScreenPercentageString);
	}	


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

void UMenuInGame::SetWarningText(FString WarningText)
{
	if (UpscalingModeWarningText)
	{
		UpscalingModeWarningText->SetText(FText::FromString(WarningText));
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

UDLSSMode UMenuInGame::GetDLSSModeFromDisplayName(FString DisplayName)
{
	if (DisplayName == DLSSOffText)
	{
		return UDLSSMode::Off;
	}
	else if (DisplayName == DLSSAutoText)
	{
		return UDLSSMode::Auto;
	}
	else if (DisplayName == DLSSDLAAText)
	{
		return UDLSSMode::DLAA;
	}
	else if (DisplayName == DLSSUltraQualityText)
	{
		return UDLSSMode::UltraQuality;
	}
	else if (DisplayName == DLSSQualityText)
	{
		return UDLSSMode::Quality;
	}
	else if (DisplayName == DLSSBalancedText)
	{
		return UDLSSMode::Balanced;
	}
	else if (DisplayName == DLSSPerformanceText)
	{
		return UDLSSMode::Performance;
	}
	else if (DisplayName == DLSSUltraPerformanceText)
	{
		return UDLSSMode::UltraPerformance;
	}
	else
	{
		return UDLSSMode::Off;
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

UNISMode UMenuInGame::GetNISModeFromDisplayName(FString DisplayName)
{
	if (DisplayName == NISOffText)
	{
		return UNISMode::Off;
	}
	else if (DisplayName == NISUltraQualityText)
	{
		return UNISMode::UltraQuality;
	}
	else if (DisplayName == NISQualityText)
	{
		return UNISMode::Quality;
	}
	else if (DisplayName == NISBalancedText)
	{
		return UNISMode::Balanced;
	}
	else if (DisplayName == NISPerformanceText)
	{
		return UNISMode::Performance;
	}
	else if (DisplayName == NISCustomText)
	{
		return UNISMode::Custom;
	}
	else
	{
		return UNISMode::Off;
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

EUpscaleMode UMenuInGame::GetUpscaleModeFromDisplayName(FString DisplayName)
{
	if (DisplayName == UpscaleDefaultText)
	{
		return EUpscaleMode::EUM_Default;
	}
	else if (DisplayName == UpscaleDLSSText)
	{
		return EUpscaleMode::EUM_DLSS;
	}
	else if (DisplayName == UpscaleNISText)
	{
		return EUpscaleMode::EUM_ImageScaling;
	}
	else if (DisplayName == TEXT("Max"))
	{
		return EUpscaleMode::EUM_Max;
	}
	else
	{
		return EUpscaleMode::EUM_Default;
	}
}

TArray<EUpscaleMode> UMenuInGame::GetUpscaleModes()
{
	TArray<EUpscaleMode> UpscaleModes;
	const UEnum* Enum = StaticEnum<EUpscaleMode>();

	for (int i = 0; i < Enum->NumEnums() -1 ; i++) // -1 to remove the Max value
	{
		EUpscaleMode UpscaleMode = (EUpscaleMode)Enum->GetValueByIndex(i);
		UpscaleModes.Add(UpscaleMode);
	}

	return UpscaleModes;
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

void UMenuInGame::OnUpscalingModeComboBoxValueChanged(FString Value, ESelectInfo::Type SelectionType)
{
	EUpscaleMode UpscaleMode = GetUpscaleModeFromDisplayName(Value);
	//Find the enum value
	SetWarningText("");
	switch (UpscaleMode)
	{
	case EUpscaleMode::EUM_Default:
		SetUpscaleDefault();
		ShowDLSSModeBox(false);
		ShowNISModeBox(false);
		break;
	case EUpscaleMode::EUM_DLSS:
		SetUpscaleDLSS();
		if (UDLSSLibrary::IsDLSSSupported())
		{
			ShowDLSSModeBox(true);
		}
		else
		{
			SetWarningText(DLSSWarningText);
		}
		ShowNISModeBox(false);
		break;
	case EUpscaleMode::EUM_ImageScaling:
		SetUpscaleNIS();
		ShowDLSSModeBox(false);
		if (UNISLibrary::IsNISSupported())
		{
			ShowNISModeBox(true);
		}
		else
		{
			SetWarningText(NISWarningText);
		}
		
		break;
	default:
		break;
	}
	//Save the upscale mode
	USaveGraphicsSetting* LoadGameInstance = Cast<USaveGraphicsSetting>(UGameplayStatics::LoadGameFromSlot(TEXT("BlasterGraphicsSetting"), 0));
	
	if (LoadGameInstance && LoadGameInstance->CurrentNISMode != UNISMode::Custom)
	{
		USaveGraphicsSetting* SaveGameInstance = Cast<USaveGraphicsSetting>(UGameplayStatics::CreateSaveGameObject(USaveGraphicsSetting::StaticClass()));
		SaveGameInstance->CurrentUpscaleMode = UpscaleMode;
		SaveGameInstance->CurrentNISMode = LoadGameInstance->CurrentNISMode;
		SaveGameInstance->NISSharpness = LoadGameInstance->NISSharpness;
		UGameplayStatics::SaveGameToSlot(SaveGameInstance, TEXT("BlasterGraphicsSetting"), 0);
	}
	else
	{
		USaveGraphicsSetting* SaveGameInstance = Cast<USaveGraphicsSetting>(UGameplayStatics::CreateSaveGameObject(USaveGraphicsSetting::StaticClass()));
		SaveGameInstance->CurrentUpscaleMode = UpscaleMode;
		UGameplayStatics::SaveGameToSlot(SaveGameInstance, TEXT("BlasterGraphicsSetting"), 0);
	
	}



	
}

void UMenuInGame::OnDLSSModeComboBoxValueChanged(FString Value, ESelectInfo::Type SelectionType)
{

		//Get the DLSS Mode
		UDLSSMode DLSSMode = GetDLSSModeFromDisplayName(Value);
		SetDLSSMode(DLSSMode);
	
}

void UMenuInGame::OnNISModeComboBoxValueChanged(FString Value, ESelectInfo::Type SelectionType)
{
	UNISMode NISMode = GetNISModeFromDisplayName(Value);
	UNISLibrary::SetNISMode(NISMode);

	float NISharpness = 0;
	//Set NIS Sharpness
	if (ValueNISSharpnessText)
	{
		NISharpness = ValueNISSharpnessText->GetText().ToString().IsNumeric() ? FCString::Atof(*ValueNISSharpnessText->GetText().ToString()) : 0.0f;
	}
	UNISLibrary::SetNISSharpness(NISharpness / 100);



	//Save the NIS mode and sharpness

	USaveGraphicsSetting* SaveGameInstance = Cast<USaveGraphicsSetting>(UGameplayStatics::CreateSaveGameObject(USaveGraphicsSetting::StaticClass()));
	SaveGameInstance->CurrentUpscaleMode = EUpscaleMode::EUM_ImageScaling;
	SaveGameInstance->CurrentNISMode = NISMode;
	SaveGameInstance->NISSharpness = NISharpness;
	UGameplayStatics::SaveGameToSlot(SaveGameInstance, TEXT("BlasterGraphicsSetting"), 0);
}

void UMenuInGame::OnNISSharpnessSliderValueChanged(float Value)
{
		UNISLibrary::SetNISSharpness(Value/100);
		//Change the sharpness value
		if (ValueNISSharpnessText)
		{
			ValueNISSharpnessText->SetText(FText::AsNumber(Value));
		}

}

void UMenuInGame::OnNISSharpnessSliderMouseEnd()
{
	if (NISSharpnessSlider)
	{
		float Value = NISSharpnessSlider->GetValue();

		//Save the sharpness
		USaveGraphicsSetting* SaveGameInstance = Cast<USaveGraphicsSetting>(UGameplayStatics::CreateSaveGameObject(USaveGraphicsSetting::StaticClass()));
		SaveGameInstance->CurrentUpscaleMode = EUpscaleMode::EUM_ImageScaling;
		SaveGameInstance->CurrentNISMode = SaveGameInstance->CurrentNISMode;
		SaveGameInstance->NISSharpness = Value;
		UGameplayStatics::SaveGameToSlot(SaveGameInstance, TEXT("BlasterGraphicsSetting"), 0);
	}
}


void UMenuInGame::OnDLSSFGCheckBoxChanged(bool bIsChecked)
{
	EStreamlineDLSSGMode DLSSGMode = bIsChecked ? EStreamlineDLSSGMode::On2X : EStreamlineDLSSGMode::Off;
	UStreamlineLibraryDLSSG::SetDLSSGMode(DLSSGMode);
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
		AddRow({DisplayModeComboBox});
		AddRow({DisplayResolutionComboBox});
		AddRow({DisplayMonitorComboBox});
		AddRow({UpscalingModeComboBox});
		AddRow({DLSSModeComboBox});
		AddRow({NISModeComboBox});
		AddRow({NISSharpnessSlider});
		AddRow({DLSSFGCheckBox});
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
