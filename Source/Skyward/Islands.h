#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Components/PrimitiveComponent.h"
#include "Islands.generated.h"

// Invisible blocking body made of simple shapes.
UCLASS()
class USolidComponent : public UPrimitiveComponent
{
    GENERATED_BODY()
public:
    void Build(const struct FKAggregateGeom& Shapes);
    class UBodySetup* GetBodySetup() override { return Setup; }
    FBoxSphereBounds CalcBounds(const FTransform& Where) const override;
    UPROPERTY() TObjectPtr<class UBodySetup> Setup;
};

UCLASS()
class AIslands : public AActor
{
    GENERATED_BODY()
public:
    AIslands();
    void BeginPlay() override;
    void Tick(float Dt) override;
    class UProceduralMeshComponent* Part(FVector P=FVector::ZeroVector);
    bool Baked(const FString& Name,FVector P);
    void Scatter(const TCHAR* Name,const TArray<FTransform>& At,int32 Cull,bool Shadow,int Region);
    void Tour(class AWanderer* Player);
    void Show(AWanderer* Player);
    void Stroll(class AWanderer* Player);
    static FVector Fragment(int I);
    UPROPERTY() TObjectPtr<class USkyLightComponent> Ambient;
    UPROPERTY() TArray<TObjectPtr<class UProceduralMeshComponent>> Rings;
    UPROPERTY() TArray<TObjectPtr<class UMaterialInstanceDynamic>> Gusts;
    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> Motes;
    int Drawn=0;
    double Time=0;
    void Plant();
    void UpdateJourney(class AWanderer* Player,float Dt);
    void VerifyJourney(AWanderer* Player);
    void Profile(AWanderer* Player);
    FVector Guide(FVector From) const;
    void Restart();
    UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> Gems;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Dust;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> SunGate;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Flocks;
    TArray<FVector> Spots;
    int Count=0;
    bool Won=false;
    float Flash=0;
    FString Location;
    UPROPERTY() TObjectPtr<class ATrials> Runs;
    bool Waiting=false;
};
