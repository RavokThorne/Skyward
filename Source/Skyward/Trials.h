#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Trials.generated.h"

enum class ETrial : uint8 { Rings, Courier, Skim, Dive };
enum class EStage : uint8 { Off, Ready, Go, Done };

struct FTrial
{
    const TCHAR* Id;                 // save key, never change
    const TCHAR* Name;
    const TCHAR* Brief;
    ETrial Kind;
    FVector Start;
    double Yaw;
    TArray<FVector> Path;
    float Gold,Silver,Bronze;        // seconds, or metres for a skim
    float Limit;                     // seconds
};

// Optional challenges beside the story. The 18 fragments are left exactly as they were.
UCLASS()
class ATrials : public AActor
{
    GENERATED_BODY()
public:
    ATrials();
    void BeginPlay() override;
    void Tick(float Dt) override;
    static const TArray<FTrial>& All();
    void Begin(int32 Index);
    void Quit();                     // back to where the player was before the mission
    bool Rescue();                   // out of bounds: return to the last ring
    bool Active() const {return Stage!=EStage::Off;}
    const FTrial& Now() const {return All()[Index];}
    bool Metres() const {return Now().Kind==ETrial::Skim;}
    static bool Metres(int32 I) {return All()[I].Kind==ETrial::Skim;}
    float Score() const {return Metres()?Low:Clock;}
    static int32 Medal(int32 I,float Value);      // 0 none, 1 bronze, 2 silver, 3 gold
    static FString Text(int32 I,float Value);
    FVector Goal() const;
    void Rig() {Finish(true);}       // test hook
    void Test(class AWanderer* Hero,float Dt);
    int32 Index=0, Step=0;
    EStage Stage=EStage::Off;
    float Clock=0, Count=0, Low=0, Height=-1, Since=99;
    bool Failed=false, Record=false, Carrying=false;
    TArray<float> Best;              // below zero: not finished yet
private:
    void Finish(bool Won);
    void Advance(AWanderer* Hero);
    void Mark();
    FVector Facing(int32 I) const;
    FVector Before=FVector::ZeroVector, Home=FVector::ZeroVector;
    double HomeYaw=0;
    bool HomeFlying=false;
    float Spin=0;
    UPROPERTY() TArray<TObjectPtr<class UProceduralMeshComponent>> Hoops;
    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> Shaft;
    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> Parcel;
};
