#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "AWVisualTypes.h"

/** Shared art direction for presentation-only AW-80 terminal geometry. */
namespace AWRetro
{
    inline const FLinearColor Phosphor(0.12f, 0.85f, 0.36f);
    inline const FLinearColor Amber(1.f, 0.42f, 0.065f);
    inline const FLinearColor Cyan(0.07f, 0.76f, 0.92f);
    inline const FLinearColor Magenta(0.83f, 0.08f, 0.38f);
    inline const FLinearColor Steel(0.045f, 0.065f, 0.075f);

    /** Batched, non-colliding planar rectangles for light strips and terminal-style effects. */
    struct FPanels
    {
        TArray<FVector> Vertices;
        TArray<int32> Triangles;
        TArray<FVector> Normals;
        TArray<FVector2D> UVs;
        TArray<FColor> Colors;

        void Rect(float X0, float Y0, float X1, float Y1, float Z)
        {
            const int32 I = Vertices.Num();
            Vertices.Append({FVector(X0, Y0, Z), FVector(X1, Y0, Z), FVector(X1, Y1, Z), FVector(X0, Y1, Z)});
            Triangles.Append({I, I+1, I+2, I, I+2, I+3});
            Normals.Append({FVector::UpVector, FVector::UpVector, FVector::UpVector, FVector::UpVector});
            UVs.Append({FVector2D(0,0), FVector2D(1,0), FVector2D(1,1), FVector2D(0,1)});
            Colors.Append({FColor::White, FColor::White, FColor::White, FColor::White});
        }

        void Apply(UProceduralMeshComponent *Mesh, int32 Section, const FLinearColor &Color, float Intensity, float Opacity = 0.9f) const
        {
            if (!Mesh || Vertices.IsEmpty())
                return;
            Mesh->CreateMeshSection(Section, Vertices, Triangles, Normals, UVs, Colors, TArray<FProcMeshTangent>(), false);
            if (UMaterialInterface *Effect = LoadObject<UMaterialInterface>(nullptr, AWVisualAssets::M_Effect))
            {
                UMaterialInstanceDynamic *Material = UMaterialInstanceDynamic::Create(Effect, Mesh);
                Material->SetVectorParameterValue(TEXT("EmissiveColor"), Color * Intensity);
                Material->SetScalarParameterValue(TEXT("Opacity"), Opacity);
                Mesh->SetMaterial(Section, Material);
            }
        }
    };
}
