// Fill out your copyright notice in the Description page of Project Settings.


#include "CombatComponent.h"
#include "AIController.h"
#include "Blaster/Weapon/Weapon.h"
#include "Blaster/Character/BlasterCharacter.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Components/SphereComponent.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "DrawDebugHelpers.h"
#include "Blaster/PlayerController/BlasterPlayerController.h"
#include "Camera/CameraComponent.h" 
#include "TimerManager.h"
#include "Sound/SoundCue.h"
#include "Blaster/Character/BlastAnimInstance.h"
#include "Blaster/Weapon/Projectile.h"
#include "Blaster/Weapon/Shotgun.h"
#include <Blaster/Weapon/ProjectileGrenade.h>
#include "Blaster/GameMode/BlasterGameMode.h"



UCombatComponent::UCombatComponent()
{
	PrimaryComponentTick.bCanEverTick = true;

	BaseWalkSpeed = 600.f;
	AimingWalkSpeed = 250.f;

}



void UCombatComponent::PickUpAmmo(EWeaponType WeaponType, int32 AmmoAmount)
{
	if (CarriedAmmoMap.Contains(WeaponType))
	{
		CarriedAmmoMap[WeaponType] += FMath::Clamp(CarriedAmmoMap[WeaponType] + AmmoAmount, 0, MaxCarriedAmmo);
		UpdateCarriedAmmo();
	}
	if (EquippedWeapon && EquippedWeapon->IsEmpty() && EquippedWeapon->GetWeaponType() == WeaponType)
	{
		Reload();
	}
}

void UCombatComponent::RemoveCrosshair()
{
	if (HUD)
	{
		HUDPackage.CrosshairsCenter = nullptr;
		HUDPackage.CrosshairsLeft = nullptr;
		HUDPackage.CrosshairsRight = nullptr;
		HUDPackage.CrosshairsTop = nullptr;
		HUDPackage.CrosshairsBottom = nullptr;
		HUD->SetHUDPackage(HUDPackage);
	}
}

void UCombatComponent::BeginPlay()
{
	Super::BeginPlay();


	if (Character)
	{
		Character->GetCharacterMovement()->MaxWalkSpeed = BaseWalkSpeed;

		if (Character->GetViewCamera())
		{
			DefaultFOV = Character->GetViewCamera()->FieldOfView;
			CurrentFOV = DefaultFOV;
		}
		if (Character->HasAuthority())
		{
			InitializeCarriedAmmo();
		}
	}
}
void UCombatComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (Character && Character->IsPlayerControlled() && Character->IsLocallyControlled())
	{
		SetHUDCrosshair(DeltaTime);
		FHitResult HitResult;
		TraceUnderCrosshair(HitResult);
		HitTarget = HitResult.ImpactPoint;
		InterpFOV(DeltaTime);
	}

}

void UCombatComponent::SetHUDCrosshair(float DeltaTime)
{
	if (Character == nullptr || Character->Controller == nullptr)
	{
		return;
	}

	// The range and the match use different controllers but share ABlasterHUD.
	if (auto* LocalPC = Cast<APlayerController>(Character->Controller))
	{
		HUD = Cast<ABlasterHUD>(LocalPC->GetHUD());
		if (HUD)
		{

			if (EquippedWeapon && !Character->IsDead())
			{				
				HUDPackage.CrosshairsCenter = EquippedWeapon->CrosshairsCenter;
				HUDPackage.CrosshairsLeft = EquippedWeapon->CrosshairsLeft;
				HUDPackage.CrosshairsRight = EquippedWeapon->CrosshairsRight;
				HUDPackage.CrosshairsTop = EquippedWeapon->CrosshairsTop;
				HUDPackage.CrosshairsBottom = EquippedWeapon->CrosshairsBottom;
			}
			else
			{
				HUDPackage.CrosshairsCenter = nullptr;
				HUDPackage.CrosshairsLeft = nullptr;
				HUDPackage.CrosshairsRight = nullptr;
				HUDPackage.CrosshairsTop = nullptr;
				HUDPackage.CrosshairsBottom = nullptr;				
			}
			//Calculate crosshair spread
			FVector2D WalkSpeedRange(0.f, Character->GetCharacterMovement()->MaxWalkSpeed);
			FVector2D VelocityMultiplierRange(0.f, 1.f);
			FVector Velocity = Character->GetVelocity();
			Velocity.Z = 0.f;
			CrosshairVelocityFactor = FMath::GetMappedRangeValueClamped(WalkSpeedRange, VelocityMultiplierRange, Velocity.Size());

			if (Character->GetCharacterMovement()->IsFalling())
			{
				CrosshairInAirFactor = FMath::FInterpTo(CrosshairInAirFactor, 2.25f, DeltaTime, 2.25f);
			}
			else
			{
				CrosshairInAirFactor = FMath::FInterpTo(CrosshairInAirFactor, 0.f, DeltaTime, 30.f);
			}

			if (bAiming)
			{
				CrosshairAimFactor = FMath::FInterpTo(CrosshairAimFactor, 0.58f, DeltaTime, 30.f);
			}
			else
			{
				CrosshairAimFactor = FMath::FInterpTo(CrosshairAimFactor, 0.f, DeltaTime, 30.f);
			}

			CrosshairShootingFactor = FMath::FInterpTo(CrosshairShootingFactor, 0.f, DeltaTime, 10.f);

			HUDPackage.CrosshairSpread = 0.5f + CrosshairVelocityFactor + CrosshairInAirFactor - CrosshairAimFactor + CrosshairShootingFactor;

			HUD->SetHUDPackage(HUDPackage);
			
			
			
		}
	}
}




