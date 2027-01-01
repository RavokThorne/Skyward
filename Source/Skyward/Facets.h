#pragma once
#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"

// Palette constants are sRGB. The vertex buffer stores linear values for the three Sky materials.
inline FLinearColor Ink(uint32 Hex)
{
    return FLinearColor::FromSRGBColor(FColor(Hex>>16,Hex>>8,Hex,255));
}
inline FVector Radial(double Angle) { return FVector(FMath::Cos(Angle),FMath::Sin(Angle),0); }

struct FFacets
{
    TArray<FVector> V,N;
    TArray<int32> Indices;
    TArray<FLinearColor> Colors;
    void Tri(FVector A,FVector B,FVector C,FLinearColor Tint)
    {
        FVector Normal=FVector::CrossProduct(B-A,C-A).GetSafeNormal();
        if(Normal.IsNearlyZero()) return;
        int32 I=V.Num();
        V.Add(A); V.Add(B); V.Add(C);
        Indices.Add(I); Indices.Add(I+2); Indices.Add(I+1);
        for(int J=0;J<3;J++){N.Add(Normal); Colors.Add(Tint);}
    }
    void Quad(FVector A,FVector B,FVector C,FVector D,FLinearColor Tint)
    {
        Tri(A,B,C,Tint); Tri(A,C,D,Tint);
    }
    void Column(FVector P,double Height,double Base,double Top,int S,FLinearColor Tint)
    {
        FVector Q=P+FVector(0,0,Height);
        for(int I=0;I<S;I++)
        {
            FVector A=Radial(2*PI*I/S),B=Radial(2*PI*(I+1)/S);
            Quad(P+A*Base,P+B*Base,Q+B*Top,Q+A*Top,Tint);
            Tri(Q,Q+A*Top,Q+B*Top,Tint*1.08f);
            Tri(P,P+B*Base,P+A*Base,Tint*.8f);
        }
    }
    void Oval(FVector P,FVector R,FLinearColor Tint,int S=7,int Rings=4)
    {
        auto At=[&](int I,int J){
            double A=PI*(double(J)/Rings-.5);
            return P+R*(Radial(2*PI*I/S)*FMath::Cos(A)+FVector(0,0,FMath::Sin(A)));
        };
        for(int J=0;J<Rings;J++) for(int I=0;I<S;I++)
            Quad(At(I,J),At(I+1,J),At(I+1,J+1),At(I,J+1),Tint*(.73f+.35f*J/(Rings-1)));
    }
    void Block(FVector P,FVector R,FLinearColor Tint,double Angle=0)
    {
        FVector X=Radial(Angle)*R.X, Y=Radial(Angle+PI/2)*R.Y,Z(0,0,R.Z);
        for(int I=0;I<3;I++)
        {
            Quad(P+Z-X-Y,P+Z+X-Y,P+Z+X+Y,P+Z-X+Y,Tint);
            Quad(P-Z-X+Y,P-Z+X+Y,P-Z+X-Y,P-Z-X-Y,Tint);
            Swap(X,Y); Swap(Y,Z);
        }
    }
    void Finish(UProceduralMeshComponent* Mesh,const TCHAR* Material,bool Solid=false)
    {
        Mesh->SetCollisionEnabled(Solid?ECollisionEnabled::QueryAndPhysics:ECollisionEnabled::NoCollision);
        if(Solid) Mesh->SetCollisionResponseToAllChannels(ECR_Block);
        Mesh->CreateMeshSection_LinearColor(0,V,Indices,N,TArray<FVector2D>(),Colors,TArray<FProcMeshTangent>(),Solid,false);
        auto Mat=LoadObject<UMaterialInterface>(nullptr,Material);
        ensure(Mat);
        Mesh->SetMaterial(0,Mat);
        if(!Solid) Mesh->SetCastShadow(false);
    }
};
