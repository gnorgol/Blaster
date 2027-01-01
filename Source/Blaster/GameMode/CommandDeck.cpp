#include "CommandDeck.h"
#include "Blaster/Character/BlasterCharacter.h"
#include "Blaster/BlasterComponents/CombatComponent.h"
#include "Blaster/Weapon/HitScanWeapon.h"
#include "Blaster/Weapon/Projectile.h"
#include "Blaster/Weapon/ProjectileGrenade.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWave.h"
#include "Animation/AnimSequence.h"
#include "Components/PrimitiveComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Components/TextRenderComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/TextRenderActor.h"
#include "EngineUtils.h"
#include "GameFramework/GameSession.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameModeBase.h"
#include "Kismet/GameplayStatics.h"
#include "MultiplayerSessionsSubsystem.h"
#include "Net/UnrealNetwork.h"
#include "OnlineSubsystem.h"

namespace Deck
{
	// The four bays are numbered from left to right when facing the targets.
	uint8 LaneAt(const FVector& P)
	{
		if (P.X > -2430 || P.X <= -2960 || P.Z < 0 || P.Z > 450) return 0;
		for (uint8 I = 0; I < 4; ++I)
			if (FMath::Abs(P.Y - (-230. - 380. * I)) < 172.) return I + 1;
		return 0;
	}

	const TCHAR* WeaponName(EWeaponType Type)
	{
		switch (Type)
		{
		case EWeaponType::EWT_Pistol: return TEXT("PISTOLET");
		case EWeaponType::EWT_SubmachineGun: return TEXT("PM");
		case EWeaponType::EWT_AssaultRifle: return TEXT("ASSAUT");
		case EWeaponType::EWT_SniperRifle: return TEXT("PRECISION");
		case EWeaponType::EWT_Shotgun: return TEXT("POMPE");
		case EWeaponType::EWT_RocketLauncher: return TEXT("LANCE-ROQUETTES");
		case EWeaponType::EWT_GrenadeLauncher: return TEXT("LANCE-GRENADES");
		default: return TEXT("");
		}
	}
	const TCHAR* const Maps[] = { TEXT("Hangar"), TEXT("Highrise"), TEXT("Solstice") };
	const TCHAR* const Difficulty[] = { TEXT("OFF"), TEXT("Easy"), TEXT("Normal"), TEXT("Hard") };
	const TCHAR* Mode(bool Teams) { return Teams ? TEXT("TeamDeathMatch") : TEXT("FreeForAll"); }

	IOnlineSessionPtr Online()
	{
		auto* OSS = IOnlineSubsystem::Get();
		return OSS ? OSS->GetSessionInterface() : nullptr;
	}

	bool Read(const FOnlineSessionSearchResult& Row, FString& Map, FString& ModeName)
	{
		const auto& Settings = Row.Session.SessionSettings;
		return Row.IsValid() && Row.Session.NumOpenPublicConnections > 0
			&& Settings.Get(TEXT("MapName"), Map) && Settings.Get(TEXT("GameMode"), ModeName)
			&& (ModeName == Mode(false) || ModeName == Mode(true))
			&& (Map == Maps[0] || Map == Maps[1] || Map == Maps[2]);
	}
}

ACommandDeck::ACommandDeck()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	bReplicates = true;
	bAlwaysRelevant = true;
	static ConstructorHelpers::FObjectFinder<USoundWave> Opening(TEXT("/Game/Maps/CommandDeck/SW_OrionDoorOpen"));
	static ConstructorHelpers::FObjectFinder<USoundWave> Closing(TEXT("/Game/Maps/CommandDeck/SW_OrionDoorClose"));
	DoorOpenSound = Opening.Object;
	DoorCloseSound = Closing.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Idle(TEXT("/Game/Blueprints/Mannequins/Animations/Manny/MM_Idle"));
	FittingIdle = Idle.Object;
	static ConstructorHelpers::FClassFinder<AWeapon> SMG(TEXT("/Game/Blueprints/Weapon/BP_SubmachineGun"));
	static ConstructorHelpers::FClassFinder<AWeapon> Pistol(TEXT("/Game/Blueprints/Weapon/BP_Pistol"));
	static ConstructorHelpers::FClassFinder<AWeapon> Pump(TEXT("/Game/Blueprints/Weapon/BP_Shotgun"));
	static ConstructorHelpers::FClassFinder<AWeapon> Rifle(TEXT("/Game/Blueprints/Weapon/BP_AssaultRiffle"));
	static ConstructorHelpers::FClassFinder<AWeapon> Sniper(TEXT("/Game/Blueprints/Weapon/BP_SniperRifle"));
	static ConstructorHelpers::FClassFinder<AWeapon> Rocket(TEXT("/Game/Blueprints/Weapon/BP_RocketLauncher"));
	static ConstructorHelpers::FClassFinder<AWeapon> Launcher(TEXT("/Game/Blueprints/Weapon/BP_GrenadeLaucher"));
	RangeKits = {Pump.Class, Pistol.Class, SMG.Class, Pistol.Class, Rifle.Class, Sniper.Class, Rocket.Class, Launcher.Class};
}