void UCombatComponent::InterpFOV(float DeltaTime)
{
	if (EquippedWeapon == nullptr)
	{
		return;
	}
	if (bAiming)
	{
		CurrentFOV = FMath::FInterpTo(CurrentFOV, EquippedWeapon->GetZoomedFOV(), DeltaTime, EquippedWeapon->GetZoomInterpSpeed());
	}
	else
	{
		CurrentFOV = FMath::FInterpTo(CurrentFOV, DefaultFOV, DeltaTime, EquippedWeapon->GetUnZoomedInterpSpeed());
	}
	if (Character && Character->GetViewCamera())
	{
		Character->GetViewCamera()->SetFieldOfView(CurrentFOV);
	}
}
void UCombatComponent::StartFireTimer()
{
	if (EquippedWeapon == nullptr || Character == nullptr)
	{
		return;
	}
	Character->GetWorldTimerManager().SetTimer(FireTimerHandle, this, &UCombatComponent::FireTimerFinished, EquippedWeapon->FireDelay);
	
}
void UCombatComponent::FireTimerFinished()
{
	bCanFire = true;
	if (EquippedWeapon == nullptr)
	{
		return ;
	}
	if (bFireButtonPressed && EquippedWeapon->bAutomaticFire)
	{
		Fire();
	}
	ReloadEmptyWeapon();

}

void UCombatComponent::SetAimingForAI(bool bIsAiming)
{
	if (Character == nullptr || EquippedWeapon == nullptr || !Character->HasAuthority())
	{
		return;
	}

	bAiming = bIsAiming;
	// Match the bot's travel and aiming speeds to the jog and aim-walk cycles.
	Character->GetCharacterMovement()->MaxWalkSpeed = bAiming ? FMath::Min(AimingWalkSpeed, 260.f) : FMath::Min(BaseWalkSpeed, 420.f);
}

void UCombatComponent::SetHitTargetForAI(const FVector& InHitTarget)
{
	HitTarget = InHitTarget;
	// Keep the visual aim stable when the firing path applies weapon scatter to HitTarget.
	AIAimTarget = InHitTarget;
}

void UCombatComponent::RefreshLocalAim()
{
	if (!Character || !Character->IsLocallyControlled() || !Character->IsPlayerControlled()) return;

	// The local montage and the replicated reload can finish in either order.
	const bool bShouldAim = bAimingButtonPressed && EquippedWeapon && !Character->IsDead() &&
		!Character->GetDisableGameplayInput() && !bLocallyReloading && CombatState == ECombatState::ECS_Unoccupied;
	if (bShouldAim == bPredictedAiming) return;

	bPredictedAiming = bShouldAim;
	bAiming = bShouldAim;
	ServerSetAiming(bShouldAim);
	Character->GetCharacterMovement()->MaxWalkSpeed = bShouldAim ? AimingWalkSpeed : BaseWalkSpeed;
	if (EquippedWeapon && EquippedWeapon->GetWeaponType() == EWeaponType::EWT_SniperRifle)
	{
		Character->ShowSniperScopeWidget(bShouldAim);
	}
}

void UCombatComponent::SetSprinting(bool bIsSprinting)
{
	if (Character == nullptr)
	{
		return;
	}
	bIsSpriting = bIsSprinting;
	ServerSetSprinting(bIsSprinting);
	if (Character->IsLocallyControlled())
	{
		bSprintingButtonPressed = bIsSprinting;
	}
	if (bIsSpriting)
	{
		CombatState = ECombatState::ECS_Sprinting;
	}
	else
	{
		CombatState = ECombatState::ECS_Unoccupied;
	}
}
void UCombatComponent::ServerSetAiming_Implementation(bool bIsAiming)
{
	bAiming = bIsAiming;
	if (Character)
	{
		Character->GetCharacterMovement()->MaxWalkSpeed = bIsAiming ? AimingWalkSpeed : BaseWalkSpeed;
	}
}

void UCombatComponent::ServerSetSprinting_Implementation(bool bIsSprinting)
{
	bIsSpriting = bIsSprinting;
	if (Character)
	{
		if (Character->IsAiming() == false)
		{
			Character->GetCharacterMovement()->MaxWalkSpeed = bIsSprinting ? SprintingSpeed : BaseWalkSpeed;
		}
		MulticastSetSprinting(bIsSprinting);
	}
}

void UCombatComponent::MulticastSetSprinting_Implementation(bool bIsSprinting)
{
	Character->GetCharacterMovement()->MaxWalkSpeed = bIsSprinting ? SprintingSpeed : BaseWalkSpeed;
}

void UCombatComponent::OnRep_EquippedWeapon()
{
	if (EquippedWeapon && Character)
	{
		EquippedWeapon->SetWeaponState(EWeaponState::EWS_Equipped);
		const USkeletalMeshSocket* RightHandSocket = Character->GetMesh()->GetSocketByName(FName("RightHandSocket"));

		AttacheActorToRightHand(EquippedWeapon);
		Character->GetCharacterMovement()->bOrientRotationToMovement = false;
		Character->bUseControllerRotationYaw = true;
		PlayEquipWeaponSound(EquippedWeapon);
		EquippedWeapon->SetHUDAmmo();
	}
}

void UCombatComponent::OnRep_SecondaryWeapon()
{
	if (SecondaryWeapon && Character)
	{
		SecondaryWeapon->SetWeaponState(EWeaponState::EWS_EquippedSecondary);
		AttachActorToBack(SecondaryWeapon);
		PlayEquipWeaponSound(SecondaryWeapon);
	}
}

void UCombatComponent::FireButtonPressed(bool bPressed)
{
	bFireButtonPressed = bPressed;

	if (bFireButtonPressed)
	{
		Fire();
	}
	
}
void UCombatComponent::ShotGunShellReloaded()
{
	if (Character && Character->HasAuthority())
	{
		UpdateShotgunAmmoValues();
	}
	

}

