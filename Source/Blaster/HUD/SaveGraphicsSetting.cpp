// Guillaume Norgol. All rights reserved

#include "SaveGraphicsSetting.h"
#include "Blaster/Character/BlasterCharacter.h"
#include "EngineUtils.h"
#include "Engine/GameViewportClient.h"
#include "Engine/EngineTypes.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "RenderUtils.h"
#include "StreamlineLibraryDeepDVC.h"
#if WITH_EDITOR && PLATFORM_WINDOWS
#include "StreamlineRHI.h"
#endif

namespace
{
	FString GraphicsSlot()
	{
#if WITH_DEV_AUTOMATION_TESTS
		if (FParse::Param(FCommandLine::Get(), TEXT("BlasterTestProfile"))) return TEXT("BlasterGraphicsAutomation");
#endif
		return TEXT("BlasterGraphicsSetting");
	}

	void SetRenderMode(const TCHAR* Name, int32 Value)
	{
		IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name);
		if (Var && Var->GetInt() != Value) Var->SetWithCurrentPriority(Value);
	}

	bool IsGraphicsFlagEnabled(const TCHAR* Name)
	{
		const IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name);
		return Var && Var->GetBool();
	}

	template<typename T>
	void SetGraphicsValue(const TCHAR* Name, T Value)
	{
		if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Var->SetWithCurrentPriority(Value);
		}
	}
}

void UBlasterGraphicsSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (InWorld.IsNetMode(NM_DedicatedServer) || !InWorld.GetGameViewport()) return;
	if (!UGameplayStatics::DoesSaveGameExist(GraphicsSlot(), 0))
	{
		SetHairQuality(EBlasterHairQuality::Balanced);
		GetDefault<USaveGraphicsSetting>()->ApplyRayTracing();
		// Console variables can survive a previous PIE run in the same editor process.
		if (!USaveGraphicsSetting::CanGenerateFrames() && UStreamlineLibraryDLSSG::IsDLSSGSupported())
		{
			UStreamlineLibraryDLSSG::SetDLSSGMode(EStreamlineDLSSGMode::Off);
		}
		return;
	}

	USaveGraphicsSetting* Settings = USaveGraphicsSetting::Load();
	SetHairQuality(Settings->HairQuality);
	Settings->ApplyUpscaling(&InWorld);
	Settings->ApplyStreamline();
}

void UBlasterGraphicsSubsystem::SetHairQuality(EBlasterHairQuality Quality)
{
	// Reapply after a global scalability change, even if the hair preset is unchanged.
	SetRenderMode(TEXT("r.HairStrands.Visibility.MSAA.SamplePerPixel"),
		Quality == EBlasterHairQuality::Ultra ? 8 : Quality == EBlasterHairQuality::Performance ? 2 : 4);
	if (HairQuality == Quality) return;
	HairQuality = Quality;
	// Cosmetic only. Each client chooses its own detail for all visible players and bots.
	for (TActorIterator<ABlasterCharacter> It(GetWorld()); It; ++It)
	{
		It->RefreshHairQuality();
	}
}

USaveGraphicsSetting* USaveGraphicsSetting::Load()
{
	auto* Settings = Cast<USaveGraphicsSetting>(UGameplayStatics::LoadGameFromSlot(GraphicsSlot(), 0));
	if (!Settings)
	{
		Settings = NewObject<USaveGraphicsSetting>();
		if (UStreamlineLibraryDLSSG::IsDLSSGSupported()) Settings->FrameGeneration = UStreamlineLibraryDLSSG::GetDLSSGMode();
		if (UStreamlineLibraryReflex::IsReflexSupported()) Settings->Reflex = UStreamlineLibraryReflex::GetReflexMode();
	}
	Settings->ValidateModes();
	return Settings;
}

void USaveGraphicsSetting::Save()
{
	if (!UGameplayStatics::SaveGameToSlot(this, GraphicsSlot(), 0))
	{
		UE_LOG(LogTemp, Warning, TEXT("Failed to save Blaster graphics preferences"));
	}
}

bool USaveGraphicsSetting::SupportsRayTracing()
{
	return IsRayTracingAllowed() && IsGraphicsFlagEnabled(TEXT("r.Lumen.HardwareRayTracing"));
}

bool USaveGraphicsSetting::HasLumenLighting()
{
	return IsGraphicsFlagEnabled(TEXT("r.Lumen.DiffuseIndirect.Allow")) || HasLumenReflections();
}

bool USaveGraphicsSetting::HasLumenReflections()
{
	return IsGraphicsFlagEnabled(TEXT("r.Lumen.Reflections.Allow"));
}

bool USaveGraphicsSetting::SupportsHitLighting()
{
	return CanUseRayTracingShaders(GMaxRHIShaderPlatform);
}

bool USaveGraphicsSetting::IsHitLightingAllowed()
{
	return IsGraphicsFlagEnabled(TEXT("r.Lumen.HardwareRayTracing.HitLighting.Allowed"));
}

