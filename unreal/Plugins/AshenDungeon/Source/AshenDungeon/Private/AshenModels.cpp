#include "AshenModels.h"

#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"

namespace AshenModels
{
	TArray<USceneComponent*> Wear(USceneComponent* Parent, const TCHAR* Model, float Feet, float Scale)
	{
		TArray<USceneComponent*> Worn;
		if (!Parent || !Model)
		{
			return Worn;
		}
		TArray<FAssetData> Assets;
		FAssetRegistryModule& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
		Registry.Get().GetAssetsByPath(FName(*FString::Printf(TEXT("/Game/AshenDescent/Monsters/%s"), Model)), Assets, true);

		TArray<UStaticMesh*> Meshes;
		FBox Bounds(ForceInit);
		for (const FAssetData& Asset : Assets)
		{
			if (Asset.AssetClassPath == UStaticMesh::StaticClass()->GetClassPathName())
			{
				if (UStaticMesh* Mesh = Cast<UStaticMesh>(Asset.GetAsset()))
				{
					Meshes.Add(Mesh);
					Bounds += Mesh->GetBoundingBox();
				}
			}
		}
		for (UStaticMesh* Mesh : Meshes)
		{
			UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(Parent->GetOwner());
			Piece->SetStaticMesh(Mesh);
			Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Piece->SetCanEverAffectNavigation(false);
			Piece->SetupAttachment(Parent);
			Piece->RegisterComponent();
			// The files face +Y once imported; actors face +X.
			Piece->SetRelativeLocationAndRotation(FVector(0.f, 0.f, Feet - Bounds.Min.Z * Scale), FRotator(0.f, -90.f, 0.f));
			Piece->SetRelativeScale3D(FVector(Scale));
			Worn.Add(Piece);
		}
		return Worn;
	}

	UStaticMesh* Pack(const TCHAR* Group, const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("/Game/AshenDescent/Packs/%s/%s/StaticMeshes/%s.%s"), Group, Name, Name, Name);
		return LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	const TCHAR* ForRace(FName Race)
	{
		static const TMap<FName, const TCHAR*> Files = {
			{ TEXT("goblin"), TEXT("goblin") }, { TEXT("skeleton"), TEXT("skel") }, { TEXT("orc"), TEXT("orc") },
			{ TEXT("wraith"), TEXT("wraith") }, { TEXT("wolf"), TEXT("wolf") }, { TEXT("spider"), TEXT("spider") },
			{ TEXT("bat"), TEXT("bat") }, { TEXT("cultist"), TEXT("cult") }, { TEXT("golem"), TEXT("golem") },
			{ TEXT("gobtaur"), TEXT("taur") }, { TEXT("dragon"), TEXT("dragon") }, { TEXT("bear"), TEXT("bear") },
			{ TEXT("crab"), TEXT("crab") }, { TEXT("imp"), TEXT("imp") }, { TEXT("minotaur"), TEXT("mino") },
			{ TEXT("croc"), TEXT("croc") },
		};
		const TCHAR* const* File = Files.Find(Race);
		return File ? *File : nullptr;
	}
}