void UCombatComponent::Fire()
{
	if (CanFire())
	{
		bCanFire = false;

		if (EquippedWeapon)
		{
			CrosshairShootingFactor = 0.75f;

			switch (EquippedWeapon->FireType)
			{
				case EFireType::EFT_Projectile:
					FireProjectileWeapon();
					break;
				case EFireType::EFT_HitScan:
					FireHitscanWeapon();
					break;
				case EFireType::EFT_Shotgun:
					FireShotgunWeapon();
					break;
			default:
				break;
			}
		}
		StartFireTimer();
	}

}

void UCombatComponent::FireProjectileWeapon()
{
	if (EquippedWeapon && Character)
	{

			LocalFire(HitTarget);
				
		ServerFire(EquippedWeapon, HitTarget, EquippedWeapon->FireDelay);
	}
}

void UCombatComponent::FireHitscanWeapon()
{
	if (EquippedWeapon && Character)
	{
		HitTarget = EquippedWeapon->bUseScatter ? EquippedWeapon->TraceEndWithScatter(HitTarget) : HitTarget;

			LocalFire(HitTarget);
		
		ServerFire(EquippedWeapon, HitTarget, EquippedWeapon->FireDelay);
	}
}

void UCombatComponent::FireShotgunWeapon()
{
	AShotgun* Shotgun = Cast<AShotgun>(EquippedWeapon);
	if (Shotgun && Character)
	{
		TArray<FVector_NetQuantize> HitTargets;
		Shotgun->ShotgunTraceEndWithScatter(HitTarget, HitTargets);
		if (!Character->HasAuthority()) LocalShotgunFire(HitTargets);
		
		ServerShotgunFire(EquippedWeapon, HitTargets, EquippedWeapon->FireDelay);
	}
}



bool UCombatComponent::CanFire()
{
	if (EquippedWeapon == nullptr)
	{
		return false;
	}
	if (!EquippedWeapon->IsEmpty() && bCanFire && CombatState == ECombatState::ECS_Reloading && EquippedWeapon->GetWeaponType() == EWeaponType::EWT_Shotgun) return true;
	if (bLocallyReloading)
	{
		return false;
	}
	return !EquippedWeapon->IsEmpty() && bCanFire && CombatState == ECombatState::ECS_Unoccupied;
}

void UCombatComponent::OnRep_CarriedAmmo()
{
	PlayerController = PlayerController == nullptr ? Cast<ABlasterPlayerController>(Character->Controller) : PlayerController;
	if (PlayerController)
	{
		PlayerController->SetHUDCarriedAmmo(CarriedAmmo);
	}
	bool bJumpToSectionEnd = CombatState == ECombatState::ECS_Reloading && EquippedWeapon != nullptr && EquippedWeapon->GetWeaponType() == EWeaponType::EWT_Shotgun && CarriedAmmo == 0;
	if (bJumpToSectionEnd)
	{
		JumpToShotgunEndReload();
	}
}

void UCombatComponent::InitializeCarriedAmmo()
{
	CarriedAmmoMap.Emplace(EWeaponType::EWT_AssaultRifle, StartingARAmmo);
	CarriedAmmoMap.Emplace(EWeaponType::EWT_RocketLauncher, StartingRocketAmmo);
	CarriedAmmoMap.Emplace(EWeaponType::EWT_Pistol, StartingPistolAmmo);
	CarriedAmmoMap.Emplace(EWeaponType::EWT_SubmachineGun, StartingSMGAmmo);
	CarriedAmmoMap.Emplace(EWeaponType::EWT_Shotgun, StartingShotgunAmmo);
	CarriedAmmoMap.Emplace(EWeaponType::EWT_SniperRifle, StartingSniperAmmo);
	CarriedAmmoMap.Emplace(EWeaponType::EWT_GrenadeLauncher, StartingGrenadeLauncherAmmo);
}


void UCombatComponent::TraceUnderCrosshair(FHitResult& TraceHitResult)
{
	FVector2D ViewportSize = FVector2D::ZeroVector;
	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->GetViewportSize(ViewportSize);
	}

	FVector2D CrosshairLocation(ViewportSize.X / 2.f, ViewportSize.Y / 2.f);
	FVector CrosshairWorldPosition;
	FVector CrosshairWorldDirection;
	bool bScreenToWorld = UGameplayStatics::DeprojectScreenToWorld(
		UGameplayStatics::GetPlayerController(this, 0),
		CrosshairLocation,
		CrosshairWorldPosition,
		CrosshairWorldDirection
	);

	if (RangeLane && (!bScreenToWorld || ViewportSize.IsNearlyZero()) && Character && Character->Controller)
	{
		FRotator View;
		Character->Controller->GetPlayerViewPoint(CrosshairWorldPosition, View);
		CrosshairWorldDirection = View.Vector();
		bScreenToWorld = true;
	}
	if (bScreenToWorld)
	{
		FVector Start = CrosshairWorldPosition;

		if (Character)
		{
			float DistanceToCharacter = (Character->GetActorLocation() - Start).Size();
			Start = Start + CrosshairWorldDirection * (DistanceToCharacter + 50) ;
		}

		FVector End = Start + CrosshairWorldDirection * TRACE_LENGTH;

		GetWorld()->LineTraceSingleByChannel(
			TraceHitResult,
			Start,
			End,
			ECollisionChannel::ECC_Visibility
		);

		if (TraceHitResult.GetActor() && TraceHitResult.GetActor()->Implements<UInteractWithCrosshairsInterface>())
		{
			ABlasterCharacter* HitCharacter = Cast<ABlasterCharacter>(TraceHitResult.GetActor());
			ABlasterGameMode* BlasterGameMode = nullptr;
			BlasterGameMode = BlasterGameMode == nullptr ? GetWorld()->GetAuthGameMode<ABlasterGameMode>() : BlasterGameMode;


			if (HitCharacter->GetTeamColor() == Character->GetTeamColor() && BlasterGameMode && BlasterGameMode->bTeamMatch)
			{
				HUDPackage.CrosshairsColor = FLinearColor::Green;
			}
			else
			{
				HUDPackage.CrosshairsColor = FLinearColor::Red;
			}
			
		}
		else
		{
			HUDPackage.CrosshairsColor = FLinearColor::White;
		}
		if (!TraceHitResult.bBlockingHit)
		{
			TraceHitResult.ImpactPoint = End;
		}
	}

}