void USaveGraphicsSetting::ApplyRayTracing() const
{
	if (!SupportsRayTracing()) return;

	// Leave the project shader setting r.RayTracing intact. Only switch the runtime flag.
	const bool bEnable = bHardwareRayTracing && HasLumenLighting();
	if (bEnable != IsRayTracingEnabled())
	{
		if (!bEnable && CanReconstruct() && UDLSSLibrary::IsDLSSRREnabled()) UDLSSLibrary::EnableDLSSRR(false);
		SetGraphicsValue(TEXT("r.RayTracing.Enable"), bEnable ? 1 : 0);
	}

	// Lumen uses 2 for reflections alone and 1 for both GI and reflections.
	int32 Mode = 0;
	if (bEnable && SupportsHitLighting() && IsHitLightingAllowed())
	{
		if (RayLighting == EBlasterRayLighting::Reflections) Mode = 2;
		else if (RayLighting == EBlasterRayLighting::Full) Mode = 1;
	}
	SetRenderMode(TEXT("r.Lumen.HardwareRayTracing.LightingMode"), Mode);

	// Screen-space reflections leave global illumination under the normal scalability settings.
	const bool bSSR = !bHardwareRayTracing && bScreenSpaceReflections;
	SetRenderMode(TEXT("r.ReflectionMethod"), bSSR ? EReflectionMethod::ScreenSpace : EReflectionMethod::Lumen);
	// In the detailed modes, shade the actual hit even when the object is also visible onscreen.
	SetRenderMode(TEXT("r.Lumen.Reflections.ScreenTraces"), Mode == 0 ? 1 : 0);
}

bool USaveGraphicsSetting::CanReconstruct()
{
	return IsRayTracingEnabled() && UDLSSLibrary::IsDLSSRRSupported();
}

bool USaveGraphicsSetting::CanGenerateFrames()
{
	// Unreal skips the Reflex tick-rate handler when stepping at a fixed delta.
	if (FApp::IsBenchmarking() || FApp::UseFixedTimeStep()) return false;

#if WITH_EDITOR && PLATFORM_WINDOWS
	// Streamline knows whether this play session has a compatible swap chain.
	if (const FStreamlineRHI* RHI = GetPlatformStreamlineRHI(); RHI && RHI->IsUnsupportedPIEActive())
	{
		return false;
	}
#endif
	return UStreamlineLibraryDLSSG::IsDLSSGSupported() && UStreamlineLibraryReflex::IsReflexSupported();
}

bool USaveGraphicsSetting::CanUseVibrance()
{
	const IConsoleVariable* Load = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Streamline.Load.DeepDVC"));
	return Load && Load->GetBool() && UStreamlineLibraryDeepDVC::IsDeepDVCSupported();
}

void USaveGraphicsSetting::ValidateModes()
{
	if (HairQuality > EBlasterHairQuality::Ultra) HairQuality = EBlasterHairQuality::Balanced;
	// A save can move between GPUs, drivers or rendering backends.
	if ((CurrentUpscaleMode == EUpscaleMode::EUM_DLSS && !UDLSSLibrary::IsDLSSSupported()) ||
		(CurrentUpscaleMode == EUpscaleMode::EUM_ImageScaling && !UNISLibrary::IsNISSupported()) ||
		CurrentUpscaleMode >= EUpscaleMode::EUM_Max)
	{
		CurrentUpscaleMode = EUpscaleMode::EUM_Default;
	}
	if (SuperResolution != UDLSSMode::Auto && (SuperResolution == UDLSSMode::Off || !UDLSSLibrary::IsDLSSModeSupported(SuperResolution)))
	{
		SuperResolution = UDLSSMode::Quality;
	}
	if (CurrentNISMode == UNISMode::Off || !UNISLibrary::GetSupportedNISModes().Contains(CurrentNISMode))
	{
		CurrentNISMode = UNISMode::Balanced;
	}
	if (ModelPreset < 11 || ModelPreset > 13) ModelPreset = 0;
	if (RayLighting > EBlasterRayLighting::Full) RayLighting = EBlasterRayLighting::SurfaceCache;
	if (!UStreamlineLibraryDLSSG::GetSupportedDLSSGModes().Contains(FrameGeneration)) FrameGeneration = EStreamlineDLSSGMode::Off;
	if (!UStreamlineLibraryReflex::GetSupportedReflexModes().Contains(Reflex)) Reflex = EStreamlineReflexMode::Off;
	if (CanGenerateFrames() && FrameGeneration != EStreamlineDLSSGMode::Off && Reflex == EStreamlineReflexMode::Off)
	{
		Reflex = EStreamlineReflexMode::Enabled;
	}
	NISResolution = FMath::Clamp(NISResolution, 50.f, 100.f);
	NISSharpness = FMath::Clamp(NISSharpness, 0.f, 100.f);
	VibranceIntensity = FMath::Clamp(VibranceIntensity, 0.f, 100.f);
	VibranceSaturation = FMath::Clamp(VibranceSaturation, 0.f, 100.f);
}

