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

	// Optional line shown below the name on the selection card.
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

UCLASS()
class BLASTER_API UBlasterSkinSave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	FName SelectedSkin;

	static FName Read();
	static bool Write(FName Id);
};