void UCombatComponent::MulticastFire_Implementation(const FVector_NetQuantize& TraceHitTarget)
{
	if (EquippedWeapon == nullptr)
	{
		return;
	}
	if (Character && Character->IsLocallyControlled() )
	{
		return;
	}
	LocalFire(TraceHitTarget);
}
void UCombatComponent::LocalFire(FVector_NetQuantize TraceHitTarget)
{
	if (EquippedWeapon == nullptr)
	{
		return;
	}
	if (Character && CombatState == ECombatState::ECS_Unoccupied)
	{
		Character->PlayFireMontage(bAiming);
		EquippedWeapon->Fire(TraceHitTarget, EquippedWeapon->GetWeaponType());

	}
}

void UCombatComponent::LocalShotgunFire(const TArray<FVector_NetQuantize>& TraceHitTarget)
{
	AShotgun* Shotgun = Cast<AShotgun>(EquippedWeapon);
	if (Shotgun == nullptr || Character == nullptr)
	{
		return;
	}
	if (CombatState == ECombatState::ECS_Reloading || CombatState == ECombatState::ECS_Unoccupied)
	{
		bLocallyReloading = false;
		CombatState = ECombatState::ECS_Unoccupied;
		RefreshLocalAim();
		Character->PlayFireMontage(bAiming);
		Shotgun->FireShotgun(TraceHitTarget);

	}
}

void UCombatComponent::ServerFire_Implementation(AWeapon* FiredWeapon, const FVector_NetQuantize& TraceHitTarget, float FireDelay)
{
	if (FiredWeapon && FiredWeapon == EquippedWeapon && CombatState == ECombatState::ECS_Unoccupied)
	{
		MulticastFire(TraceHitTarget);
	}
}
bool UCombatComponent::ServerFire_Validate(AWeapon* FiredWeapon, const FVector_NetQuantize& TraceHitTarget, float FireDelay)
{
	// A shot can arrive after a swap; only validate its delay against the weapon that fired it.
	return !FiredWeapon || FiredWeapon != EquippedWeapon || FMath::IsNearlyEqual(FiredWeapon->FireDelay, FireDelay, 0.001f);
}

void UCombatComponent::ServerShotgunFire_Implementation(AWeapon* FiredWeapon, const TArray<FVector_NetQuantize>& TraceHitTargets, float FireDelay)
{
	if (FiredWeapon && FiredWeapon == EquippedWeapon &&
		(CombatState == ECombatState::ECS_Unoccupied || CombatState == ECombatState::ECS_Reloading))
	{
		MulticastShotgunFire(TraceHitTargets);
	}
}
bool UCombatComponent::ServerShotgunFire_Validate(AWeapon* FiredWeapon, const TArray<FVector_NetQuantize>& TraceHitTargets, float FireDelay)
{
	return !FiredWeapon || FiredWeapon != EquippedWeapon || FMath::IsNearlyEqual(FiredWeapon->FireDelay, FireDelay, 0.001f);
}

void UCombatComponent::MulticastShotgunFire_Implementation(const TArray<FVector_NetQuantize>& TraceHitTraget)
{
	if (Character && Character->IsLocallyControlled() && !Character->HasAuthority())
	{
		return;
	}
	LocalShotgunFire(TraceHitTraget);

}


void UCombatComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UCombatComponent, EquippedWeapon);
	DOREPLIFETIME(UCombatComponent, SecondaryWeapon);
	DOREPLIFETIME(UCombatComponent, RangeLane);
	DOREPLIFETIME_CONDITION(UCombatComponent, RangeScore, COND_OwnerOnly);
	DOREPLIFETIME(UCombatComponent, bAiming);
	DOREPLIFETIME(UCombatComponent, AIAimTarget);
	DOREPLIFETIME_CONDITION(UCombatComponent, CarriedAmmo, COND_OwnerOnly);
	DOREPLIFETIME(UCombatComponent, CombatState);
	DOREPLIFETIME(UCombatComponent, GrenadeAmount);
	DOREPLIFETIME(UCombatComponent, bIsSpriting);
}

void UCombatComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (RangeLane && Character && Character->HasAuthority() && EndPlayReason == EEndPlayReason::Destroyed)
	{
		if (IsValid(EquippedWeapon)) EquippedWeapon->Destroy();
		if (IsValid(SecondaryWeapon)) SecondaryWeapon->Destroy();
	}
	Super::EndPlay(EndPlayReason);
}

void UCombatComponent::RecordRangeImpact(bool bHit, uint32 Round)
{
	// A delayed detonation must not enter the next drill.
	if (!RangeLane || Round != RangeRound || !GetOwner()->HasAuthority()) return;
	if (bHit) ++RangeScore.X;
	++RangeScore.Y;
}

void UCombatComponent::ServerResetRangeScore_Implementation()
{
	if (!RangeLane) return;
	RangeScore = FIntPoint::ZeroValue;
	++RangeRound;
}

