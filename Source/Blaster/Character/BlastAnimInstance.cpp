// Fill out your copyright notice in the Description page of Project Settings.


#include "BlastAnimInstance.h"
#include "BlasterCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/KismetMathLibrary.h"
#include "Blaster/BlasterComponents/CombatComponent.h"
#include "Blaster/Weapon/Weapon.h"
#include "Blaster/BlasterTypes/CombatState.h"

void UBlastAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();

	BlasterCharacter = Cast<ABlasterCharacter>(TryGetPawnOwner());
}

void UBlastAnimInstance::NativeUpdateAnimation(float DeltaTime)
{
	Super::NativeUpdateAnimation(DeltaTime);

	if (BlasterCharacter == nullptr)
	{
		BlasterCharacter = Cast<ABlasterCharacter>(TryGetPawnOwner());
	}
	if (BlasterCharacter == nullptr) return;

	FVector Velocity = BlasterCharacter->GetVelocity();
	Velocity.Z = 0.f;
	Speed = Velocity.Size();

	bIsInAir = BlasterCharacter->GetCharacterMovement()->IsFalling();
	const bool bHasMovementAcceleration = !BlasterCharacter->GetCharacterMovement()->GetCurrentAcceleration().IsNearlyZero();
	bIsAccelerating = bHasMovementAcceleration || (!BlasterCharacter->IsPlayerControlled() && Speed > 3.f);
	bWeaponEquipped = BlasterCharacter->IsWeaponEquipped();
	EquippedWeapon = BlasterCharacter->GetEquippedWeapon();
	bIsCrouching = BlasterCharacter->bIsCrouched;
	bIsAiming = BlasterCharacter->IsAiming();
	bIsSprint = BlasterCharacter->IsSprinting();
	TurningInPlaceState = BlasterCharacter->GetTurningInPlace();
	bRotateRootBone = BlasterCharacter->ShouldRotateRootBone();
	bIsDead = BlasterCharacter->IsDead();
	bLocallyControlled = BlasterCharacter->IsLocallyControlled();
	const bool bUsesPlayerAim = bLocallyControlled && BlasterCharacter->IsPlayerControlled();

	// Offset Yaw for Strafing
	FRotator AimRotation = BlasterCharacter->GetBaseAimRotation();
	FRotator MovementRotation = UKismetMathLibrary::MakeRotFromX(BlasterCharacter->GetVelocity());
	FRotator DeltaRot = UKismetMathLibrary::NormalizedDeltaRotator(MovementRotation, AimRotation);
	DeltaRotation = FMath::RInterpTo(DeltaRotation, DeltaRot, DeltaTime, 6.f);
	YawOffset = DeltaRotation.Yaw;

	CharacterRotationLastFrame = CharacterRotation;
	CharacterRotation = BlasterCharacter->GetActorRotation();
	const FRotator Delta = UKismetMathLibrary::NormalizedDeltaRotator(CharacterRotation, CharacterRotationLastFrame);
	const float Target = Delta.Yaw / DeltaTime;
	const float Interp = FMath::FInterpTo(Lean, Target, DeltaTime, 6.f);
	Lean = FMath::Clamp(Interp, -90.f, 90.f);

	AO_Yaw = BlasterCharacter->GetAO_Yaw();
	AO_Pitch = BlasterCharacter->GetAO_Pitch();

	const bool bCanUseAimPose = BlasterCharacter->GetCombatState() == ECombatState::ECS_Unoccupied &&
		!BlasterCharacter->GetDisableGameplayInput();
	const APlayerState* PlayerState = BlasterCharacter->GetPlayerState();
	bTransformRightHand = false;
	if (bWeaponEquipped && EquippedWeapon && EquippedWeapon->GetWeaponMesh() && BlasterCharacter->GetMesh())
	{
		const USkeletalMeshComponent* WeaponMesh = EquippedWeapon->GetWeaponMesh();
		static const FName RightHandBone(TEXT("hand_r"));
		static const FName MuzzleSocket(TEXT("MuzzleFlash"));
		LeftHandTransform = WeaponMesh->GetSocketTransform(FName("LeftHandSocket"), ERelativeTransformSpace::RTS_World);
		FVector OutPosition;
		FRotator OutRotation;
		BlasterCharacter->GetMesh()->TransformToBoneSpace(RightHandBone, LeftHandTransform.GetLocation(), FRotator::ZeroRotator, OutPosition, OutRotation);
		LeftHandTransform.SetLocation(OutPosition);
		LeftHandTransform.SetRotation(FQuat(OutRotation));

		if (bUsesPlayerAim)
		{
			FTransform RightHandTransform = WeaponMesh->GetSocketTransform(RightHandBone, ERelativeTransformSpace::RTS_World);
			FRotator LookAtRotation = UKismetMathLibrary::FindLookAtRotation(RightHandTransform.GetLocation(), RightHandTransform.GetLocation() + (RightHandTransform.GetLocation() - BlasterCharacter->GetHitTarget()));
			RightHandRotation = FMath::RInterpTo(RightHandRotation, LookAtRotation, DeltaTime, 30.f);
			bTransformRightHand = bCanUseAimPose;
		}
		else if (bCanUseAimPose && bIsAiming && PlayerState && PlayerState->IsABot() && WeaponMesh->DoesSocketExist(MuzzleSocket))
		{
			const FTransform Muzzle = WeaponMesh->GetSocketTransform(MuzzleSocket);
			const FVector AimTarget = BlasterCharacter->GetCombatComponent()->GetAIAimTarget();
			const FVector AimDirection = (AimTarget - Muzzle.GetLocation()).GetSafeNormal();
			if (!AimDirection.IsNearlyZero())
			{
				const FQuat Hand = BlasterCharacter->GetMesh()->GetSocketTransform(RightHandBone).GetRotation();
				const FQuat Correction = FQuat::FindBetweenNormals(Muzzle.GetUnitAxis(EAxis::X), AimDirection);
				RightHandRotation = FMath::QInterpTo(Hand, Correction * Hand, DeltaTime, 30.f).Rotator();
				bTransformRightHand = true;
			}
		}
	}

	bUseFABRIK = BlasterCharacter->GetCombatState() == ECombatState::ECS_Unoccupied;
	bool bFABRIKOverride = BlasterCharacter->IsLocallyControlled() &&
		BlasterCharacter->GetCombatState() != ECombatState::ECS_ThrowingGrenade&&
		BlasterCharacter->GetCombatState() != ECombatState::ECS_Sprinting &&
		BlasterCharacter->GetCombatState() != ECombatState::ECS_SwappingWeapon

		&& BlasterCharacter->bFinishedSwapping;
	if (bFABRIKOverride)
	{
		bUseFABRIK = !BlasterCharacter->IsLocallyReloading() ;
	}


	bUseAimOffsets = bCanUseAimPose;

}
