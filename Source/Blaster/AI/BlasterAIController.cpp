#include "BlasterAIController.h"

#include "Blaster/BlasterComponents/CombatComponent.h"
#include "Blaster/BlasterTypes/Team.h"
#include "Blaster/Character/BlasterCharacter.h"
#include "Blaster/Character/BlasterSkins.h"
#include "Blaster/PlayerState/BlasterPlayerState.h"
#include "Blaster/Weapon/Weapon.h"
#include "Blaster/Pickups/Pickup.h"
#include "Blaster/Pickups/HealthPickup.h"
#include "Blaster/Pickups/ShieldPickup.h"
#include "Blaster/Pickups/AmmoPickup.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "EngineUtils.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameMode.h"

namespace
{
	constexpr float MinGrenadeDistance = 1150.f;
	constexpr float MaxGrenadeDistance = 2100.f;

	struct FWeaponDistances
	{
		float Preferred;
		float Maximum;
	};

	FWeaponDistances GetWeaponDistances(const AWeapon* Weapon, const FBotDifficultySettings& Settings)
	{
		switch (Weapon ? Weapon->GetWeaponType() : EWeaponType::EWT_MAX)
		{
		case EWeaponType::EWT_Shotgun: return { 420.f, FMath::Min(1100.f, Settings.AttackRange) };
		case EWeaponType::EWT_SubmachineGun: return { 650.f, FMath::Min(1900.f, Settings.AttackRange) };
		case EWeaponType::EWT_SniperRifle: return { FMath::Min(2600.f, Settings.AttackRange * 0.85f), Settings.AttackRange };
		case EWeaponType::EWT_RocketLauncher:
		case EWeaponType::EWT_GrenadeLauncher: return { 1500.f, Settings.AttackRange };
		default: return { Settings.PreferredCombatDistance, Settings.AttackRange };
		}
	}

	bool IsAvailableWeapon(AWeapon* Weapon)
	{
		return IsValid(Weapon) && !Weapon->GetOwner() && !Weapon->IsEmpty() &&
			(Weapon->GetWeaponState() == EWeaponState::EWS_Initial || Weapon->GetWeaponState() == EWeaponState::EWS_Dropped);
	}
}

ABlasterAIController::ABlasterAIController()
{
	PrimaryActorTick.bCanEverTick = true;
	bWantsPlayerState = true;
}

void ABlasterAIController::ConfigureBot(EBotDifficulty InDifficulty, const FBotDifficultySettings& InSettings, int32 InBotIndex)
{
	Difficulty = InDifficulty;
	Settings = InSettings;
	BotIndex = InBotIndex;

	if (PlayerState)
	{
		PlayerState->SetPlayerName(FString::Printf(TEXT("BOT %02d"), BotIndex));
	}
}

void ABlasterAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	BotCharacter = Cast<ABlasterCharacter>(InPawn);
	CurrentTarget = nullptr;
	CurrentObjective.Reset();
	FailedObjective.Reset();
	LastSeenLocation.Reset();
	TimeSinceTargetAcquired = 0.f;
	TimeUntilTargetRefresh = 0.f;
	TimeUntilAimRefresh = 0.f;
	TimeUntilMoveUpdate = 0.f;
	TimeUntilStrafeChange = 0.f;
	TimeUntilNextShot = 0.f;
	TimeUntilGrenade = FMath::FRandRange(8.f, 14.f);
	SniperAimTime = 0.f;
	bSettlingForSniperShot = false;
	TimeUntilObjectiveRefresh = FMath::FRandRange(0.f, 0.3f);

	if (PlayerState)
	{
		PlayerState->SetPlayerName(FString::Printf(TEXT("BOT %02d"), BotIndex));
	}
	if (BotCharacter)
	{
		if (BotSkinId.IsNone())
		{
			if (const auto* Catalog = UBlasterSkinCatalog::LoadCatalog())
			{
				BotSkinId = Catalog->ChooseBotSkin(GetWorld());
				if (FBlasterStyle::DefaultTop(BotSkinId))
				{
					if (FMath::RandRange(0, 3)) BotStyle.ShuffleOutfit(BotSkinId);
					if (FMath::RandBool())
					{
						TArray<uint8> Cuts;
						for (uint8 Cut=1; Cut<=FBlasterStyle::LastHaircut; ++Cut)
							if (FBlasterStyle::Available(BotSkinId,&FBlasterStyle::Haircut,Cut)) Cuts.Add(Cut);
						if (Cuts.Num()) BotStyle.Haircut = Cuts[FMath::RandHelper(Cuts.Num())];
					}
				}
			}
		}
		BotCharacter->SetSkin(BotSkinId, BotStyle);
		GetPathFollowingComponent()->SetBlockDetection(35.f, 0.2f, 5);
		UCharacterMovementComponent* Movement = BotCharacter->GetCharacterMovement();
		Movement->GetNavMovementProperties()->bUseAccelerationForPaths = true;
		Movement->SetAvoidanceEnabled(true);
		Movement->AvoidanceConsiderationRadius = 350.f;
	}
	if (BotCharacter && BotCharacter->HasAuthority() && !BotCharacter->IsWeaponEquipped())
	{
		BotCharacter->SpawnDefaultWeapon();
	}
}

void ABlasterAIController::OnUnPossess()
{
	SetFiring(false);
	ClearFocus(EAIFocusPriority::Gameplay);
	CurrentObjective.Reset();
	BotCharacter = nullptr;
	CurrentTarget = nullptr;
	Super::OnUnPossess();
}

void ABlasterAIController::UpdateControlRotation(float DeltaTime, bool bUpdatePawn)
{
	const FRotator Previous = GetControlRotation();
	Super::UpdateControlRotation(DeltaTime, false);
	if (APawn* ControlledPawn = GetPawn())
	{
		FRotator Desired = GetControlRotation();
		const FVector Velocity = ControlledPawn->GetVelocity();
		if (!GetFocusActor() && Velocity.SizeSquared2D() > FMath::Square(60.f))
		{
			Desired = Velocity.GetSafeNormal2D().Rotation();
		}
		const FRotator Facing = FMath::RInterpTo(Previous, Desired, DeltaTime, 12.f);
		SetControlRotation(Facing);
		if (bUpdatePawn)
		{
			ControlledPawn->FaceRotation(Facing, DeltaTime);
		}
	}
}

void ABlasterAIController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const AGameMode* GameMode = GetWorld()->GetAuthGameMode<AGameMode>();
	if (!HasAuthority() || !IsValid(BotCharacter) || BotCharacter->IsDead() || BotCharacter->GetDisableGameplayInput() ||
		(GameMode && GameMode->GetMatchState() != MatchState::InProgress))
	{
		SetFiring(false);
		ClearFocus(EAIFocusPriority::Gameplay);
		CurrentObjective.Reset();
		if (GetMoveStatus() != EPathFollowingStatus::Idle)
		{
			StopMovement();
		}
		return;
	}

	TimeUntilMoveUpdate -= DeltaSeconds;
	TimeUntilStrafeChange -= DeltaSeconds;
	TimeUntilTargetRefresh -= DeltaSeconds;
	if (TimeUntilTargetRefresh <= 0.f || (CurrentTarget && !IsValidEnemy(CurrentTarget)))
	{
		RefreshTarget();
		TimeUntilTargetRefresh = FMath::Max(Settings.TargetRefreshInterval, 0.1f);
	}

	const bool bVisible = IsValidEnemy(CurrentTarget) && LineOfSightTo(CurrentTarget);
	UpdateCombat(DeltaSeconds, bVisible);

	TimeUntilObjectiveRefresh -= DeltaSeconds;
	if (TimeUntilObjectiveRefresh <= 0.f && !CurrentObjective.IsValid() && !bSettlingForSniperShot)
	{
		RefreshObjective();
		TimeUntilObjectiveRefresh = FMath::Max(Settings.ObjectiveRefreshInterval, 0.2f);
	}

	if (bSettlingForSniperShot || FollowObjective() || TimeUntilMoveUpdate > 0.f)
	{
		return;
	}

	if (bVisible)
	{
		UpdateCombatMovement();
	}
	else if (!CurrentTarget && (LastSeenLocation.IsSet() || GetMoveStatus() == EPathFollowingStatus::Idle))
	{
		UpdatePatrol();
	}
}

