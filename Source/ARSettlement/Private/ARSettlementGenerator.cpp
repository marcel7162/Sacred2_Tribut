#include "ARSettlementGenerator.h"
#include "ARSettlementPlanner.h"
#include "ARProceduralBuilding.h"
#include "ARScheduleAnchor.h"
#include "ARVillagerCharacter.h"
#include "ARNPCScheduleComponent.h"
#include "ARMessageSubsystem.h"
#include "ARLog.h"
#include "ARMaterialLibrary.h"
#include "Components/BillboardComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/CollisionProfile.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/RandomStream.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "ARSettlement"

namespace
{
	UInstancedStaticMeshComponent* MakeISM(AActor* Owner, USceneComponent* Parent, const TCHAR* Name, UStaticMesh* Mesh, bool bCollide)
	{
		UInstancedStaticMeshComponent* ISM = Owner->CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		ISM->SetupAttachment(Parent);
		ISM->SetStaticMesh(Mesh);
		ISM->SetMobility(EComponentMobility::Static);
		ISM->SetCollisionProfileName(bCollide ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);
		ISM->SetCanEverAffectNavigation(bCollide);
		return ISM;
	}

	void SetSurface(AActor* Owner, UInstancedStaticMeshComponent* ISM, const TCHAR* ProjectMaterial, const FLinearColor& Color)
	{
		static const FSoftObjectPath GrayboxPath(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		UMaterialInterface* Graybox = Cast<UMaterialInterface>(GrayboxPath.TryLoad());
		const TSoftObjectPtr<UMaterialInterface> Textured(FARMaterialLibrary::ProjectMaterial(ProjectMaterial));
		if (UMaterialInstanceDynamic* MID = FARMaterialLibrary::MakeSurface(Owner, Textured, FLinearColor::White, Graybox, Color))
		{
			ISM->SetMaterial(0, MID);
		}
	}

	/** World transform helper: box of Size (cm) at world Center. ISMs live in world-aligned generator space. */
	void WorldBox(UInstancedStaticMeshComponent* ISM, const FVector& Center, const FVector& Size, const FRotator& Rotation = FRotator::ZeroRotator)
	{
		ISM->AddInstance(FTransform(Rotation, Center, Size / 100.f), true);
	}

	FName SlotFor(EARBuildingType Type)
	{
		switch (Type)
		{
		case EARBuildingType::Inn: return TEXT("Tavern");
		case EARBuildingType::Chapel: return TEXT("Chapel");
		default: return NAME_None;
		}
	}
}

AARSettlementGenerator::AARSettlementGenerator()
{
	PrimaryActorTick.bCanEverTick = false;
	VillagerClass = AARVillagerCharacter::StaticClass();
	SettlementName = LOCTEXT("DefaultName", "Eichenfurt");

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* CubeMesh = Cube.Succeeded() ? Cube.Object : nullptr;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Static);
	RootComponent = Root;

	// Roads have no collision: they are decals-on-terrain in spirit; the landscape carries the player.
	RoadISM = MakeISM(this, Root, TEXT("Roads"), CubeMesh, false);
	PavingISM = MakeISM(this, Root, TEXT("Paving"), CubeMesh, false);
	WoodISM = MakeISM(this, Root, TEXT("Wood"), CubeMesh, true);
	ClothISM = MakeISM(this, Root, TEXT("Cloth"), CubeMesh, false);
	// Keep instance transforms in world space regardless of the actor's rotation/scale.
	for (UInstancedStaticMeshComponent* ISM : { RoadISM.Get(), PavingISM.Get(), WoodISM.Get(), ClothISM.Get() })
	{
		ISM->SetUsingAbsoluteLocation(true);
		ISM->SetUsingAbsoluteRotation(true);
		ISM->SetUsingAbsoluteScale(true);
	}

#if WITH_EDITORONLY_DATA
	Sprite = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("Sprite"));
	if (Sprite)
	{
		Sprite->SetupAttachment(Root);
	}
#endif
}

void AARSettlementGenerator::BeginPlay()
{
	Super::BeginPlay();
	if (bGenerateOnBeginPlay && SpawnedActors.IsEmpty())
	{
		Generate();
	}
	GetWorldTimerManager().SetTimer(DiscoveryTimer, this, &ThisClass::CheckDiscovery, 1.f, true);
}