void UCombatComponent::SetRangeLoadout(uint8 Lane, TSubclassOf<AWeapon> Primary, TSubclassOf<AWeapon> Sidearm)
{
	if (!Character || !Character->HasAuthority() || Lane == RangeLane) return;
	const uint8 PreviousLane = RangeLane;
	if (PreviousLane)
	{
		CombatState = ECombatState::ECS_Unoccupied;
		bAiming = false;
		CarriedAmmo = GrenadeAmount = 0;
		bGrenadeLaunched = true;
		if (IsValid(EquippedWeapon)) EquippedWeapon->Destroy();
		if (IsValid(SecondaryWeapon)) SecondaryWeapon->Destroy();
		EquippedWeapon = SecondaryWeapon = nullptr;
		RangeLane = 0;
		RangeScore = FIntPoint::ZeroValue;
		++RangeRound;
		OnRep_AtRange(PreviousLane);
		Character->ForceNetUpdate();
	}
	if (!Lane || !Primary || !Sidearm || EquippedWeapon || SecondaryWeapon ||
		CombatState != ECombatState::ECS_Unoccupied) return;

	FActorSpawnParameters Params;
	Params.Owner = Character;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto Spawn = [&](TSubclassOf<AWeapon> Class)
	{
		return GetWorld()->SpawnActor<AWeapon>(Class, Character->GetActorLocation(), FRotator::ZeroRotator, Params);
	};
	AWeapon* First = Spawn(Primary);
	AWeapon* Second = Spawn(Sidearm);
	if (!First || !Second)
	{
		if (First) First->Destroy();
		if (Second) Second->Destroy();
		return;
	}
	RangeLane = Lane;
	GrenadeAmount = Primary.GetDefaultObject()->GetWeaponType() == EWeaponType::EWT_RocketLauncher ? MaxGrenadeAmount : 0;
	for (AWeapon* Gun : {First, Second})
	{
		Gun->bDestroyWeapon = true;
		CarriedAmmoMap.Add(Gun->GetWeaponType(), MaxCarriedAmmo);
		EquipWeapon(Gun);
	}
	Character->ForceNetUpdate();
}

void UCombatComponent::OnRep_AtRange(uint8 PreviousLane)
{
	if (!PreviousLane || !Character) return;
	ShowAttachedGrenade(false);
	if (Character->IsLocallyControlled() && bPredictedAiming) Character->ShowSniperScopeWidget(false);
	// Leaving during automatic fire, ADS, reload or swap must restore unarmed movement.
	Character->GetWorldTimerManager().ClearTimer(FireTimerHandle);
	bCanFire = true;
	bFireButtonPressed = bAimingButtonPressed = bPredictedAiming = bLocallyReloading = false;
	Character->bFinishedSwapping = true;
	Character->StopAnimMontage();
	Character->bUseControllerRotationYaw = RangeLane != 0;
	Character->GetCharacterMovement()->bOrientRotationToMovement = RangeLane == 0;
	Character->GetCharacterMovement()->MaxWalkSpeed = bIsSpriting ? SprintingSpeed : BaseWalkSpeed;
	CurrentFOV = DefaultFOV;
	if (Character->GetViewCamera()) Character->GetViewCamera()->SetFieldOfView(DefaultFOV);
}

void UCombatComponent::EquipWeapon(AWeapon* WeaponToEquip)
{
	if (Character == nullptr || WeaponToEquip == nullptr)
	{
		return;
	}
	if (CombatState != ECombatState::ECS_Unoccupied)
	{
		return;
	}
	if (EquippedWeapon != nullptr && SecondaryWeapon == nullptr)
	{
		EquipSecondaryWeapon(WeaponToEquip);
	}
	else
	{
		EquipPrimaryWeapon(WeaponToEquip);
	}

	Character->GetCharacterMovement()->bOrientRotationToMovement = false;
	Character->bUseControllerRotationYaw = true;
}
void UCombatComponent::SwapWeapon()
{
	if (CombatState != ECombatState::ECS_Unoccupied || !Character || !Character->HasAuthority() ||
		Character->IsDead() || !ShouldSwapWeapon()) return;

	bSwapAttached = false;
	CombatState = ECombatState::ECS_SwappingWeapon;
	if (RangeLane) RefreshLocalAim();
	Character->bFinishedSwapping = false;
	if (!Character->PlaySwapMontage())
	{
		CompleteSwap(false);
	}
}
void UCombatComponent::EquipPrimaryWeapon(AWeapon* WeaponToEquip)
{
	if (WeaponToEquip == nullptr)
	{
		return;
	}
	DropEquippedWeapon();

	EquippedWeapon = WeaponToEquip;
	EquippedWeapon->SetWeaponState(EWeaponState::EWS_Equipped);

	AttacheActorToRightHand(EquippedWeapon);

	EquippedWeapon->SetOwner(Character);
	EquippedWeapon->SetHUDAmmo();

	UpdateCarriedAmmo();

	PlayEquipWeaponSound(WeaponToEquip);
	ReloadEmptyWeapon();
}

void UCombatComponent::EquipSecondaryWeapon(AWeapon* WeaponToEquip)
{
	if (WeaponToEquip == nullptr)
	{
		return;
	}
	SecondaryWeapon = WeaponToEquip;
	SecondaryWeapon->SetWeaponState(EWeaponState::EWS_EquippedSecondary);
	AttachActorToBack(WeaponToEquip);
	SecondaryWeapon->SetOwner(Character);

	PlayEquipWeaponSound(WeaponToEquip);
}
void UCombatComponent::OnRep_Aiming()
{
	if (Character && Character->IsLocallyControlled())
	{
		bAiming = bPredictedAiming;
	}
}
void UCombatComponent::OnRep_Sprinting()
{
	if (Character && Character->IsLocallyControlled())
	{
		bIsSpriting = bSprintingButtonPressed;
	}
}
void UCombatComponent::ReloadEmptyWeapon()
{
	if (EquippedWeapon && EquippedWeapon->IsEmpty())
	{
		Reload();
	}
}

