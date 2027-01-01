#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameModeBase.h"
#include "Flight.generated.h"

UCLASS()
class ASkyMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ASkyMode();
    void StartPlay() override;
};

// How the player aims. Mouse and stick are independent, and so are the two axes.
struct FAim
{
    float MouseX=1, MouseY=1, StickX=1, StickY=1;
    float Curve=1.4f;          // 1 = linear; higher gives finer control near the middle
    bool Invert=false;
    int32 Smooth=1;            // 0 none, 1 light, 2 cinematic
};

UCLASS()
class AWanderer : public ACharacter
{
    GENERATED_BODY()
public:
    static constexpr float Cruise=1600, Sprint=4500, Soar=2200, Burst=6500;
    AWanderer();
    void SetupPlayerInputComponent(UInputComponent* Input) override;
    void Tick(float Dt) override;
    void Landed(const FHitResult& Hit) override;
    void ResetFlight();
    void Place(FVector At,double Yaw,bool Fly);
    void Toggle();
    void Press(int32 Action);
    void Release(int32 Action);
    void Probe(float Dt);
    void Sound(int32 Id);
    bool Flying() const;
    bool Held[10]={};
    bool Frozen=false, Pad=false;
    bool Pinned=false;                       // held in place during a countdown; looking around still works
    FAim Aim;
    void ApplyAim();
    float Age=0, Pulse=0, CameraScale=1;
    float SinceLaunch=99;
    bool Shake=true;
    FVector LaunchFrom=FVector::ZeroVector,Tremor=FVector::ZeroVector;
    FRotator Jolt=FRotator::ZeroRotator;
    float Lens() const;

    // Impact frames: a short freeze and one ink-style flash. One pulse, never a strobe.
    bool Impacts=true;
    void Impact(float Power,float Hold);
    void TickImpact();
    float ImpactAge=99, ImpactPower=0, ImpactHold=0, Flash=0;
    bool Slowed=false;
    int32 Warm=0;
    UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> Ink;

    // Pose and wings.
    void Pose(float Dt,float Side);
    void Trails(float Dt);
    void Steps(float Dt,float Bob);          // legs: planted steps on the ground, trailing in the air
    void Dressed();                          // called once the models are attached
    float Lean=0, Bank=0, TurnRate=0, LastYaw=0, Momentum=0, Sweep=0;
    float WingAngle[2]={68,68}, WingSpeed[2]={0,0}, FlapPhase=0, BuffetPhase=0;
    float Gait=0, Planted=1, Aloft=0, Pacing=0;   // step cycle 0..1, blend weights for ground and flight, how much of a step to take
    bool Down[2]={true,true};                // is this foot carrying weight
    UPROPERTY() TObjectPtr<class UStaticMeshComponent> Shin[2];
    UPROPERTY() TObjectPtr<class UStaticMeshComponent> Foot[2];
    TArray<FVector> Wake[2];
    TArray<float> WakePower;
    float LinePhase=0, LinePower=0;
    UPROPERTY() TArray<TObjectPtr<class UMaterialInstanceDynamic>> Plumes;
    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> Ribbon;
    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> Lines;
    UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> LineInk;

    float Master=.8f,Effects=.75f,Music=.5f;
    void Score(float Dt);
    UPROPERTY() TObjectPtr<class UAudioComponent> ScoreLoop;
    float ScoreLevel=0,ScoreRetry=0;
    void AirSound();
    UPROPERTY() TObjectPtr<class USoundWaveProcedural> Wind;
    UPROPERTY() TObjectPtr<class UAudioComponent> AirLoop;
    float Low=0,Mid=0;
    int64 Sample=0;
    float LastSpeed=0,LastFall=0;
    UPROPERTY() TObjectPtr<class USpringArmComponent> Boom;
    UPROPERTY() TObjectPtr<class UCameraComponent> View;
    UPROPERTY() TObjectPtr<class UInputMappingContext> Keys;
    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> Body;
    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> Left;
    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> Right;
};