void AARSettlementGenerator::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(DiscoveryTimer);
	Super::EndPlay(EndPlayReason);
}

void AARSettlementGenerator::CheckDiscovery()
{
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!bDiscovered && Player && FVector::Dist2D(Player->GetActorLocation(), GetActorLocation()) < Params.Radius * 0.8f)
	{
		bDiscovered = true;
		GetWorldTimerManager().ClearTimer(DiscoveryTimer);
		if (UARMessageSubsystem* Messages = UARMessageSubsystem::Get(this))
		{
			Messages->PostMessage(FText::GetEmpty(), FText::Format(LOCTEXT("Discovered", "Entdeckt: {0}"), SettlementName), 4.f);
		}
	}
}

bool AARSettlementGenerator::SampleHeight(const FVector2D& Location, float& OutHeight) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	const float Z = GetActorLocation().Z;
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ARSettlementSample), false, this);
	for (const TObjectPtr<AActor>& Spawned : SpawnedActors)
	{
		QueryParams.AddIgnoredActor(Spawned.Get());
	}
	FHitResult Hit;
	if (!World->LineTraceSingleByChannel(Hit, FVector(Location, Z + 20000.f), FVector(Location, Z - 20000.f), ECC_WorldStatic, QueryParams))
	{
		return false;
	}
	// Water surfaces (tagged "Water") are not buildable.
	if (Hit.GetActor() && Hit.GetActor()->ActorHasTag(TEXT("Water")))
	{
		return false;
	}
	OutHeight = Hit.ImpactPoint.Z;
	return true;
}

void AARSettlementGenerator::Clear()
{
	for (AActor* Actor : SpawnedActors)
	{
		if (IsValid(Actor))
		{
			Actor->Destroy();
		}
	}
	SpawnedActors.Reset();
	for (UInstancedStaticMeshComponent* ISM : { RoadISM.Get(), PavingISM.Get(), WoodISM.Get(), ClothISM.Get() })
	{
		ISM->ClearInstances();
	}
	LastPlan = FARSettlementPlan();
}

