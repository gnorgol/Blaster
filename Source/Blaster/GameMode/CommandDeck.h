#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Info.h"
#include "OnlineSessionSettings.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "Blaster/Character/BlasterSkins.h"
#include "CommandDeck.generated.h"

class UMultiplayerSessionsSubsystem;
class AWeapon;
class UAudioComponent;
class USoundWave;

// One replicated director per bridge. Only the listen host can change the
// manifest. Each machine renders its own instruments and rotating map.
UCLASS()
class BLASTER_API ACommandDeck : public AInfo
{
	GENERATED_BODY()

public:
	ACommandDeck();
	void Leave();
	bool CancelFitting(APlayerController* PC);
	bool IsFitting(const APlayerController* PC) const;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	enum class EOperation { Idle, Creating, Searching, Joining, Leaving, Travelling };
	EOperation Operation = EOperation::Idle;
	UPROPERTY(Replicated)
	uint8 Arena = 0;
	UPROPERTY(Replicated)
	bool bTeams = false;
	UPROPERTY(Replicated)
	uint8 Bots = 0;
	UPROPERTY(Replicated)
	uint8 Capacity = 8;
	UPROPERTY(Replicated)
	bool bHosting = false;

	UPROPERTY()
	TObjectPtr<UMultiplayerSessionsSubsystem> Sessions;

	TMap<FName, TWeakObjectPtr<AActor>> Instruments;
	TArray<TWeakObjectPtr<AActor>> AtlasPanel;
	TArray<FOnlineSessionSearchResult> Matches;
	FName Nearby;
	int32 Current = 0;
	int32 Crew = -1;
	FDelegateHandle RangeSpawnHandle;
	FString HostStatus;
	FString RadarStatus;
	double NextRefresh = 0;
	double ConfirmUntil = 0;

	void Display(FName Id, const FString& Text);
	void Refresh();
	void Command(FName Station, bool Use, bool Next, bool Option, int32 Direction = 0);
	struct FLeaf
	{
		TWeakObjectPtr<AActor> Actor;
		FVector Closed;
		int32 Door;
		float Travel;
	};
	TArray<FLeaf> Leaves;
	TArray<FVector> DoorCenters;
	float DoorAlpha[5]{};
	UPROPERTY(Replicated)
	uint8 OpenDoors = 0;
	uint8 PreviousDoorMask = 0;
	UPROPERTY()
	TObjectPtr<USoundWave> DoorOpenSound;
	UPROPERTY()
	TObjectPtr<USoundWave> DoorCloseSound;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAudioComponent>> DoorAudio;
	UPROPERTY()
	TArray<TSubclassOf<AWeapon>> RangeKits;
	bool bPad = false;

	// Each local view has its own fitting session. Only a confirmed look is sent.
	TWeakObjectPtr<class ACameraActor> FittingCamera;
	TWeakObjectPtr<class ABlasterCharacter> Mannequin;
	TWeakObjectPtr<class ABlasterCharacter> Visitor;
	TWeakObjectPtr<APlayerController> FittingController;
	TArray<TWeakObjectPtr<AActor>> HiddenVisitors;
	UPROPERTY(Transient)
	TObjectPtr<UBlasterSkinCatalog> WardrobeCatalog;
	UPROPERTY()
	TObjectPtr<class UAnimSequence> FittingIdle;
	TMap<FName, FBlasterStyle> Drafts;
	FBlasterStyle Draft;
	int32 SkinIndex = 0;
	int32 StyleRow = 0;
	bool bFaceTab = false;
	bool bFitSaveError = false;
	bool bEnterToSave = false;
	bool bFitCursor = false;
	TSharedPtr<class SWardrobePanel> Panel;
	UPROPERTY(Transient)
	TObjectPtr<class UWidgetComponent> FittingDisplay;
	void SelectStyleRow(int32 Row);
	void RefreshPanel();
	void ChangeOutfit(bool Shuffle);
	void SetFittingCursor(APlayerController* PC, bool Visible);
	void UpdateFittingFov();
	FVector2D PanelPoint(FVector2D Pixel) const;
	void ClickPanel(FVector2D LocalPoint);
	float PreviewYaw = 0.f;
	bool bPortrait = false;
	bool bCanStyle = false;
	bool bByWardrobe = false;
	bool StickHeld = true;
	double NextStickStep = 0;
	double FitMessageUntil = 0;
	void UpdateWardrobe(APlayerController* PC, bool Active, bool Use, int32 Direction);
	void StartFitting(APlayerController* PC);
	void ChangeLook(int32 Step);
	TMap<TWeakObjectPtr<AActor>, FTransform> FittingBoard;
	void FrameFitting();
	void ShowLook(bool Apply = true);
	struct FSignLine
	{
		TWeakObjectPtr<class UWidgetComponent> Display;
		TSharedPtr<class STextBlock> Caption;
		FString LastText;
	};
	TMap<FName, FSignLine> WardrobeLines;
	void BuildWardrobeSigns();
	void WardrobeSign();
	void EndFitting(bool Save);
	void UpdateRooms(float DeltaSeconds);
	void TrackRangeActor(AActor* Actor);
	void Publish();
	void Launch();
	UFUNCTION()
	void Created(bool Success);
	UFUNCTION()
	void DestroyedSession(bool Success);
	void Found(const TArray<FOnlineSessionSearchResult>& Results, bool Success);
	void Joined(EOnJoinSessionCompleteResult::Type Result);

#if WITH_DEV_AUTOMATION_TESTS
	friend class FDeckSessionTest;
	friend class FDeckRoundTripTest;
	friend class FBlasterStudioTest;
#endif
};
