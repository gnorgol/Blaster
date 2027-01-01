// Fill out your copyright notice in the Description page of Project Settings.


#include "BlasterGameMode.h"
#include "Blaster/AI/BlasterAIController.h"
#include "Blaster/Character/BlasterCharacter.h"
#include "Blaster/PlayerController/BlasterPlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Blaster/PlayerStart/TeamPlayerStart.h"
#include "Engine/PlayerStartPIE.h"
#include "Components/CapsuleComponent.h"
#include "Blaster/PlayerState/BlasterPlayerState.h"
#include "Blaster/GameState/BlasterGameState.h"
#include "EngineUtils.h"
#include "MultiplayerSessionsSubsystem.h"


namespace MatchState
{
	const FName Cooldown = FName("Cooldown"); 

}




ABlasterGameMode::ABlasterGameMode()
{
	bDelayedStart = true;
	BotControllerClass = ABlasterAIController::StaticClass();

	EasyBotSettings.ReactionTime = 0.8f;
	EasyBotSettings.AimErrorRadius = 220.f;
	EasyBotSettings.DetectionRange = 2800.f;
	EasyBotSettings.AttackRange = 2200.f;
	EasyBotSettings.PreferredCombatDistance = 950.f;
	EasyBotSettings.TargetRefreshInterval = 0.8f;
	EasyBotSettings.AimRefreshInterval = 0.2f;

	NormalBotSettings = FBotDifficultySettings();

	HardBotSettings.ReactionTime = 0.15f;
	HardBotSettings.AimErrorRadius = 35.f;
	HardBotSettings.DetectionRange = 6000.f;
	HardBotSettings.AttackRange = 5000.f;
	HardBotSettings.PreferredCombatDistance = 550.f;
	HardBotSettings.TargetRefreshInterval = 0.2f;
	HardBotSettings.AimRefreshInterval = 0.06f;
}

void ABlasterGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	// Relative travel carries the host's selection from the lobby into the match and subsequent rounds.
	const FString BotFillOption = UGameplayStatics::ParseOption(Options, TEXT("FillEmptySlotsWithBots"));
	if (BotFillOption == TEXT("0") || BotFillOption == TEXT("1"))
	{
		bFillEmptySlotsWithBots = (BotFillOption == TEXT("1"));
	}
	else if (UGameplayStatics::HasOption(Options, TEXT("FillEmptySlotsWithBots")))
	{
		UE_LOG(LogTemp, Warning, TEXT("Invalid FillEmptySlotsWithBots option; keeping the GameMode default"));
	}
	const FString Difficulty = UGameplayStatics::ParseOption(Options, TEXT("BotDifficulty"));
	if (Difficulty == TEXT("Easy"))
	{
		BotDifficulty = EBotDifficulty::Easy;
	}
	else if (Difficulty == TEXT("Normal"))
	{
		BotDifficulty = EBotDifficulty::Normal;
	}
	else if (Difficulty == TEXT("Hard"))
	{
		BotDifficulty = EBotDifficulty::Hard;
	}
}

bool ABlasterGameMode::ReturnCrewToDeck()
{
	if (GetNetMode() != NM_ListenServer) return false;

	// Keep the connections and the named session. Relative travel also preserves
	// the host's bot options for the next round.
	const bool bPreviousSeamless = bUseSeamlessTravel;
	bUseSeamlessTravel = true;
	if (GetWorld()->ServerTravel(TEXT("/Game/Maps/CommandDeck?listen"))) return true;
	bUseSeamlessTravel = bPreviousSeamless;
	return false;
}

void ABlasterGameMode::BeginPlay()
{
	Super::BeginPlay();
	LevelStartingTime = GetWorld()->GetTimeSeconds();
}

void ABlasterGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	ScheduleBotReconciliation();
}

void ABlasterGameMode::Logout(AController* Exiting)
{
	PendingSpawns.Remove(Exiting);
	Super::Logout(Exiting);
	ScheduleBotReconciliation();
}

void ABlasterGameMode::ScheduleBotReconciliation()
{
	if (!bFillEmptySlotsWithBots || GetWorld() == nullptr || GetMatchState() != MatchState::InProgress)
	{
		return;
	}

	GetWorldTimerManager().SetTimer(BotReconciliationTimer, this, &ABlasterGameMode::ReconcileBots, 0.5f, false);
}

