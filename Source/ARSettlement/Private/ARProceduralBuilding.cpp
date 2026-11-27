#include "ARProceduralBuilding.h"
#include "ARDoor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/ChildActorComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/CollisionProfile.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/RandomStream.h"
#include "UObject/ConstructorHelpers.h"
#include "ARMaterialLibrary.h"

namespace
{
	constexpr float DoorWidth = 120.f;
	constexpr float DoorHeight = 220.f;
	constexpr float WindowWidth = 80.f;
	constexpr float WindowSill = 100.f;
	constexpr float WindowTop = 200.f;

	UInstancedStaticMeshComponent* MakeISM(AActor* Owner, USceneComponent* Parent, const TCHAR* Name, UStaticMesh* Mesh)
	{
		UInstancedStaticMeshComponent* ISM = Owner->CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		ISM->SetupAttachment(Parent);
		ISM->SetStaticMesh(Mesh);
		ISM->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		ISM->SetMobility(EComponentMobility::Static);
		return ISM;
	}
}

AARProceduralBuilding::AARProceduralBuilding()
{
	PrimaryActorTick.bCanEverTick = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	UStaticMesh* CubeMesh = Cube.Succeeded() ? Cube.Object : nullptr;
	BaseMaterial = BasicMaterial.Succeeded() ? BasicMaterial.Object : nullptr;
	PlasterMaterial = TSoftObjectPtr<UMaterialInterface>(FARMaterialLibrary::ProjectMaterial(TEXT("MI_Plaster")));
	TimberMaterial = TSoftObjectPtr<UMaterialInterface>(FARMaterialLibrary::ProjectMaterial(TEXT("MI_Timber_World")));
	TileRoofMaterial = TSoftObjectPtr<UMaterialInterface>(FARMaterialLibrary::ProjectMaterial(TEXT("MI_RoofTiles")));
	ThatchRoofMaterial = TSoftObjectPtr<UMaterialInterface>(FARMaterialLibrary::ProjectMaterial(TEXT("MI_Thatch")));
	StoneMaterial = TSoftObjectPtr<UMaterialInterface>(FARMaterialLibrary::ProjectMaterial(TEXT("MI_Rock_World")));
	WoodMaterial = TSoftObjectPtr<UMaterialInterface>(FARMaterialLibrary::ProjectMaterial(TEXT("MI_Planks_World")));

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Static);
	RootComponent = Root;

	Plaster = MakeISM(this, Root, TEXT("Plaster"), CubeMesh);
	Timber = MakeISM(this, Root, TEXT("Timber"), CubeMesh);
	Roof = MakeISM(this, Root, TEXT("Roof"), CubeMesh);
	Stone = MakeISM(this, Root, TEXT("Stone"), CubeMesh);
	Wood = MakeISM(this, Root, TEXT("Wood"), CubeMesh);

	Door = CreateDefaultSubobject<UChildActorComponent>(TEXT("Door"));
	Door->SetupAttachment(Root);
	Door->SetChildActorClass(AARDoor::StaticClass());
}

void AARProceduralBuilding::ConfigureFromLot(const FARBuildingLot& Lot)
{
	const FARBuildingArchetype& Arch = FARBuildingArchetype::Get(Lot.Type);
	Type = Lot.Type;
	Footprint = Lot.Footprint;
	Floors = Lot.Floors;
	FloorHeight = Arch.FloorHeight;
	Seed = Lot.Seed;

	// Palette variation keeps rows of houses from looking cloned.
	FRandomStream Rng(Seed);
	const float Warmth = Rng.FRandRange(-0.06f, 0.06f);
	PlasterColor = FLinearColor(0.78f + Warmth, 0.72f + Warmth * 0.5f, 0.6f - Warmth * 0.5f) * Rng.FRandRange(0.85f, 1.05f);
	TimberColor = FLinearColor(0.16f, 0.1f, 0.06f) * Rng.FRandRange(0.7f, 1.3f);
	const float RoofPick = Rng.FRand();
	RoofColor = RoofPick < 0.45f ? FLinearColor(0.35f, 0.14f, 0.09f)   // clay tiles
		: RoofPick < 0.8f ? FLinearColor(0.42f, 0.36f, 0.2f)             // thatch
		: FLinearColor(0.2f, 0.21f, 0.24f);                              // slate
	RoofStyle = RoofPick < 0.45f ? 0 : (RoofPick < 0.8f ? 1 : 2);
	RoofPitch = RoofPick >= 0.45f && RoofPick < 0.8f ? Rng.FRandRange(45.f, 52.f) : Rng.FRandRange(34.f, 44.f);
	if (Type == EARBuildingType::Chapel || Type == EARBuildingType::Watchtower)
	{
		PlasterColor = StoneColor * 1.25f;
	}
}

