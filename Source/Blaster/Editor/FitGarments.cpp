// Editor-only tool. Run Blaster.FitGarments from a clean editor commandlet.
// Sources stay intact. Each output uses the recipient's reference pose and weights.
#if WITH_EDITOR
#include "Blaster/Character/BlasterSkins.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetCompilingManager.h"
#include "Engine/SkeletalMesh.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "Rendering/SkeletalMeshModel.h"
#include "Rendering/SkeletalMeshLODModel.h"
#include "SkeletalMeshAttributes.h"
#include "UObject/SavePackage.h"

namespace BlasterFit
{
enum EPart : int32 { Upper, Lower, Foot };
struct FSource
{
	USkeletalMesh* Mesh;
	TArray<TObjectPtr<UMaterialInterface>> Materials;
	int32 FirstLOD;
};
FSource FromSkin(const FBlasterSkin& Skin, FName Name)
{
	const auto Part = Skin.Meshes.FindRef(Name);
	return {Part.Mesh, Part.Materials, Name == TEXT("Torso") && !Skin.Meshes.FindRef(TEXT("Legs")).Mesh ? 1 : 0};
}
FSource Fitted(FString Code, bool Body)
{
	const FString Root = TEXT("/Game/Characters/Skins/Studio/Wardrobe/") + Code;
	const FString Path = Body ? Root / TEXT("Body") / (TEXT("SKM_") + Code + TEXT("_BodyMesh")) :
		Root / TEXT("Clothing") / (Code + TEXT("_Outfits"));
	return {LoadObject<USkeletalMesh>(nullptr,*Path), {}, Body ? 0 : 1};
}
EPart Category(const FString& Name)
{
	if (Name.Contains(TEXT("Shoe")) || Name.Contains(TEXT("Boot")) || Name.Contains(TEXT("Slipper"))) return Foot;
	if (Name.Contains(TEXT("Pant")) || Name.Contains(TEXT("Short"))) return Lower;
	return Upper;
}
void Inspect(const FSource& Src)
{
	if (!Src.Mesh) return;
	auto& LODs = Src.Mesh->GetImportedModel()->LODModels;
	auto& Rig = Src.Mesh->GetRefSkeleton();
	const auto Pos = [&Rig](FName Name) {
		const int32 Index = Rig.FindBoneIndex(Name);
		return Index == INDEX_NONE ? FVector::ZeroVector : Rig.GetBoneAbsoluteTransform(Index).GetTranslation();
	};
	UE_LOG(LogTemp, Display, TEXT("TAILOR %s lods %d hand %s calf %s"), *Src.Mesh->GetName(), LODs.Num(), *Pos(TEXT("hand_l")).ToCompactString(), *Pos(TEXT("calf_l")).ToCompactString());
	for (const auto& S : LODs[FMath::Min(Src.FirstLOD,LODs.Num()-1)].Sections)
	{
		FBox3f Box(ForceInit);
		TSet<int32> Bands;
		for (auto& V : S.SoftVertices)
		{
			Box += V.Position;
			Bands.Add(FMath::FloorToInt(V.Position.Z / 5));
		}
		FString Ranges;
		for (int32 I=0; I<34; ++I) Ranges += Bands.Contains(I) ? TEXT("+") : TEXT(".");
		UE_LOG(LogTemp, Display, TEXT("TAILOR   %s %d z %.2f-%.2f %s"), *Src.Mesh->GetMaterials()[S.MaterialIndex].MaterialSlotName.ToString(), S.SoftVertices.Num(), Box.Min.Z, Box.Max.Z,*Ranges);
	}
}
// Only write the skin exposed by the selected sleeve, hem or shoe. The original
// body remains the animation driver and supplies the skin material at runtime.
struct FPiece
{
	USkeletalMesh* Output;
	const FReferenceSkeleton& Rig;
	EPart Part;
	int32 Style;
	FMeshDescription Desc;
	FSkeletalMeshAttributes Attr{Desc};
	TMap<FName,FPolygonGroupID> Groups;
	float NeckHeight = 146.f;