void AARSettlementGenerator::Generate()
{
	Clear();
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	SetSurface(this, RoadISM, TEXT("MI_Road_World"), FLinearColor(0.32f, 0.25f, 0.17f));
	SetSurface(this, PavingISM, TEXT("MI_Cobblestone_World"), FLinearColor(0.45f, 0.43f, 0.4f));
	SetSurface(this, WoodISM, TEXT("MI_Planks_World"), FLinearColor(0.35f, 0.23f, 0.13f));
	SetSurface(this, ClothISM, TEXT("MI_Cloth_World"), FLinearColor(0.55f, 0.15f, 0.1f));

	const FVector2D Center(GetActorLocation().X, GetActorLocation().Y);
	LastPlan = FARSettlementPlanner::Plan(Params, Center,
		[this](const FVector2D& P, float& H) { return SampleHeight(P, H); });

	UE_LOG(LogAR, Log, TEXT("Settlement %s: %d lots, %d roads"), *SettlementName.ToString(), LastPlan.Lots.Num(), LastPlan.Roads.Num());

	BuildRoads();
	BuildMarket();

	FRandomStream Rng(Params.Seed ^ 0x5EED);
	TArray<AARProceduralBuilding*> Buildings;
	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	for (const FARBuildingLot& Lot : LastPlan.Lots)
	{
		// Floor sits just above the highest corner; the plinth reaches down to the lowest one.
		const FVector Location(Lot.Center, Lot.GroundMax + 5.f);
		const FTransform Transform(FRotator(0.f, Lot.Yaw, 0.f), Location);
		AARProceduralBuilding* Building = World->SpawnActorDeferred<AARProceduralBuilding>(AARProceduralBuilding::StaticClass(), Transform, this);
		if (!Building)
		{
			Buildings.Add(nullptr);
			continue;
		}
		Building->ConfigureFromLot(Lot);
		Building->FoundationDepth = (Lot.GroundMax - Lot.GroundMin) + 80.f;
		Building->FinishSpawning(Transform);
#if WITH_EDITOR
		Building->SetActorLabel(FString::Printf(TEXT("%s_%s_%d"), *SettlementName.ToString(),
			*StaticEnum<EARBuildingType>()->GetNameStringByValue(static_cast<int64>(Lot.Type)), Buildings.Num()));
		Building->SetFolderPath(*FString::Printf(TEXT("Settlements/%s"), *SettlementName.ToString()));
#endif
		SpawnedActors.Add(Building);
		Buildings.Add(Building);
		if (Lot.Type != EARBuildingType::Well)
		{
			BuildYard(Lot, Rng);
		}
	}

	// Shared anchors.
	TMap<FName, AARScheduleAnchor*> Shared;
	{
		float MarketZ = GetActorLocation().Z;
		SampleHeight(LastPlan.MarketCenter, MarketZ);
		Shared.Add(TEXT("Market"), SpawnAnchor(FVector(LastPlan.MarketCenter, MarketZ), FRotator::ZeroRotator, Params.MarketRadius * 0.8f, false));

		// Patrol: loop out along each road and back through the market.
		if (AARScheduleAnchor* Patrol = SpawnAnchor(FVector(LastPlan.MarketCenter, MarketZ), FRotator::ZeroRotator, 200.f, false))
		{
			for (const FARRoad& Road : LastPlan.Roads)
			{
				const int32 Last = FMath::Min(Road.Points.Num() - 1, 8);
				for (const int32 Index : { Last / 2, Last })
				{
					if (Road.Points.IsValidIndex(Index))
					{
						float Z = MarketZ;
						SampleHeight(Road.Points[Index], Z);
						Patrol->PatrolPoints.Add(Patrol->GetActorTransform().InverseTransformPosition(FVector(Road.Points[Index], Z)));
					}
				}
				Patrol->PatrolPoints.Add(FVector::ZeroVector);
			}
			Shared.Add(TEXT("Patrol"), Patrol);
		}
	}
	for (int32 i = 0; i < LastPlan.Lots.Num(); ++i)
	{
		const FName Slot = SlotFor(LastPlan.Lots[i].Type);
		if (!Slot.IsNone() && Buildings[i] && !Shared.Contains(Slot))
		{
			Shared.Add(Slot, SpawnAnchor(Buildings[i]->GetWorkLocation() + FVector(150.f, 0.f, 0.f), Buildings[i]->GetActorRotation(), 250.f, true));
		}
	}

	if (bSpawnVillagers)
	{
		SpawnVillagers(Buildings, LastPlan.Lots, Shared, Rng);
	}
}

void AARSettlementGenerator::BuildRoads()
{
	for (const FARRoad& Road : LastPlan.Roads)
	{
		for (int32 i = 0; i + 1 < Road.Points.Num(); ++i)
		{
			float ZA = 0.f, ZB = 0.f;
			if (!SampleHeight(Road.Points[i], ZA) || !SampleHeight(Road.Points[i + 1], ZB))
			{
				continue;
			}
			const FVector A(Road.Points[i], ZA);
			const FVector B(Road.Points[i + 1], ZB);
			const FVector Dir = B - A;
			const float Length = Dir.Size();
			// Slightly sunk into the terrain so edges blend; small overlap hides joints.
			const FRotator Rotation = Dir.Rotation();
			WorldBox(RoadISM, (A + B) * 0.5f + FVector(0, 0, 2.f), FVector(Length + Params.RoadWidth * 0.3f, Params.RoadWidth, 8.f), Rotation);
		}
	}
}