void AARProceduralBuilding::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Build();
}

void AARProceduralBuilding::Box(UInstancedStaticMeshComponent* ISM, const FVector& Center, const FVector& Size, const FRotator& Rotation)
{
	if (ISM && Size.X > 0.5f && Size.Y > 0.5f && Size.Z > 0.5f)
	{
		ISM->AddInstance(FTransform(Rotation, Center, Size / 100.f), false);
	}
}

void AARProceduralBuilding::ApplySurface(UInstancedStaticMeshComponent* ISM, const TSoftObjectPtr<UMaterialInterface>& Textured,
	const FLinearColor& Color, const FLinearColor& ReferenceColor)
{
	if (!ISM)
	{
		return;
	}
	// The textured material already has the right look; the palette color becomes a subtle tint
	// (ratio to the reference color) so neighbouring houses still differ.
	FLinearColor Tint(
		FMath::Clamp(Color.R / FMath::Max(ReferenceColor.R, 0.01f), 0.55f, 1.5f),
		FMath::Clamp(Color.G / FMath::Max(ReferenceColor.G, 0.01f), 0.55f, 1.5f),
		FMath::Clamp(Color.B / FMath::Max(ReferenceColor.B, 0.01f), 0.55f, 1.5f), 1.f);
	if (UMaterialInstanceDynamic* MID = FARMaterialLibrary::MakeSurface(this, Textured, Tint, BaseMaterial, Color))
	{
		ISM->SetMaterial(0, MID);
	}
}

void AARProceduralBuilding::BuildWall(UInstancedStaticMeshComponent* ISM, const FVector& Start, const FVector& Dir, float Length,
	float Z0, float Height, float Thickness, TArray<FOpening> Openings)
{
	Openings.Sort([](const FOpening& A, const FOpening& B) { return A.Start < B.Start; });
	const FRotator Rotation = Dir.Rotation();

	auto Segment = [&](float From, float To, float Bottom, float Top)
	{
		if (To - From < 1.f || Top - Bottom < 1.f)
		{
			return;
		}
		const float Mid = (From + To) * 0.5f;
		const FVector Center = Start + Dir * Mid + FVector(0.f, 0.f, Z0 + (Bottom + Top) * 0.5f);
		Box(ISM, Center, FVector(To - From, Thickness, Top - Bottom), Rotation);
	};

	float Cursor = 0.f;
	for (const FOpening& O : Openings)
	{
		Segment(Cursor, O.Start, 0.f, Height);
		Segment(O.Start, O.End, 0.f, O.Bottom);   // below a window
		Segment(O.Start, O.End, O.Top, Height);   // lintel
		Cursor = O.End;
	}
	Segment(Cursor, Length, 0.f, Height);
}

void AARProceduralBuilding::BuildTimberFrame(const FVector& Start, const FVector& Dir, float Length, float Z0, float Height,
	const TArray<FOpening>& Openings, FRandomStream& Rng)
{
	const FRotator Rotation = Dir.Rotation();
	const FVector Out = FVector::CrossProduct(FVector::UpVector, Dir) * -1.f; // outward normal for counter-clockwise walls
	const float Beam = 18.f;
	const float Proud = WallThickness() * 0.5f + 3.f;

	auto Post = [&](float At)
	{
		Box(Timber, Start + Dir * At + Out * Proud + FVector(0, 0, Z0 + Height * 0.5f), FVector(Beam, 6.f, Height), Rotation);
	};

	// Sill and top plate.
	Box(Timber, Start + Dir * (Length * 0.5f) + Out * Proud + FVector(0, 0, Z0 + Beam * 0.5f), FVector(Length, 6.f, Beam), Rotation);
	Box(Timber, Start + Dir * (Length * 0.5f) + Out * Proud + FVector(0, 0, Z0 + Height - Beam * 0.5f), FVector(Length, 6.f, Beam), Rotation);

	Post(Beam * 0.5f);
	Post(Length - Beam * 0.5f);
	for (const FOpening& O : Openings)
	{
		Post(O.Start - Beam * 0.5f);
		Post(O.End + Beam * 0.5f);
	}

	// Diagonal braces in solid panels (classic Fachwerk), chosen per seed.
	float Cursor = Beam;
	TArray<FOpening> Sorted = Openings;
	Sorted.Sort([](const FOpening& A, const FOpening& B) { return A.Start < B.Start; });
	Sorted.Add({ Length - Beam, Length, 0.f, 0.f });
	for (const FOpening& O : Sorted)
	{
		const float PanelLength = O.Start - Cursor;
		if (PanelLength > 120.f && Rng.FRand() < 0.75f)
		{
			const float Diagonal = FMath::Sqrt(FMath::Square(PanelLength) + FMath::Square(Height - 2.f * Beam));
			const float Angle = FMath::RadiansToDegrees(FMath::Atan2(Height - 2.f * Beam, PanelLength)) * (Rng.FRand() < 0.5f ? 1.f : -1.f);
			const FVector Center = Start + Dir * (Cursor + PanelLength * 0.5f) + Out * Proud + FVector(0, 0, Z0 + Height * 0.5f);
			Box(Timber, Center, FVector(Diagonal, 5.f, Beam * 0.8f), FRotator(Angle, Rotation.Yaw, 0.f));
		}
		Cursor = O.End;
	}
}