void ACommandDeck::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ACommandDeck, Arena);
	DOREPLIFETIME(ACommandDeck, OpenDoors);
	DOREPLIFETIME(ACommandDeck, bTeams);
	DOREPLIFETIME(ACommandDeck, Bots);
	DOREPLIFETIME(ACommandDeck, Capacity);
	DOREPLIFETIME(ACommandDeck, bHosting);
}

void ACommandDeck::BeginPlay()
{
	Super::BeginPlay();
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		for (FName Tag : It->Tags)
		{
			if (Tag == "AtlasPanel") AtlasPanel.Add(*It);
			else if (Tag == "FittingBoard") FittingBoard.Add(*It, It->GetActorTransform());
			else Instruments.Add(Tag, *It);
		}
	}
	BuildWardrobeSigns();
	// The editor previews just the default model. In play, Refresh selects
	// which one to show via the actor's hidden-in-game flag.
	for (const auto* Name : Deck::Maps)
	{
		if (auto* Model = Instruments.FindRef(Name).Get()) Model->GetRootComponent()->SetVisibility(true);
	}
	// Apply the filters after map load. A saved BlockAll preset can otherwise
	// restore pawn collision across all four entrances.
	auto ConfigureScreen = [this](FName Tag, ECollisionChannel BlockedChannel)
	{
		auto* Screen = Instruments.FindRef(Tag).Get();
		auto* Wall = Screen ? Cast<UPrimitiveComponent>(Screen->GetRootComponent()) : nullptr;
		if (!Wall) return;
		Wall->SetCollisionObjectType(ECC_WorldStatic);
		Wall->SetCollisionResponseToAllChannels(ECR_Ignore);
		Wall->SetCollisionResponseToChannel(BlockedChannel, ECR_Block);
		Wall->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	};
	ConfigureScreen("RangeBarrier", ECC_Pawn);
	ConfigureScreen("RangeBackstop", ECC_WorldDynamic);
	for (int32 I = 0; I < UE_ARRAY_COUNT(DoorAlpha); ++I)
	{
		FVector Center = FVector::ZeroVector;
		for (int32 Side : {-1, 1})
		{
			for (const TCHAR* Prefix : {TEXT("Door"), TEXT("Panel")})
			{
				const FName Id(*FString::Printf(TEXT("%s%d%s"), Prefix, I, Side > 0 ? TEXT("P") : TEXT("N")));
				if (auto* Leaf = Instruments.FindRef(Id).Get())
				{
					Leaves.Add({Leaf, Leaf->GetActorLocation(), I, Side * 168.f});
					Center += Leaf->GetActorLocation() * .25;
				}
			}
		}
		DoorCenters.Add(Center);
		if (GetNetMode() != NM_DedicatedServer)
		{
			// One local emitter per doorway, shared by both sliding leaves.
			auto* Audio = NewObject<UAudioComponent>(this);
			Audio->SetAutoActivate(false);
			Audio->SetWorldLocation(Center);
			FSoundAttenuationSettings Falloff;
			Falloff.bSpatialize = true;
			Falloff.bAttenuate = true;
			Falloff.AttenuationShapeExtents = FVector(250.f, 0.f, 0.f);
			Falloff.FalloffDistance = 950.f;
			Audio->AdjustAttenuation(Falloff);
			Audio->RegisterComponent();
			DoorAudio.Add(Audio);
		}
	}
	Sessions = GetGameInstance()->GetSubsystem<UMultiplayerSessionsSubsystem>();
	if (HasAuthority())
	{
		RangeSpawnHandle = GetWorld()->AddOnActorSpawnedHandler(
			FOnActorSpawned::FDelegate::CreateUObject(this, &ThisClass::TrackRangeActor));
	}
	if (Sessions && HasAuthority())
	{
		// The listen server and its online session survive the trip back from a match.
		if (GetNetMode() == NM_ListenServer)
		{
			bHosting = true;
			if (Sessions->DesiredNumPublicConnections > 0)
				Capacity = FMath::Clamp(Sessions->DesiredNumPublicConnections, 2, 12);
			for (int32 I = 0; I < UE_ARRAY_COUNT(Deck::Maps); ++I)
				if (Sessions->DesiredMapName == Deck::Maps[I]) Arena = I;
			bTeams = Sessions->DesiredGameMode == Deck::Mode(true);
			auto* GM = GetWorld()->GetAuthGameMode();
			GM->GameSession->MaxPlayers = Capacity;
			if (UGameplayStatics::ParseOption(GM->OptionsString, TEXT("FillEmptySlotsWithBots")) == TEXT("1"))
			{
				const FString LevelName = UGameplayStatics::ParseOption(GM->OptionsString, TEXT("BotDifficulty"));
				for (int32 I = 1; I < UE_ARRAY_COUNT(Deck::Difficulty); ++I)
					if (LevelName == Deck::Difficulty[I]) Bots = I;
			}
		}
		Sessions->MultiplayerOnCreateSessionComplete.AddDynamic(this, &ThisClass::Created);
		Sessions->MultiplayerOnFindSessionsComplete.AddUObject(this, &ThisClass::Found);
		Sessions->MultiplayerOnJoinSessionComplete.AddUObject(this, &ThisClass::Joined);
	}
	if (Sessions) Sessions->MultiplayerOnDestroySessionComplete.AddDynamic(this, &ThisClass::DestroyedSession);
	Refresh();
}