void AARSettlementGenerator::BuildMarket()
{
	float Z = GetActorLocation().Z;
	SampleHeight(LastPlan.MarketCenter, Z);
	const FVector Center(LastPlan.MarketCenter, Z);
	FRandomStream Rng(Params.Seed ^ 0x3A12);

	// Irregular paving: overlapping slabs instead of one perfect disc.
	const int32 Slabs = 18;
	for (int32 i = 0; i < Slabs; ++i)
	{
		const float Angle = 2.f * PI * i / Slabs;
		const float Dist = Params.MarketRadius * Rng.FRandRange(0.3f, 0.75f);
		const FVector P = Center + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Dist;
		float PZ = Z;
		SampleHeight(FVector2D(P), PZ);
		WorldBox(PavingISM, FVector(P.X, P.Y, PZ + 3.f), FVector(Params.MarketRadius * 0.7f, Params.MarketRadius * 0.55f, 8.f),
			FRotator(0.f, Rng.FRandRange(0.f, 180.f), 0.f));
	}
	WorldBox(PavingISM, Center + FVector(0, 0, 4.f), FVector(Params.MarketRadius, Params.MarketRadius, 8.f), FRotator(0, Rng.FRandRange(0.f, 90.f), 0));

	// Market stalls around the square.
	const int32 Stalls = Rng.RandRange(3, 5);
	for (int32 i = 0; i < Stalls; ++i)
	{
		const float Angle = Rng.FRandRange(0.f, 2.f * PI);
		const FVector P = Center + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Params.MarketRadius * 0.6f;
		float PZ = Z;
		SampleHeight(FVector2D(P), PZ);
		const FRotator Facing(0.f, FMath::RadiansToDegrees(Angle) + 180.f, 0.f);
		const FVector Base(P.X, P.Y, PZ);
		// Counter, four posts, cloth roof.
		WorldBox(WoodISM, Base + FVector(0, 0, 50.f), FVector(90.f, 240.f, 100.f), Facing);
		for (const FVector2D& Corner : { FVector2D(1, 1), FVector2D(1, -1), FVector2D(-1, 1), FVector2D(-1, -1) })
		{
			const FVector Offset = Facing.RotateVector(FVector(Corner.X * 70.f, Corner.Y * 130.f, 125.f));
			WorldBox(WoodISM, Base + Offset, FVector(10.f, 10.f, 250.f), Facing);
		}
		WorldBox(ClothISM, Base + FVector(0, 0, 255.f), FVector(190.f, 300.f, 6.f), FRotator(8.f, Facing.Yaw, 0.f));
		// Crates and barrels.
		for (int32 c = 0; c < Rng.RandRange(1, 3); ++c)
		{
			const FVector Offset = Facing.RotateVector(FVector(Rng.FRandRange(-120.f, -60.f), Rng.FRandRange(-150.f, 150.f), 30.f));
			WorldBox(WoodISM, Base + Offset, FVector(60.f), FRotator(0.f, Rng.FRandRange(0.f, 90.f), 0.f));
		}
	}
}

