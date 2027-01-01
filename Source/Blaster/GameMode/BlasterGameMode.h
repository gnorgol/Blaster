// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameMode.h"
#include "Blaster/AI/BlasterAIController.h"
#include <Blaster/Weapon/WeaponTypes.h>
#include "BlasterGameMode.generated.h"

namespace MatchState
{
	extern BLASTER_API const FName Cooldown; // Match duration has ended, displaying cooldown screen
}

/**
 * 
 */
class ABlasterCharacter;
class ABlasterPlayerController;
class ABlasterPlayerState;

UCLASS()
class BLASTER_API ABlasterGameMode : public AGameMode
{
	GENERATED_BODY()

public:
	ABlasterGameMode();
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void Tick(float DeltaTime) override;
	virtual void RestartPlayer(AController* NewPlayer) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual void PlayerEliminated(ABlasterCharacter* EliminatedPlayer, AController* VictimController, AController* Killer, EWeaponType KillerWeaponType);
	virtual void RequestRespawn(ACharacter* CharacterToRespawn , AController* Controller);
	void PlayerLeftGame(ABlasterPlayerState* PlayerStateLever);
	bool ReturnCrewToDeck();
	virtual float CalculateDamage(AController* Killer, AController* Victim, float Damage);
	void SendChatMsg(const FText& Text, const FString& PlayerName);

	UPROPERTY(EditDefaultsOnly, Category = "Time")
		float WarmupTime = 5.0f;
	UPROPERTY(EditDefaultsOnly, Category = "Time")
		float MatchTime = 120.0f;
	UPROPERTY(EditDefaultsOnly, Category = "Time")
		float CooldownTime = 10.0f;
	UPROPERTY(EditDefaultsOnly, Category = "Time")
		float LevelStartingTime = 0.f;

	float lastTime = 0.f;

	bool bTeamMatch = false;

	UPROPERTY(EditDefaultsOnly, Category = "Bots")
	bool bFillEmptySlotsWithBots = true;

	UPROPERTY(EditDefaultsOnly, Category = "Bots", meta = (ClampMin = "1", UIMin = "1"))
	int32 FallbackTargetPlayerCount = 4;

	UPROPERTY(EditDefaultsOnly, Category = "Bots")
	EBotDifficulty BotDifficulty = EBotDifficulty::Normal;

	UPROPERTY(EditDefaultsOnly, Category = "Bots")
	TSubclassOf<ABlasterAIController> BotControllerClass;

	UPROPERTY(EditDefaultsOnly, Category = "Bots|Difficulty")
	FBotDifficultySettings EasyBotSettings;

	UPROPERTY(EditDefaultsOnly, Category = "Bots|Difficulty")
	FBotDifficultySettings NormalBotSettings;

	UPROPERTY(EditDefaultsOnly, Category = "Bots|Difficulty")
	FBotDifficultySettings HardBotSettings;

protected:
	virtual void BeginPlay() override;
	virtual void OnMatchStateSet() override;
	virtual void OnBotCreated(ABlasterAIController* BotController);
	virtual void OnBotRemoved(ABlasterAIController* BotController);
private:
	void RestartAtFreeStart(AController* Controller, bool bRespawn);
	void RetryPendingSpawns();
	TMap<TWeakObjectPtr<AController>, bool> PendingSpawns;
	FTimerHandle SpawnRetryTimer;

	void ScheduleBotReconciliation();
	void ReconcileBots();
	int32 GetTargetPlayerCount() const;
	const FBotDifficultySettings& GetBotDifficultySettings() const;

	float CountdownTime = 0.0f;
	FTimerHandle BotReconciliationTimer;
	int32 NextBotIndex = 1;

public:
	FORCEINLINE float GetCountdownTime() const { return CountdownTime; }

	void SetMatchStatest(FName NewState);
	//FORCEINLINE void SetMatchState(FName NewState) { MatchState = NewState; }
};