void ACommandDeck::EndPlay(const EEndPlayReason::Type Reason)
{
	EndFitting(false);
	if (RangeSpawnHandle.IsValid()) GetWorld()->RemoveOnActorSpawnedHandler(RangeSpawnHandle);
	if (Sessions)
	{
		Sessions->MultiplayerOnCreateSessionComplete.RemoveDynamic(this, &ThisClass::Created);
		Sessions->MultiplayerOnFindSessionsComplete.RemoveAll(this);
		Sessions->MultiplayerOnJoinSessionComplete.RemoveAll(this);
		Sessions->MultiplayerOnDestroySessionComplete.RemoveDynamic(this, &ThisClass::DestroyedSession);
	}
	Super::EndPlay(Reason);
}

void ACommandDeck::Display(FName Id, const FString& Text)
{
	if (auto* Sign = Cast<ATextRenderActor>(Instruments.FindRef(Id).Get()))
	{
		auto* Component = Sign->GetTextRender();
		const FString Prompt = bPad ? Text.Replace(TEXT("[E]"), TEXT("[X]")).Replace(TEXT("[F]"), TEXT("[HAUT]")) : Text;
		if (Component->Text.ToString() != Prompt)
			Component->SetText(FText::AsCultureInvariant(Prompt));
	}
}