void ABlasterGameMode::ReconcileBots()
{
	if (!bFillEmptySlotsWithBots || !HasAuthority() || GetMatchState() != MatchState::InProgress)
	{
		return;
	}

	TSubclassOf<ABlasterAIController> EffectiveBotControllerClass = BotControllerClass;
	if (EffectiveBotControllerClass == nullptr)
	{
		EffectiveBotControllerClass = ABlasterAIController::StaticClass();
	}

	int32 HumanPlayerCount = 0;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		++HumanPlayerCount;
	}

	TArray<ABlasterAIController*> ExistingBots;
	for (TActorIterator<ABlasterAIController> It(GetWorld()); It; ++It)
	{
		ExistingBots.Add(*It);
	}

	const int32 DesiredBotCount = FMath::Max(0, GetTargetPlayerCount() - HumanPlayerCount);
	UE_LOG(LogTemp, Display, TEXT("Bot reconciliation: humans=%d existingBots=%d desiredBots=%d"), HumanPlayerCount, ExistingBots.Num(), DesiredBotCount);
	while (ExistingBots.Num() > DesiredBotCount)
	{
		ABlasterAIController* BotController = ExistingBots.Pop();
		OnBotRemoved(BotController);
		if (APawn* BotPawn = BotController->GetPawn())
		{
			BotPawn->Destroy();
		}
		BotController->Destroy();
	}

	for (int32 BotNumber = ExistingBots.Num(); BotNumber < DesiredBotCount; ++BotNumber)
	{
		ABlasterAIController* BotController = GetWorld()->SpawnActor<ABlasterAIController>(EffectiveBotControllerClass);
		if (BotController == nullptr)
		{
			UE_LOG(LogTemp, Error, TEXT("Unable to spawn Blaster bot controller"));
			break;
		}

		BotController->ConfigureBot(BotDifficulty, GetBotDifficultySettings(), NextBotIndex++);
		OnBotCreated(BotController);
		RestartPlayer(BotController);
		if (PendingSpawns.Contains(BotController))
		{
			continue;
		}
		if (BotController->GetPawn() == nullptr)
		{
			UE_LOG(LogTemp, Error, TEXT("Unable to spawn a pawn for Blaster bot"));
			OnBotRemoved(BotController);
			BotController->Destroy();
			continue;
		}
		UE_LOG(LogTemp, Display, TEXT("Spawned Blaster bot %s"), *BotController->GetName());
	}
}

int32 ABlasterGameMode::GetTargetPlayerCount() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	const UMultiplayerSessionsSubsystem* SessionsSubsystem = GameInstance ? GameInstance->GetSubsystem<UMultiplayerSessionsSubsystem>() : nullptr;
	if (SessionsSubsystem && SessionsSubsystem->DesiredNumPublicConnections > 0)
	{
		return SessionsSubsystem->DesiredNumPublicConnections;
	}
	return FMath::Max(1, FallbackTargetPlayerCount);
}

const FBotDifficultySettings& ABlasterGameMode::GetBotDifficultySettings() const
{
	switch (BotDifficulty)
	{
	case EBotDifficulty::Easy:
		return EasyBotSettings;
	case EBotDifficulty::Hard:
		return HardBotSettings;
	case EBotDifficulty::Normal:
	default:
		return NormalBotSettings;
	}
}

void ABlasterGameMode::OnBotCreated(ABlasterAIController* BotController)
{
}

void ABlasterGameMode::OnBotRemoved(ABlasterAIController* BotController)
{
	ABlasterGameState* BlasterGameState = GetGameState<ABlasterGameState>();
	ABlasterPlayerState* BotPlayerState = BotController ? BotController->GetPlayerState<ABlasterPlayerState>() : nullptr;
	if (BlasterGameState && BotPlayerState)
	{
		BlasterGameState->TopScoringPlayers.Remove(BotPlayerState);
	}
}

void ABlasterGameMode::OnMatchStateSet()
{
	Super::OnMatchStateSet();

	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; It++)
	{
		ABlasterPlayerController* PlayerController = Cast<ABlasterPlayerController>(*It);
		if (PlayerController)
		{
			PlayerController->OnMatchStateSet(MatchState, bTeamMatch);
		}
	}

	if (GetMatchState() == MatchState::InProgress)
	{
		ScheduleBotReconciliation();
	}
	else
	{
		GetWorldTimerManager().ClearTimer(BotReconciliationTimer);
		GetWorldTimerManager().ClearTimer(SpawnRetryTimer);
		PendingSpawns.Reset();
	}
}
void ABlasterGameMode::SetMatchStatest(FName NewState)
{
	MatchState = NewState;
	OnMatchStateSet();
}
void ABlasterGameMode::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (MatchState == MatchState::WaitingToStart)
	{
		CountdownTime = WarmupTime - GetWorld()->GetTimeSeconds() + LevelStartingTime - lastTime;
		if (CountdownTime <= 0.0f)
		{
			StartMatch();
		}

	}
	else if (MatchState == MatchState::InProgress)
	{
		CountdownTime = WarmupTime + MatchTime - GetWorld()->GetTimeSeconds() + LevelStartingTime;
		lastTime = CountdownTime;

		if (CountdownTime <= 0.0f)
		{
			lastTime = 0.f;
			SetMatchState(MatchState::Cooldown);
		}
	}
	else if (MatchState == MatchState::Cooldown)
	{
		CountdownTime = CooldownTime + WarmupTime + MatchTime - GetWorld()->GetTimeSeconds() + LevelStartingTime - lastTime;
		if (CountdownTime <= 0.0f)
		{
			RestartGame();
		}
	}
}