void AARProceduralBuilding::BuildRoof(float WallTop, FRandomStream& Rng)
{
	const float D = Footprint.X;
	const float W = Footprint.Y;
	const float Overhang = 45.f;
	const float Thickness = 22.f;

	if (Type == EARBuildingType::Watchtower)
	{
		// Flat stone platform with crenellations.
		Box(Stone, FVector(0, 0, WallTop + 15.f), FVector(D + 60.f, W + 60.f, 30.f));
		const int32 Merlons = 4;
		for (int32 i = 0; i < Merlons; ++i)
		{
			const float T = -0.5f + (i + 0.5f) / Merlons;
			for (const FVector2D& Edge : { FVector2D(1, 0), FVector2D(-1, 0), FVector2D(0, 1), FVector2D(0, -1) })
			{
				const FVector Pos = Edge.X != 0.f
					? FVector(Edge.X * (D * 0.5f + 20.f), T * W, WallTop + 75.f)
					: FVector(T * D, Edge.Y * (W * 0.5f + 20.f), WallTop + 75.f);
				Box(Stone, Pos, FVector(50.f, 50.f, 90.f));
			}
		}
		return;
	}

	// Gable roof: ridge along Y, slopes fall towards front (+X) and back (-X).
	const float HalfSpan = D * 0.5f + Overhang;
	const float Rise = FMath::Tan(FMath::DegreesToRadians(RoofPitch)) * (D * 0.5f);
	const float Slope = HalfSpan / FMath::Cos(FMath::DegreesToRadians(RoofPitch));
	const float RoofW = W + Overhang * 2.f;
	const float CenterRise = (HalfSpan * 0.5f) * FMath::Tan(FMath::DegreesToRadians(RoofPitch));
	const float BaseZ = WallTop + Rise - (HalfSpan * FMath::Tan(FMath::DegreesToRadians(RoofPitch))) + Thickness * 0.5f;

	for (const float Side : { 1.f, -1.f })
	{
		const FVector Center(Side * HalfSpan * 0.5f, 0.f, BaseZ + (HalfSpan * FMath::Tan(FMath::DegreesToRadians(RoofPitch))) - CenterRise);
		Box(Roof, Center, FVector(Slope, RoofW, Thickness), FRotator(-Side * RoofPitch, 0.f, 0.f));
	}
	// Ridge beam.
	Box(Timber, FVector(0, 0, WallTop + Rise + Thickness * 0.6f), FVector(30.f, RoofW + 10.f, 26.f));

	// Gable triangles on both side walls (stepped fill, hidden behind the roof edge).
	const int32 Steps = 8;
	for (const float Side : { 1.f, -1.f })
	{
		for (int32 s = 0; s < Steps; ++s)
		{
			const float H0 = Rise * s / Steps;
			const float Width = D * (1.f - (s + 0.5f) / Steps);
			Box(Plaster, FVector(0.f, Side * (W * 0.5f - WallThickness() * 0.5f), WallTop + H0 + Rise / Steps * 0.5f),
				FVector(Width, WallThickness(), Rise / Steps));
		}
	}

	// Chimney.
	const bool bChimney = Type == EARBuildingType::Smithy || Type == EARBuildingType::Inn
		|| ((Type == EARBuildingType::House || Type == EARBuildingType::Farmhouse) && Rng.FRand() < 0.7f);
	if (bChimney)
	{
		const float Y = (Rng.FRand() < 0.5f ? -1.f : 1.f) * W * 0.3f;
		const float Height = WallTop + Rise + 120.f - FloorLevel();
		Box(Stone, FVector(-D * 0.15f, Y, FloorLevel() + Height * 0.5f), FVector(70.f, 70.f, Height));
	}
}