void ABlasterAIController::RefreshTarget()
{
	ABlasterCharacter* BestTarget = nullptr;
	float BestDistanceSquared = FMath::Square(Settings.DetectionRange);

	for (TActorIterator<ABlasterCharacter> It(GetWorld()); It; ++It)
	{
		ABlasterCharacter* Candidate = *It;
		if (!IsValidEnemy(Candidate))
		{
			continue;
		}

		const float DistanceSquared = FVector::DistSquared(BotCharacter->GetActorLocation(), Candidate->GetActorLocation());
		// Prefer to finish a duel instead of switching between nearby opponents.
		const float Score = Candidate == CurrentTarget ? DistanceSquared * 0.65f : DistanceSquared;
		if (DistanceSquared <= FMath::Square(Settings.DetectionRange) && Score < BestDistanceSquared && LineOfSightTo(Candidate))
		{
			BestDistanceSquared = Score;
			BestTarget = Candidate;
		}
	}

	if (CurrentTarget != BestTarget)
	{
		SetFiring(false);
		if (!IsValidEnemy(CurrentTarget))
		{
			LastSeenLocation.Reset();
		}
		CurrentTarget = BestTarget;
		TimeSinceTargetAcquired = 0.f;
		TimeUntilAimRefresh = 0.f;
		SniperAimTime = 0.f;
		TimeUntilMoveUpdate = 0.f;
		TimeUntilStrafeChange = 0.f;
	}
}