	void Begin()
	{
		Attr.Register();
		const int32 Neck = Rig.FindBoneIndex(TEXT("neck_01"));
		if (Neck != INDEX_NONE) NeckHeight = float(Rig.GetBoneAbsoluteTransform(Neck).GetTranslation().Z);
		Attr.GetVertexInstanceUVs().SetNumChannels(2);
		for (int32 I=0; I<Rig.GetRawBoneNum(); ++I)
		{
			const auto Bone = Attr.CreateBone();
			Attr.GetBoneNames()[Bone] = Rig.GetBoneName(I);
			Attr.GetBoneParentIndices()[Bone] = Rig.GetParentIndex(I);
			Attr.GetBonePoses()[Bone] = Rig.GetRefBonePose()[I];
		}
	}
	FPolygonGroupID Group(FName Slot, UMaterialInterface* Material)
	{
		if (auto* Existing = Groups.Find(Slot)) return *Existing;
		if (!Output->GetMaterials().ContainsByPredicate([Slot](const auto& M){return M.MaterialSlotName == Slot;}))
			Output->GetMaterials().Emplace(Material, true, false, Slot, Slot);
		const auto Id = Desc.CreatePolygonGroup();
		Groups.Add(Slot,Id);
		Attr.GetPolygonGroupMaterialSlotNames()[Id] = Slot;
		return Id;
	}

	// MetroF has a split collar vertex at the origin, weighted to foot_r.
	// Rejoin its five triangles at the centre of their ring. Use a neighbour's
	// spine weights for all copies, preserving the original UV seams.
	static TOptional<FSoftSkinVertex> RepairCollar(const FSkeletalMeshLODModel& Model, const FSkelMeshSection& Section)
	{
		FVector3f Sum = FVector3f::ZeroVector;
		int32 Count = 0;
		const FSoftSkinVertex* Neighbour = nullptr;
		for (uint32 I=0; I<Section.NumTriangles; ++I)
		{
			const auto* Indices = &Model.IndexBuffer[Section.BaseIndex + 3*I];
			auto Vertex = [&](int32 N) -> const FSoftSkinVertex& {
				return Section.SoftVertices[Indices[N] - Section.BaseVertexIndex];
			};
			for (int32 N=0; N<3; ++N)
			{
				if (!Vertex(N).Position.IsZero()) continue;
				const auto& A = Vertex((N+1)%3);
				const auto& B = Vertex((N+2)%3);
				Sum += A.Position + B.Position;
				Count += 2;
				Neighbour = &A;
			}
		}
		if (!Neighbour) return {};
		auto Repair = *Neighbour;
		Repair.Position = Sum / float(Count);
		return Repair;
	}

