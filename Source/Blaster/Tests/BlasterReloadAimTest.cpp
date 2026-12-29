#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blaster/BlasterComponents/CombatComponent.h"
#include "Blaster/Character/BlasterCharacter.h"
#include "Blaster/Weapon/Weapon.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"

// Run in a fresh standalone Lobby with the default mouse and keyboard mappings.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlasterReloadAimTest, "Blaster.Weapons.ReloadAim",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FBlasterReloadAimTest::RunTest(const FString& Parameters)
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* PC = World ? World->GetFirstPlayerController() : nullptr;
	auto* Player = PC ? Cast<ABlasterCharacter>(PC->GetPawn()) : nullptr;
	if (!TestNotNull(TEXT("Local player"), Player) || !TestFalse(TEXT("Requires empty hands"), Player->IsWeaponEquipped())) return false;
	auto* Combat = Player->GetCombatComponent();
	const float WalkSpeed = Player->GetCharacterMovement()->MaxWalkSpeed;
	const float DefaultFOV = Player->GetViewCamera()->FieldOfView;
	auto Key = [PC](FKey Button, bool bDown)
	{
		auto Device = IPlatformInputDeviceMapper::Get().GetDefaultInputDevice();
		PC->InputKey(FInputKeyEventArgs(nullptr, Device, Button, bDown ? IE_Pressed : IE_Released,
			bDown ? 1.f : 0.f, false, FPlatformTime::Cycles64()));
	};
	auto After = [](float Delay, TFunction<void()> Callback)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand(MoveTemp(Callback), Delay));
	};

	for (bool bSniper : { false, true })
	{
		const FString Label = bSniper ? TEXT("Sniper") : TEXT("Rifle");
		auto* Class = LoadClass<AWeapon>(nullptr, bSniper
			? TEXT("/Game/Blueprints/Weapon/BP_SniperRifle.BP_SniperRifle_C")
			: TEXT("/Game/Blueprints/Weapon/BP_AssaultRiffle.BP_AssaultRiffle_C"));
		if (!TestNotNull(Label, Class)) return false;
		auto* Gun = World->SpawnActor<AWeapon>(Class, Player->GetActorLocation() + FVector(0,0,500), FRotator::ZeroRotator);
		if (!TestNotNull(Label, Gun)) return false;
		After(.1f, [=]()
		{
			Combat->EquipWeapon(Gun);
			if (bSniper) Combat->SwapWeapon();
		});
		After(bSniper ? 2.5f : .3f, [=, this]()
		{
			TestTrue(Label + TEXT(" equipped"), Player->GetEquippedWeapon() == Gun);
			Combat->PickUpAmmo(Gun->GetWeaponType(), 20);
		});
		for (bool bHold : { true, false })
		{
			const FString Case = Label + (bHold ? TEXT(" held") : TEXT(" released"));
			After(.25f, [=]() { Key(EKeys::RightMouseButton, true); });
			After(.35f, [=, this]()
			{
				TestTrue(Case + TEXT(" start ADS"), Player->IsAiming());
				Key(EKeys::LeftMouseButton, true);
			});
			After(.035f, [=]() { Key(EKeys::LeftMouseButton, false); });
			After(.22f, [=, this]()
			{
				TestTrue(Case + TEXT(" shot fired"), Gun->GetCurrentAmmo() < Gun->GetMagCapacity());
				Key(EKeys::R, true);
			});
			After(.12f, [=, this]()
			{
				Key(EKeys::R, false);
				TestTrue(Case + TEXT(" reloading"), Player->IsLocallyReloading());
				TestFalse(Case + TEXT(" ADS suspended"), Player->IsAiming());
				if (!bHold) Key(EKeys::RightMouseButton, false);
			});
			After(4.f, [=, this]()
			{
				TestFalse(Case + TEXT(" reload finished"), Player->IsLocallyReloading());
				TestEqual(Case + TEXT(" ammo restored"), Gun->GetCurrentAmmo(), Gun->GetMagCapacity());
				TestEqual(Case + TEXT(" ADS after reload"), Player->IsAiming(), bHold);
				if (bHold) Key(EKeys::RightMouseButton, false);
			});
			After(.85f, [=, this]()
			{
				TestFalse(Case + TEXT(" release clears ADS"), Player->IsAiming());
				TestEqual(Case + TEXT(" walk speed restored"), Player->GetCharacterMovement()->MaxWalkSpeed, WalkSpeed);
				TestTrue(Case + TEXT(" FOV restored"), FMath::Abs(Player->GetViewCamera()->FieldOfView - DefaultFOV) < 1.f);
			});
		}
	}
	return true;
}

#endif
