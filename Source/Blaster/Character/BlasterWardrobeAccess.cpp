#include "BlasterCharacter.h"

#include "GameFramework/PlayerState.h"
#include "OnlineSubsystem.h"
#include "TimerManager.h"
#if PLATFORM_WINDOWS
THIRD_PARTY_INCLUDES_START
#include "steam/steam_api.h"
#include "steam/steam_gameserver.h"
THIRD_PARTY_INCLUDES_END
#endif

int32 ABlasterCharacter::WardrobeDlcAppId()
{
	int32 App = 0;
	GConfig->GetInt(TEXT("Blaster.Wardrobe"), TEXT("SteamDlcAppId"), App, GGameIni);
	return App;
}

void ABlasterCharacter::OpenWardrobeStore()
{
	const int32 App = WardrobeDlcAppId();
	if (App <= 0) return;
#if PLATFORM_WINDOWS
	const auto* OSS = IOnlineSubsystem::Get();
	if (OSS && OSS->GetSubsystemName() == TEXT("STEAM") && SteamUtils() &&
		SteamUtils()->IsOverlayEnabled() && SteamFriends())
	{
		SteamFriends()->ActivateGameOverlayToStore(App, k_EOverlayToStoreFlag_None);
		return;
	}
#endif
	const FString URL = FString::Printf(TEXT("https://store.steampowered.com/app/%d/"), App);
	FPlatformProcess::LaunchURL(*URL, nullptr, nullptr);
}

namespace
{
	enum class EAccess { Locked, Pending, Owned };

	EAccess CheckWardrobe(const ABlasterCharacter& Player)
	{
		const int32 App = ABlasterCharacter::WardrobeDlcAppId();
#if WITH_EDITOR
		if (FParse::Param(FCommandLine::Get(), TEXT("NoWardrobeDLC"))) return EAccess::Locked;
		if (App == 0) return EAccess::Owned;
#endif
#if PLATFORM_WINDOWS
		if (App <= 0) return EAccess::Locked;
		const auto* OSS = IOnlineSubsystem::Get();
		if (!OSS || OSS->GetSubsystemName() != TEXT("STEAM") || OSS->GetAppId() == FString::FromInt(App))
			return EAccess::Locked;
		if (Player.IsLocallyControlled())
		{
			auto* Apps = SteamApps();
			return Apps && Apps->BIsDlcInstalled(App) ? EAccess::Owned : EAccess::Locked;
		}

		// SteamAuth starts the peer session. Never trust a client-supplied DLC flag.
		if (!Player.HasAuthority()) return EAccess::Locked;
		const auto* State = Player.GetPlayerState();
		if (!State || !State->GetUniqueId().IsValid()) return EAccess::Pending;
		const auto& Id = State->GetUniqueId();
		if (Id->GetType() != TEXT("STEAM")) return EAccess::Locked;
		const CSteamID Remote(FCString::Strtoui64(*Id->ToString(), nullptr, 10));
		if (!Remote.IsValid()) return EAccess::Locked;
		auto Result = k_EUserHasLicenseResultNoAuth;
		if (Player.GetNetMode() == NM_DedicatedServer)
		{
			if (auto* Server = SteamGameServer()) Result = Server->UserHasLicenseForApp(Remote, App);
		}
		else if (auto* Host = SteamUser()) Result = Host->UserHasLicenseForApp(Remote, App);
		if (Result == k_EUserHasLicenseResultHasLicense) return EAccess::Owned;
		if (Result == k_EUserHasLicenseResultNoAuth) return EAccess::Pending;
#endif
		return EAccess::Locked;
	}
}

bool ABlasterCharacter::CanCustomize() const
{
	return CheckWardrobe(*this) == EAccess::Owned;
}

void ABlasterCharacter::ServerSelectSkin_Implementation(FName Id, FBlasterStyle Style)
{
	if (!IsPlayerControlled() || !Style.Fits(Id)) return;
	if (!SkinCatalog) SkinCatalog = UBlasterSkinCatalog::LoadCatalog();
	if (!SkinCatalog || SkinCatalog->FindIndex(Id) == INDEX_NONE) return;
	GetWorldTimerManager().ClearTimer(SkinAuthTimer);
	ApplyAuthorizedStyle(Id, Style, 16);
}

void ABlasterCharacter::ApplyAuthorizedStyle(FName Id, FBlasterStyle Style, int32 Retries)
{
	if (!IsPlayerControlled()) return;
	const auto Access = CheckWardrobe(*this);
	if (Access == EAccess::Pending && Retries > 0)
	{
		if (Retries == 16) SetSkin(Id, {});
		const TWeakObjectPtr<AController> OwnerAtRequest = GetController();
		GetWorldTimerManager().SetTimer(SkinAuthTimer, FTimerDelegate::CreateWeakLambda(this,
			[this, Id, Style, Retries, OwnerAtRequest]()
			{
				if (OwnerAtRequest.Get() == GetController()) ApplyAuthorizedStyle(Id, Style, Retries - 1);
			}), .5f, false);
		return;
	}
	SetSkin(Id, Access == EAccess::Owned ? Style : FBlasterStyle{});
}