void ABlasterGameMode::PlayerEliminated(ABlasterCharacter* EliminatedPlayer, AController* VictimController, AController* Killer, EWeaponType KillerWeaponType)
{
	ABlasterPlayerState* KillerPlayerState = Killer ? Killer->GetPlayerState<ABlasterPlayerState>() : nullptr;
	ABlasterPlayerState* VictimPlayerState = VictimController ? VictimController->GetPlayerState<ABlasterPlayerState>() : nullptr;
	ABlasterGameState* BlasterGameState = GetGameState<ABlasterGameState>();

	if (VictimPlayerState)
	{
		VictimPlayerState->AddToDefeats(1);
		VictimPlayerState->SetKilledBy(KillerPlayerState ? KillerPlayerState->GetPlayerName() : FString());
		FTimerHandle KilledByTimer;
		GetWorldTimerManager().SetTimer(KilledByTimer, [VictimPlayerState]() {VictimPlayerState->SetKilledBy(""); }, 5.f, false);
	}
	if (KillerPlayerState && KillerPlayerState != VictimPlayerState && BlasterGameState)
	{
		TArray<ABlasterPlayerState*> PlayersCurrentlyTopScoring;
		for (auto TopPlayer : BlasterGameState->TopScoringPlayers)
		{
			PlayersCurrentlyTopScoring.Add(TopPlayer);
		}
		KillerPlayerState->AddToScore(1.f);
		BlasterGameState->UpdateTopScoringPlayers(KillerPlayerState);
		if (BlasterGameState->TopScoringPlayers.Contains(KillerPlayerState))
		{
			ABlasterCharacter* CharacterWinner = Cast<ABlasterCharacter>(KillerPlayerState->GetPawn());
			if (CharacterWinner)
			{
				CharacterWinner->MultcastGainTheLead();
			}

		}

		for (int32 i = 0; i < PlayersCurrentlyTopScoring.Num(); i++)
		{
			if (!BlasterGameState->TopScoringPlayers.Contains(PlayersCurrentlyTopScoring[i]))
			{
				ABlasterCharacter* CharacterLoser = Cast<ABlasterCharacter>(PlayersCurrentlyTopScoring[i]->GetPawn());
				if (CharacterLoser)
				{
					CharacterLoser->MulticastLoseTheLead();
				}
			}

		}


		KillerPlayerState->SetKillName(VictimPlayerState->GetPlayerName());
		//clear kill after 5 seconds
		FTimerHandle KillTimer;
		GetWorldTimerManager().SetTimer(KillTimer, [KillerPlayerState]() {KillerPlayerState->SetKillName(""); }, 5.f, false);
		//KillerPlayerState->UpdateKillFieldHUD(KillerPlayerState->GetPlayerName(), VictimPlayerState->GetPlayerName());
	}
	ABlasterCharacter* KillerCharacter = Killer ? Cast<ABlasterCharacter>(Killer->GetPawn()) : nullptr;

	if (EliminatedPlayer)
	{
		EliminatedPlayer->RagdollDeath(false);
		EliminatedPlayer->SetKiller(KillerCharacter);		
	}
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator();It; It++)
	{
		ABlasterPlayerController* PlayerController = Cast<ABlasterPlayerController>(*It);
		if (PlayerController && KillerPlayerState && VictimPlayerState)
		{
			PlayerController->BrodcastKillFeed(KillerPlayerState, VictimPlayerState, KillerWeaponType);
		}

	}
}

void ABlasterGameMode::RestartPlayer(AController* NewPlayer)
{
	RestartAtFreeStart(NewPlayer, false);
}

void ABlasterGameMode::RequestRespawn(ACharacter* CharacterToRespawn, AController* Controller)
{
	if (CharacterToRespawn)
	{
		CharacterToRespawn->Reset();
		CharacterToRespawn->Destroy();
	}
	RestartAtFreeStart(Controller, true);
}