void ABlasterAIController::UpdateCombat(float DeltaSeconds, bool bVisible)
{
	UCombatComponent* Combat = BotCharacter->GetCombatComponent();
	AWeapon* EquippedWeapon = BotCharacter->GetEquippedWeapon();
	TimeUntilNextShot -= DeltaSeconds;
	TimeUntilGrenade -= DeltaSeconds;
	bSettlingForSniperShot = false;
	if (bVisible)
	{
		LastSeenLocation = CurrentTarget->GetActorLocation();
		TimeSinceTargetAcquired += DeltaSeconds;
		TimeUntilAimRefresh -= DeltaSeconds;
	}

	if (!Combat || !EquippedWeapon)
	{
		ClearFocus(EAIFocusPriority::Gameplay);
		SniperAimTime = 0.f;
		SetFiring(false);
		return;
	}

	const EWeaponType WeaponType = EquippedWeapon->GetWeaponType();
	const bool bSniper = WeaponType == EWeaponType::EWT_SniperRifle;
	const bool bExplosive = WeaponType == EWeaponType::EWT_RocketLauncher || WeaponType == EWeaponType::EWT_GrenadeLauncher;
	const float Distance = bVisible ? BotCharacter->GetDistanceTo(CurrentTarget) : MAX_flt;
	const float MinimumDistance = bSniper ? 1000.f : (bExplosive ? 950.f : 0.f);
	const bool bInWeaponRange = Distance >= MinimumDistance && Distance <= GetWeaponDistances(EquippedWeapon, Settings).Maximum;
	const bool bInGrenadeRange = TimeUntilGrenade <= 0.f && Combat->GetGrenades() > 0 &&
		Distance >= MinGrenadeDistance && Distance <= MaxGrenadeDistance;
	const bool bTrackTarget = bVisible && ((!CurrentObjective.IsValid() && (bInWeaponRange || bInGrenadeRange)) ||
		BotCharacter->GetCombatState() == ECombatState::ECS_ThrowingGrenade);
	if (bTrackTarget)
	{
		SetFocus(CurrentTarget, EAIFocusPriority::Gameplay);
	}
	else
	{
		ClearFocus(EAIFocusPriority::Gameplay);
	}

	AWeapon* Backup = Combat->GetSecondaryWeapon();
	const bool bSwap = IsValid(Backup) && !Backup->IsEmpty() &&
		((EquippedWeapon->IsEmpty() && Combat->GetCarriedAmmo() == 0) ||
		 (bVisible && Distance < MinimumDistance && Distance <= GetWeaponDistances(Backup, Settings).Maximum &&
		  Backup->GetWeaponType() != EWeaponType::EWT_SniperRifle &&
		  Backup->GetWeaponType() != EWeaponType::EWT_RocketLauncher && Backup->GetWeaponType() != EWeaponType::EWT_GrenadeLauncher) ||
		 (EquippedWeapon->bDestroyWeapon && !Backup->bDestroyWeapon &&
		  (!bVisible || Distance >= 1200.f || GetWeaponDistances(Backup, Settings).Preferred < 1200.f)));
	if (bSwap || EquippedWeapon->IsEmpty() || BotCharacter->GetCombatState() != ECombatState::ECS_Unoccupied)
	{
		SniperAimTime = 0.f;
		SetFiring(false);
		Combat->SetAimingForAI(false);
		if (BotCharacter->GetCombatState() == ECombatState::ECS_Unoccupied)
		{
			if (bSwap)
			{
				Combat->SwapWeapon();
			}
			else
			{
				Combat->ReloadForAI();
			}
		}
		return;
	}

	const bool bFacingTarget = bTrackTarget && BotCharacter->GetHorizontalDotProductTo(CurrentTarget) > 0.9f;
	if (bFacingTarget && TryThrowGrenade(Distance))
	{
		Combat->SetAimingForAI(false);
		SniperAimTime = 0.f;
		return;
	}

	const bool bCanAttack = bFacingTarget && bInWeaponRange;
	if (bCanAttack)
	{
		if (TimeUntilAimRefresh <= 0.f)
		{
			const FVector TargetCenter = CurrentTarget->GetActorLocation() + FVector(0.f, 0.f, CurrentTarget->BaseEyeHeight * 0.75f);
			CurrentAimPoint = TargetCenter + FMath::VRand() * FMath::FRandRange(0.f, Settings.AimErrorRadius);
			TimeUntilAimRefresh = FMath::Max(Settings.AimRefreshInterval, 0.03f);
		}
		Combat->SetHitTargetForAI(CurrentAimPoint);
	}
	Combat->SetAimingForAI(bCanAttack);
	if (!bCanAttack || TimeSinceTargetAcquired < Settings.ReactionTime)
	{
		SniperAimTime = 0.f;
		SetFiring(false);
		return;
	}

	if (bSniper)
	{
		SetFiring(false);
		if (CurrentObjective.IsValid() || TimeUntilNextShot > 0.55f)
		{
			SniperAimTime = 0.f;
			return;
		}
		bSettlingForSniperShot = true;
		if (GetMoveStatus() != EPathFollowingStatus::Idle)
		{
			StopMovement();
		}
		SniperAimTime = BotCharacter->GetVelocity().SizeSquared2D() <= FMath::Square(90.f) ? SniperAimTime + DeltaSeconds : 0.f;
		if (SniperAimTime < FMath::Max(0.45f, Settings.ReactionTime))
		{
			return;
		}
	}

	if (EquippedWeapon->bAutomaticFire && !bSniper)
	{
		SetFiring(true);
	}
	else if (TimeUntilNextShot <= 0.f)
	{
		SetFiring(true);
		SetFiring(false);
		TimeUntilNextShot = FMath::Max(EquippedWeapon->FireDelay, 0.22f) + FMath::FRandRange(0.03f, 0.15f);
		if (bSniper)
		{
			TimeUntilNextShot = FMath::Max(TimeUntilNextShot, FMath::FRandRange(1.65f, 2.2f));
			SniperAimTime = 0.f;
			bSettlingForSniperShot = false;
		}
	}
}