void AARProceduralBuilding::BuildStairs(float Z0, float Height)
{
	// Straight stair along the back-left wall, leaving the front free for the door.
	const int32 Steps = FMath::CeilToInt(Height / 22.f);
	const float Run = GetStairRun(Steps);
	const float StartX = -Footprint.X * 0.5f + WallThickness() + 60.f;
	const float Y = -Footprint.Y * 0.5f + WallThickness() + 55.f;
	for (int32 i = 0; i < Steps; ++i)
	{
		const float StepTop = Z0 + (i + 1) * (Height / Steps);
		Box(Wood, FVector(StartX + i * Run, Y, (Z0 + StepTop) * 0.5f), FVector(Run, 100.f, StepTop - Z0));
	}
}

void AARProceduralBuilding::BuildWell()
{
	const float R = 110.f;
	const int32 Segments = 10;
	for (int32 i = 0; i < Segments; ++i)
	{
		const float A = 2.f * PI * i / Segments;
		const FVector Pos(FMath::Cos(A) * R, FMath::Sin(A) * R, 45.f);
		Box(Stone, Pos, FVector(40.f, 2.f * PI * R / Segments + 6.f, 90.f), FRotator(0.f, FMath::RadiansToDegrees(A), 0.f));
	}
	Box(Stone, FVector(0, 0, 5.f), FVector(2.f * R, 2.f * R, 10.f));
	for (const float Side : { 1.f, -1.f })
	{
		Box(Timber, FVector(0.f, Side * (R + 10.f), 150.f), FVector(16.f, 16.f, 300.f));
	}
	Box(Timber, FVector(0, 0, 230.f), FVector(10.f, 2.f * R + 40.f, 10.f));
	for (const float Side : { 1.f, -1.f })
	{
		Box(Roof, FVector(Side * 55.f, 0.f, 320.f), FVector(140.f, 2.f * R + 80.f, 10.f), FRotator(-Side * 35.f, 0.f, 0.f));
	}
	WorkLocal = FVector(R + 80.f, 0.f, 0.f);
	WorkYaw = 180.f;
	SleepLocal = WorkLocal;
}

