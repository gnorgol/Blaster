// Fill out your copyright notice in the Description page of Project Settings.


#include "Menu.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Button.h"
#include "Components/CheckBox.h"
#include "Components/Slider.h"
#include "MultiplayerSessionsSubsystem.h"
#include "OnlineSessionSettings.h"
#include "Online/OnlineSessionNames.h"
#include "OnlineSubsystem.h"
#include "GameFramework/GameUserSettings.h"


void UMenu::MenuSetup(int32 NumberOfPublicConnections, FString TypeOfMatch,FString LobbyPath, FString Map)
{
	MaxNumPlayers = NumberOfPublicConnections;
	if (USlider* Limit = Cast<USlider>(GetWidgetFromName(TEXT("AnalogSlider_256"))))
	{
		MaxNumPlayers = FMath::Clamp(MaxNumPlayers, FMath::RoundToInt(Limit->GetMinValue()), FMath::RoundToInt(Limit->GetMaxValue()));
		Limit->SetValue(MaxNumPlayers);
		if (UTextBlock* Count = Cast<UTextBlock>(GetWidgetFromName(TEXT("ValueSlideText"))))
		{
			Count->SetText(FText::AsNumber(MaxNumPlayers));
		}
	}
	GameMode = TypeOfMatch;
	SelectMap(Map);
	PathToLobbyMap = FString::Printf(TEXT("%s?listen"), *LobbyPath);
	AddToViewport();
	SetVisibility(ESlateVisibility::Visible);
	SetIsFocusable(true);

	UWorld* World = GetWorld();
	if (!ensure(World != nullptr)) return;
	APlayerController* PlayerController = World->GetFirstPlayerController();
	if (!ensure(PlayerController != nullptr)) return;
	FInputModeUIOnly InputModeData;
	InputModeData.SetWidgetToFocus(TakeWidget());
	InputModeData.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PlayerController->SetInputMode(InputModeData);
	PlayerController->bShowMouseCursor = true;

	UGameInstance* GameInstance = World->GetGameInstance();
	if (!ensure(GameInstance != nullptr)) return;
	MultiplayerSessionsSubsystem = GameInstance->GetSubsystem<UMultiplayerSessionsSubsystem>();

	if (MultiplayerSessionsSubsystem)
	{
		MultiplayerSessionsSubsystem->MultiplayerOnCreateSessionComplete.AddDynamic(this, &ThisClass::OnCreateSession);
		MultiplayerSessionsSubsystem->MultiplayerOnFindSessionsComplete.AddUObject(this, &ThisClass::OnFindSessions);
		MultiplayerSessionsSubsystem->MultiplayerOnJoinSessionComplete.AddUObject(this, &ThisClass::OnJoinSession);
		MultiplayerSessionsSubsystem->MultiplayerOnStartSessionComplete.AddDynamic(this, &ThisClass::OnStartSession);
		MultiplayerSessionsSubsystem->MultiplayerOnDestroySessionComplete.AddDynamic(this, &ThisClass::OnDestroySession);

	}
#if !WITH_EDITOR
	SteamAPI_RestartAppIfNecessary(atoi(APP_ID));
#endif

	if (ISteamApps* SteamAppsInterface = SteamApps())
	{
		const FString CurrentGameLanguage = UTF8_TO_TCHAR(SteamAppsInterface->GetCurrentGameLanguage());

		//List of languages de el en es fr it ja pt ru uk vi zh-Hant
		if (CurrentGameLanguage == "japanese") FInternationalization::Get().SetCurrentCulture(TEXT("ja"));
		if (CurrentGameLanguage == "french") FInternationalization::Get().SetCurrentCulture(TEXT("fr"));
		if (CurrentGameLanguage == "german") FInternationalization::Get().SetCurrentCulture(TEXT("de"));
		if (CurrentGameLanguage == "spanish") FInternationalization::Get().SetCurrentCulture(TEXT("es"));
		if (CurrentGameLanguage == "italian") FInternationalization::Get().SetCurrentCulture(TEXT("it"));
		if (CurrentGameLanguage == "greek") FInternationalization::Get().SetCurrentCulture(TEXT("el"));
		if (CurrentGameLanguage == "portuguese") FInternationalization::Get().SetCurrentCulture(TEXT("pt"));
		if (CurrentGameLanguage == "russian") FInternationalization::Get().SetCurrentCulture(TEXT("ru"));
		if (CurrentGameLanguage == "ukrainian") FInternationalization::Get().SetCurrentCulture(TEXT("uk"));
		if (CurrentGameLanguage == "vietnamese") FInternationalization::Get().SetCurrentCulture(TEXT("vi"));
		if (CurrentGameLanguage == "tchinese") FInternationalization::Get().SetCurrentCulture(TEXT("zh-Hant"));
		if (CurrentGameLanguage == "english") FInternationalization::Get().SetCurrentCulture(TEXT("en"));
		}
	}

