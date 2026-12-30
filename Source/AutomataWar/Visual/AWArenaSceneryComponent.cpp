#include "AWArenaSceneryComponent.h"
#include "AWArenaTheme.h"
#include "AWVisualTypes.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "StaticMeshResources.h"

namespace
{
    struct FTerrainTriangle
    {
        FVector A, B, C;
    };

    // The exterior terrain deliberately has no collision. Read the small authored
    // LOD0 mesh (CPU access enabled on the terrain assets) and sample its actual surface.
    TArray<FTerrainTriangle> ReadTerrain(const UStaticMeshComponent* Terrain)
    {
        TArray<FTerrainTriangle> Triangles;
        const UStaticMesh* Mesh = Terrain ? Terrain->GetStaticMesh() : nullptr;
        if (!Mesh || !Mesh->GetRenderData() || Mesh->GetRenderData()->LODResources.IsEmpty())
            return Triangles;

        const FStaticMeshLODResources& LOD = Mesh->GetRenderData()->LODResources[0];
        const FPositionVertexBuffer& Positions = LOD.VertexBuffers.PositionVertexBuffer;
        if (!Positions.GetVertexData() || LOD.IndexBuffer.GetIndexDataSize() == 0)
            return Triangles;

        const FIndexArrayView Indices = LOD.IndexBuffer.GetArrayView();
        const FTransform Transform = Terrain->GetComponentTransform();
        Triangles.Reserve(Indices.Num() / 3);
        for (int32 I = 0; I + 2 < Indices.Num(); I += 3)
        {
            const uint32 A = Indices[I], B = Indices[I + 1], C = Indices[I + 2];
            if (A >= Positions.GetNumVertices() || B >= Positions.GetNumVertices() || C >= Positions.GetNumVertices())
                continue;
            Triangles.Add({
                Transform.TransformPosition(FVector(Positions.VertexPosition(A))),
                Transform.TransformPosition(FVector(Positions.VertexPosition(B))),
                Transform.TransformPosition(FVector(Positions.VertexPosition(C)))});
        }
        return Triangles;
    }

    bool GroundHeight(const TArray<FTerrainTriangle>& Triangles, const FVector2D& Position, double& Height)
    {
        // The terrain is a single height field. On shared edges use the highest
        // matching triangle, making the result independent of index ordering.
        bool bFound = false;
        for (const FTerrainTriangle& T : Triangles)
        {
            double Z;
            if (UAWArenaSceneryComponent::SampleTriangleHeight(T.A, T.B, T.C, Position, Z))
            {
                Height = bFound ? FMath::Max(Height, Z) : Z;
                bFound = true;
            }
        }
        return bFound;
    }
}

UAWArenaSceneryComponent::UAWArenaSceneryComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(false);
}