void AARProceduralBuilding::Furnish(FRandomStream& Rng)
{
	const float HX = Footprint.X * 0.5f - WallThickness();
	const float HY = Footprint.Y * 0.5f - WallThickness();
	const float Z = FloorLevel();

	auto Table = [&](const FVector& At, float Yaw)
	{
		Box(Wood, At + FVector(0, 0, 75.f), FVector(90.f, 160.f, 6.f), FRotator(0, Yaw, 0));
		Box(Wood, At + FVector(0, 0, 37.f), FVector(12.f, 120.f, 74.f), FRotator(0, Yaw, 0));
		const FVector Side = FRotator(0, Yaw, 0).RotateVector(FVector(75.f, 0, 0));
		Box(Wood, At + Side + FVector(0, 0, 22.f), FVector(30.f, 150.f, 44.f), FRotator(0, Yaw, 0));
		Box(Wood, At - Side + FVector(0, 0, 22.f), FVector(30.f, 150.f, 44.f), FRotator(0, Yaw, 0));
	};

	switch (Type)
	{
	case EARBuildingType::Smithy:
	{
		// Forge against the back wall, anvil in front of it, tool rack.
		const FVector Forge(-HX + 70.f, HY * 0.3f, Z);
		Box(Stone, Forge + FVector(0, 0, 50.f), FVector(130.f, 160.f, 100.f));
		Box(Stone, Forge + FVector(-20.f, 0, 160.f), FVector(80.f, 110.f, 120.f));
		const FVector Anvil(-HX + 220.f, HY * 0.3f, Z);
		Box(Stone, Anvil + FVector(0, 0, 30.f), FVector(40.f, 40.f, 60.f));
		Box(Timber, Anvil + FVector(0, 0, 70.f), FVector(45.f, 90.f, 22.f));
		Box(Wood, FVector(-HX + 12.f, -HY * 0.4f, Z + 120.f), FVector(10.f, 200.f, 140.f));
		WorkLocal = Anvil + FVector(70.f, 0.f, 0.f);
		WorkYaw = 180.f;
		SleepLocal = FVector(HX * 0.2f, -HY * 0.6f, Z);
		Box(Wood, SleepLocal + FVector(0, 0, 25.f), FVector(200.f, 100.f, 50.f));
		break;
	}
	case EARBuildingType::Inn:
	{
		// Bar counter along the back, tables in the hall, fireplace on a side wall.
		Box(Wood, FVector(-HX + 120.f, 0.f, Z + 55.f), FVector(60.f, HY * 1.1f, 110.f));
		Box(Wood, FVector(-HX + 25.f, 0.f, Z + 150.f), FVector(30.f, HY * 1.2f, 180.f));
		for (int32 i = 0; i < 3; ++i)
		{
			const float Y = -HY * 0.6f + i * HY * 0.6f;
			Table(FVector(HX * 0.25f + Rng.FRandRange(-30.f, 30.f), Y, Z), 90.f);
		}
		Box(Stone, FVector(0.f, HY - 40.f, Z + 80.f), FVector(160.f, 60.f, 160.f));
		WorkLocal = FVector(-HX + 60.f, 0.f, Z);
		WorkYaw = 0.f;
		SleepLocal = FVector(0.f, -HY * 0.5f, Z + FloorHeight);
		break;
	}
	case EARBuildingType::Shop:
	{
		Box(Wood, FVector(HX * 0.1f, 0.f, Z + 50.f), FVector(70.f, HY, 100.f));
		for (const float Side : { 1.f, -1.f })
		{
			Box(Wood, FVector(-HX + 25.f, Side * HY * 0.5f, Z + 110.f), FVector(40.f, HY * 0.8f, 220.f));
		}
		Box(Wood, FVector(-HX * 0.3f, -HY * 0.7f, Z + 30.f), FVector(60.f, 60.f, 60.f));
		WorkLocal = FVector(-HX * 0.25f, 0.f, Z);
		WorkYaw = 0.f;
		SleepLocal = FVector(0.f, 0.f, Z + FloorHeight);
		break;
	}
	case EARBuildingType::Chapel:
	{
		Box(Stone, FVector(-HX + 80.f, 0.f, Z + 50.f), FVector(80.f, 220.f, 100.f));
		Box(Stone, FVector(-HX + 30.f, 0.f, Z + 30.f), FVector(60.f, 400.f, 60.f));
		const int32 Rows = FMath::Max(2, FMath::FloorToInt((HX * 1.4f) / 140.f));
		for (int32 r = 0; r < Rows; ++r)
		{
			const float X = -HX + 260.f + r * 140.f;
			if (X > HX - 120.f) break;
			for (const float Side : { 1.f, -1.f })
			{
				Box(Wood, FVector(X, Side * HY * 0.45f, Z + 23.f), FVector(45.f, HY * 0.6f, 46.f));
			}
		}
		WorkLocal = FVector(-HX + 160.f, 0.f, Z);
		WorkYaw = 180.f;
		SleepLocal = FVector(-HX + 120.f, HY * 0.7f, Z);
		break;
	}
	case EARBuildingType::Barn:
	case EARBuildingType::Storehouse:
	{
		const int32 Bales = Rng.RandRange(4, 9);
		for (int32 i = 0; i < Bales; ++i)
		{
			const FVector At(Rng.FRandRange(-HX + 80.f, HX * 0.2f), Rng.FRandRange(-HY + 80.f, HY - 80.f), Z + 45.f);
			Box(Type == EARBuildingType::Barn ? Roof : Wood, At, FVector(120.f, 80.f, 90.f), FRotator(0, Rng.FRandRange(-20.f, 20.f), 0));
		}
		WorkLocal = FVector(HX * 0.4f, 0.f, Z);
		SleepLocal = WorkLocal;
		break;
	}
	case EARBuildingType::Watchtower:
	{
		WorkLocal = FVector(HX * 0.3f, 0.f, Z + FloorHeight * (Floors - 1));
		SleepLocal = FVector(0.f, 0.f, Z);
		break;
	}
	case EARBuildingType::House:
	case EARBuildingType::Farmhouse:
	default:
	{
		SleepLocal = FVector(-HX + 120.f, HY - 70.f, Z);
		Box(Wood, SleepLocal + FVector(0, 0, 25.f), FVector(200.f, 100.f, 50.f));
		Box(Wood, FVector(-HX + 40.f, -HY + 60.f, Z + 35.f), FVector(60.f, 100.f, 70.f)); // chest
		Table(FVector(Rng.FRandRange(-HX * 0.2f, HX * 0.2f), Rng.FRandRange(-HY * 0.2f, HY * 0.1f), Z), Rng.FRandRange(-10.f, 10.f));
		Box(Stone, FVector(-HX + 40.f, 0.f, Z + 70.f), FVector(70.f, 140.f, 140.f)); // hearth
		WorkLocal = FVector(-HX + 120.f, 0.f, Z);
		WorkYaw = 180.f;
		break;
	}
	}
}