bool ABlasterAIController::TryThrowGrenade(float TargetDistance)
{
	UCombatComponent* Combat = BotCharacter->GetCombatComponent();
	if (TimeUntilGrenade > 0.f || Combat->GetGrenades() <= 0 || CurrentObjective.IsValid() ||
		TimeSinceTargetAcquired < 1.f || TargetDistance < MinGrenadeDistance || TargetDistance > MaxGrenadeDistance)
	{
		return false;
	}

	const FVector Target = CurrentTarget->GetActorLocation();
	for (TActorIterator<ABlasterCharacter> It(GetWorld()); It; ++It)
	{
		if (*It != BotCharacter && !It->IsDead() && !IsValidEnemy(*It) &&
			FVector::DistSquared(It->GetActorLocation(), Target) < FMath::Square(950.f))
		{
			TimeUntilGrenade = 2.f;
			return false;
		}
	}

	SetFiring(false);
	TimeUntilGrenade = FMath::FRandRange(14.f, 24.f);
	return Combat->TryThrowGrenadeForAI(Target + FVector(0.f, 0.f, 250.f));
}

void ABlasterAIController::RefreshObjective()
{
	UCombatComponent* Combat = BotCharacter->GetCombatComponent();
	if (!Combat || BotCharacter->GetCombatState() != ECombatState::ECS_Unoccupied)
	{
		return;
	}

	AWeapon* Equipped = BotCharacter->GetEquippedWeapon();
	AWeapon* Backup = Combat->GetSecondaryWeapon();
	const bool bOutOfAmmo = !Equipped || (Equipped->IsEmpty() && Combat->GetCarriedAmmo() == 0);
	const bool bNeedsWeapon = bOutOfAmmo || !Backup || (Backup->IsEmpty() && Equipped->bDestroyWeapon);
	const bool bNeedsHealth = BotCharacter->GetHealth() <= BotCharacter->GetMaxHealth() * Settings.LowHealthThreshold / 100.f;
	const bool bNeedsShield = BotCharacter->GetShield() <= Settings.LowShieldThreshold;
	const bool bNeedsAmmo = Equipped && Combat->GetCarriedAmmo() + Equipped->GetCurrentAmmo() <= Equipped->GetMagCapacity() / 2;

	if (!bNeedsWeapon && !bNeedsHealth && !bNeedsShield && !bNeedsAmmo)
	{
		return;
	}

	TSet<AActor*> Unavailable;
	if (GetWorld()->GetTimeSeconds() < RetryObjectiveTime)
	{
		Unavailable.Add(FailedObjective.Get());
	}
	for (TActorIterator<ABlasterAIController> It(GetWorld()); It; ++It)
	{
		if (It->CurrentObjective.IsValid())
		{
			Unavailable.Add(It->CurrentObjective.Get());
		}
	}

	const bool bHasNavMesh = HasNavMesh();
	float BestScore = MAX_flt;
	auto Consider = [&](AActor* Candidate, float Priority)
	{
		const float Distance = BotCharacter->GetDistanceTo(Candidate);
		if (Unavailable.Contains(Candidate) || Distance > Settings.PickupSearchRadius ||
			(CurrentTarget && !bOutOfAmmo && Distance > (Priority >= 2.f ? 1200.f : 500.f)))
		{
			return;
		}
		const float Score = (Distance + 300.f) * FMath::FRandRange(0.8f, 1.2f) / Priority;
		if (Score < BestScore && (bHasNavMesh || CanWalkDirectly(Candidate->GetActorLocation())))
		{
			BestScore = Score;
			CurrentObjective = Candidate;
		}
	};

	if (bNeedsWeapon)
	{
		for (TActorIterator<AWeapon> It(GetWorld()); It; ++It)
		{
			AWeapon* Weapon = *It;
			if (IsAvailableWeapon(Weapon) && (bOutOfAmmo || Weapon->GetWeaponType() != Equipped->GetWeaponType()))
			{
				Consider(Weapon, bOutOfAmmo ? 5.f : 2.f);
			}
		}
	}
	if (bNeedsHealth || bNeedsShield || bNeedsAmmo)
	{
		for (TActorIterator<APickup> It(GetWorld()); It; ++It)
		{
			const AAmmoPickup* Ammo = Cast<AAmmoPickup>(*It);
			if (bNeedsHealth && It->IsA<AHealthPickup>())
			{
				Consider(*It, 3.f);
			}
			else if (bNeedsAmmo && Ammo && Ammo->GetWeaponType() == Equipped->GetWeaponType())
			{
				Consider(*It, bOutOfAmmo ? 4.f : 1.f);
			}
			else if (bNeedsShield && It->IsA<AShieldPickup>())
			{
				Consider(*It, 1.f);
			}
		}
	}

	if (!CurrentObjective.IsValid())
	{
		return;
	}

	// Vary the approach on longer, non-urgent runs, never the actual pickup position.
	const FVector Start = BotCharacter->GetNavAgentLocation();
	const FVector Goal = CurrentObjective->GetActorLocation();
	const FVector Offset = Goal - Start;
	bTakingDetour = false;
	if (bHasNavMesh && !CurrentTarget && !bOutOfAmmo && !bNeedsHealth && Offset.Size2D() > 1100.f && FMath::FRand() < 0.65f)
	{
		const FVector Side = FVector::CrossProduct(FVector::UpVector, Offset.GetSafeNormal2D());
		const float Lateral = FMath::FRandRange(220.f, 480.f) * (FMath::RandBool() ? 1.f : -1.f);
		bTakingDetour = MoveToPoint(Start + Offset * FMath::FRandRange(0.35f, 0.65f) + Side * Lateral, 100.f);
	}
	if (!bTakingDetour && !MoveToPoint(Goal, 35.f))
	{
		StopMovement();
	}
}