bool UMenu::Initialize()
{
	if (!Super::Initialize())
	{
		return false;
	}
	SetupMapChoices();
	if (CreateButton)
	{
		CreateButton->OnClicked.AddDynamic(this, &ThisClass::CreateButtonClicked);
	}
	if (JoinButton)
	{
		JoinButton->OnClicked.AddDynamic(this, &ThisClass::JoinButtonClicked);
	}
	if (FillBotsCheckBox && BotDifficultyPanel && BotEasyCheckBox && BotNormalCheckBox && BotHardCheckBox)
	{
		FillBotsCheckBox->OnCheckStateChanged.AddDynamic(this, &ThisClass::OnFillBotsChanged);
		BotEasyCheckBox->OnCheckStateChanged.AddDynamic(this, &ThisClass::OnEasySelected);
		BotNormalCheckBox->OnCheckStateChanged.AddDynamic(this, &ThisClass::OnNormalSelected);
		BotHardCheckBox->OnCheckStateChanged.AddDynamic(this, &ThisClass::OnHardSelected);
		OnFillBotsChanged(FillBotsCheckBox->IsChecked());
	}

	UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
	if (Settings && !IsDesignTime() && Settings->GetLastCPUBenchmarkResult() < 0.f)
	{
		Settings->RunHardwareBenchmark();
		float CPUBenchmark = Settings->GetLastCPUBenchmarkResult();
		float GPUBenchmark = Settings->GetLastGPUBenchmarkResult();
		//GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Green, FString::Printf(TEXT("CPUBenchmark : %f"), CPUBenchmark));
		//GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Green, FString::Printf(TEXT("GPUBenchmark : %f"), GPUBenchmark));
		// Déterminez le niveau de qualité en fonction des résultats du benchmark
		int32 Quality;
		if (CPUBenchmark > 250.0f && GPUBenchmark > 800.0f)
		{
			Quality = 3; // Epic
		}
		else if (CPUBenchmark > 100.0f && GPUBenchmark > 290.0f)
		{
			Quality = 2; // High
		}
		else if (CPUBenchmark > 50.0f && GPUBenchmark > 150.0f)
		{
			Quality = 1; // Medium
		}
		else
		{
			Quality = 0; // Low
		}

		// Appliquez le niveau de qualité
		//GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Green, FString::Printf(TEXT("Quality : %d"), Quality));
		Settings->ScalabilityQuality.SetFromSingleQualityLevel(Quality);
		Settings->ApplySettings(false);
		
	}
	UCommonActivatableWidget::ActivateWidget();
	return true;
}

void UMenu::NativeDestruct()
{
	Super::NativeDestruct();
	MenuTeardown();
}

void UMenu::OnCreateSession(bool bWasSuccessful)
{
	if (bWasSuccessful)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Green, TEXT("Session Created"));
		}
		UWorld* World = GetWorld();
		if (World)
		{
			World->ServerTravel(PendingLobbyURL);
		}
		
	}
	else
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Red, TEXT("Session Creation Failed"));
		}		
		CreateButton->SetIsEnabled(true);
		FillBotsCheckBox->SetIsEnabled(true);
		OnFillBotsChanged(FillBotsCheckBox->IsChecked());
	}
}

