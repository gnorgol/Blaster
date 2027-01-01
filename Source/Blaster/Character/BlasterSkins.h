#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Components/LODSyncComponent.h"
#include "GameFramework/SaveGame.h"
#include "BlasterSkins.generated.h"

class UGroomAsset;
class UGroomBindingAsset;
class UMaterialInterface;
class USkeletalMesh;
class UTexture2D;
class UAnimInstance;

USTRUCT(BlueprintType)
struct FBlasterSkinMesh
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere)
	TObjectPtr<USkeletalMesh> Mesh;

	UPROPERTY(EditAnywhere)
	TArray<TObjectPtr<UMaterialInterface>> Materials;
};

USTRUCT(BlueprintType)
struct FBlasterSkinGroom
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere)
	TObjectPtr<UGroomAsset> Groom;

	UPROPERTY(EditAnywhere)
	TObjectPtr<UGroomBindingAsset> Binding;

	UPROPERTY(EditAnywhere)
	TArray<TObjectPtr<UMaterialInterface>> Materials;
};

USTRUCT(BlueprintType)
struct FBlasterSkin
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere)
	FName SkinId;

	UPROPERTY(EditAnywhere)
	FText DisplayName;

	// Retained for existing catalog entries. The selector only displays the name.
	UPROPERTY(EditAnywhere)
	FText Catchphrase;

	UPROPERTY(EditAnywhere)
	TObjectPtr<UTexture2D> Portrait;

	UPROPERTY(EditAnywhere)
	TSubclassOf<UAnimInstance> FaceAnimClass;

	UPROPERTY(EditAnywhere)
	int32 LODCount = 8;

	UPROPERTY(EditAnywhere)
	TMap<FName, FLODMappingData> LODMapping;

	UPROPERTY(EditAnywhere)
	FLinearColor Accent = FLinearColor::White;

	// Keys are the names of the MetaHuman components on the playable Blueprint.
	UPROPERTY(EditAnywhere)
	TMap<FName, FBlasterSkinMesh> Meshes;

	UPROPERTY(EditAnywhere)
	TMap<FName, FBlasterSkinGroom> Grooms;
};

UCLASS()
class BLASTER_API UBlasterSkinCatalog : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere)
	TArray<FBlasterSkin> Skins;

	static UBlasterSkinCatalog* LoadCatalog();
	int32 FindIndex(FName Id) const;
	FName ChooseBotSkin(UWorld* World) const;
};

// Zero always means the original catalog appearance. Only indices cross the network.
USTRUCT()
struct BLASTER_API FBlasterStyle
{
	GENERATED_BODY()

	UPROPERTY()
	uint8 Top = 0;
	UPROPERTY()
	uint8 Bottom = 0;
	UPROPERTY()
	uint8 Shoes = 0;
	UPROPERTY()
	uint8 Hair = 0;
	UPROPERTY()
	uint8 Eyes = 0;
	UPROPERTY()
	uint8 Shave = 0;
	UPROPERTY()
	uint8 Glasses = 0;

	// Kept for migration of old local saves. Never accepted as a network selection.
	UPROPERTY(NotReplicated)
	uint8 Outfit = 0;
	UPROPERTY()
	uint8 Shirt = 0;
	UPROPERTY()
	uint8 Pants = 0;
	UPROPERTY()
	uint8 Footwear = 0;
	UPROPERTY()
	uint8 Hat = 0;
	UPROPERTY()
	uint8 HatColor = 0;
	UPROPERTY()
	uint8 Haircut = 0;

	static constexpr uint8 LastHaircut = 20;
	static constexpr uint8 LastPiece = 8;
	using FField = uint8 FBlasterStyle::*;
	static uint8 DefaultTop(FName Id);
	float HairRootScale(FName Id) const;
	static bool UsesStreetWardrobe(FName Id);
	static bool Available(FName Id, FField Field, uint8 Choice);
	uint8 Selected(FName Id, FField Field) const;
	bool Fits(FName Id) const;
	void ShuffleOutfit(FName Id);
	void Migrate(FName Id);

	bool IsValid() const;
	static FLinearColor Fabric(uint8 Index);
};

UCLASS()
class BLASTER_API UBlasterSkinSave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	FName SelectedSkin;

	static FName Read();
	static FBlasterStyle ReadStyle(FName Id);
	static bool Write(FName Id, const FBlasterStyle& Style);

private:
	UPROPERTY()
	TMap<FName, FBlasterStyle> Styles;
	static UBlasterSkinSave* LoadProfile();
};