bool ABlasterAIController::FollowObjective()
{
	AActor* Goal = CurrentObjective.Get();
	if (!Goal && !CurrentObjective.IsStale())
	{
		return false;
	}

	AWeapon* Weapon = Cast<AWeapon>(Goal);
	const bool bBreakOff = Goal && CurrentTarget && BotCharacter->GetDistanceTo(Goal) > 1200.f &&
		BotCharacter->GetEquippedWeapon() && !BotCharacter->GetEquippedWeapon()->IsEmpty() && !Goal->IsA<AHealthPickup>();
	if (Goal && !bBreakOff && (!Weapon || IsAvailableWeapon(Weapon)))
	{
		if (Weapon && Weapon->GetAreaSphere()->IsOverlappingActor(BotCharacter))
		{
			if (BotCharacter->GetCombatState() != ECombatState::ECS_Unoccupied)
			{
				return true;
			}
			SetFiring(false);
			BotCharacter->GetCombatComponent()->EquipWeapon(Weapon);
		}
		else if (GetMoveStatus() != EPathFollowingStatus::Idle)
		{
			return true;
		}
		else if (bTakingDetour && MoveToPoint(Goal->GetActorLocation(), 35.f))
		{
			bTakingDetour = false;
			return true;
		}
		else
		{
			// A blocked path or an inaccessible item must not pin the bot here.
			FailedObjective = Goal;
			RetryObjectiveTime = GetWorld()->GetTimeSeconds() + 8.f;
		}
	}
	CurrentObjective.Reset();
	TimeUntilMoveUpdate = 0.f;
	StopMovement();
	return false;
}