void UMenu::OnFindSessions(const TArray<FOnlineSessionSearchResult>& SessionResults, bool bWasSuccessful)
{
	JoinButton->SetIsEnabled(true);
	ClearGamesBox();
	for (const FOnlineSessionSearchResult& Result : SessionResults)
	{
		FString Mode;
		FString Map;
		const FOnlineSessionSettings& Settings = Result.Session.SessionSettings;
		if (!Result.IsValid() || !Settings.Get(FName("GameMode"), Mode) || !Settings.Get(FName("MapName"), Map))
		{
			continue;
		}

		UButtonJoinGame* Row = CreateWidget<UButtonJoinGame>(this, ButtonJoinGameClass);
		if (!ensure(Row))
		{
			break;
		}

		const int32 Capacity = Settings.NumPublicConnections;
		const int32 Occupied = Capacity - Result.Session.NumOpenPublicConnections;
		Row->HostNameText->SetText(FText::FromString(Result.Session.OwningUserName));
		Row->GameModeNameText->SetText(FText::FromString(Mode));
		Row->MapNameText->SetText(FText::FromString(Map));
		Row->NumPlayersText->SetText(FText::FromString(FString::Printf(TEXT("%d/%d"), Occupied, Capacity)));
		Row->SearchResult = Result;
		Row->MultiplayerSubsystem = MultiplayerSessionsSubsystem;
		Row->JoinButton->SetIsEnabled(Occupied < Capacity);
		GamesBox->AddChild(Row);
	}

	if (JoinMenuPanel->IsVisible()) RefreshNavigation();
	InfoJoinText->SetText(GamesBox->HasAnyChildren() ? FText::GetEmpty() :
		NSLOCTEXT("StartupMenu", "NoMatches", "No matches found. Try again or host a match."));
}

void UMenu::OnJoinSession(EOnJoinSessionCompleteResult::Type Result)
{
	IOnlineSubsystem* OnlineSubsystem = IOnlineSubsystem::Get();
	GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Green, TEXT("Joining Session"));
	if (OnlineSubsystem)
	{
		IOnlineSessionPtr SessionInterface = OnlineSubsystem->GetSessionInterface();
		if (SessionInterface.IsValid())
		{
			FString Address;
			if (SessionInterface->GetResolvedConnectString(NAME_GameSession, Address))
			{
				APlayerController* PlayerController = GetGameInstance()->GetFirstLocalPlayerController();
				if (PlayerController)
				{
					PlayerController->ClientTravel(Address, ETravelType::TRAVEL_Absolute);
				}
			}
		}
	}
	if (Result != EOnJoinSessionCompleteResult::Success)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Red, TEXT("Session Join Failed"));
			MultiplayerSessionsSubsystem->DestroySession();

		}
		JoinButton->SetIsEnabled(true);
	}
}



void UMenu::OnStartSession(bool bWasSuccessful)
{
	if (bWasSuccessful)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Green, TEXT("Session Started"));
		}
	}
	else
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Red, TEXT("Session Start Failed"));
		}
	}
}

void UMenu::OnDestroySession(bool bWasSuccessful)
{
	if (bWasSuccessful)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Green, TEXT("Session Destroyed"));
		}
	}
	else
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Red, TEXT("Session Destroy Failed"));
		}
	}
}



void UMenu::ShowJoinMenu(ESlateVisibility bShow)
{
	if (JoinMenuPanel)
	{
		JoinMenuPanel->SetVisibility(bShow);
	}
	else
	{
		GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Red, TEXT("Join Menu Panel not found"));
	}

}

void UMenu::ShowMainMenu(ESlateVisibility bShow)
{
	if (MainMenuPanel)
	{
		MainMenuPanel->SetVisibility(bShow);
	}
	else
	{
		GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Red, TEXT("Main Menu Panel not found"));
	}
	if (bShow == ESlateVisibility::Visible && !JoinButton->GetIsEnabled())
	{
			JoinButton->SetIsEnabled(true);
	}

}

void UMenu::ShowCreateMenu(ESlateVisibility bShow)
{
	if (CreateMenuPanel)
	{
		CreateMenuPanel->SetVisibility(bShow);
	}
	else
	{
		GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Red, TEXT("Create Menu Panel not found"));
	}
}

void UMenu::ClearGamesBox()
{
	if (GamesBox)
	{
		GamesBox->ClearChildren();
	}
	else
	{
		GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Red, TEXT("GamesBox not found"));
	}

}

void UMenu::OnFillBotsChanged(bool bEnabled)
{
	BotDifficultyPanel->SetIsEnabled(bEnabled);
}

void UMenu::OnEasySelected(bool bChecked)
{
	SelectBotDifficulty(BotEasyCheckBox);
}