void ACommandDeck::Refresh()
{
	WardrobeSign();
	const auto* GS = GetWorld()->GetGameState();
	const int32 Count = GS ? GS->PlayerArray.Num() : 0;
	if (Crew != Count)
	{
		Crew = Count;
		if (HasAuthority() && bHosting) Publish();
	}
	for (int32 I = 0; I < UE_ARRAY_COUNT(Deck::Maps); ++I)
	{
		if (auto* Model = Instruments.FindRef(Deck::Maps[I]).Get()) Model->SetActorHiddenInGame(I != Arena);
	}
	Display("Map", FString(Deck::Maps[Arena]).ToUpper());
	Display("Mode", FString(bTeams ? TEXT("EQUIPES") : TEXT("CHACUN POUR SOI")) + TEXT("   /   IA ") + Deck::Difficulty[Bots]);
	Display("AtlasKeys", !HasAuthority() ? TEXT("SELECTION DE L'HOTE") :
		Nearby == "Map" ? (bPad ? TEXT("[G/D] CARTE   [BAS] MODE   [HAUT] IA") : TEXT("[E] CARTE    [R] MODE    [F] IA")) : TEXT("APPROCHEZ POUR CHOISIR"));
	const bool Online = bHosting || !HasAuthority();
	Display("Host", !HostStatus.IsEmpty() ? HostStatus :
		FString::Printf(TEXT("%s    %d / %d"), Online ? TEXT("EN LIGNE") : TEXT("LOCAL"), Count, Capacity));
	Display("HostKeys", Online ? TEXT("COMMANDANT CONNECTE") :
		Nearby == "Host" ? (bPad ? TEXT("[X] OUVRIR    [G/D] PLACES") : TEXT("[E] OUVRIR    [R] PLACES")) : TEXT("APPROCHEZ POUR CREER"));
	Display("Launch", !HasAuthority() ? TEXT("EN ATTENTE DE L'HOTE") :
		!bHosting ? TEXT("CREEZ UNE SESSION") :
		Nearby == "Launch" ? TEXT("[E] LANCER LA PARTIE") : TEXT("APPROCHEZ POUR LANCER"));
	if (Online)
	{
		Display("Radar", HasAuthority() ? TEXT("FERMER LA SESSION") : TEXT("QUITTER LA SESSION"));
		Display("RadarKeys", Nearby != "Radar" ? TEXT("APPROCHEZ POUR QUITTER") :
			ConfirmUntil > GetWorld()->GetTimeSeconds() ? TEXT("[E] CONFIRMER") : TEXT("[E] DECONNEXION"));
	}
	else if (Matches.IsValidIndex(Current))
	{
		const auto& Row = Matches[Current];
		FString Map, ModeName;
		Deck::Read(Row, Map, ModeName);
		const int32 Limit = Row.Session.SessionSettings.NumPublicConnections;
		Display("Radar", FString::Printf(TEXT("%d/%d   %s   %d/%d\n%s  /  %s"), Current+1, Matches.Num(),
			*Row.Session.OwningUserName.Left(16), Limit-Row.Session.NumOpenPublicConnections, Limit, *Map, *ModeName));
		Display("RadarKeys", Nearby == "Radar" ? (bPad ? TEXT("[X] REJOINDRE   [G/D] LISTE   [HAUT] SCAN") : TEXT("[E] REJOINDRE   [R] SUIV.   [F] SCAN")) : TEXT("APPROCHEZ POUR REJOINDRE"));
	}
	else
	{
		Display("Radar", RadarStatus.IsEmpty() ? TEXT("RESEAU") : RadarStatus);
		Display("RadarKeys", Nearby == "Radar" ? TEXT("[E] RECHERCHER") : TEXT("APPROCHEZ POUR REJOINDRE"));
	}
	auto* PC = GetGameInstance()->GetFirstLocalPlayerController();
	auto* Player = PC ? Cast<ABlasterCharacter>(PC->GetPawn()) : nullptr;
	AWeapon* Weapon = Player ? Player->GetEquippedWeapon() : nullptr;
	auto* Combat = Player ? Player->GetCombatComponent() : nullptr;
	const uint8 Lane = Combat ? Combat->GetRangeLane() : 0;
	// The labels are local. Neighbouring bays keep their equipment list visible.
	for (int32 I = 1; I <= 4; ++I)
	{
		const FName Info(*FString::Printf(TEXT("Range%d"), I));
		const FName Points(*FString::Printf(TEXT("Points%d"), I));
		const FName Keys(*FString::Printf(TEXT("RangeKeys%d"), I));
		if (Weapon && Lane == I)
		{
			const FIntPoint Score = Combat->GetRangeScore();
			const FString Grenades = Lane == 4 ? FString::Printf(TEXT("   [%s] GRENADE x%d"), bPad ? TEXT("B") : TEXT("G"), Combat->GetGrenades()) : FString();
			Display(Info, FString::Printf(TEXT("%s   %d + %d"), Deck::WeaponName(Weapon->GetWeaponType()), Weapon->GetCurrentAmmo(), Combat->GetCarriedAmmo()));
			Display(Points, FString::Printf(TEXT("%s  %d / %d%s"), Lane == 4 ? TEXT("ZONE") : TEXT("IMPACTS"), Score.X, Score.Y, *Grenades));
			Display(Keys, bPad ? TEXT("G/D ARME    X RECH.    HAUT RAZ") : TEXT("MOLETTE ARME    R RECH.    F RAZ"));
		}
		else
		{
			const int32 Kit = 2 * (I-1);
			if (RangeKits[Kit] && RangeKits[Kit+1])
				Display(Info, FString::Printf(TEXT("%s  /  %s"), Deck::WeaponName(RangeKits[Kit].GetDefaultObject()->GetWeaponType()),
					Deck::WeaponName(RangeKits[Kit+1].GetDefaultObject()->GetWeaponType())));
			Display(Points, I == 4 ? TEXT("GRENADES   /   9 + 17 M") : TEXT("AVANCEZ SUR LA LIGNE"));
			Display(Keys, TEXT("RECULEZ POUR CHANGER DE POSTE"));
		}
	}
}