void AARSettlementGenerator::BuildYard(const FARBuildingLot& Lot, FRandomStream& Rng)
{
	const FRotator Facing(0.f, Lot.Yaw, 0.f);
	const FVector2D Half = Lot.Footprint * 0.5f;

	// Farms get a fenced field behind the house.
	if (Lot.Type == EARBuildingType::Farmhouse || (Lot.Type == EARBuildingType::Barn && Rng.FRand() < 0.6f))
	{
		const float FieldDepth = Rng.FRandRange(900.f, 1500.f);
		const float FieldWidth = Lot.Footprint.Y + Rng.FRandRange(200.f, 700.f);
		const FVector2D FieldCenter2D = Lot.Center + FVector2D(Facing.Vector().X, Facing.Vector().Y) * -(Half.X + FieldDepth * 0.5f + 150.f);
		const int32 PostsX = FMath::CeilToInt(FieldDepth / 250.f);
		const int32 PostsY = FMath::CeilToInt(FieldWidth / 250.f);
		auto Fence = [&](const FVector2D& LocalA, const FVector2D& LocalB, int32 Posts)
		{
			for (int32 p = 0; p <= Posts; ++p)
			{
				const FVector2D Local = FMath::Lerp(LocalA, LocalB, static_cast<float>(p) / Posts);
				const FVector Offset = Facing.RotateVector(FVector(Local, 0.f));
				const FVector2D World2D = FieldCenter2D + FVector2D(Offset.X, Offset.Y);
				float Z = 0.f;
				if (!SampleHeight(World2D, Z))
				{
					continue;
				}
				WorldBox(WoodISM, FVector(World2D, Z + 55.f), FVector(12.f, 12.f, 110.f), Facing);
				if (p < Posts)
				{
					const FVector2D NextLocal = FMath::Lerp(LocalA, LocalB, static_cast<float>(p + 1) / Posts);
					const FVector RailDir = Facing.RotateVector(FVector(NextLocal - Local, 0.f));
					const FVector RailCenter = FVector(World2D, Z + 80.f) + RailDir * 0.5f;
					WorldBox(WoodISM, RailCenter, FVector(RailDir.Size(), 6.f, 8.f), RailDir.Rotation());
				}
			}
		};
		const FVector2D H(FieldDepth * 0.5f, FieldWidth * 0.5f);
		Fence(FVector2D(-H.X, -H.Y), FVector2D(H.X, -H.Y), PostsX);
		Fence(FVector2D(H.X, -H.Y), FVector2D(H.X, H.Y), PostsY);
		Fence(FVector2D(H.X, H.Y), FVector2D(-H.X, H.Y), PostsX);
		Fence(FVector2D(-H.X, H.Y), FVector2D(-H.X, -H.Y), PostsY);

		float FieldZ = 0.f;
		if (SampleHeight(FieldCenter2D, FieldZ))
		{
			// Crop rows.
			const int32 Rows = FMath::FloorToInt(FieldWidth / 120.f);
			for (int32 r = 0; r < Rows; ++r)
			{
				const FVector Offset = Facing.RotateVector(FVector(0.f, -H.Y + 60.f + r * 120.f, 0.f));
				WorldBox(ClothISM, FVector(FieldCenter2D, FieldZ) + Offset + FVector(0, 0, 10.f), FVector(FieldDepth - 100.f, 50.f, 25.f), Facing);
			}
		}
	}

	// Small props near the door: barrels, crates, firewood.
	const int32 Props = Rng.RandRange(0, 3);
	for (int32 i = 0; i < Props; ++i)
	{
		const float Side = Rng.FRand() < 0.5f ? -1.f : 1.f;
		const FVector Local(Half.X + Rng.FRandRange(40.f, 120.f), Side * Rng.FRandRange(Half.Y * 0.4f, Half.Y), 0.f);
		const FVector Offset = Facing.RotateVector(Local);
		const FVector2D P = Lot.Center + FVector2D(Offset.X, Offset.Y);
		float Z = 0.f;
		if (SampleHeight(P, Z))
		{
			const float Size = Rng.FRandRange(45.f, 70.f);
			WorldBox(WoodISM, FVector(P, Z + Size * 0.5f), FVector(Size, Size, Size * Rng.FRandRange(0.8f, 1.4f)), FRotator(0.f, Rng.FRandRange(0.f, 90.f), 0.f));
		}
	}
}

AARScheduleAnchor* AARSettlementGenerator::SpawnAnchor(const FVector& Location, const FRotator& Rotation, float WanderRadius, bool bInterior)
{
	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AARScheduleAnchor* Anchor = GetWorld()->SpawnActor<AARScheduleAnchor>(AARScheduleAnchor::StaticClass(), Location, Rotation, SpawnParams);
	if (Anchor)
	{
		Anchor->WanderRadius = WanderRadius;
		Anchor->bInterior = bInterior;
#if WITH_EDITOR
		Anchor->SetFolderPath(*FString::Printf(TEXT("Settlements/%s/Anchors"), *SettlementName.ToString()));
#endif
		SpawnedActors.Add(Anchor);
	}
	return Anchor;
}

FText AARSettlementGenerator::MakeName(FRandomStream& Rng) const
{
	// Original name syllables (no names from existing games).
	static const TCHAR* Given[] = { TEXT("Alrik"), TEXT("Berwin"), TEXT("Cora"), TEXT("Dagna"), TEXT("Edwin"), TEXT("Frida"),
		TEXT("Gerold"), TEXT("Hilde"), TEXT("Ivo"), TEXT("Jorun"), TEXT("Kunrat"), TEXT("Lioba"), TEXT("Mathis"), TEXT("Nele"),
		TEXT("Oswin"), TEXT("Petra"), TEXT("Ruprecht"), TEXT("Svea"), TEXT("Thilo"), TEXT("Ulla"), TEXT("Volker"), TEXT("Wilma") };
	static const TCHAR* Family[] = { TEXT("Mahler"), TEXT("Brenner"), TEXT("Kessler"), TEXT("Moorbach"), TEXT("Steinhauer"),
		TEXT("Wendt"), TEXT("Haselgrund"), TEXT("Fuhrmann"), TEXT("Eichler"), TEXT("Rotdorn") };
	return FText::FromString(FString::Printf(TEXT("%s %s"), Given[Rng.RandRange(0, UE_ARRAY_COUNT(Given) - 1)],
		Family[Rng.RandRange(0, UE_ARRAY_COUNT(Family) - 1)]));
}

