// Guillaume Norgol. All rights reserved

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/WorldSubsystem.h"
#include "UpscaleMode.h"
#include "NISLibrary.h"
#include "DLSSLibrary.h"
#include "StreamlineLibraryDLSSG.h"
#include "StreamlineLibraryReflex.h"
#include "SaveGraphicsSetting.generated.h"

UENUM()
enum class EBlasterHairQuality : uint8
{
	Performance,
	Balanced,
	Ultra
};

UENUM()
enum class EBlasterRayLighting : uint8
{
	SurfaceCache,
	Reflections,
	Full
};

UCLASS()
class BLASTER_API USaveGraphicsSetting : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	EBlasterHairQuality HairQuality = EBlasterHairQuality::Balanced;

	// Preserve the original slot and field names for existing players.
	UPROPERTY()
	EUpscaleMode CurrentUpscaleMode = EUpscaleMode::EUM_Default;
	UPROPERTY()
	UNISMode CurrentNISMode = UNISMode::Balanced;
	UPROPERTY()
	float NISSharpness = 0.f;
	UPROPERTY()
	float NISResolution = 75.f;
	UPROPERTY()
	UDLSSMode SuperResolution = UDLSSMode::Quality;
	UPROPERTY()
	int32 ModelPreset = 0;
	UPROPERTY()
	bool bHardwareRayTracing = true;
	// Keep software Lumen for players who previously switched off hardware tracing.
	UPROPERTY()
	bool bScreenSpaceReflections = false;
	UPROPERTY()
	EBlasterRayLighting RayLighting = EBlasterRayLighting::SurfaceCache;
	UPROPERTY()
	bool bRayReconstruction = false;
	UPROPERTY()
	EStreamlineDLSSGMode FrameGeneration = EStreamlineDLSSGMode::Off;
	UPROPERTY()
	EStreamlineReflexMode Reflex = EStreamlineReflexMode::Off;
	UPROPERTY()
	bool bVibrance = false;
	UPROPERTY()
	float VibranceIntensity = 50.f;
	UPROPERTY()
	float VibranceSaturation = 25.f;

	static USaveGraphicsSetting* Load();
	void Save();
	void ApplyUpscaling(UWorld* World) const;
	void ApplyStreamline() const;
	void ApplySliders() const;
	void ApplyRayTracing() const;
	static bool SupportsRayTracing();
	static bool HasLumenLighting();
	static bool HasLumenReflections();
	static bool SupportsHitLighting();
	static bool IsHitLightingAllowed();
	static bool CanReconstruct();
	static bool CanGenerateFrames();
	static bool CanUseVibrance();
	void ValidateModes();
};

/** Restore the player's graphics preferences even when the pause menu is never opened. */
UCLASS()
class UBlasterGraphicsSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	EBlasterHairQuality GetHairQuality() const { return HairQuality; }
	void SetHairQuality(EBlasterHairQuality Quality);

private:
	EBlasterHairQuality HairQuality = EBlasterHairQuality::Balanced;
};