void ACommandDeck::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateRooms(DeltaSeconds);

	// Same phase for all models, including late joiners. Only the visible
	// projection moves. The table stays the interaction point.
	const AGameStateBase* State = GetWorld()->GetGameState();
	const double Seconds = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
	AActor* Atlas = Instruments.FindRef(Deck::Maps[Arena]).Get();
	if (Atlas)
	{
		const double Yaw = FMath::Fmod(Seconds, 30.0) * 12.0;
		Atlas->SetActorRotation(FRotator(0., Yaw, 0.));
	}
	auto* PC = GetGameInstance()->GetFirstLocalPlayerController();
	if (!PC || !PC->GetPawn() || !Sessions)
	{
		EndFitting(false);
		return;
	}
	const FVector P = PC->GetPawn()->GetActorLocation();
	// Hide the suspended panel locally while the follow camera crosses it.
	// Use its footprint so that looking up or down cannot clip the lettering.
	if (const auto* Screen = Instruments.FindRef("AtlasScreen").Get())
	{
		FVector Camera;
		FRotator View;
		PC->GetPlayerViewPoint(Camera, View);
		const FBox Bounds = Screen->GetComponentsBoundingBox(true).ExpandBy(12.);
		const FVector End(P.X, P.Y, Bounds.GetCenter().Z);
		Camera.Z = End.Z;
		const bool Occluded = FMath::LineBoxIntersection(Bounds, Camera, End, End - Camera);
		if (Screen->IsHidden() != Occluded)
		{
			for (const auto& Part : AtlasPanel)
				if (auto* Actor = Part.Get()) Actor->SetActorHiddenInGame(Occluded);
		}
	}
	const bool Active = (FittingController.IsValid() || !PC->ShouldShowMouseCursor()) && Operation == EOperation::Idle;
	auto Pressed = [PC, Active](FKey Key, FKey Pad)
	{
		return Active && (PC->WasInputKeyJustPressed(Key) || PC->WasInputKeyJustPressed(Pad));
	};
	const bool Use = Pressed(EKeys::E, EKeys::Gamepad_FaceButton_Left);
	const bool Next = Pressed(EKeys::R, EKeys::Gamepad_DPad_Down) || (Active && PC->WasInputKeyJustPressed(EKeys::Down));
	const bool Option = Pressed(EKeys::F, EKeys::Gamepad_DPad_Up) || (Active && PC->WasInputKeyJustPressed(EKeys::Up));
	const int32 Direction = Pressed(EKeys::Left, EKeys::Gamepad_DPad_Left) ? -1 :
		Pressed(EKeys::Right, EKeys::Gamepad_DPad_Right) ? 1 : 0;
	const bool WasPad = bPad;
	if (Active)
	{
		if (PC->WasInputKeyJustPressed(EKeys::E) || PC->WasInputKeyJustPressed(EKeys::R) ||
			PC->WasInputKeyJustPressed(EKeys::F) || PC->WasInputKeyJustPressed(EKeys::Left) ||
			PC->WasInputKeyJustPressed(EKeys::Up) || PC->WasInputKeyJustPressed(EKeys::Down) ||
			PC->WasInputKeyJustPressed(EKeys::Right) || PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) ||
			FMath::Abs(PC->GetInputAnalogKeyState(EKeys::MouseX)) > .1f ||
			FMath::Abs(PC->GetInputAnalogKeyState(EKeys::MouseY)) > .1f) bPad = false;
		else if (Use || Next || Option || Direction ||
			FMath::Abs(PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX)) > .25f ||
			FMath::Abs(PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftY)) > .25f ||
			FMath::Abs(PC->GetInputAnalogKeyState(EKeys::Gamepad_RightX)) > .25f ||
			FMath::Abs(PC->GetInputAnalogKeyState(EKeys::Gamepad_RightY)) > .25f ||
			PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis) > .25f) bPad = true;
	}
	UpdateWardrobe(PC, Active, Use, Direction);
	const bool InRange = Deck::LaneAt(P) != 0;
	if (InRange && Option)
	{
		if (auto* Player = Cast<ABlasterCharacter>(PC->GetPawn()))
			Player->GetCombatComponent()->ServerResetRangeScore();
	}
	FName Station;
	if (!InRange && !bByWardrobe)
	{
		for (FName Id : { FName("Host"), FName("Radar"), FName("Map"), FName("Launch") })
		{
			const AActor* Sign = Id == "Map" ? Atlas : Instruments.FindRef(Id).Get();
			const float Radius = Id == "Map" ? 485.f : 365.f;
			if (Sign && FVector::DistSquared2D(P, Sign->GetActorLocation()) <= FMath::Square(Radius))
			{
				Station = Id;
				break;
			}
		}
	}
	if (!Station.IsNone() && (Use || Next || Option || Direction)) Command(Station, Use, Next, Option, Direction);
	const double Now = GetWorld()->GetTimeSeconds();
	if (Nearby != Station || WasPad != bPad || Direction) NextRefresh = 0;
	Nearby = Station;
	if (Now >= NextRefresh || Use || Next || Option)
	{
		Refresh();
		NextRefresh = Now + .2;
	}
}