	void Append(const FSource& Src, int32 Level, bool bSkin, bool bCombined, bool bAnkle = false)
	{
		const auto& Base = Src.Mesh->GetRefSkeleton();
		auto& Models = Src.Mesh->GetImportedModel()->LODModels;
		const auto& Model = Models[FMath::Min(Src.FirstLOD + Level, Models.Num()-1)];
		TArray<int32> Map;
		TArray<FVector3f> Offsets;
		for (int32 I=0; I<Base.GetRawBoneNum(); ++I)
		{
			const int32 Dst = Rig.FindBoneIndex(Base.GetBoneName(I));
			if (Dst == INDEX_NONE)
			{
				int32 Parent = Base.GetParentIndex(I);
				Map.Add(Parent >= 0 ? Map[Parent] : 0);
				const FVector3f Offset = Parent >= 0 ? Offsets[Parent] : FVector3f::ZeroVector;
				Offsets.Add(Offset);
				continue;
			}
			Map.Add(Dst);
			Offsets.Add(FVector3f(Rig.GetBoneAbsoluteTransform(Dst).GetTranslation() - Base.GetBoneAbsoluteTransform(I).GetTranslation()));
		}
		for (const auto& Section : Model.Sections)
		{
			const int32 Mat = Section.MaterialIndex;
			auto& Slot = Src.Mesh->GetMaterials()[Mat];
			const FName Name = bSkin ? FName("ExposedSkin") : Slot.MaterialSlotName;
			if (!bSkin && bCombined && Category(Name.ToString()) != Part) continue;
			auto* Material = Src.Materials.IsValidIndex(Mat) && Src.Materials[Mat] ?
				Src.Materials[Mat].Get() : Slot.MaterialInterface.Get();
			TOptional<FSoftSkinVertex> Collar;
			if (Name == TEXT("MI_Street_Wear_Bomber_Jacket") && Src.Mesh->GetFName() == TEXT("MetroF_Outfits"))
				Collar = RepairCollar(Model, Section);
			TMap<int32,FVertexID> Points;
			for (uint32 Tri=0; Tri<Section.NumTriangles; ++Tri)
			{
				const auto* Indices = &Model.IndexBuffer[Section.BaseIndex+Tri*3];
				auto Get = [&](int32 N) -> const FSoftSkinVertex& { return Section.SoftVertices[Indices[N]-Section.BaseVertexIndex]; };
				const FVector3f Center = (Get(0).Position+Get(1).Position+Get(2).Position)/3.f;
				if (bSkin && !KeepSkin(Center,bAnkle)) continue;
				FVertexInstanceID Corners[3];
				for (int32 N=0; N<3; ++N)
				{
					const FSoftSkinVertex& V = Get(N);
					auto& Point = Points.FindOrAdd(Indices[N],FVertexID::Invalid);
					if (Point == FVertexID::Invalid)
					{
						Point = Desc.CreateVertex();
						const auto& Skinning = Collar.IsSet() && V.Position.IsZero() ? Collar.GetValue() : V;
						FVector3f Pos = Skinning.Position;
						TArray<UE::AnimationCore::FBoneWeight,TInlineAllocator<MAX_TOTAL_INFLUENCES>> Weights;
						for (int32 J=0; J<MAX_TOTAL_INFLUENCES && Skinning.InfluenceWeights[J]; ++J)
						{
							const int32 Bone = Section.BoneMap[Skinning.InfluenceBones[J]];
							Weights.Emplace(Map[Bone],Skinning.InfluenceWeights[J]);
							Pos += Offsets[Bone]*(Skinning.InfluenceWeights[J]/65535.f);
						}
						Attr.GetVertexPositions()[Point] = Shape(Pos,bSkin);
						Attr.GetVertexSkinWeights().Set(Point,Weights);
					}
					const FVertexInstanceID VI = Corners[N] = Desc.CreateVertexInstance(Point);
					Attr.GetVertexInstanceNormals()[VI] = FVector3f(V.TangentZ);
					Attr.GetVertexInstanceTangents()[VI] = V.TangentX;
					Attr.GetVertexInstanceBinormalSigns()[VI] = V.TangentZ.W;
					Attr.GetVertexInstanceColors()[VI] = FVector4f(V.Color.ReinterpretAsLinear());
					for (int32 UV=0; UV<2; ++UV) Attr.GetVertexInstanceUVs().Set(VI,UV,V.UVs[UV < int32(Model.NumTexCoords) ? UV : 0]);
				}
				Desc.CreateTriangle(Group(Name,Material),Corners);
			}
		}
	}
	bool KeepSkin(FVector3f P, bool bAnkle) const
	{
		if (Part == Upper) return P.Z >= 80.f;
		if (Part == Lower) return P.Z < 80.f && P.Z >= 22.f;
		if (bAnkle)
		{
			// Share the short's shin ring with every shoe. High tops cover more ankle.
			const float Cuff = Style==8 ? 14.f : Style==3 || Style==6 || Style==7 ? 11.5f : 7.f;
			return P.Z < 22.f && P.Z >= Cuff;
		}
		return Style==8 ? P.Z < 16.f : Style==2 ? P.Z < 10.f : false;
	}
	FVector3f Shape(FVector3f P, bool bSkin) const
	{
		// Blend the ankle into a high shoe below the visible shin.
		if (bSkin && Part == Foot && (Style == 3 || Style == 6 || Style == 7))
		{
			const float Tuck = .26f * FMath::Clamp((19.f-P.Z)/6.f,0.f,1.f);
			P.X = FMath::Lerp(P.X,FMath::Sign(P.X)*13.4f,Tuck);
			P.Y *= 1.f-Tuck;
		}
		if (!bSkin && Part == Lower)
		{
			// Taper long trousers over the ankle. A wide hem otherwise intersects
			// the tongues of the high tops when the foot bends.
			if (Style==7 || Style==8)
			{
				const float Tuck = .17f*(1.f-FMath::SmoothStep(12.f,25.f,P.Z));
				P.X = FMath::Lerp(P.X,FMath::Sign(P.X)*13.4f,Tuck);
				P.Y *= 1.f-Tuck;
				// Keep the lowest edge above the shoe tongue and below the
				// shin ring shared by the separate footwear meshes.
				P.Z += FMath::Max(0.f,22.f-P.Z)*.68f;
			}
			const float Waist = FMath::Clamp((P.Z-87.f)/13.f,0.f,1.f);
			P.X *= 1.f - .055f*Waist;
			P.Y *= 1.f - .07f*Waist;
		}
		if (!bSkin && Part == Upper && (Style==2 || Style==5) && FMath::Abs(P.X)>30.f)
		{
			// A small overlap keeps the wrist covered as the hand rotates.
			P.Z -= 1.4f*(1.f-FMath::SmoothStep(100.f,115.f,P.Z));
		}
		if (!bSkin && Part == Upper && FMath::Abs(P.X)<23.f)
		{
			// Allow clearance over waistbands and around the base of the neck.
			// A MetaHuman face continues down over the sternum. Ease the cloth
			// around it without moving the neck seam, sleeve ends or shoulders.
			const float Chest = FMath::SmoothStep(NeckHeight-33.f,NeckHeight-17.f,P.Z)
				* (1.f-FMath::SmoothStep(NeckHeight-10.f,NeckHeight+1.f,P.Z))
				* (1.f-FMath::SmoothStep(11.f,22.f,FMath::Abs(P.X)));
			P.Y *= 1.f + .22f*Chest;
			const float Ease = FMath::Clamp((112.f-P.Z)/14.f,0.f,1.f);
			P.X *= 1.f + .055f*Ease;
			P.Y *= 1.f + .075f*Ease;
			if (Style==8) P.Z -= 3.f*Ease;
			if (Style==5)
			{
				const float Collar = FMath::SmoothStep(NeckHeight-17.f,NeckHeight-5.f,P.Z)
					* (1.f-FMath::SmoothStep(11.f,22.f,FMath::Abs(P.X)));
				P.Z += 3.8f*Collar;
				P.Y *= 1.f+.13f*Collar;
			}
		}
		return P;
	}
};
bool Make(const FBlasterSkin& Target, EPart Part, int32 Style, const FSource& Garment, const FSource& Skin, const FSource& Ankle, bool bCombined)
{
	if (!Garment.Mesh || !Skin.Mesh || !Ankle.Mesh) return false;
	auto* Body = Target.Meshes.FindChecked(TEXT("Body")).Mesh.Get();
	const FString Id = Target.SkinId.ToString();
	const FString Name = FString::Printf(TEXT("SK_%s_%d_%d"),*Id,int32(Part),Style);
	const FString Path = TEXT("/Game/Characters/Skins/Studio/Pieces/") + Id / Name;
	UPackage* Package = CreatePackage(*Path);
	Package->FullyLoad();
	auto* Mesh = NewObject<USkeletalMesh>(Package,*Name,RF_Public|RF_Standalone);
	Mesh->SetSkeleton(Body->GetSkeleton());
	Mesh->SetRefSkeleton(Body->GetRefSkeleton());
	Mesh->CalculateInvRefMatrices();
	for (int32 Level=0; Level<3; ++Level)
	{
		FPiece Piece{Mesh,Body->GetRefSkeleton(),Part,Style};
		Piece.Begin();
		Piece.Append(Garment,Level,false,bCombined);
		if (Piece.Desc.Triangles().Num()==0) return false;
		if (Part==Upper || (Part==Lower && Style==4) || (Part==Foot && (Style==8 || Style==2))) Piece.Append(Skin,Level,true,false);
		if (Part==Foot) Piece.Append(Ankle,Level,true,false,true);
		auto& Info = Mesh->AddLODInfo();
		Info.ScreenSize.Default = Level==0 ? 1.f : Level==1 ? .35f : .15f;
		Info.ReductionSettings.BaseLOD = Level;
		const bool SingleLOD = Garment.Mesh->GetImportedModel()->LODModels.Num()==1;
		Info.ReductionSettings.NumOfTrianglesPercentage = !SingleLOD || Level==0 ? 1.f : Level==1 ? .45f : .2f;
		Info.ReductionSettings.NumOfVertPercentage = 1.f;
		Info.BuildSettings.bRecomputeNormals = false;
		Info.BuildSettings.bRecomputeTangents = false;
		Info.BuildSettings.bUseFullPrecisionUVs = true;
		Mesh->GetImportedModel()->LODModels.Add(new FSkeletalMeshLODModel);
		Mesh->CreateMeshDescription(Level,MoveTemp(Piece.Desc));
		if (!Mesh->CommitMeshDescription(Level)) return false;
	}
	Mesh->SetImportedBounds(Body->GetImportedBounds());
	Mesh->PostEditChange();
	FAssetCompilingManager::Get().FinishAllCompilation();
	FAssetRegistryModule::AssetCreated(Mesh);
	FSavePackageArgs Save;
	Save.TopLevelFlags = RF_Public|RF_Standalone;
	const auto File = FPackageName::LongPackageNameToFilename(Path,FPackageName::GetAssetPackageExtension());
	if (!UPackage::SavePackage(Package,Mesh,*File,Save)) return false;
	UE_LOG(LogTemp, Display, TEXT("TAILOR Saved %s"),*Name);
	return true;
}
void Run(const TArray<FString>& Args)
{
	auto* Cat = UBlasterSkinCatalog::LoadCatalog();
	if (!Cat) return;
	for (FName SourceName : {FName("Ettore"), FName("Myles"), FName("Victor"), FName("Walter"), FName("Celeste"), FName("Ada")})
	{
		const int32 Index = Cat->FindIndex(SourceName);
		if (Index == INDEX_NONE || !Cat->Skins[Index].Meshes.FindRef(TEXT("Body")).Mesh
			|| !Cat->Skins[Index].Meshes.FindRef(TEXT("Torso")).Mesh)
		{
			UE_LOG(LogTemp,Error,TEXT("Missing garment source %s"),*SourceName.ToString());
			return;
		}
	}
	if (Args.IsEmpty())
	{
		for (auto& Skin : Cat->Skins)
			for (FName Key : {FName("Body"), FName("Torso"), FName("Legs"), FName("Feet")})
				if (Skin.Meshes.FindRef(Key).Mesh) Inspect(FromSkin(Skin,Key));
		for (auto Code : {TEXT("TrailM"),TEXT("MetroM"),TEXT("CoastM"),TEXT("TrailF"),TEXT("MetroF"),TEXT("CoastF"),TEXT("TrailW")})
			for (bool Body : {true,false}) Inspect(Fitted(Code, Body));
		return;
	}
	if (!IsRunningCommandlet()) return;
	const auto Find = [Cat](FName Name) -> const FBlasterSkin& { return Cat->Skins[Cat->FindIndex(Name)]; };
	for (const auto& Target : Cat->Skins)
	{
		const auto Id = Target.SkinId;
		if (!FBlasterStyle::DefaultTop(Id) || (!Args.Contains(Id.ToString()) && !Args.Contains(TEXT("All")))) continue;
		const bool Female = Id == TEXT("Ada") || Id == TEXT("Celeste");
		for (int32 Style = 1; Style <= FBlasterStyle::LastPiece; ++Style)
		{
			if (!FBlasterStyle::Available(Id, &FBlasterStyle::Shirt, Style)) continue;
			FSource Body{}, Outfit{};
			if (Style>=6)
			{
				const FString Type = Style==6 ? TEXT("Trail") : Style==7 ? TEXT("Metro") : TEXT("Coast");
				const FString Suffix = Female ? TEXT("F") : Id==TEXT("Walter") && Style!=8 ? TEXT("W") : TEXT("M");
				Body = Fitted(Type+Suffix,true);
				Outfit = Fitted(Type+Suffix,false);
			}
			else if (Style>=3 && Style!=5)
			{
				const auto& Base = Find(Style==4 ? TEXT("Celeste") : Female ? TEXT("Ada") : TEXT("Victor"));
				Body = FromSkin(Base,TEXT("Body"));
				Outfit = FromSkin(Base,TEXT("Torso"));
			}
			for (EPart Part : {Upper,Lower,Foot})
			{
				const FBlasterStyle::FField Field = Part==Upper ? &FBlasterStyle::Shirt :
					Part==Lower ? &FBlasterStyle::Pants : &FBlasterStyle::Footwear;
				if (!FBlasterStyle::Available(Id,Field,Style)) continue;
				if (Args.Contains(TEXT("Bomber")) && (Part!=Upper || Style!=7)) continue;
				if (Args.Contains(TEXT("Hems")) && !(Part==Lower && (Style==7 || Style==8)) &&
					!(Part==Upper && (Style==5 || Style==2))) continue;
				const bool Combined = Style>=3 && Style!=5;
				if (!Combined)
				{
					const FName Key = Part==Upper ? TEXT("Torso") : Part==Lower ? TEXT("Legs") : TEXT("Feet");
					const auto& Base = Find(Style==1 ? (Id==TEXT("Walter") && Part!=Foot ? TEXT("Walter") : TEXT("Ettore")) :
						Part==Foot ? TEXT("Walter") : TEXT("Myles"));
					Body = FromSkin(Base,TEXT("Body"));
					Outfit = FromSkin(Base,Key);
					if (Part==Upper && Id==TEXT("Victor") && (Style==2 || Style==5))
						Body = FromSkin(Target,TEXT("Body"));
					if (Style==5)
					{
						Outfit.Mesh = LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Characters/Skins/Studio/SKM_ClassicHoodie"));
					}
					if (Style==1 && Part==Upper && Id==TEXT("Victor"))
						Outfit.Mesh = LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Characters/Skins/Studio/SKM_RelaxedTee"));
				}
				if (!Make(Target,Part,Style,Outfit,Body,FromSkin(Find(TEXT("Celeste")),TEXT("Body")),Combined))
				{
					UE_LOG(LogTemp,Error,TEXT("TAILOR Error %s part %d style %d"), *Id.ToString(),int32(Part),Style);
					return;
				}
			}
		}
	}
}
static FAutoConsoleCommand FitCommand(TEXT("Blaster.FitGarments"), TEXT("Inspect garment sources or bake fitted pieces for a character."), FConsoleCommandWithArgsDelegate::CreateStatic(&Run));
}
#endif