TArray<FAWSceneryPlacement> UAWArenaSceneryComponent::GenerateLayout(
    int32 Width, int32 Height, uint64 MatchSeed, EAWArenaTheme Theme,
    const TArray<FAWSceneryShape>& Shapes, float Density, int32 Maximum)
{
    TArray<FAWSceneryPlacement> Result;
    if (Width < 1 || Height < 1 || Shapes.IsEmpty() || Density <= 0.f || Maximum <= 0)
        return Result;

    // Use the full match seed, theme and dimensions, not the simulation's RNG.
    const uint32 Seed = uint32(MatchSeed) ^ uint32(MatchSeed >> 32) ^
        (uint32(Theme) * 2246822519u) ^ (uint32(Width) * 73856093u) ^ (uint32(Height) * 19349663u);
    FRandomStream Random(static_cast<int32>(Seed));
    const int32 Count = FMath::Clamp(FMath::RoundToInt((Width + Height) * Density), 1, FMath::Min(Maximum, 64));
    const float Outer = UAWArenaThemeAsset::SceneMarginCells;
    // Try each asset before selecting repeats. Randomize the order independently of the match.
    TArray<int32> Bag;
    for (int32 I = 0; I < Shapes.Num(); ++I) Bag.Add(I);
    for (int32 I = Bag.Num() - 1; I > 0; --I) Bag.Swap(I, Random.RandRange(0, I));

    for (int32 N = 0; N < Count; ++N)
    {
        const int32 ShapeIndex = N < Bag.Num() ? Bag[N] : Random.RandRange(0, Shapes.Num() - 1);
        const FAWSceneryShape& Shape = Shapes[ShapeIndex];
        const float Radius = FMath::Max(Shape.RadiusCells, 0.04f);
        const float Inner = InnerClearanceCells + Radius;
        const float MaxCenter = Outer - Radius;
        if (Inner >= MaxCenter) continue;

        // Rejection sampling keeps the complete footprint in the exterior ring.
        // Near-side scenery is kept short so it cannot hide the arena from the camera.
        for (int32 Attempt = 0; Attempt < 64; ++Attempt)
        {
            const int32 Side = Random.RandRange(0, Shape.HeightCells <= 0.72f ? 3 : 2);
            const float Distance = Random.FRandRange(Inner, MaxCenter);
            FVector2D P;
            if (Side == 0)      P = FVector2D(Width + Distance, Random.FRandRange(-Outer + Radius, Height + Outer - Radius));
            else if (Side == 1) P = FVector2D(Random.FRandRange(0.f, float(Width)), -Distance);
            else if (Side == 2) P = FVector2D(Random.FRandRange(0.f, float(Width)), Height + Distance);
            else                P = FVector2D(-Distance, Random.FRandRange(-Outer + Radius, Height + Outer - Radius));

            // Use circular footprints so yaw cannot cause an overlap or intrude on the board.
            bool bOverlaps = false;
            for (const FAWSceneryPlacement& Previous : Result)
            {
                const double Gap = Radius + Previous.RadiusCells + SeparationCells;
                if (FVector2D::DistSquared(P, Previous.Position) < Gap * Gap)
                {
                    bOverlaps = true;
                    break;
                }
            }
            if (bOverlaps) continue;

            // A few 90-degree rotations keep houses and equipment aligned to arena edges.
            Result.Add({ShapeIndex, P, Radius, float(Random.RandRange(0, 3) * 90)});
            break;
        }
    }
    return Result;
}

bool UAWArenaSceneryComponent::SampleTriangleHeight(const FVector& A, const FVector& B, const FVector& C,
                                                     const FVector2D& P, double& OutHeight)
{
    const FVector2D AB(B.X - A.X, B.Y - A.Y), AC(C.X - A.X, C.Y - A.Y);
    const FVector2D AP(P.X - A.X, P.Y - A.Y);
    const double Denominator = AB.X * AC.Y - AB.Y * AC.X;
    if (FMath::IsNearlyZero(Denominator)) return false;
    // Keep the divisor non-zero even when an optimized unity build folds
    // a constant degenerate-triangle test into the caller.
    const double SafeDenominator = Denominator < 0.0 ?
        FMath::Min(Denominator, -UE_DOUBLE_SMALL_NUMBER) :
        FMath::Max(Denominator, UE_DOUBLE_SMALL_NUMBER);
    const double U = (AP.X * AC.Y - AP.Y * AC.X) / SafeDenominator;
    const double V = (AB.X * AP.Y - AB.Y * AP.X) / SafeDenominator;
    if (U < -1.e-6 || V < -1.e-6 || U + V > 1.0 + 1.e-6) return false;
    OutHeight = A.Z + U * (B.Z - A.Z) + V * (C.Z - A.Z);
    return true;
}