void ACommandDeck::UpdateRooms(float DeltaSeconds)
{
	if (HasAuthority())
	{
		uint8 Desired = 0;
		for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			auto* PC = It->Get();
			auto* Player = PC ? Cast<ABlasterCharacter>(PC->GetPawn()) : nullptr;
			if (!Player) continue;
			const FVector P = Player->GetActorLocation();
			for (int32 I = 0; I < DoorCenters.Num(); ++I)
			{
				const FVector Delta = P - DoorCenters[I];
				if (FMath::Abs(Delta.X) < 450 && FMath::Abs(Delta.Y) < 295) Desired |= 1 << I;
			}
			if (auto* Combat = Player->GetCombatComponent())
			{
				const uint8 Lane = Deck::LaneAt(P);
				if (Lane != Combat->GetRangeLane())
				{
					const int32 Kit = (int32(Lane) - 1) * 2;
					Combat->SetRangeLoadout(Lane, Lane ? RangeKits[Kit] : nullptr, Lane ? RangeKits[Kit+1] : nullptr);
				}
			}
		}
		if (Desired != OpenDoors)
		{
			OpenDoors = Desired;
			ForceNetUpdate();
		}
	}
	// Drive local audio from the replicated motion, including mid-travel reversals.
	constexpr float DoorSpeed = 2.8f;
	const uint8 Changed = OpenDoors ^ PreviousDoorMask;
	PreviousDoorMask = OpenDoors;
	for (int32 I = 0; I < DoorCenters.Num(); ++I)
	{
		const float Goal = (OpenDoors & (1 << I)) ? 1.f : 0.f;
		if (Goal == DoorAlpha[I]) continue;
		if ((Changed & (1 << I)) && DoorAudio.IsValidIndex(I))
		{
			UAudioComponent* Audio = DoorAudio[I];
			Audio->Stop();
			Audio->SetSound(Goal > 0.f ? DoorOpenSound.Get() : DoorCloseSound.Get());
			const float Progress = Goal > 0.f ? DoorAlpha[I] : 1.f - DoorAlpha[I];
			Audio->Play(Progress / DoorSpeed);
		}
		DoorAlpha[I] = FMath::FInterpConstantTo(DoorAlpha[I], Goal, DeltaSeconds, DoorSpeed);
		for (const FLeaf& Leaf : Leaves)
		{
			if (Leaf.Door == I && Leaf.Actor.IsValid())
				Leaf.Actor->SetActorLocation(Leaf.Closed + FVector(0, Leaf.Travel * DoorAlpha[I], 0));
		}
	}
}

