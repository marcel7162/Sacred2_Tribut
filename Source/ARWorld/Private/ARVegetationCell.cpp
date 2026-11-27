#include "ARVegetationCell.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/CollisionProfile.h"

AARVegetationCell::AARVegetationCell()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Static);
}

void AARVegetationCell::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Rebuild();
}

void AARVegetationCell::BeginPlay()
{
	Super::BeginPlay();
	// Transient components are not duplicated into PIE / cooked worlds: build them here.
	if (BuiltComponents.IsEmpty())
	{
		Rebuild();
	}
}

void AARVegetationCell::Rebuild()
{
	for (UHierarchicalInstancedStaticMeshComponent* Component : BuiltComponents)
	{
		if (Component)
		{
			Component->DestroyComponent();
		}
	}
	BuiltComponents.Reset();

	for (const FARScatterLayer& Layer : Layers)
	{
		UStaticMesh* Mesh = Layer.Mesh.LoadSynchronous();
		if (!Mesh || Layer.Instances.IsEmpty())
		{
			continue;
		}

		UHierarchicalInstancedStaticMeshComponent* HISM = NewObject<UHierarchicalInstancedStaticMeshComponent>(this, NAME_None, RF_Transient);
		HISM->SetMobility(EComponentMobility::Static);
		HISM->SetupAttachment(RootComponent);
		HISM->SetStaticMesh(Mesh);
		HISM->SetCollisionProfileName(Layer.bCollision ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);
		HISM->SetCanEverAffectNavigation(Layer.bCollision);
		if (Layer.CullDistance.Y > 0.f)
		{
			HISM->SetCullDistances(FMath::RoundToInt(Layer.CullDistance.X), FMath::RoundToInt(Layer.CullDistance.Y));
		}
		HISM->RegisterComponent();
		AddInstanceComponent(HISM);
		HISM->AddInstances(Layer.Instances, false, true);
		BuiltComponents.Add(HISM);
	}
}
