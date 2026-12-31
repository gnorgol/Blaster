#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Info.h"
#include "OnlineSessionSettings.h"
#include "Interfaces/OnlineSessionInterface.h"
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
#endif
};