// Bind only on the server in CommandDeck. Traces count individual pellets, live
// projectiles count once at impact or detonation, including a hand grenade.
void ACommandDeck::TrackRangeActor(AActor* Actor)
{
	auto* Shooter = Cast<ABlasterCharacter>(Actor->GetOwner());
	auto* Combat = Shooter ? Shooter->GetCombatComponent() : nullptr;
	if (!Combat) return;
	if (auto* Gun = Cast<AHitScanWeapon>(Actor))
	{
		Gun->OnTraceImpact.BindWeakLambda(Combat, [Combat](const FHitResult& Hit)
		{
			const auto* Target = Hit.GetActor();
			const FName Id(*FString::Printf(TEXT("Plate%d"), int32(Combat->GetRangeLane())));
			const bool Scored = Target && Target->ActorHasTag(Id) &&
				FVector::DistSquared(Hit.ImpactPoint, Target->GetActorLocation()) <= FMath::Square(Target->GetActorScale3D().Y * 50.);
			Combat->RecordRangeImpact(Scored, Combat->GetRangeRound());
		});
	}
	else if (auto* Projectile = Cast<AProjectile>(Actor))
	{
		const uint8 Lane = Combat->GetRangeLane();
		if (!Lane) return;
		const FName Id(*FString::Printf(TEXT("Plate%d"), int32(Lane)));
		auto* Plate = Instruments.FindRef(Id).Get();
		if (!Plate) return;
		const FVector Center = Plate->GetActorLocation();
		const double Radius = Lane == 4 ? 250. : Plate->GetActorScale3D().Y * 50.;
		const uint32 Round = Combat->GetRangeRound();
		// Floor discs are alternative objectives for bouncing grenades only.
		TArray<FSphere, TInlineAllocator<2>> Zones;
		if (Lane == 4 && Projectile->IsA<AProjectileGrenade>())
		{
			for (FName Name : {FName("NearZone"), FName("FarZone")})
			{
				if (const auto* Zone = Instruments.FindRef(Name).Get())
					Zones.Emplace(Zone->GetActorLocation(), Zone->GetActorScale3D().X * 50.);
			}
		}
		Projectile->OnPracticeImpact.BindWeakLambda(Combat, [Combat, Center, Radius, Round, Zones](const FVector& Point)
		{
			const bool Hit = FVector::DistSquared(Center, Point) <= FMath::Square(Radius) ||
				Zones.ContainsByPredicate([&Point](const FSphere& Zone) { return FVector::DistSquared(Zone.Center, Point) <= FMath::Square(Zone.W); });
			Combat->RecordRangeImpact(Hit, Round);
		});
	}
}

void ACommandDeck::Command(FName Station, bool Use, bool Next, bool Option, int32 Direction)
{
	if (Operation != EOperation::Idle || !Sessions) return;
	if (Station == "Radar" && (bHosting || !HasAuthority()) && Use)
	{
		const double Now = GetWorld()->GetTimeSeconds();
		if (Now < ConfirmUntil) Leave();
		else ConfirmUntil = Now + 4.;
		return;
	}
	if (!HasAuthority()) return;
	if (Station == "Map")
	{
		if (Use || Direction) Arena = (Arena + (Direction < 0 ? 2 : 1)) % UE_ARRAY_COUNT(Deck::Maps);
		if (Next) bTeams = !bTeams;
		if (Option) Bots = (Bots + 1) % UE_ARRAY_COUNT(Deck::Difficulty);
		Publish();
	}
	else if (Station == "Host" && !bHosting)
	{
		HostStatus.Reset();
		if (Direction < 0) Capacity = Capacity == 2 ? 12 : Capacity - 2;
		else if (Next || Direction) Capacity = Capacity == 12 ? 2 : Capacity + 2;
		if (Use)
		{
			Operation = EOperation::Creating;
			HostStatus = TEXT("OUVERTURE...");
			Sessions->CreateSession(Capacity, Deck::Mode(bTeams), Deck::Maps[Arena]);
		}
	}
	else if (Station == "Radar" && !bHosting)
	{
		if (Option || (Use && Matches.IsEmpty()))
		{
			Matches.Reset();
			Current = 0;
			Operation = EOperation::Searching;
			RadarStatus = TEXT("RECHERCHE...");
			Sessions->FindSessions(1000);
		}
		else if (Matches.IsValidIndex(Current))
		{
			if (Next || Direction) Current = (Current + Matches.Num() + (Direction < 0 ? -1 : 1)) % Matches.Num();
			if (Use)
			{
				Operation = EOperation::Joining;
				RadarStatus = TEXT("CONNEXION...");
				const FOnlineSessionSearchResult Choice = Matches[Current];
				Matches.Reset();
				Sessions->JoinSession(Choice);
			}
		}
	}
	else if (Station == "Launch" && bHosting && Use) Launch();
}