void UMenu::OnNormalSelected(bool bChecked)
{
	SelectBotDifficulty(BotNormalCheckBox);
}

void UMenu::OnHardSelected(bool bChecked)
{
	SelectBotDifficulty(BotHardCheckBox);
}

void UMenu::SelectBotDifficulty(UCheckBox* Choice)
{
	// Keep one option selected even when the host clicks the active choice again.
	BotEasyCheckBox->SetIsChecked(Choice == BotEasyCheckBox);
	BotNormalCheckBox->SetIsChecked(Choice == BotNormalCheckBox);
	BotHardCheckBox->SetIsChecked(Choice == BotHardCheckBox);
}

void UMenu::SetupMapChoices()
{
	auto* Hangar = Cast<UCheckBox>(GetWidgetFromName(TEXT("HangarCheckBox")));
	auto* Highrise = Cast<UCheckBox>(GetWidgetFromName(TEXT("HighriseCheckBox")));
	auto* Example = Cast<UTextBlock>(GetWidgetFromName(TEXT("HighriseText")));
	if (!CreateMenuPanel || !Hangar || !Highrise || !Example) return;

	auto* First = Cast<UCanvasPanelSlot>(Hangar->Slot);
	auto* Last = Cast<UCanvasPanelSlot>(Highrise->Slot);
	if (!First || !Last) return;

	// Fit three choices in the existing map row without moving the translated heading.
	const FVector2D Origin = First->GetPosition();
	const float Gap = Last->GetPosition().X - Origin.X - First->GetSize().X;
	const float Width = (Last->GetPosition().X + Last->GetSize().X - Origin.X - 2 * Gap) / 3;
	const FVector2D Size(Width, First->GetSize().Y);
	First->SetSize(Size);
	Last->SetSize(Size);
	Last->SetPosition(Origin + FVector2D(Width + Gap, 0));

	SolsticeCheckBox = WidgetTree->ConstructWidget<UCheckBox>(UCheckBox::StaticClass(), TEXT("SolsticeCheckBox"));
	SolsticeCheckBox->SetWidgetStyle(Highrise->GetWidgetStyle());
	auto* Label = WidgetTree->ConstructWidget<UTextBlock>();
	Label->SetFont(Example->GetFont());
	Label->SetColorAndOpacity(Example->GetColorAndOpacity());
	Label->SetJustification(ETextJustify::Center);
	Label->SetText(FText::AsCultureInvariant(TEXT("Solstice")));
	SolsticeCheckBox->SetContent(Label);
	auto* SlotSolstice = CreateMenuPanel->AddChildToCanvas(SolsticeCheckBox);
	SlotSolstice->SetAnchors(First->GetAnchors());
	SlotSolstice->SetPosition(Origin + FVector2D(2 * (Width + Gap), 0));
	SlotSolstice->SetSize(Size);
	SlotSolstice->SetZOrder(First->GetZOrder());

	Hangar->OnCheckStateChanged.AddDynamic(this, &ThisClass::OnOtherMapSelected);
	Highrise->OnCheckStateChanged.AddDynamic(this, &ThisClass::OnOtherMapSelected);
	SolsticeCheckBox->OnCheckStateChanged.AddDynamic(this, &ThisClass::OnSolsticeSelected);
}

void UMenu::SelectMap(const FString& Name)
{
	MapName = Name;
	if (!SolsticeCheckBox) return;
	CastChecked<UCheckBox>(GetWidgetFromName(TEXT("HangarCheckBox")))->SetIsChecked(Name == TEXT("Hangar"));
	CastChecked<UCheckBox>(GetWidgetFromName(TEXT("HighriseCheckBox")))->SetIsChecked(Name == TEXT("Highrise"));
	SolsticeCheckBox->SetIsChecked(Name == TEXT("Solstice"));
}

void UMenu::OnSolsticeSelected(bool bChecked)
{
	SelectMap(TEXT("Solstice"));
}

void UMenu::OnOtherMapSelected(bool bChecked)
{
	if (bChecked) SolsticeCheckBox->SetIsChecked(false);
}

