#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blaster/GameMode/CommandDeck.h"
#include "Blaster/HUD/BlasterHUD.h"
#include "EngineUtils.h"
#include "Blaster/Character/BlasterCharacter.h"
#include "Blaster/BlasterComponents/CombatComponent.h"
#include "Blaster/Weapon/Weapon.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWave.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "InputKeyEventArgs.h"
#include "MultiplayerSessionsSubsystem.h"
#include "OnlineSubsystem.h"
#include "Tests/AutomationCommon.h"

// The host moves the connected guest to the long lane. Wait for the new
// pawn and its replicated kit before firing through the normal client path.
class FWaitForRangeKit final : public IAutomationLatentCommand
{
public:
	virtual bool Update() override
	{
		auto* World = AutomationCommon::GetAnyGameWorld();
		auto* PC = World ? World->GetFirstPlayerController() : nullptr;
		auto* Player = PC ? Cast<ABlasterCharacter>(PC->GetPawn()) : nullptr;
		if (Player && Player->GetCombatComponent()->GetRangeLane() == 3 && Player->IsWeaponEquipped())
		{
			PC->SetControlRotation(FRotator(0,180,0));
			return true;
		}
		if (Deadline == 0.) Deadline = FPlatformTime::Seconds() + 18.;
		return FPlatformTime::Seconds() > Deadline;
	}
private:
	double Deadline = 0.;
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDeckSessionTest, "Blaster.Deck.Stations",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FDeckSessionTest::RunTest(const FString& Parameters)
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* PC = World ? World->GetFirstPlayerController() : nullptr;
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!TestNotNull(TEXT("Local player"), Pawn)) return false;
	TActorIterator<ACommandDeck> It(World);
	if (!TestTrue(TEXT("Run in CommandDeck"), !!It)) return false;
	ACommandDeck* Deck = *It;
	if (!TestEqual(TEXT("One emitter per door"), Deck->DoorAudio.Num(), 5) ||
		!TestNotNull(TEXT("Opening sound"), Deck->DoorOpenSound.Get()) ||
		!TestNotNull(TEXT("Closing sound"), Deck->DoorCloseSound.Get())) return false;
	for (int32 I = 0; I < Deck->DoorAudio.Num(); ++I)
	{
		TestTrue(TEXT("Sound source centered on doorway"), Deck->DoorAudio[I]->GetComponentLocation().Equals(Deck->DoorCenters[I], 1.));
	}
	for (FName Id : TArray<FName>{"Host","Radar","Map","AtlasScreen","Launch","Hangar","Highrise","Solstice","Range1","Range2","Range3","Range4","Plate1","Plate2","Plate3","Plate4","NearZone","FarZone","RangeBackstop","RangeBarrier"})
	{
		TestTrue(Id.ToString(), Deck->Instruments.FindRef(Id).IsValid());
	}
	TestFalse(TEXT("No world-space aiming sphere"), Deck->Instruments.Contains("Dot"));
	TestNotNull(TEXT("Match crosshair renderer"), Cast<ABlasterHUD>(PC->GetHUD()));
	auto After = [](float Delay, TFunction<void()> Callback)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand(MoveTemp(Callback), Delay));
	};
	auto Tap = [PC, After](FKey Button)
	{
		for (bool Down : {true, false})
		{
			After(.1f, [=]()
			{
				auto Device = IPlatformInputDeviceMapper::Get().GetDefaultInputDevice();
				PC->InputKey(FInputKeyEventArgs(nullptr, Device, Button, Down ? IE_Pressed : IE_Released,
					Down ? 1.f : 0.f, Button.IsGamepadKey(), FPlatformTime::Cycles64()));
			});
		}
	};
	const bool RangeLAN = FParse::Param(FCommandLine::Get(), TEXT("DeckRangeLAN"));
	const bool LAN = FParse::Param(FCommandLine::Get(), TEXT("DeckLAN")) &&
		IOnlineSubsystem::Get() && IOnlineSubsystem::Get()->GetSubsystemName() == "NULL";
	if (LAN && FParse::Param(FCommandLine::Get(), TEXT("DeckClient")))
	{
		Pawn->SetActorLocation(FVector(-420,850,102));
		Tap(EKeys::Gamepad_FaceButton_Left);
		After(7.f, [=, this](){ TestTrue(TEXT("Found LAN host"), Deck->Matches.Num() > 0); });
		Tap(EKeys::E);
		After(13.f, [this]()
		{
			auto* Active = AutomationCommon::GetAnyGameWorld();
			if (!TestTrue(TEXT("Connected client"), Active && Active->GetNetMode() == NM_Client)) return;
			TActorIterator<ACommandDeck> Other(Active);
			if (!TestTrue(TEXT("Replicated bridge"), !!Other)) return;
			TestTrue(TEXT("Host selection replicated"), Other->bHosting && Other->Arena == 2 && Other->bTeams);
			Other->Command("Map", true, false, false);
			TestEqual(TEXT("Guest cannot override selection"), int32(Other->Arena), 2);
		});
		if (RangeLAN)
		{
			ADD_LATENT_AUTOMATION_COMMAND(FWaitForRangeKit());
			auto GetGuest = []() -> ABlasterCharacter*
			{
				auto* World = AutomationCommon::GetAnyGameWorld();
				auto* Controller = World ? World->GetFirstPlayerController() : nullptr;
				return Controller ? Cast<ABlasterCharacter>(Controller->GetPawn()) : nullptr;
			};
			After(.55f, [=, this]()
			{
				auto* Guest = GetGuest();
				if (!TestTrue(TEXT("Guest in precision bay"), Guest && Guest->GetCombatComponent()->GetRangeLane() == 3)) return;
				Guest->GetCombatComponent()->FireButtonPressed(true);
				Guest->GetCombatComponent()->FireButtonPressed(false);
			});
			After(2.f, [=, this]()
			{
				auto* Guest = GetGuest();
				TestTrue(TEXT("Guest receives own projectile score"), Guest && Guest->GetCombatComponent()->GetRangeScore().Y == 1);
			});
		}
		return true;
	}
	auto* Player = CastChecked<ABlasterCharacter>(Pawn);
	// Sweep the actual character capsule through the aisle and into each booth.
	// Teleporting directly to the firing position used to miss entrance blockers.
	auto Cross = [this, Pawn](double X, double Y)
	{
		const FVector Goal(X, Y, Pawn->GetActorLocation().Z);
		FHitResult Hit;
		Pawn->SetActorLocation(Goal, true, &Hit);
		TestTrue(FString::Printf(TEXT("Clear route to %s (blocker: %s)"), *Goal.ToString(), *GetNameSafe(Hit.GetActor())),
			!Hit.bBlockingHit && Pawn->GetActorLocation().Equals(Goal, 1.));
	};
	auto EnterBay = [Pawn, Cross](int32 Y)
	{
		Cross(-2220, Pawn->GetActorLocation().Y);
		Cross(-2220, Y);
		Cross(-2680, Y);
	};
	Pawn->SetActorLocation(FVector(-1720,-800,102));
	PC->SetControlRotation(FRotator(0,180,0));
	After(.55f, [=, this]()
	{
		TestTrue(TEXT("Range doors open"), Deck->DoorAlpha[0] == 1.f);
		TestTrue(TEXT("Range opening sound"), Deck->DoorAudio[0]->GetSound() == Deck->DoorOpenSound.Get());
		EnterBay(-610);
	});
	After(.45f, [=, this]()
	{
		TestTrue(TEXT("Two weapons issued"), Player->IsWeaponEquipped() && Player->GetCombatComponent()->ShouldSwapWeapon());
		TestTrue(TEXT("Door closes behind player"), Deck->DoorAlpha[0] == 0.f);
		TestTrue(TEXT("Range closing sound"), Deck->DoorAudio[0]->GetSound() == Deck->DoorCloseSound.Get());
		// Isolate centre-line scoring from random SMG spread on this test instance.
		if (AWeapon* SMG = Player->GetEquippedWeapon()) SMG->bUseScatter = false;
	});
	Tap(EKeys::LeftMouseButton);
	After(.3f, [=, this]()
	{
		TestTrue(TEXT("Live fire"), Player->GetCombatComponent()->GetRangeScore().Y > 0);
		TestTrue(TEXT("Centre target hit"), Player->GetCombatComponent()->GetRangeScore().X > 0);
	});
	Tap(EKeys::Gamepad_DPad_Right);
	After(1.7f, [=, this]()
	{
		TestTrue(TEXT("Pistol selected"), Player->GetEquippedWeapon() && Player->GetEquippedWeapon()->GetWeaponType() == EWeaponType::EWT_Pistol);
	});
	After(.15f, [=]()
	{
		auto Device = IPlatformInputDeviceMapper::Get().GetDefaultInputDevice();
		PC->InputKey(FInputKeyEventArgs(nullptr, Device, EKeys::Gamepad_RightTriggerAxis, 1.f, World->GetDeltaSeconds(), 1, FPlatformTime::Cycles64()));
	});
	After(.2f, [=, this]()
	{
		auto Device = IPlatformInputDeviceMapper::Get().GetDefaultInputDevice();
		PC->InputKey(FInputKeyEventArgs(nullptr, Device, EKeys::Gamepad_RightTriggerAxis, 0.f, World->GetDeltaSeconds(), 1, FPlatformTime::Cycles64()));
		TestTrue(TEXT("Trigger fired pistol"), Player->GetEquippedWeapon() && Player->GetEquippedWeapon()->GetCurrentAmmo() < Player->GetEquippedWeapon()->GetClass()->GetDefaultObject<AWeapon>()->GetCurrentAmmo());
	});
	Tap(EKeys::F);
	After(.1f, [=, this]()
	{
		TestEqual(TEXT("Score reset"), Player->GetCombatComponent()->GetRangeScore().Y, 0);
	});
	if (!LAN)
	{
		auto Visit = [=, this](int32 Y, EWeaponType Type)
		{
			After(.05f, [=](){ EnterBay(Y); });
			After(.45f, [=, this]()
			{
				TestTrue(TEXT("Lane weapon issued"), Player->GetEquippedWeapon() && Player->GetEquippedWeapon()->GetWeaponType() == Type);
				TestEqual(TEXT("Clean lane score"), Player->GetCombatComponent()->GetRangeScore().Y, 0);
			});
		};
		auto FireAndCheck = [=, this](float Delay, const FString& Name, bool RequireHit)
		{
			Tap(EKeys::LeftMouseButton);
			After(Delay, [=, this]()
			{
				const FIntPoint Score = Player->GetCombatComponent()->GetRangeScore();
				TestTrue(Name + TEXT(" registers"), Score.Y > 0);
				if (RequireHit) TestTrue(Name + TEXT(" reaches plate"), Score.X > 0);
				UE_LOG(LogTemp, Display, TEXT("Deck range %s: %d / %d"), *Name, Score.X, Score.Y);
			});
		};
		auto SwapTo = [=, this](EWeaponType Type)
		{
			Tap(EKeys::Gamepad_DPad_Left);
			After(1.7f, [=, this]()
			{
				TestTrue(TEXT("Alternate weapon issued"), Player->GetEquippedWeapon() && Player->GetEquippedWeapon()->GetWeaponType() == Type);
			});
			Tap(EKeys::Gamepad_DPad_Up);
		};
		Visit(-230, EWeaponType::EWT_Shotgun);
		FireAndCheck(1.3f, TEXT("Shotgun"), true);
		Visit(-990, EWeaponType::EWT_AssaultRifle);
		FireAndCheck(.8f, TEXT("Assault rifle"), false);
		SwapTo(EWeaponType::EWT_SniperRifle);
		FireAndCheck(.7f, TEXT("Sniper"), true);
		Visit(-1370, EWeaponType::EWT_RocketLauncher);
		FireAndCheck(1.7f, TEXT("Rocket"), true);
		SwapTo(EWeaponType::EWT_GrenadeLauncher);
		FireAndCheck(4.0f, TEXT("Grenade launcher"), false);
		Tap(EKeys::F);
		Tap(EKeys::G);
		After(5.f, [=, this]()
		{
			UE_LOG(LogTemp, Display, TEXT("Deck range hand grenade: %d / %d"), Player->GetCombatComponent()->GetRangeScore().X, Player->GetCombatComponent()->GetRangeScore().Y);
			TestTrue(TEXT("Hand grenade detonates"), Player->GetCombatComponent()->GetRangeScore().Y == 1);
			TestTrue(TEXT("Training leaves health intact"), Player->GetHealth() == Player->GetMaxHealth());
		});
	}
	After(.05f, [=]()
	{
		Cross(-2220, Pawn->GetActorLocation().Y);
		Pawn->SetActorLocation(FVector(-1720,400,102));
	});
	After(.5f, [=, this]()
	{
		TestFalse(TEXT("Unarmed outside"), Player->IsWeaponEquipped());
		TestEqual(TEXT("No grenades outside"), Player->GetCombatComponent()->GetGrenades(), 0);
		TestTrue(TEXT("Cabin door opens"), Deck->DoorAlpha[1] == 1.f);
		TestTrue(TEXT("Cabin opening sound"), Deck->DoorAudio[1]->GetSound() == Deck->DoorOpenSound.Get());
	});
	for (const auto& Entry : TArray<TPair<int32, int32>>{{2,1200}, {3,-2100}, {4,2100}})
	{
		const int32 Index = Entry.Key;
		const int32 Y = Entry.Value;
		After(.05f, [=](){ Pawn->SetActorLocation(FVector(-1720,Y,102)); });
		After(.55f, [=, this]()
		{
			TestTrue(FString::Printf(TEXT("Door %d opens"), Index), Deck->DoorAlpha[Index] == 1.f);
			TestTrue(TEXT("Opening sound on correct door"), Deck->DoorAudio[Index]->GetSound() == Deck->DoorOpenSound.Get());
			FHitResult Hit;
			Pawn->SetActorLocation(FVector(-2270,Y,102), true, &Hit);
			TestFalse(TEXT("Doorway clear for character capsule"), Hit.bBlockingHit);
			TestFalse(TEXT("No weapons in accommodation or engineering"), Player->IsWeaponEquipped());
		});
	}
	After(.05f, [=]()
	{
		Pawn->SetActorLocation(FVector(450,0,102));
		PC->SetControlRotation(FRotator::ZeroRotator);
	});
	After(.35f, [=, this]()
	{
		if (auto* Screen = Deck->Instruments.FindRef("AtlasScreen").Get()) TestTrue(TEXT("Panel clears the follow camera"), Screen->IsHidden());
		Pawn->SetActorLocation(FVector(-300,0,102));
		PC->SetControlRotation(FRotator::ZeroRotator);
	});
	const auto ProjectionStart = MakeShared<FTransform>();
	After(.2f, [=, this]()
	{
		if (const auto* Model = Deck->Instruments.FindRef("Hangar").Get())
		{
			*ProjectionStart = Model->GetActorTransform();
			TestTrue(TEXT("Atlas stays horizontal"), Model->GetActorUpVector().Equals(FVector::UpVector, .001));
		}
		if (auto* Screen = Deck->Instruments.FindRef("AtlasScreen").Get()) TestFalse(TEXT("Panel visible from table"), Screen->IsHidden());
		TestTrue(TEXT("Controls active at the front of the table"), Deck->Nearby == "Map");
	});
	After(.4f, [=, this]()
	{
		if (const auto* Model = Deck->Instruments.FindRef("Hangar").Get())
		{
			TestTrue(TEXT("Atlas rotates around a fixed point"),
				ProjectionStart->GetLocation().Equals(Model->GetActorLocation(), .01) &&
				ProjectionStart->GetRotation().AngularDistance(Model->GetActorQuat()) > .01);
		}
	});
	Tap(EKeys::E);
	After(.1f, [=, this](){ TestTrue(TEXT("Keyboard map selection"), Deck->Arena == 1 && !Deck->bPad); });
	Tap(EKeys::Gamepad_DPad_Left);
	After(.1f, [=, this](){ TestTrue(TEXT("Controller previous map"), Deck->Arena == 0 && Deck->bPad); });
	Tap(EKeys::Gamepad_DPad_Right);
	Tap(EKeys::Gamepad_DPad_Down);
	Tap(EKeys::Gamepad_DPad_Up);
	After(.3f, [=, this]()
	{
		TestTrue(TEXT("Highrise teams with bots"), Deck->Arena == 1 && Deck->bTeams && Deck->Bots == 1);
		TestTrue(TEXT("Previous model hidden"), Deck->Instruments.FindChecked("Hangar")->IsHidden());
		TestFalse(TEXT("New model visible"), Deck->Instruments.FindChecked("Highrise")->IsHidden());
		Pawn->SetActorLocation(FVector(-420,-850,102));
	});
	Tap(EKeys::Gamepad_DPad_Right);
	After(.2f, [=, this](){ TestEqual(TEXT("Capacity"), int32(Deck->Capacity), 10); });
	if (LAN)
	{
		Tap(EKeys::Gamepad_FaceButton_Left);
		After(1.f, [=, this]()
		{
			TestTrue(TEXT("Listening in place"), Deck->bHosting && World->GetNetMode() == NM_ListenServer);
			Deck->Command("Map", true, false, false);
			TestEqual(TEXT("New arena"), Deck->Sessions->DesiredMapName, FString(TEXT("Solstice")));
		});
		if (FParse::Param(FCommandLine::Get(), TEXT("DeckLaunch")))
		{
			if (RangeLAN)
			{
				After(26.f, [=, this]()
				{
					Pawn->SetActorLocation(FVector(-2680,-610,102));
					for (auto P = World->GetPlayerControllerIterator(); P; ++P)
					{
						auto* Guest = P->Get();
						if (Guest && Guest != PC && Guest->GetPawn())
							Guest->GetPawn()->TeleportTo(FVector(-2680,-990,102), FRotator(0,180,0));
					}
				});
			}
			After(RangeLAN ? 22.f : 48.f, [=, this]()
			{
				TestEqual(TEXT("Crew assembled"), World->GetGameState()->PlayerArray.Num(), 2);
				if (RangeLAN)
				{
					TestEqual(TEXT("Host score is independent"), Player->GetCombatComponent()->GetRangeScore().Y, 0);
					for (auto P = World->GetPlayerControllerIterator(); P; ++P)
					{
						auto* Guest = P->Get();
						if (!Guest || Guest == PC) continue;
						auto* Shooter = Cast<ABlasterCharacter>(Guest->GetPawn());
						TestTrue(TEXT("Server scored guest shot"), Shooter && Shooter->GetCombatComponent()->GetRangeScore().Y == 1);
					}
				}
				Pawn->SetActorLocation(FVector(790,600,102));
			});
			Tap(EKeys::Gamepad_FaceButton_Left);
			After(10.f, [this]()
			{
				auto* Active = AutomationCommon::GetAnyGameWorld();
				TestTrue(TEXT("Travelled to chosen match"), Active && Active->GetMapName().EndsWith(TEXT("SolsticeTeamDeathMatch")));
			});
		}
	}
	return true;
}

#endif
