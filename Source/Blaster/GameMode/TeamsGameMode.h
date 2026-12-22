// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BlasterGameMode.h"
#include "TeamsGameMode.generated.h"

/**
 * 
 */
UCLASS()
class BLASTER_API ATeamsGameMode : public ABlasterGameMode
{
	GENERATED_BODY()



protected:
	virtual void HandleMatchHasStarted() override;
	virtual float CalculateDamage(AController* Killer, AController* Victim, float Damage) override;
	virtual void PlayerEliminated(ABlasterCharacter* EliminatedPlayer, AController* VictimController, AController* Killer, EWeaponType KillerWeaponType) override;
	virtual void OnBotSpawned(ABlasterAIController* BotController) override;
	virtual void OnBotRemoved(ABlasterAIController* BotController) override;


public:
	ATeamsGameMode();
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	
};