void AARProceduralBuilding::Build()
{
	for (UInstancedStaticMeshComponent* ISM : { Plaster.Get(), Timber.Get(), Roof.Get(), Stone.Get(), Wood.Get() })
	{
		ISM->ClearInstances();
	}
	ApplySurface(Plaster, PlasterMaterial, PlasterColor, FLinearColor(0.78f, 0.72f, 0.6f));
	ApplySurface(Timber, TimberMaterial, TimberColor, FLinearColor(0.16f, 0.1f, 0.06f));
	switch (RoofStyle)
	{
	case 1: ApplySurface(Roof, ThatchRoofMaterial, RoofColor, FLinearColor(0.42f, 0.36f, 0.2f)); break;
	case 2: ApplySurface(Roof, TileRoofMaterial, RoofColor, FLinearColor(0.35f, 0.14f, 0.09f) * 1.6f); break;
	default: ApplySurface(Roof, TileRoofMaterial, RoofColor, FLinearColor(0.35f, 0.14f, 0.09f)); break;
	}
	ApplySurface(Stone, StoneMaterial, StoneColor, FLinearColor(0.38f, 0.37f, 0.35f));
	ApplySurface(Wood, WoodMaterial, WoodColor, FLinearColor(0.42f, 0.28f, 0.16f));

	FRandomStream Rng(Seed);

	if (Type == EARBuildingType::Well)
	{
		Door->SetChildActorClass(nullptr);
		BuildWell();
		return;
	}
	if (!Door->GetChildActorClass())
	{
		Door->SetChildActorClass(AARDoor::StaticClass());
	}

	const float D = Footprint.X;
	const float W = Footprint.Y;
	const float T = WallThickness();
	const float Z0 = FloorLevel();
	const bool bStoneWalls = Type == EARBuildingType::Chapel || Type == EARBuildingType::Watchtower;
	UInstancedStaticMeshComponent* WallISM = bStoneWalls ? Stone.Get() : Plaster.Get();

	// Plinth: reaches FoundationDepth below the origin so sloped ground is covered.
	Box(Stone, FVector(0, 0, (Z0 - FoundationDepth) * 0.5f), FVector(D + 30.f, W + 30.f, Z0 + FoundationDepth));
	// Entrance step.
	Box(Stone, FVector(D * 0.5f + 45.f, 0.f, Z0 * 0.5f - 10.f), FVector(70.f, DoorWidth + 60.f, Z0 + 20.f));

	// Corners counter-clockwise seen from above: front-right, back-right, back-left, front-left.
	const FVector Corners[4] = {
		FVector(D * 0.5f - T * 0.5f, W * 0.5f - T * 0.5f, 0.f),
		FVector(-D * 0.5f + T * 0.5f, W * 0.5f - T * 0.5f, 0.f),
		FVector(-D * 0.5f + T * 0.5f, -W * 0.5f + T * 0.5f, 0.f),
		FVector(D * 0.5f - T * 0.5f, -W * 0.5f + T * 0.5f, 0.f) };

	const float DoorOffset = (Type == EARBuildingType::House || Type == EARBuildingType::Farmhouse) ? Rng.FRandRange(-W * 0.2f, W * 0.2f) : 0.f;

	for (int32 Floor = 0; Floor < Floors; ++Floor)
	{
		const float FloorZ = Z0 + Floor * FloorHeight;

		// Floor slab (ground floor inside the plinth top, upper floors with a stair hole).
		if (Floor > 0)
		{
			const int32 StairSteps = FMath::CeilToInt(FloorHeight / 22.f);
			const float HoleLength = FMath::Max(200.f, StairSteps * GetStairRun(StairSteps) - 40.f);
			const float HoleStartX = -D * 0.5f + T + 40.f;
			// Slab split around the stair opening along the left wall.
			Box(Wood, FVector(HoleStartX + HoleLength + (D * 0.5f - T - (HoleStartX + HoleLength)) * 0.5f, 0.f, FloorZ - 8.f),
				FVector(D * 0.5f - T - (HoleStartX + HoleLength), W - 2.f * T, 16.f));
			Box(Wood, FVector(HoleStartX + HoleLength * 0.5f - 20.f, 55.f, FloorZ - 8.f),
				FVector(HoleLength + 40.f, W - 2.f * T - 110.f, 16.f));
			BuildStairs(FloorZ - FloorHeight, FloorHeight);
		}
		else
		{
			Box(Wood, FVector(0, 0, FloorZ - 3.f), FVector(D - 2.f * T, W - 2.f * T, 6.f));
		}

		for (int32 WallIndex = 0; WallIndex < 4; ++WallIndex)
		{
			const FVector Start = Corners[(WallIndex + 3) % 4];
			const FVector End = Corners[WallIndex];
			const FVector Dir = (End - Start).GetSafeNormal();
			const float Length = FVector::Dist(Start, End) + T; // overlap corners
			const FVector WallStart = Start - Dir * T * 0.5f;

			TArray<FOpening> Openings;
			const bool bFront = WallIndex == 0; // wall from front-left to front-right (+X side)
			if (bFront && Floor == 0)
			{
				const float Center = Length * 0.5f + DoorOffset;
				Openings.Add({ Center - DoorWidth * 0.5f, Center + DoorWidth * 0.5f, 0.f, DoorHeight });
			}

			// Windows spaced along the wall; fewer on stone buildings.
			const int32 MaxWindows = FMath::FloorToInt(Length / (bStoneWalls ? 420.f : 260.f));
			for (int32 w = 0; w < MaxWindows; ++w)
			{
				const float Center = Length * (w + 1.f) / (MaxWindows + 1.f);
				const FOpening Window{ Center - WindowWidth * 0.5f, Center + WindowWidth * 0.5f, WindowSill, FMath::Min(WindowTop, FloorHeight - 40.f) };
				const bool bClash = Openings.ContainsByPredicate([&Window](const FOpening& O) { return Window.Start < O.End + 60.f && Window.End > O.Start - 60.f; });
				const bool bSkip = Type == EARBuildingType::Barn || (Rng.FRand() < 0.2f);
				if (!bClash && !bSkip)
				{
					Openings.Add(Window);
				}
			}

			BuildWall(WallISM, WallStart, Dir, Length, FloorZ, FloorHeight, T, Openings);
			if (!bStoneWalls)
			{
				BuildTimberFrame(WallStart, Dir, Length, FloorZ, FloorHeight, Openings, Rng);
			}
			if (bFront && Floor == 0)
			{
				const float DoorCenter = Length * 0.5f + DoorOffset;
				const FVector DoorPos = WallStart + Dir * DoorCenter + FVector(0, 0, FloorZ);
				Door->SetRelativeLocation(DoorPos);
				Door->SetRelativeRotation(FRotator::ZeroRotator);
			}
		}
	}

	const float WallTop = Z0 + Floors * FloorHeight;
	// Top ceiling (attic floor) keeps the interior closed under the roof.
	Box(Wood, FVector(0, 0, WallTop - 6.f), FVector(D - 2.f * T, W - 2.f * T, 12.f));
	BuildRoof(WallTop, Rng);

	if (bFurnish)
	{
		Furnish(Rng);
	}
}

FVector AARProceduralBuilding::GetDoorOutsideLocation() const
{
	return GetActorTransform().TransformPosition(FVector(Footprint.X * 0.5f + 160.f, 0.f, FloorLevel()));
}

FVector AARProceduralBuilding::GetSleepLocation() const
{
	return GetActorTransform().TransformPosition(SleepLocal);
}

FVector AARProceduralBuilding::GetWorkLocation() const
{
	return GetActorTransform().TransformPosition(WorkLocal);
}

FRotator AARProceduralBuilding::GetWorkRotation() const
{
	return FRotator(0.f, GetActorRotation().Yaw + WorkYaw, 0.f);
}
