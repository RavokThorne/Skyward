#pragma once
#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"

// Smooth, textured surfaces built from point grids. Used for terrain, cliffs and water.
struct FSkin
{
    TArray<FVector> V,N;
    TArray<int32> I;
    TArray<FLinearColor> C;
    TArray<FVector2D> U;
    struct FPoint { FVector P=FVector::ZeroVector; FLinearColor C=FLinearColor(0,0,1); FVector2D U=FVector2D::ZeroVector; bool Skip=false; };
    // Faces point along (next row) x (next column). Closed grids share normals across the seam.
    void Grid(int Rows,int Cols,TFunctionRef<FPoint(int,int)> At,bool Closed=false);
    // Splits the sheet into sectors. One very large physics mesh can come out empty, smaller ones do not.
    TArray<FSkin> Wedges(FVector Mid,int Count) const;
    void Finish(UProceduralMeshComponent* Mesh,const TCHAR* Material,bool Solid,bool Shadow) const;
};

// The shape of each island. One function answers "how high is the ground here" for the mesh, plants and collision alike.
namespace Shape
{
    extern const FVector Centers[3];
    extern const double Radii[3];
    constexpr double Water=-28, FallAngle=2.57;
    double Rim(int K,double Angle);
    double Pond(int K,FVector2D Q);      // 0 dry .. 1 deep
    double Paved(int K,FVector2D Q);     // 0 grass .. 1 flagstones
    double Ground(int K,FVector2D Q);    // local height
    void Island(FSkin& Skin,int K);
    void Distant(FSkin& Skin,FVector P,double Radius,int Seed);
    void Horizon(FRandomStream& R,int I,FVector& P,double& Radius);   // where the far islands sit
    void Steps(FSkin& Skin,FVector P);
    void Pool(FSkin& Skin);
    void Falls(FSkin& Skin);
}
