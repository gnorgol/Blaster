// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BlasterMenuScreen.h"
#include "Interfaces/OnlineSessionInterface.h"
#include <Components/CanvasPanel.h>
#include <Components/TextBlock.h>
#include <ButtonJoinGame.h>
#include <Components/VerticalBox.h>
#include "OnlineSessionSettings.h"
#pragma warning(push)
#pragma warning(disable: 4996)
#include "steam/steam_api.h"
#pragma warning(pop)


#include "Menu.generated.h"

#define RAW_APP_ID "2731180"






/**
 * 
 */
class UButton;
class UCheckBox;
class UCanvasPanel;
class UTextBlock;
class UButtonJoinGame;
class UVerticalBox;
class FOnlineSessionSearchResult;
UCLASS()
class MULTIPLAYERSESSIONS_API UMenu : public UBlasterMenuScreen
{
	GENERATED_BODY()
public:
	UFUNCTION(BlueprintCallable)
		void MenuSetup(int32 NumberOfPublicConnections = 4 , FString TypeOfMatch = TEXT("FreeForAll"), FString LobbyPath = TEXT("/Game/Maps/Lobby"), FString MapName = TEXT("Hangar"));
	UPROPERTY(BlueprintReadWrite, meta = (BindWidget))
		UButton* HostButton;
	UPROPERTY(BlueprintReadWrite, meta = (BindWidget))
		UButton* CreateButton;
	UPROPERTY(BlueprintReadWrite, meta = (BindWidget))
		UButton* JoinButton;

		static constexpr const char* APP_ID = RAW_APP_ID;

protected:
	virtual bool Initialize() override;
	virtual UWidget* ActivePanel() const override;
	virtual void BuildNavigation(UWidget* Panel) override;
	virtual void NativeDestruct() override;

	// Callbacks for the custom delegates
	UFUNCTION()
		void OnCreateSession(bool bWasSuccessful);

	void OnFindSessions(const TArray<FOnlineSessionSearchResult>& SessionResults, bool bWasSuccessful);
	void OnJoinSession(EOnJoinSessionCompleteResult::Type Result);
	UFUNCTION()
		void OnStartSession(bool bWasSuccessful);
	UFUNCTION()
		void OnDestroySession(bool bWasSuccessful);
private:

	UPROPERTY(meta = (BindWidget))
	UCanvasPanel* MainMenuPanel;
	UPROPERTY(meta = (BindWidget))
	UCanvasPanel* JoinMenuPanel;
	UPROPERTY(meta = (BindWidget))
	UTextBlock* InfoJoinText;
	UPROPERTY(meta = (BindWidget))
		UCanvasPanel* CreateMenuPanel;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCheckBox> FillBotsCheckBox;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCanvasPanel> BotDifficultyPanel;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCheckBox> BotEasyCheckBox;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCheckBox> BotNormalCheckBox;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCheckBox> BotHardCheckBox;

	UFUNCTION()
	void OnFillBotsChanged(bool bEnabled);
	UFUNCTION()
	void OnEasySelected(bool bChecked);
	UFUNCTION()
	void OnNormalSelected(bool bChecked);
	UFUNCTION()
	void OnHardSelected(bool bChecked);
	void SelectBotDifficulty(UCheckBox* Choice);

	void SetupMapChoices();
	void SelectMap(const FString& Name);

	UPROPERTY(Transient)
	TObjectPtr<UCheckBox> SolsticeCheckBox;

	UFUNCTION()
	void OnSolsticeSelected(bool bChecked);
	UFUNCTION()
	void OnOtherMapSelected(bool bChecked);
	UFUNCTION(BlueprintCallable)
	void ShowJoinMenu(ESlateVisibility bShow);
	UFUNCTION(BlueprintCallable)
	void ShowMainMenu(ESlateVisibility bShow);
	UFUNCTION(BlueprintCallable)
	void ShowCreateMenu(ESlateVisibility bShow);
	UPROPERTY(meta = (BindWidget))
	UVerticalBox* GamesBox;


	UPROPERTY(EditAnywhere, Category = HUD)
		TSubclassOf<class UUserWidget> ButtonJoinGameClass;

	void ClearGamesBox();


	UFUNCTION()
	void CreateButtonClicked();
	UFUNCTION()
	void JoinButtonClicked();

	void MenuTeardown();

	//The Subsystem that will be used to create the session
	class UMultiplayerSessionsSubsystem* MultiplayerSessionsSubsystem;
	UPROPERTY(BlueprintReadWrite, meta = (AllowPrivateAccess = "true"))
	int32 MaxNumPlayers{ 4 };
	UPROPERTY(BlueprintReadWrite, meta = (AllowPrivateAccess = "true"))
	FString GameMode {TEXT("FreeForAll")};
	UPROPERTY(BlueprintReadWrite, meta = (AllowPrivateAccess = "true"))
	FString MapName{ TEXT("Hangar") };

	FString PathToLobbyMap{ TEXT("") };
	FString PendingLobbyURL;

};