void UAWArenaSceneryComponent::Rebuild(int32 Width, int32 Height, uint64 MatchSeed,
    EAWArenaTheme Theme, const UAWArenaThemeAsset* Art, const UStaticMeshComponent* Terrain)
{
    ClearInstances();
    if (!GetOwner() || !Art || Art->SceneryEntries.IsEmpty() || Width <= 0 || Height <= 0)
        return;

    const TArray<FTerrainTriangle> Triangles = ReadTerrain(Terrain);
    if (Triangles.IsEmpty())
    {
        UE_LOG(LogAutomataVisual, Warning, TEXT("AW scenery skipped: terrain CPU geometry unavailable"));
        return; // Never place floating props when the terrain data is missing.
    }

    const float CellSize = AWVisualConfig::CellSize;
    const float SizeFactor = FMath::Clamp(float(FMath::Min(Width, Height)) / 16.f, 0.82f, 1.0f);
    struct FMeshShape { UStaticMesh* Mesh; FBox Bounds; float Scale; };
    TArray<FMeshShape> Meshes;
    TArray<FAWSceneryShape> Shapes;
    for (const FAWArenaSceneryEntry& Entry : Art->SceneryEntries)
    {
        if (!Entry.Mesh) continue;
        const FBox Bounds = Entry.Mesh->GetBoundingBox();
        const FVector Extents = Bounds.GetExtent();
        const double Radius = FVector2D(Extents.X, Extents.Y).Size();
        const double HeightUU = Bounds.GetSize().Z;
        if (Radius <= KINDA_SMALL_NUMBER || HeightUU <= KINDA_SMALL_NUMBER) continue;
        // Normalize imported assets by actual dimensions: source unit systems may differ.
        const float Scale = float(FMath::Min(
            double(FMath::Clamp(Entry.RadiusCells, 0.08f, 0.95f) * CellSize * SizeFactor) / Radius,
            double(FMath::Max(0.1f, Entry.MaxHeightCells) * CellSize * SizeFactor) / HeightUU)) * UAWArenaThemeAsset::SceneryVisualScale;
        Meshes.Add({Entry.Mesh.Get(), Bounds, Scale});
        Shapes.Add({float(Radius * Scale / CellSize), float(HeightUU * Scale / CellSize)});
    }

    const TArray<FAWSceneryPlacement> Layout = GenerateLayout(
        Width, Height, MatchSeed, Theme, Shapes, Art->SceneryDensity, Art->MaxSceneryCount);
    TMap<UStaticMesh*, UInstancedStaticMeshComponent*> Batches;
    const FVector Origin = GetOwner()->GetActorLocation();
    int32 Placed = 0;
    for (const FAWSceneryPlacement& P : Layout)
    {
        const FMeshShape& Shape = Meshes[P.ShapeIndex];
        const FVector2D XY(Origin.X + P.Position.X * CellSize, Origin.Y + P.Position.Y * CellSize);
        double Z = 0.0;
        if (!GroundHeight(Triangles, XY, Z)) continue;
        // Sink the base slightly into the lowest point under its footprint. A tree or
        // crate stays upright, but never hovers over a downhill terrain triangle.
        const double CenterZ = Z;
        const double Footprint = P.RadiusCells * CellSize * 0.65;
        for (const FVector2D& Offset : {FVector2D(Footprint,0), FVector2D(-Footprint,0),
                                       FVector2D(0,Footprint), FVector2D(0,-Footprint)})
        {
            double EdgeZ;
            if (GroundHeight(Triangles, XY + Offset, EdgeZ))
                Z = FMath::Min(Z, EdgeZ);
        }

        // Avoid burying tall landmarks when a footprint straddles a dip.
        Z = FMath::Max(Z, CenterZ - 12.0);

        UInstancedStaticMeshComponent*& Component = Batches.FindOrAdd(Shape.Mesh);
        if (!Component)
        {
            Component = NewObject<UInstancedStaticMeshComponent>(GetOwner(), NAME_None, RF_Transient);
            Component->SetMobility(EComponentMobility::Movable);
            Component->SetStaticMesh(Shape.Mesh);
            Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Component->SetGenerateOverlapEvents(false);
            Component->SetCanEverAffectNavigation(false);
            Component->SetIsReplicated(false);
            Component->SetupAttachment(GetOwner()->GetRootComponent());
            GetOwner()->AddInstanceComponent(Component);
            Component->RegisterComponent();
            Instances.Add(Component);
        }

        const FQuat Rotation(FRotator(0.f, P.Yaw, 0.f));
        const FVector Center = Shape.Bounds.GetCenter();
        const FVector PivotOffset = Rotation.RotateVector(FVector(Center.X, Center.Y, Shape.Bounds.Min.Z) * Shape.Scale);
        const FVector Position = FVector(XY.X, XY.Y, Z - 1.5) - PivotOffset;
        Component->AddInstance(FTransform(Rotation, Position, FVector(Shape.Scale)), true);
        ++Placed;
    }
    UE_LOG(LogAutomataVisual, Display, TEXT("AW scenery: placed %d/%d mesh instances for theme %d (%dx%d)"),
        Placed, Layout.Num(), int32(Theme), Width, Height);
}

void UAWArenaSceneryComponent::ClearInstances()
{
    for (UInstancedStaticMeshComponent* Component : Instances)
        if (IsValid(Component)) Component->DestroyComponent();
    Instances.Reset();
}

void UAWArenaSceneryComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    ClearInstances();
    Super::EndPlay(EndPlayReason);
}