void UCombatComponent::PlayEquipWeaponSound(AWeapon* WeaponToEquip)
{
	if (WeaponToEquip->EquipSound && Character && WeaponToEquip)
	{
		UGameplayStatics::PlaySoundAtLocation(this, WeaponToEquip->EquipSound, Character->GetActorLocation());

	}
}

void UCombatComponent::UpdateCarriedAmmo()
{
	if (EquippedWeapon == nullptr)
	{
		return;
	}
	if (CarriedAmmoMap.Contains(EquippedWeapon->GetWeaponType()))
	{
		CarriedAmmo = CarriedAmmoMap[EquippedWeapon->GetWeaponType()];
	}

	PlayerController = PlayerController == nullptr ? Cast<ABlasterPlayerController>(Character->Controller) : PlayerController;
	if (PlayerController)
	{
		PlayerController->SetHUDCarriedAmmo(CarriedAmmo);
	}
}

void UCombatComponent::ShowAttachedGrenade(bool bShow)
{
	if (Character && Character->GetAttachedGrenade())
	{
		Character->GetAttachedGrenade()->SetVisibility(bShow);
	}
}



void UCombatComponent::DropEquippedWeapon()
{
	if (EquippedWeapon)
	{
		EquippedWeapon->DropWeapon();
	}
}

void UCombatComponent::AttacheActorToRightHand(AActor* ActorToAttach)
{
	if (Character == nullptr || ActorToAttach == nullptr || Character->GetMesh() == nullptr)
	{
		return;
	}
	const USkeletalMeshSocket* RightHandSocket = Character->GetMesh()->GetSocketByName(FName("RightHandSocket"));
	if (RightHandSocket)
	{
		RightHandSocket->AttachActor(ActorToAttach, Character->GetMesh());
	}
}

void UCombatComponent::AttachActorToLeftHand(AActor* ActorToAttach)
{
	if (Character == nullptr || ActorToAttach == nullptr || Character->GetMesh() == nullptr || EquippedWeapon == nullptr)
	{
		return;
	}
	bool bUseLeftHandPistolSocket = EquippedWeapon->GetWeaponType() == EWeaponType::EWT_Pistol || EquippedWeapon->GetWeaponType() == EWeaponType::EWT_SubmachineGun;
	FName SocketName = bUseLeftHandPistolSocket ? FName("LeftHandPistolSocket") : FName("LeftHandSocket");
	const USkeletalMeshSocket* LeftHandSocket = Character->GetMesh()->GetSocketByName(SocketName);
	if (LeftHandSocket)
	{
		LeftHandSocket->AttachActor(ActorToAttach, Character->GetMesh());
	}
}

void UCombatComponent::AttachActorToBack(AActor* ActorToAttach)
{
	if (Character == nullptr || ActorToAttach == nullptr || Character->GetMesh() == nullptr)
	{
		return;
	}
	const USkeletalMeshSocket* BackSocket = Character->GetMesh()->GetSocketByName(FName("BackSocket"));
	if (BackSocket)
	{
		BackSocket->AttachActor(ActorToAttach, Character->GetMesh());
	}
}

void UCombatComponent::Reload()
{
	if (Character && Character->GetController<AAIController>())
	{
		ReloadForAI();
		return;
	}

	if (CarriedAmmo > 0 && CombatState == ECombatState::ECS_Unoccupied && EquippedWeapon && !EquippedWeapon->IsFull() && !bLocallyReloading)
	{
		bLocallyReloading = true;
		RefreshLocalAim();
		ServerReload();
		HandleReload();
	}
	
}

void UCombatComponent::ReloadForAI()
{
	if (Character == nullptr || !Character->HasAuthority() || EquippedWeapon == nullptr || EquippedWeapon->IsFull() || CombatState != ECombatState::ECS_Unoccupied || bLocallyReloading || CarriedAmmo <= 0)
	{
		return;
	}

	CombatState = ECombatState::ECS_Reloading;
	bLocallyReloading = true;
	HandleReload();
	Character->GetWorldTimerManager().SetTimer(AIReloadTimerHandle, this, &UCombatComponent::FinishReloading, 1.1f, false);
}

void UCombatComponent::FinishReloading()
{
	if (!Character || Character->IsDead())
	{
		return;
	}
	bLocallyReloading = false;
	if (Character->HasAuthority() && CombatState != ECombatState::ECS_Reloading)
	{
		return;
	}
	Character->GetWorldTimerManager().ClearTimer(AIReloadTimerHandle);
	if (Character->HasAuthority())
	{
		CombatState = ECombatState::ECS_Unoccupied;
		UpdateAmmoValues();
	}
	RefreshLocalAim();
	if (bFireButtonPressed)
	{
		Fire();
	}
	
}

void UCombatComponent::CancelReload()
{
	if (!Character || Character->IsDead())
	{
		return;
	}
	bLocallyReloading = false;
	if (Character->HasAuthority() && CombatState == ECombatState::ECS_Reloading)
	{
		Character->GetWorldTimerManager().ClearTimer(AIReloadTimerHandle);
		CombatState = ECombatState::ECS_Unoccupied;
		RefreshLocalAim();
		if (bFireButtonPressed && Character->IsLocallyControlled())
		{
			Fire();
		}
	}
	else if (!Character->HasAuthority())
	{
		RefreshLocalAim();
	}
}