void UMenu::CreateButtonClicked()
{
	if (!ensure(MultiplayerSessionsSubsystem != nullptr))
	{
		return;
	}

	// Snapshot both options before the asynchronous session request.
	if (FillBotsCheckBox->IsChecked())
	{
		const TCHAR* Difficulty = BotEasyCheckBox->IsChecked() ? TEXT("Easy") :
			BotHardCheckBox->IsChecked() ? TEXT("Hard") : TEXT("Normal");
		PendingLobbyURL = PathToLobbyMap + TEXT("?FillEmptySlotsWithBots=1?BotDifficulty=") + Difficulty;
	}
	else
	{
		PendingLobbyURL = PathToLobbyMap + TEXT("?FillEmptySlotsWithBots=0");
	}
	CreateButton->SetIsEnabled(false);
	FillBotsCheckBox->SetIsEnabled(false);
	BotDifficultyPanel->SetIsEnabled(false);
	MultiplayerSessionsSubsystem->CreateSession(MaxNumPlayers, GameMode, MapName);
}

void UMenu::JoinButtonClicked()
{
	if (!ensure(MultiplayerSessionsSubsystem))
	{
		return;
	}

	ShowMainMenu(ESlateVisibility::Hidden);
	ShowJoinMenu(ESlateVisibility::Visible);
	ClearGamesBox();
	InfoJoinText->SetText(NSLOCTEXT("StartupMenu", "Searching", "Searching for matches..."));
	JoinButton->SetIsEnabled(false);
	if (IOnlineSubsystem* Online = IOnlineSubsystem::Get())
	{
		const IOnlineSessionPtr Sessions = Online->GetSessionInterface();
		if (Sessions.IsValid() && Sessions->GetNamedSession(NAME_GameSession))
		{
			MultiplayerSessionsSubsystem->DestroySession();
		}
	}
	MultiplayerSessionsSubsystem->FindSessions(10000);
}

void UMenu::MenuTeardown()
{
	RemoveFromParent();
	SetVisibility(ESlateVisibility::Hidden);
	SetIsFocusable(false);

	UWorld* World = GetWorld();
	if (!ensure(World != nullptr)) return;
	APlayerController* PlayerController = World->GetFirstPlayerController();
	if (!ensure(PlayerController != nullptr)) return;
	FInputModeGameOnly InputModeData;
	PlayerController->SetInputMode(InputModeData);
	PlayerController->bShowMouseCursor = false;
}

UWidget* UMenu::ActivePanel() const
{
	if (CreateMenuPanel && CreateMenuPanel->IsVisible()) return CreateMenuPanel;
	if (JoinMenuPanel && JoinMenuPanel->IsVisible()) return JoinMenuPanel;
	return MainMenuPanel;
}

void UMenu::BuildNavigation(UWidget* Panel)
{
	if (Panel == CreateMenuPanel)
	{
		AddRow({GetWidgetFromName(TEXT("AnalogSlider_256"))});
		AddRow({GetWidgetFromName(TEXT("FreeForAllCheckBox")), GetWidgetFromName(TEXT("TeamDeathmatchCheckBox"))});
		AddRow({GetWidgetFromName(TEXT("HangarCheckBox")), GetWidgetFromName(TEXT("HighriseCheckBox")), SolsticeCheckBox});
		AddRow({FillBotsCheckBox});
		AddRow({BotEasyCheckBox, BotNormalCheckBox, BotHardCheckBox});
		UWidget* Back = GetWidgetFromName(TEXT("ReturnMainMenuButton_1"));
		AddRow({Back, CreateButton});
		AddRow({GetWidgetFromName(TEXT("QuitButton_2"))});
		SetBackAction(Back, HostButton);
	}
	else if (Panel == JoinMenuPanel)
	{
		MinimumWidth = 1640.f;
		for (UWidget* Child : GamesBox->GetAllChildren())
		{
			if (auto* Row = Cast<UButtonJoinGame>(Child)) AddRow({Row->JoinButton});
		}
		UWidget* Back = GetWidgetFromName(TEXT("ReturnMainMenuButton"));
		AddRow({Back});
		AddRow({GetWidgetFromName(TEXT("QuitButton_1"))});
		SetBackAction(Back, JoinButton);
	}
	else
	{
		AddRow({HostButton});
		AddRow({JoinButton});
		AddRow({GetWidgetFromName(TEXT("QuitButton"))});
	}
}