void USaveGraphicsSetting::ApplyUpscaling(UWorld* World) const
{
	ApplyRayTracing();
	const bool bDLSS = CurrentUpscaleMode == EUpscaleMode::EUM_DLSS;
	const bool bNIS = CurrentUpscaleMode == EUpscaleMode::EUM_ImageScaling;
	if (UNISLibrary::IsNISSupported())
	{
		// The NIS plugin overrides temporal AA and mip bias but does not restore them on Off.
		static TMap<FString, FString> BeforeNIS;
		if (bNIS && BeforeNIS.IsEmpty())
		{
			for (const TCHAR* Name : {TEXT("r.TemporalAA.Upscaler"), TEXT("r.TemporalAA.Upsampling"), TEXT("r.MipMapLODBias")})
			{
				if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name)) BeforeNIS.Add(Name, Var->GetString());
			}
		}
		UNISLibrary::SetNISMode(UNISMode::Off);
		if (!bNIS)
		{
			for (const auto& Pair : BeforeNIS) SetGraphicsValue(*Pair.Key, *Pair.Value);
			BeforeNIS.Reset();
		}
		UNISLibrary::SetNISSharpness(0.f);
	}
	if (UDLSSLibrary::IsDLSSSupported())
	{
		if (CanReconstruct() && UDLSSLibrary::IsDLSSRREnabled() && (!bDLSS || !bRayReconstruction)) UDLSSLibrary::EnableDLSSRR(false);
		SetGraphicsValue(TEXT("r.NGX.DLSS.Preset"), bDLSS ? ModelPreset : 0);
		UDLSSLibrary::EnableDLSS(bDLSS);
	}
	if (bNIS)
	{
		// NIS owns the screen percentage for the selected quality level.
		if (CurrentNISMode == UNISMode::Custom) UNISLibrary::SetNISCustomScreenPercentage(NISResolution);
		UNISLibrary::SetNISMode(CurrentNISMode);
		UNISLibrary::SetNISSharpness(NISSharpness / 100.f);
		return;
	}

	float Percentage = 100.f;
	if (bDLSS)
	{
		FVector2D Size = FVector2D::ZeroVector;
		if (World && World->GetGameViewport()) World->GetGameViewport()->GetViewportSize(Size);
		bool bSupported = false, bFixed = false;
		float Min = 0.f, Max = 0.f, Sharpness = 0.f;
		UDLSSLibrary::GetDLSSModeInformation(SuperResolution, Size, bSupported, Percentage, bFixed, Min, Max, Sharpness);
		// Auto may return no recommendation for a small viewport. Use native DLAA there.
		if (Percentage <= 0.f) Percentage = 100.f;
		if (bRayReconstruction && CanReconstruct()) UDLSSLibrary::EnableDLSSRR(true);
	}
	SetGraphicsValue(TEXT("r.ScreenPercentage"), Percentage);
}

void USaveGraphicsSetting::ApplyStreamline() const
{
	// Do not replace the saved standalone mode when using the embedded PIE viewport.
	const EStreamlineDLSSGMode ActiveMode = CanGenerateFrames() ? FrameGeneration : EStreamlineDLSSGMode::Off;
	const bool bFG = UStreamlineLibraryDLSSG::IsDLSSGSupported();
	if (bFG && ActiveMode == EStreamlineDLSSGMode::Off) UStreamlineLibraryDLSSG::SetDLSSGMode(ActiveMode);
	if (UStreamlineLibraryReflex::IsReflexSupported()) UStreamlineLibraryReflex::SetReflexMode(Reflex);
	if (bFG && ActiveMode != EStreamlineDLSSGMode::Off) UStreamlineLibraryDLSSG::SetDLSSGMode(ActiveMode);
	if (CanUseVibrance())
	{
		UStreamlineLibraryDeepDVC::SetDeepDVCMode(bVibrance ? EStreamlineDeepDVCMode::On : EStreamlineDeepDVCMode::Off);
	}
	ApplySliders();
}

void USaveGraphicsSetting::ApplySliders() const
{
	if (CurrentUpscaleMode == EUpscaleMode::EUM_ImageScaling)
	{
		if (CurrentNISMode == UNISMode::Custom) UNISLibrary::SetNISCustomScreenPercentage(NISResolution);
		UNISLibrary::SetNISSharpness(NISSharpness / 100.f);
	}
	if (bVibrance && CanUseVibrance())
	{
		UStreamlineLibraryDeepDVC::SetDeepDVCIntensity(VibranceIntensity / 100.f);
		UStreamlineLibraryDeepDVC::SetDeepDVCSaturationBoost(VibranceSaturation / 100.f);
	}
}