void UCombatComponent::HandleReload()
{
	if (Character)
	{
		Character->PlayReloadMontage();
	}	
}
int32 UCombatComponent::AmountNeededToReload()
{
	if (EquippedWeapon == nullptr)
	{
		return 0 ;
	}
	int32 AmmoMissing = EquippedWeapon->GetMagCapacity() - EquippedWeapon->GetCurrentAmmo();
	if (CarriedAmmoMap.Contains(EquippedWeapon->GetWeaponType()))
	{
		int32 AmmoAvailable = CarriedAmmoMap[EquippedWeapon->GetWeaponType()];
		int32 LeastOfTwo = FMath::Min(AmmoMissing, AmmoAvailable);
		return FMath::Clamp(AmmoMissing, 0, LeastOfTwo);
	}
	return 0;
}
void UCombatComponent::ServerReload_Implementation()
{
	if (Character == nullptr || EquippedWeapon == nullptr || CombatState != ECombatState::ECS_Unoccupied)
	{
		return;
	}

	CombatState = ECombatState::ECS_Reloading;
	if (!Character->IsLocallyControlled())
	{
		HandleReload();
	}
	
}

void UCombatComponent::OnRep_CombatState(ECombatState PreviousState)
{
	if (Character)
	{
		Character->bFinishedSwapping = CombatState != ECombatState::ECS_SwappingWeapon;
	}
	switch (CombatState)
	{
	case ECombatState::ECS_Unoccupied:
		if (PreviousState == ECombatState::ECS_Reloading)
		{
			RefreshLocalAim();
		}
		if (bFireButtonPressed)
		{
			Fire();
		}
		break;
	case ECombatState::ECS_Reloading:
		RefreshLocalAim();
		if (Character && !Character->IsLocallyControlled())
		{
			HandleReload();
		}
		
		break;
	case ECombatState::ECS_ThrowingGrenade:
		if (Character && !Character->IsLocallyControlled())
		{
			Character->PlayThrowGrenadeMontage();
			AttachActorToLeftHand(EquippedWeapon);
			ShowAttachedGrenade(true);
		}
		break;
	case ECombatState::ECS_SwappingWeapon:
		if (RangeLane) RefreshLocalAim();
		// The server refused any reload predicted before this swap.
		bLocallyReloading = false;
		if (Character)
		{
			Character->PlaySwapMontage();
		}
		break;
	case ECombatState::ECS_Sprinting:
		if (Character && !Character->IsLocallyControlled())
		{
			Character->GetCharacterMovement()->MaxWalkSpeed = SprintingSpeed;
		}
		break;
	case ECombatState::ECS_Max:
		break;
	default:
		break;
	}

}

void UCombatComponent::UpdateAmmoValues()
{
	if (Character == nullptr || EquippedWeapon == nullptr)
	{
		return;
	}
	int32 ReloadAmount = AmountNeededToReload();
	if (CarriedAmmoMap.Contains(EquippedWeapon->GetWeaponType()))
	{
		CarriedAmmoMap[EquippedWeapon->GetWeaponType()] -= ReloadAmount;
		CarriedAmmo = CarriedAmmoMap[EquippedWeapon->GetWeaponType()];
	}
	PlayerController = PlayerController == nullptr ? Cast<ABlasterPlayerController>(Character->Controller) : PlayerController;
	if (PlayerController)
	{
		PlayerController->SetHUDCarriedAmmo(CarriedAmmo);
	}
	EquippedWeapon->AddAmmo(ReloadAmount);
}

void UCombatComponent::UpdateShotgunAmmoValues()
{
	if (Character == nullptr || EquippedWeapon == nullptr)
	{
		return;
	}
	if (CarriedAmmoMap.Contains(EquippedWeapon->GetWeaponType()))
	{
		CarriedAmmoMap[EquippedWeapon->GetWeaponType()] -= 1;
		CarriedAmmo = CarriedAmmoMap[EquippedWeapon->GetWeaponType()];
	}
	PlayerController = PlayerController == nullptr ? Cast<ABlasterPlayerController>(Character->Controller) : PlayerController;
	if (PlayerController)
	{
		PlayerController->SetHUDCarriedAmmo(CarriedAmmo);
	}
	EquippedWeapon->AddAmmo(1);
	bCanFire = true;
	if (EquippedWeapon->IsFull() || CarriedAmmo == 0)
	{
		JumpToShotgunEndReload();
	}
}
void UCombatComponent::OnRep_GrenadeAmount()
{
	UpdateHUDGrenadeAmount();
}
void UCombatComponent::UpdateHUDGrenadeAmount()
{
	PlayerController = PlayerController == nullptr ? Cast<ABlasterPlayerController>(Character->Controller) : PlayerController;
	if (PlayerController)
	{
		PlayerController->SetHUDGrenadeAmount(GrenadeAmount);
	}
}
bool UCombatComponent::ShouldSwapWeapon()
{
	return IsValid(EquippedWeapon) && IsValid(SecondaryWeapon) && EquippedWeapon != SecondaryWeapon &&
		EquippedWeapon->GetOwner() == Character && SecondaryWeapon->GetOwner() == Character;
}

bool UCombatComponent::TryThrowGrenadeForAI(const FVector& Target)
{
	if (!Character || !Character->HasAuthority() || Character->IsDead() || Character->IsPlayerControlled() ||
		CombatState != ECombatState::ECS_Unoccupied || GrenadeAmount <= 0 || !IsValid(EquippedWeapon))
	{
		return false;
	}
	if (!GrenadeClass || !Character->GetAttachedGrenade() || !Character->CanPlayThrowGrenadeMontage())
	{
		UE_LOG(LogTemp, Warning, TEXT("%s cannot throw grenades: projectile, socket mesh or montage is missing"), *GetNameSafe(Character));
		return false;
	}

	AIGrenadeTarget = Target;
	ThrowGrenade();
	return true;
}

