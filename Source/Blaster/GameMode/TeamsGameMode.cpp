// Fill out your copyright notice in the Description page of Project Settings.


#include "TeamsGameMode.h"
#include "Blaster/GameState/BlasterGameState.h"
#include "Blaster/PlayerState/BlasterPlayerState.h"
#include "Blaster/PlayerController/BlasterPlayerController.h"
#include "Kismet/GameplayStatics.h"

void ATeamsGameMode::HandleMatchHasStarted()
{
	Super::HandleMatchHasStarted();

	ABlasterGameState* BGameState = Cast<ABlasterGameState>(UGameplayStatics::GetGameState(this));
	if (BGameState)
	{
		for (auto PState : BGameState->PlayerArray)
		{
			ABlasterPlayerState* BPState = Cast<ABlasterPlayerState>(PState.Get());
			if (BPState && BPState->GetTeam() == ETeam::ET_NoTeam)
			{
				if (BGameState->BlueTeam.Num() >= BGameState->RedTeam.Num())
				{
					BPState->SetTeam(ETeam::ET_RedTeam);
					BGameState->RedTeam.AddUnique(BPState);
				}
				else
				{
					BPState->SetTeam(ETeam::ET_BlueTeam);
					BGameState->BlueTeam.AddUnique(BPState);
				}
			}
		}
	}
}

float ATeamsGameMode::CalculateDamage(AController* Killer, AController* Victim, float Damage)
{
	if (Killer == nullptr || Victim == nullptr)
	{
		return Damage;
	}
	ABlasterPlayerState* KillerPlayerState = Killer->GetPlayerState<ABlasterPlayerState>();
	ABlasterPlayerState* VictimPlayerState = Victim->GetPlayerState<ABlasterPlayerState>();
	if (KillerPlayerState == nullptr || VictimPlayerState == nullptr)
	{
		return Damage;
	}
	if (KillerPlayerState->GetTeam() == VictimPlayerState->GetTeam())
	{
		return 0.f;
	}
	return Damage;
}

void ATeamsGameMode::PlayerEliminated(ABlasterCharacter* EliminatedPlayer, AController* VictimController, AController* Killer, EWeaponType KillerWeaponType)
{
	Super::PlayerEliminated(EliminatedPlayer, VictimController, Killer, KillerWeaponType);

	ABlasterGameState* BGameState = Cast<ABlasterGameState>(UGameplayStatics::GetGameState(this));
	ABlasterPlayerState* KillerPlayerState = Killer ? Cast<ABlasterPlayerState>(Killer->PlayerState) : nullptr;

	if (BGameState && KillerPlayerState)
	{
		if (KillerPlayerState->GetTeam() == ETeam::ET_BlueTeam)
		{
			BGameState->SetBlueTeamScore();
		}
		else if (KillerPlayerState->GetTeam() == ETeam::ET_RedTeam)
		{
			BGameState->SetRedTeamScore();

		}

	}
}



ATeamsGameMode::ATeamsGameMode()
{
	bTeamMatch = true;
}

void ATeamsGameMode::OnBotSpawned(ABlasterAIController* BotController)
{
	Super::OnBotSpawned(BotController);

	ABlasterGameState* BGameState = GetGameState<ABlasterGameState>();
	ABlasterPlayerState* BotPlayerState = BotController ? BotController->GetPlayerState<ABlasterPlayerState>() : nullptr;
	if (BGameState == nullptr || BotPlayerState == nullptr || BotPlayerState->GetTeam() != ETeam::ET_NoTeam)
	{
		return;
	}

	if (BGameState->BlueTeam.Num() >= BGameState->RedTeam.Num())
	{
		BotPlayerState->SetTeam(ETeam::ET_RedTeam);
		BGameState->RedTeam.AddUnique(BotPlayerState);
	}
	else
	{
		BotPlayerState->SetTeam(ETeam::ET_BlueTeam);
		BGameState->BlueTeam.AddUnique(BotPlayerState);
	}
}

void ATeamsGameMode::OnBotRemoved(ABlasterAIController* BotController)
{
	Super::OnBotRemoved(BotController);

	ABlasterGameState* BGameState = GetGameState<ABlasterGameState>();
	ABlasterPlayerState* BotPlayerState = BotController ? BotController->GetPlayerState<ABlasterPlayerState>() : nullptr;
	if (BGameState == nullptr || BotPlayerState == nullptr)
	{
		return;
	}

	BGameState->RedTeam.Remove(BotPlayerState);
	BGameState->BlueTeam.Remove(BotPlayerState);
}

void ATeamsGameMode::PostLogin(APlayerController* NewPlayer)
{
Super::PostLogin(NewPlayer);

	ABlasterGameState* BGameState = Cast<ABlasterGameState>(UGameplayStatics::GetGameState(this));
	if (BGameState)
	{
		ABlasterPlayerState* BPState = Cast<ABlasterPlayerState>(NewPlayer->PlayerState);
		if (BPState && BPState->GetTeam() == ETeam::ET_NoTeam)
		{
			if (BGameState->BlueTeam.Num() >= BGameState->RedTeam.Num())
			{
				BPState->SetTeam(ETeam::ET_RedTeam);
				BGameState->RedTeam.AddUnique(BPState);
			}
			else
			{
				BPState->SetTeam(ETeam::ET_BlueTeam);
				BGameState->BlueTeam.AddUnique(BPState);
			}
		}
	}

}

void ATeamsGameMode::Logout(AController* Exiting)
{
	Super::Logout(Exiting);

	ABlasterGameState* BGameState = Cast<ABlasterGameState>(UGameplayStatics::GetGameState(this));
	if (BGameState)
	{
		ABlasterPlayerState* BPState = Cast<ABlasterPlayerState>(Exiting->PlayerState);
		if (BPState)
		{
			if (BGameState->RedTeam.Contains(BPState))
			{
				BGameState->RedTeam.Remove(BPState);
			}
			else if (BGameState->BlueTeam.Contains(BPState))
			{
				BGameState->BlueTeam.Remove(BPState);
			}
		}
	}
}
