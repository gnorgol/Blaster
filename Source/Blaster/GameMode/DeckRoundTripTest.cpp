#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blaster/GameMode/CommandDeck.h"
#include "Blaster/HUD/MenuInGame.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "EngineUtils.h"
#include "Blaster/Character/BlasterCharacter.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "InputKeyEventArgs.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "OnlineSubsystem.h"
#include "Tests/AutomationCommon.h"
#include "TimerManager.h"

// Run two game processes with the same save directory, -BlasterTestProfile
// and -DeckRoundTrip -culture=fr. Join the host via loopback with -DeckClient.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDeckRoundTripTest, "Blaster.Deck.RoundTrip",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FDeckRoundTripTest::RunTest(const FString& Parameters)
{
	if (!FParse::Param(FCommandLine::Get(), TEXT("DeckRoundTrip")) ||
		!FParse::Param(FCommandLine::Get(), TEXT("BlasterTestProfile"))) return true;
	const bool Host = !FParse::Param(FCommandLine::Get(), TEXT("DeckClient"));
	const double End = FPlatformTime::Seconds() + 90.;
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Host, End, Step = 0, Wait = 0., Yaw = 0., NextStatus = 0., Round = 1]() mutable
	{
		const double Now = FPlatformTime::Seconds();
		if (Now > End)
		{
			AddError(FString::Printf(TEXT("Deck round trip timed out at step %d"), Step));
			return true;
		}
		if (Now < Wait) return false;
		auto* World = AutomationCommon::GetAnyGameWorld();
		auto* PC = World ? World->GetFirstPlayerController() : nullptr;
		auto* Local = PC ? Cast<ABlasterCharacter>(PC->GetPawn()) : nullptr;
		if (!Local || !Local->IsLocallyControlled()) return false;
		TActorIterator<ACommandDeck> Deck(World);
		const FName Mine = Host ? TEXT("Victor") : TEXT("Ada");
		const FName Peer = Host ? TEXT("Ada") : TEXT("Victor");
		if (Step == 0)
		{
			if (!Deck || (!Host && World->GetNetMode() != NM_Client)) return false;
			TestTrue(TEXT("Save personal skin"), UBlasterSkinSave::Write(Mine, {}));
			Local->ServerSelectSkin(Mine, {});
			if (Host)
			{
				Deck->Command("Host", false, true, false);
				Deck->Command("Host", true, false, false);
			}
			++Step;
			return false;
		}
		if (World->GetNetMode() != (Host ? NM_ListenServer : NM_Client)) return false;
		bool HasPeer = false;
		for (TActorIterator<ABlasterCharacter> It(World); It; ++It)
			if (*It != Local && It->GetPlayerState() && It->GetSkinId() == Peer) HasPeer = true;
		if (Now > NextStatus)
		{
			NextStatus = Now + 4.;
			UE_LOG(LogTemp, Display, TEXT("RoundTrip %d %s hosting=%d local=%s peer=%d"), Step,
				*World->GetMapName(), Deck && Deck->bHosting, *Local->GetSkinId().ToString(), HasPeer);
		}
		if (!HasPeer || Local->GetSkinId() != Mine) return false;
		if (Step == 1)
		{
			if (!Deck || !Deck->bHosting) return false;
			TestEqual(TEXT("Other instance did not overwrite local save"), UBlasterSkinSave::Read(), Mine);
			AddInfo(TEXT("Both skins ready on deck"));
			++Step;
			// A previously saved guest skin may replicate before the client's
			// automation worker has finished its initial test discovery.
			Wait = Now + (Host ? 10. : 0.);
			return false;
		}
		if (Step == 2)
		{
			if (Host && Deck) Deck->Launch();
			++Step;
			return false;
		}
		if (Step == 3)
		{
			if (!World->GetMapName().EndsWith(TEXT("HangarFreeForAll"))) return false;
			AddInfo(TEXT("Both skins restored in match"));
			++Step;
			Wait = Now + (Host ? 3. : 0.);
			return false;
		}
		auto ShowMenu = [this, PC](const TCHAR* Expected)
		{
			auto* Type = LoadClass<UMenuInGame>(nullptr, TEXT("/Game/Blueprints/HUD/WBP_MenuInGame.WBP_MenuInGame_C"));
			auto* Menu = CreateWidget<UMenuInGame>(PC, Type);
			if (!Menu) return static_cast<UButton*>(nullptr);
			Menu->MenuSetup();
			auto* Label = Cast<UTextBlock>(Menu->GetWidgetFromName(TEXT("ReturnText")));
			auto* Button = Cast<UButton>(Menu->GetWidgetFromName(TEXT("ReturnMainMenuButton")));
			TestTrue(TEXT("Action label belongs to button"), Label && Button && Label->IsChildOf(Button));
			if (Label) TestEqual(TEXT("Contextual menu action"), Label->GetText().ToString(), FString(Expected));
			return Button;
		};
		if (Step == 4)
		{
			auto* Button = ShowMenu(Host ? TEXT("Retour au lobby") : TEXT("Quitter la partie"));
			if (!TestNotNull(TEXT("Match menu button"), Button)) return true;
			++Step;
			if (Host) Button->OnClicked.Broadcast();
			return false;
		}
		if (!Deck || !Deck->bHosting) return false;
		if (Step == 5)
		{
			if (Host)
			{
				const auto Sessions = IOnlineSubsystem::Get()->GetSessionInterface();
				TestTrue(TEXT("Online session retained"), Sessions && Sessions->GetNamedSession(NAME_GameSession));
			}
			TestEqual(TEXT("Capacity restored"), int32(Deck->Capacity), 10);
			TestFalse(TEXT("Look input enabled"), PC->IsLookInputIgnored());
			TestFalse(TEXT("Cursor hidden"), PC->bShowMouseCursor != 0);
			TestFalse(TEXT("Pawn controls enabled"), Local->bDisableGameplayInput);
			TestEqual(TEXT("Party intact"), World->GetGameState()->PlayerArray.Num(), 2);
			Yaw = PC->GetControlRotation().Yaw;
			PC->InputKey(FInputKeyEventArgs(nullptr, IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(),
				EKeys::MouseX, IE_Axis, 12.f, false, FPlatformTime::Cycles64()));
			Wait = Now + .3;
			++Step;
			return false;
		}
		TestFalse(TEXT("Camera rotates after return"), FMath::IsNearlyEqual(Yaw, PC->GetControlRotation().Yaw));
		AddInfo(TEXT("Back on shared deck with both skins"));
		if (Round++ == 1)
		{
			Step = 2;
			Wait = Now + (Host ? 2. : 0.);
			return false;
		}
		auto* Button = ShowMenu(TEXT("Quitter le jeu"));
		if (TestNotNull(TEXT("Lobby menu button"), Button) && FParse::Param(FCommandLine::Get(), TEXT("DeckTestQuit")))
		{
			// Let automation record its result before exiting through the real menu.
			FTimerHandle QuitTimer;
			World->GetTimerManager().SetTimer(QuitTimer, FTimerDelegate::CreateWeakLambda(Button, [Button]()
			{
				UE_LOG(LogTemp, Display, TEXT("RoundTrip: clicking lobby quit"));
				Button->OnClicked.Broadcast();
			}), Host ? 6.f : 4.f, false);
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([]{}, Host ? 3.f : 2.f));
	return true;
}

#endif