void AARSettlementGenerator::SpawnVillagers(const TArray<AARProceduralBuilding*>& Buildings, const TArray<FARBuildingLot>& Lots,
	const TMap<FName, AARScheduleAnchor*>& Shared, FRandomStream& Rng)
{
	UWorld* World = GetWorld();
	TSubclassOf<AARVillagerCharacter> Class = VillagerClass ? VillagerClass : TSubclassOf<AARVillagerCharacter>(AARVillagerCharacter::StaticClass());

	// Farm fields for farmers.
	TArray<AARScheduleAnchor*> Fields;
	for (int32 i = 0; i < Lots.Num(); ++i)
	{
		if (Lots[i].Type == EARBuildingType::Farmhouse && Buildings[i])
		{
			const FVector Behind = Buildings[i]->GetActorTransform().TransformPosition(FVector(-Lots[i].Footprint.X * 0.5f - 700.f, 0.f, 0.f));
			Fields.Add(SpawnAnchor(Behind, Buildings[i]->GetActorRotation(), 450.f, false));
		}
	}

	for (int32 i = 0; i < Lots.Num(); ++i)
	{
		AARProceduralBuilding* Building = Buildings[i];
		const FARBuildingLot& Lot = Lots[i];
		const FARBuildingArchetype& Arch = FARBuildingArchetype::Get(Lot.Type);
		if (!Building || Arch.MaxResidents <= 0)
		{
			continue;
		}

		AARScheduleAnchor* Home = SpawnAnchor(Building->GetSleepLocation() + FVector(0, 0, 90.f), Building->GetActorRotation(), 80.f, true);
		AARScheduleAnchor* Work = SpawnAnchor(Building->GetWorkLocation() + FVector(0, 0, 90.f), Building->GetWorkRotation(), 120.f, true);

		const int32 Residents = Rng.RandRange(Arch.MinResidents, Arch.MaxResidents);
		for (int32 r = 0; r < Residents; ++r)
		{
			EARNPCRole Role = EARNPCRole::Villager;
			switch (Lot.Type)
			{
			case EARBuildingType::Smithy: Role = EARNPCRole::Smith; break;
			case EARBuildingType::Inn: Role = r == 0 ? EARNPCRole::Innkeeper : EARNPCRole::Traveler; break;
			case EARBuildingType::Shop: Role = EARNPCRole::Merchant; break;
			case EARBuildingType::Chapel: Role = EARNPCRole::Priest; break;
			case EARBuildingType::Watchtower: Role = EARNPCRole::Guard; break;
			case EARBuildingType::Farmhouse: Role = EARNPCRole::Farmer; break;
			default: Role = Rng.FRand() < 0.35f ? EARNPCRole::Farmer : EARNPCRole::Villager; break;
			}

			const FVector SpawnAt = Building->GetDoorOutsideLocation() + FVector(Rng.FRandRange(-80.f, 80.f), Rng.FRandRange(-80.f, 80.f), 100.f);
			const FTransform Transform(Building->GetActorRotation(), SpawnAt);
			AARVillagerCharacter* Villager = World->SpawnActorDeferred<AARVillagerCharacter>(Class, Transform, this, nullptr,
				ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
			if (!Villager)
			{
				continue;
			}
			Villager->InitVillager(Role, MakeName(Rng));

			UARNPCScheduleComponent* Schedule = Villager->GetSchedule();
			Schedule->Anchors.Add(TEXT("Home"), Home);
			Schedule->Anchors.Add(TEXT("Work"), Work);
			for (const TPair<FName, AARScheduleAnchor*>& Pair : Shared)
			{
				Schedule->Anchors.Add(Pair.Key, Pair.Value);
			}
			if (Role == EARNPCRole::Farmer && !Fields.IsEmpty())
			{
				Schedule->Anchors.Add(TEXT("Field"), Fields[Rng.RandRange(0, Fields.Num() - 1)]);
			}

			Villager->FinishSpawning(Transform);
#if WITH_EDITOR
			Villager->SetFolderPath(*FString::Printf(TEXT("Settlements/%s/People"), *SettlementName.ToString()));
#endif
			SpawnedActors.Add(Villager);
		}
	}
}

#undef LOCTEXT_NAMESPACE