bool ABlasterAIController::HasNavMesh() const
{
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Nav || !Nav->GetDefaultNavDataInstance(FNavigationSystem::DontCreate) || !BotCharacter)
	{
		return false;
	}
	// Stale or partial navmesh data must not freeze bots standing outside its tiles.
	FNavLocation Projected;
	return Nav->ProjectPointToNavigation(BotCharacter->GetNavAgentLocation(), Projected, FVector(100.f, 100.f, 250.f));
}

bool ABlasterAIController::CanWalkDirectly(const FVector& Point) const
{
	// On maps without a navmesh, only take short, clear steps with ground support.
	const FVector Start = BotCharacter->GetActorLocation();
	const FVector End(Point.X, Point.Y, Start.Z);
	if (FVector::DistSquared(Start, End) > FMath::Square(1300.f))
	{
		return false;
	}
	const UCapsuleComponent* Capsule = BotCharacter->GetCapsuleComponent();
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(BotDirectMove), false, BotCharacter);
	const FCollisionShape Shape = FCollisionShape::MakeSphere(Capsule->GetScaledCapsuleRadius());
	if (GetWorld()->SweepTestByChannel(Start, End, FQuat::Identity, ECC_Pawn, Shape, Params))
	{
		return false;
	}
	const FVector Down(0.f, 0.f, Capsule->GetScaledCapsuleHalfHeight() + BotCharacter->GetCharacterMovement()->MaxStepHeight);
	for (float Alpha : { 0.5f, 1.f })
	{
		const FVector Sample = FMath::Lerp(Start, End, Alpha);
		FHitResult Floor;
		if (!GetWorld()->LineTraceSingleByChannel(Floor, Sample, Sample - Down, ECC_Pawn, Params) ||
			!BotCharacter->GetCharacterMovement()->IsWalkable(Floor))
		{
			return false;
		}
	}
	return true;
}

bool ABlasterAIController::MoveToPoint(const FVector& Point, float AcceptanceRadius)
{
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!HasNavMesh())
	{
		const FVector Goal(Point.X, Point.Y, BotCharacter->GetNavAgentLocation().Z);
		return CanWalkDirectly(Point) && MoveToLocation(Goal, AcceptanceRadius, false, false, false, true, nullptr, false)
			== EPathFollowingRequestResult::RequestSuccessful;
	}
	FNavLocation Projected;
	if (!Nav->ProjectPointToNavigation(Point, Projected, FVector(100.f, 100.f, 250.f)))
	{
		return false;
	}
	return MoveToLocation(Projected.Location, AcceptanceRadius, false, true, false, true, nullptr, false)
		== EPathFollowingRequestResult::RequestSuccessful;
}

void ABlasterAIController::UpdateCombatMovement()
{
	const FVector Start = BotCharacter->GetNavAgentLocation();
	const FVector Target = CurrentTarget->GetNavAgentLocation();
	const FVector Offset = Start - Target;
	const float Distance = Offset.Size2D();
	const FVector Outward = Distance > UE_KINDA_SMALL_NUMBER ? Offset.GetSafeNormal2D() : -BotCharacter->GetActorForwardVector();
	const float PreferredDistance = GetWeaponDistances(BotCharacter->GetEquippedWeapon(), Settings).Preferred;
	const float Advance = FMath::Clamp((Distance - PreferredDistance) * 0.7f, -450.f, 750.f);
	const float NextRadius = FMath::Max(Distance - Advance, 150.f);
	if (TimeUntilStrafeChange <= 0.f)
	{
		StrafeSide = FMath::RandBool() ? 1.f : -1.f;
		TimeUntilStrafeChange = FMath::FRandRange(1.6f, 3.f);
	}
	const float Angle = FMath::RadiansToDegrees(FMath::FRandRange(260.f, 460.f) / NextRadius);
	const float Turn = FMath::Clamp(Angle, 5.f, 50.f) * StrafeSide;
	TimeUntilMoveUpdate = FMath::FRandRange(0.55f, 0.85f);
	const bool bHasNavMesh = HasNavMesh();
	for (float Step : { Turn, Turn * 0.5f, -Turn, -Turn * 0.5f })
	{
		FVector Destination = Target + Outward.RotateAngleAxis(Step, FVector::UpVector) * NextRadius;
		Destination.Z = Start.Z;
		FVector Hit;
		if ((!bHasNavMesh || !UNavigationSystemV1::NavigationRaycast(this, Start, Destination, Hit, nullptr, this)) &&
			MoveToPoint(Destination, 35.f))
		{
			StrafeSide = FMath::Sign(Step);
			return;
		}
	}
	UpdatePatrol();
}

