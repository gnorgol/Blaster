#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "Blaster/Character/BlasterSkins.h"
#include "BlasterAIController.generated.h"

UENUM(BlueprintType)
enum class EBotDifficulty : uint8
{
	Easy UMETA(DisplayName = "Easy"),
	Normal UMETA(DisplayName = "Normal"),
	Hard UMETA(DisplayName = "Hard")
};

USTRUCT(BlueprintType)
struct FBotDifficultySettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bots")
	float ReactionTime = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bots")
	float AimErrorRadius = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bots")
	float DetectionRange = 4000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bots")
	float AttackRange = 3000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bots")
	float PreferredCombatDistance = 700.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bots")
	float TargetRefreshInterval = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bots")
	float AimRefreshInterval = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bots|Objectives")
	float ObjectiveRefreshInterval = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bots|Objectives")
	float PickupSearchRadius = 3500.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bots|Objectives")
	float LowHealthThreshold = 45.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bots|Objectives")
	float LowShieldThreshold = 20.f;
};

class ABlasterCharacter;

UCLASS()
class BLASTER_API ABlasterAIController : public AAIController
{
	GENERATED_BODY()

public:
	ABlasterAIController();
	virtual void Tick(float DeltaSeconds) override;
	virtual void UpdateControlRotation(float DeltaTime, bool bUpdatePawn = true) override;
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

	void ConfigureBot(EBotDifficulty InDifficulty, const FBotDifficultySettings& InSettings, int32 InBotIndex);

private:
	void RefreshTarget();
	void RefreshObjective();
	bool FollowObjective();
	bool HasNavMesh() const;
	bool CanWalkDirectly(const FVector& Point) const;
	bool MoveToPoint(const FVector& Point, float AcceptanceRadius);
	void UpdateCombat(float DeltaSeconds, bool bVisible);
	bool TryThrowGrenade(float TargetDistance);
	void UpdateCombatMovement();
	void UpdatePatrol();
	bool IsValidEnemy(const ABlasterCharacter* Candidate) const;
	void SetFiring(bool bShouldFire);

	UPROPERTY()
	ABlasterCharacter* BotCharacter;

	UPROPERTY()
	ABlasterCharacter* CurrentTarget;

	TWeakObjectPtr<AActor> CurrentObjective;
	TWeakObjectPtr<AActor> FailedObjective;
	bool bTakingDetour = false;
	float RetryObjectiveTime = 0.f;
	TOptional<FVector> LastSeenLocation;

	EBotDifficulty Difficulty = EBotDifficulty::Normal;
	FBotDifficultySettings Settings;
	int32 BotIndex = 0;
	FName BotSkinId;
	FBlasterStyle BotStyle;
	float TimeSinceTargetAcquired = 0.f;
	float TimeUntilTargetRefresh = 0.f;
	float TimeUntilAimRefresh = 0.f;
	float TimeUntilMoveUpdate = 0.f;
	float TimeUntilStrafeChange = 0.f;
	float StrafeSide = 1.f;
	float TimeUntilNextShot = 0.f;
	float TimeUntilGrenade = 0.f;
	float SniperAimTime = 0.f;
	bool bSettlingForSniperShot = false;
	float TimeUntilObjectiveRefresh = 0.f;
	FVector CurrentAimPoint = FVector::ZeroVector;
	bool bIsFiring = false;
};