void ACommandDeck::Created(bool Success)
{
	if (Operation != EOperation::Creating) return;
	Operation = EOperation::Idle;
	HostStatus = TEXT("ECHEC   /   REESSAYER");
	if (!Success) return;
	if (!GetGameInstance()->EnableListenServer(true))
	{
		Sessions->DestroySession();
		return;
	}
	bHosting = true;
	HostStatus.Reset();
	GetWorld()->GetAuthGameMode()->GameSession->MaxPlayers = Capacity;
	Publish();
}

void ACommandDeck::Publish()
{
	if (!bHosting || !HasAuthority()) return;
	Sessions->DesiredGameMode = Deck::Mode(bTeams);
	Sessions->DesiredMapName = Deck::Maps[Arena];
	auto Interface = Deck::Online();
	auto* Named = Interface ? Interface->GetNamedSession(NAME_GameSession) : nullptr;
	if (!Named) return;
	auto Settings = Named->SessionSettings;
	const auto Advertise = EOnlineDataAdvertisementType::ViaOnlineServiceAndPing;
	Settings.Set(TEXT("MapName"), Sessions->DesiredMapName, Advertise);
	Settings.Set(TEXT("GameMode"), Sessions->DesiredGameMode, Advertise);
	Settings.Set(TEXT("NumPlayers"), Crew, Advertise);
	Interface->UpdateSession(NAME_GameSession, Settings);
	ForceNetUpdate();
}

void ACommandDeck::Found(const TArray<FOnlineSessionSearchResult>& Results, bool Success)
{
	if (Operation != EOperation::Searching) return;
	Operation = EOperation::Idle;
	RadarStatus = TEXT("AUCUNE PARTIE");
	if (!Success) return;
	FString Map, ModeName;
	for (const auto& Result : Results)
	{
		if (Deck::Read(Result, Map, ModeName)) Matches.Add(Result);
	}
}

void ACommandDeck::Joined(EOnJoinSessionCompleteResult::Type Result)
{
	if (Operation != EOperation::Joining) return;
	FString Address;
	auto Interface = Deck::Online();
	auto* PC = GetGameInstance()->GetFirstLocalPlayerController();
	if (Result == EOnJoinSessionCompleteResult::Success && Interface && PC &&
		Interface->GetResolvedConnectString(NAME_GameSession, Address) && !Address.IsEmpty())
	{
		Operation = EOperation::Travelling;
		PC->ClientTravel(Address, TRAVEL_Absolute);
		return;
	}
	Operation = EOperation::Idle;
	RadarStatus = TEXT("CONNEXION IMPOSSIBLE");
	if (Interface && Interface->GetNamedSession(NAME_GameSession)) Sessions->DestroySession();
}

void ACommandDeck::Leave()
{
	if (!Sessions || Operation != EOperation::Idle || (HasAuthority() && !bHosting)) return;
	Operation = EOperation::Leaving;
	Sessions->DestroySession();
}

void ACommandDeck::DestroyedSession(bool Success)
{
	if (Operation != EOperation::Leaving) return;
	Operation = EOperation::Travelling;
	if (auto* GM = GetWorld()->GetAuthGameMode()) GM->ReturnToMainMenuHost();
	else if (auto* PC = GetGameInstance()->GetFirstLocalPlayerController()) PC->ClientReturnToMainMenuWithTextReason(FText());
}

void ACommandDeck::Launch()
{
	if (!HasAuthority() || !bHosting) return;
	const FString URL = FString::Printf(TEXT("/Game/Maps/%s%s?listen?FillEmptySlotsWithBots=%d?BotDifficulty=%s"),
		Deck::Maps[Arena], Deck::Mode(bTeams), Bots != 0, Bots ? Deck::Difficulty[Bots] : TEXT("Normal"));
	if (GetWorld()->ServerTravel(URL)) Operation = EOperation::Travelling;
}