void ABlasterAIController::UpdatePatrol()
{
	TimeUntilMoveUpdate = 0.4f;
	if (LastSeenLocation.IsSet() && !CurrentTarget)
	{
		const FVector SearchPoint = LastSeenLocation.GetValue();
		LastSeenLocation.Reset();
		if (MoveToPoint(SearchPoint, 100.f))
		{
			return;
		}
	}
	if (!HasNavMesh())
	{
		const FVector Start = BotCharacter->GetActorLocation();
		const float Heading = BotCharacter->GetActorRotation().Yaw + FMath::FRandRange(-30.f, 30.f);
		const float Side = FMath::RandBool() ? 1.f : -1.f;
		for (float Turn : { 0.f, 45.f, -45.f, 90.f, -90.f, 135.f, -135.f, 180.f })
		{
			const FVector Direction = FRotator(0.f, Heading + Turn * Side, 0.f).Vector();
			if (MoveToPoint(Start + Direction * FMath::FRandRange(550.f, 1150.f), 50.f))
			{
				break;
			}
		}
		return;
	}
	UNavigationSystemV1* NavigationSystem = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const FVector Start = BotCharacter->GetNavAgentLocation();
	const FVector Forward = BotCharacter->GetActorForwardVector();
	TOptional<FVector> PatrolGoal;
	float BestScore = -MAX_flt;
	for (int32 Sample = 0; Sample < 4; ++Sample)
	{
		FNavLocation Candidate;
		if (NavigationSystem->GetRandomReachablePointInRadius(Start, 2200.f, Candidate))
		{
			const FVector Offset = Candidate.Location - Start;
			const float Score = FVector::DotProduct(Forward, Offset.GetSafeNormal2D()) +
				FMath::Min(Offset.Size2D() / 750.f, 1.f);
			if (Score > BestScore)
			{
				BestScore = Score;
				PatrolGoal = Candidate.Location;
			}
		}
	}
	if (PatrolGoal.IsSet())
	{
		MoveToPoint(PatrolGoal.GetValue(), 70.f);
	}
}

bool ABlasterAIController::IsValidEnemy(const ABlasterCharacter* Candidate) const
{
	if (!IsValid(Candidate) || Candidate == BotCharacter || Candidate->IsDead() || Candidate->GetController() == nullptr)
	{
		return false;
	}

	const ABlasterPlayerState* MyPlayerState = GetPlayerState<ABlasterPlayerState>();
	const ABlasterPlayerState* CandidatePlayerState = Candidate->GetController()->GetPlayerState<ABlasterPlayerState>();
	if (MyPlayerState && CandidatePlayerState && MyPlayerState->GetTeam() != ETeam::ET_NoTeam && MyPlayerState->GetTeam() == CandidatePlayerState->GetTeam())
	{
		return false;
	}

	return true;
}

void ABlasterAIController::SetFiring(bool bShouldFire)
{
	if (bIsFiring == bShouldFire)
	{
		return;
	}

	bIsFiring = bShouldFire;
	if (BotCharacter && BotCharacter->GetCombatComponent())
	{
		BotCharacter->GetCombatComponent()->FireButtonPressed(bIsFiring);
	}
}