void UCombatComponent::ThrowGrenade()
{
	
	if (GrenadeAmount == 0)
	{
		return;
	}
	if (CombatState != ECombatState::ECS_Unoccupied)
	{
		return;
	}
	CombatState = ECombatState::ECS_ThrowingGrenade;
	if (Character)
	{
		Character->PlayThrowGrenadeMontage();
		AttachActorToLeftHand(EquippedWeapon);
		ShowAttachedGrenade(true);

	}
	if (Character && !Character->HasAuthority())
	{
		ServerThrowGrenade();
	}
	if (Character && Character->HasAuthority())
	{
		bGrenadeLaunched = false;
		GrenadeAmount = FMath::Clamp(GrenadeAmount - 1, 0, MaxGrenadeAmount);
		UpdateHUDGrenadeAmount();
	}
	

}
void UCombatComponent::ServerThrowGrenade_Implementation()
{
	if (GrenadeAmount == 0)
	{
		return;
	}
	CombatState = ECombatState::ECS_ThrowingGrenade;
	bGrenadeLaunched = false;
	if (Character)
	{
		Character->PlayThrowGrenadeMontage();
		AttachActorToLeftHand(EquippedWeapon);
		ShowAttachedGrenade(true);
	}
	GrenadeAmount = FMath::Clamp(GrenadeAmount - 1, 0, MaxGrenadeAmount);
}

void UCombatComponent::JumpToShotgunEndReload()
{
	// Jump to ShotgunEnd Section
	UAnimInstance* AnimInstance = Character->GetMesh()->GetAnimInstance();
	if (AnimInstance && Character->GetReloadMontage())
	{
		AnimInstance->Montage_JumpToSection(FName("ShotgunEnd"), Character->GetReloadMontage());
	}

}

void UCombatComponent::ThrowGrenadeFinished()
{
	if (!Character || Character->IsDead() || (Character->HasAuthority() && CombatState != ECombatState::ECS_ThrowingGrenade))
	{
		return;
	}
	CombatState = ECombatState::ECS_Unoccupied;
	ShowAttachedGrenade(false);
	AttacheActorToRightHand(EquippedWeapon);
}

void UCombatComponent::FinishSwap()
{
	CompleteSwap(false);
}

void UCombatComponent::CompleteSwap(bool bInterrupted)
{
	if (!Character || !Character->HasAuthority() || Character->IsDead() || CombatState != ECombatState::ECS_SwappingWeapon)
	{
		return;
	}
	if (!bInterrupted && !bSwapAttached)
	{
		FinishSwapAttachWeapon();
	}
	CombatState = ECombatState::ECS_Unoccupied;
	Character->bFinishedSwapping = true;
	if (bSwapAttached)
	{
		ReloadEmptyWeapon();
	}
	if (Character->IsLocallyControlled() && bFireButtonPressed)
	{
		Fire();
	}
}

void UCombatComponent::FinishSwapAttachWeapon()
{
	if (!Character || !Character->HasAuthority() || Character->IsDead() ||
		CombatState != ECombatState::ECS_SwappingWeapon || bSwapAttached || !ShouldSwapWeapon())
	{
		return;
	}

	bSwapAttached = true;
	Swap(EquippedWeapon, SecondaryWeapon);
	EquippedWeapon->SetWeaponState(EWeaponState::EWS_Equipped);
	AttacheActorToRightHand(EquippedWeapon);
	EquippedWeapon->SetHUDAmmo();
	UpdateCarriedAmmo();
	PlayEquipWeaponSound(EquippedWeapon);

	SecondaryWeapon->SetWeaponState(EWeaponState::EWS_EquippedSecondary);
	AttachActorToBack(SecondaryWeapon);

}

void UCombatComponent::LaunchGrenade()
{
	ShowAttachedGrenade(false);

	if (!Character || Character->IsDead())
	{
		return;
	}
	if (Character->HasAuthority() && !Character->IsPlayerControlled() && CombatState == ECombatState::ECS_ThrowingGrenade)
	{
		ServerLaunchGrenade(AIGrenadeTarget);
	}
	else if (Character->IsLocallyControlled() && Character->IsPlayerControlled())
	{
		ServerLaunchGrenade(HitTarget);
	}

}

void UCombatComponent::ServerLaunchGrenade_Implementation(const FVector_NetQuantize& Target)
{
	if (Character && !Character->IsDead() && !bGrenadeLaunched && GrenadeClass && Character->GetAttachedGrenade())
	{
		bGrenadeLaunched = true;
		const FVector SpawnLocation = Character->GetAttachedGrenade()->GetComponentLocation();

		FVector ToTarget = Target - SpawnLocation;
		FActorSpawnParameters SpawnParameters;
		SpawnParameters.Owner = Character;
		SpawnParameters.Instigator = Character;
		UWorld* World = GetWorld();
		AProjectile* SpawnedProjectile = nullptr;
		if (World)
		{
			SpawnedProjectile = World->SpawnActor<AProjectile>(GrenadeClass, SpawnLocation, ToTarget.Rotation(), SpawnParameters);
			if (!SpawnedProjectile)
			{
				UE_LOG(LogTemp, Warning, TEXT("%s failed to spawn a grenade"), *GetNameSafe(Character));
				return;
			}
			SpawnedProjectile->SetWeaponType(EWeaponType::EWT_Grenade);
			//Ignore Character
			if (AProjectileGrenade* Grenade = Cast<AProjectileGrenade>(SpawnedProjectile))
			{
				if (UPrimitiveComponent* PrimitiveComponent = Grenade->FindComponentByClass<UPrimitiveComponent>())
				{
					PrimitiveComponent->IgnoreActorWhenMoving(Character, true);
				}
			}

		}

	}
}

