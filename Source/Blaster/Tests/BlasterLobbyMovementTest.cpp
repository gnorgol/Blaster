#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Animation/AnimInstance.h"
#include "Animation/BlendSpace.h"
#include "AnimNodes/AnimNode_BlendSpacePlayer.h"
#include "Blaster/Character/BlasterCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"

// Run in a standalone Lobby with space to move around the player start.
class FBlasterLobbyStep : public IAutomationLatentCommand
{
public:
	FBlasterLobbyStep(FAutomationTestBase* InTest, ABlasterCharacter* InPlayer, float InAngle, bool bInCrouch)
		: Test(InTest), Player(InPlayer), Angle(InAngle), bCrouch(bInCrouch) {}

	virtual bool Update() override
	{
		auto* Pawn = Player.Get();
		if (!Pawn)
		{
			Test->AddError(TEXT("Lobby pawn lost"));
			return true;
		}
		if (bCrouch) Pawn->Crouch();
		else Pawn->UnCrouch();
		if (Frames++ < 8 || Elapsed < .45f)
		{
			Elapsed += Pawn->GetWorld()->GetDeltaSeconds();
			Pawn->AddMovementInput(FRotator(0, Pawn->GetControlRotation().Yaw + Angle, 0).Vector());
			return false;
		}

		const FString Label = FString::Printf(TEXT("Crouch=%d angle=%.0f"), bCrouch, Angle);
		Test->TestEqual(Label + TEXT(" posture"), bool(Pawn->bIsCrouched), bCrouch);
		Test->TestTrue(Label + TEXT(" camera facing"), Pawn->bUseControllerRotationYaw &&
			!Pawn->GetCharacterMovement()->bOrientRotationToMovement);
		const FName Expected = bCrouch ? TEXT("BS_UnarmedCrouchLegs") : TEXT("BS_UnarmedLegs");
		auto* Anim = Pawn->GetMesh()->GetAnimInstance();
		if (!Test->TestNotNull(TEXT("Locomotion instance"), Anim)) return true;
		for (TFieldIterator<FStructProperty> It(Anim->GetClass()); It; ++It)
		{
			if (It->Struct != FAnimNode_BlendSpacePlayer::StaticStruct()) continue;
			const auto* Node = It->ContainerPtrToValuePtr<FAnimNode_BlendSpacePlayer>(Anim);
			if (!Node->GetBlendSpace() || Node->GetBlendSpace()->GetFName() != Expected) continue;
			const FVector Position = Node->GetPosition();
			Test->AddInfo(FString::Printf(TEXT("%s %s X=%.1f Y=%.1f weight=%.2f"), *Label,
				*Expected.ToString(), Position.X, Position.Y, Node->GetCachedBlendWeight()));
			Test->TestTrue(Label + TEXT(" active legs"), Node->GetCachedBlendWeight() > .5f);
			Test->TestTrue(Label + TEXT(" moving"), Position.Y > 1.);
			Test->TestTrue(Label + TEXT(" direction"),
				FMath::Abs(FMath::UnwindDegrees(float(Position.X) - Angle)) < 5.f);
			return true;
		}
		Test->AddError(TEXT("Missing locomotion blend space ") + Expected.ToString());
		return true;
	}

private:
	FAutomationTestBase* Test;
	TWeakObjectPtr<ABlasterCharacter> Player;
	float Angle;
	bool bCrouch;
	int32 Frames = 0;
	float Elapsed = 0.f;
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlasterLobbyMovementTest, "Blaster.Lobby.UnarmedMovement",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FBlasterLobbyMovementTest::RunTest(const FString& Parameters)
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* PC = World ? World->GetFirstPlayerController() : nullptr;
	auto* Player = PC ? Cast<ABlasterCharacter>(PC->GetPawn()) : nullptr;
	if (!TestNotNull(TEXT("Local lobby pawn"), Player) ||
		!TestFalse(TEXT("Requires unarmed player"), Player->IsWeaponEquipped())) return false;

	for (bool bCrouch : { true, false })
	{
		for (float Angle : { 180.f, 0.f, -90.f, 90.f, -135.f, 45.f, 135.f, -45.f })
		{
			ADD_LATENT_AUTOMATION_COMMAND(FBlasterLobbyStep(this, Player, Angle, bCrouch));
		}
	}
	return true;
}

#endif