void ABlasterGameMode::RestartAtFreeStart(AController* Controller, bool bRespawn)
{
	if (!IsValid(Controller) || Controller->GetPawn() || MustSpectate(Cast<APlayerController>(Controller)))
	{
		return;
	}

	UClass* PawnClass = GetDefaultPawnClassForController(Controller);
	ACharacter* Template = PawnClass ? Cast<ACharacter>(PawnClass->GetDefaultObject()) : nullptr;
	if (!Template)
	{
		Super::RestartPlayer(Controller);
		return;
	}

	const ABlasterPlayerState* State = Controller->GetPlayerState<ABlasterPlayerState>();
	const ETeam Team = bTeamMatch && State ? State->GetTeam() : ETeam::ET_NoTeam;
	const UCapsuleComponent* Capsule = Template->GetCapsuleComponent();
	TArray<const ABlasterCharacter*> Players;
	for (TActorIterator<ABlasterCharacter> It(GetWorld()); It; ++It)
	{
		if (!It->IsDead()) Players.Add(*It);
	}

	// Check actual positions, including pawns spawned earlier in this server frame.
	// This also catches distinct PlayerStarts whose capsules overlap.
	const auto IsOccupied = [&](const FVector& Position)
	{
		for (const ABlasterCharacter* Player : Players)
		{
			const UCapsuleComponent* Other = Player->GetCapsuleComponent();
			const FVector Delta = Player->GetActorLocation() - Position;
			const float Separation = Capsule->GetScaledCapsuleRadius() + Other->GetScaledCapsuleRadius();
			if (FMath::Abs(Delta.Z) < Capsule->GetScaledCapsuleHalfHeight() + Other->GetScaledCapsuleHalfHeight()
				&& Delta.SizeSquared2D() < FMath::Square(Separation))
			{
				return true;
			}
		}
		return false;
	};

	// Prefer the team's base on entry and neutral starts after elimination.
	// Resolve small floor intersections on legacy maps before checking the final position.
	TArray<FTransform> Choices;
	int32 BestPriority = -1;
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		const ATeamPlayerStart* TeamStart = Cast<ATeamPlayerStart>(*It);
		if (TeamStart && TeamStart->Team != Team) continue;

		const bool bPreferredStart = bRespawn ? !TeamStart : TeamStart != nullptr;
		int32 Priority = bPreferredStart ? 2 : 0;
		if (It->IsA<APlayerStartPIE>()) Priority = 4;
		FVector Position = It->GetActorLocation();
		const FRotator Rotation = It->GetActorRotation();
		if (Priority + 1 < BestPriority || IsOccupied(Position)) continue;
		if (!GetWorld()->EncroachingBlockingGeometry(Template, Position, Rotation))
		{
			++Priority;
		}
		else if (!GetWorld()->FindTeleportSpot(Template, Position, Rotation) || IsOccupied(Position))
		{
			continue;
		}

		if (Priority > BestPriority)
		{
			BestPriority = Priority;
			Choices.Reset();
		}
		if (Priority == BestPriority) Choices.Emplace(Rotation, Position);
	}

	if (Choices.IsEmpty())
	{
		// Unreal's default restart may reuse a cached, occupied start when no start is free.
		PendingSpawns.Add(Controller, bRespawn);
		if (!GetWorldTimerManager().IsTimerActive(SpawnRetryTimer))
		{
			GetWorldTimerManager().SetTimer(SpawnRetryTimer, this, &ABlasterGameMode::RetryPendingSpawns, 0.25f, true);
		}
		return;
	}

	PendingSpawns.Remove(Controller);
	RestartPlayerAtTransform(Controller, Choices[FMath::RandHelper(Choices.Num())]);
}

void ABlasterGameMode::RetryPendingSpawns()
{
	auto Waiting = MoveTemp(PendingSpawns);
	for (const auto& Entry : Waiting)
	{
		RestartAtFreeStart(Entry.Key.Get(), Entry.Value);
	}
	if (PendingSpawns.IsEmpty()) GetWorldTimerManager().ClearTimer(SpawnRetryTimer);
}

void ABlasterGameMode::PlayerLeftGame(ABlasterPlayerState* PlayerStateLever)
{
	if (PlayerStateLever == nullptr)
	{
		return;
	}
	ABlasterGameState* BlasterGameState = GetGameState<ABlasterGameState>();
	if (BlasterGameState && BlasterGameState->TopScoringPlayers.Contains(PlayerStateLever))
	{
		BlasterGameState->TopScoringPlayers.Remove(PlayerStateLever);
	}
	ABlasterCharacter* CharacterLeaving = Cast<ABlasterCharacter>(PlayerStateLever->GetPawn());
	if (CharacterLeaving)
	{
		CharacterLeaving->RagdollDeath(true);
	}


}

float ABlasterGameMode::CalculateDamage(AController* Killer, AController* Victim, float Damage)
{
	return Damage;
}

void ABlasterGameMode::SendChatMsg(const FText& Text, const FString& PlayerName)
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		ABlasterPlayerController* BlasterPlayerController = Cast<ABlasterPlayerController>(*It);
		if (BlasterPlayerController)
		{
			BlasterPlayerController->ClientChatCommitted(Text, PlayerName);
		}
	}
}



