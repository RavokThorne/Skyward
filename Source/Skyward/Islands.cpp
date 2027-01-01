#include "Islands.h"
#include "Flight.h"
#include "InputKeyEventArgs.h"
#include "Horizon.h"
#include "Trials.h"
#include "EngineUtils.h"
#include "Facets.h"
#include "Engine/DirectionalLight.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/LocalFogVolumeComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "UnrealClient.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#include "Scenery.h"
#include "PhysicsEngine/BodySetup.h"
#include "Engine/SkyLight.h"
#include "Components/SkyLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
const TCHAR* Dawn=TEXT("/Game/Sky/Dawn.Dawn");
const TCHAR* Beacon=TEXT("/Game/Sky/Beacon.Beacon");
#define LOOK(Name) TEXT("/Game/Sky/Look/" Name "." Name)
const FVector Z(0,0,1);
using Shape::Centers;
using Shape::Radii;
const FLinearColor Slate=Ink(0x504764), Marble=Ink(0xe6bf96), Gold=Ink(0xffbf49);

UStaticMesh* Model(const TCHAR* Name)
{
    auto Mesh=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Sky/Look/Kit/%s.%s"),Name,Name));
    ensure(Mesh);
    return Mesh;
}
UStaticMeshComponent* Attach(AActor* Owner,USceneComponent* Parent,const TCHAR* Name,const FTransform& Where)
{
    auto M=NewObject<UStaticMeshComponent>(Owner);
    M->SetMobility(EComponentMobility::Movable);
    M->SetStaticMesh(Model(Name));
    M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    M->SetupAttachment(Parent);
    M->SetRelativeTransform(Where);
    M->RegisterComponent();
    return M;
}
void Dress(AWanderer* Player)
{
    Attach(Player,Player->Body,TEXT("Hero"),FTransform::Identity);
    for(int J=0;J<2;J++)
    {
        const FTransform Ankle(FVector(0,J?13:-13,-74));
        Player->Shin[J]=Attach(Player,Player->Body,TEXT("Shin"),Ankle);
        Player->Foot[J]=Attach(Player,Player->Body,TEXT("Foot"),Ankle);
    }
    for(int S:{-1,1})
    {
        auto Side=S<0?Player->Left:Player->Right;
        Side->SetRelativeLocation({-26,17.*S,18});
        Side->SetRelativeScale3D(FVector(.38));
        Side->SetRelativeRotation(FRotator(0,0,68*S));
        Attach(Player,Side,TEXT("Wing"),FTransform(FRotator::ZeroRotator,FVector(-19,14*S,21),FVector(1,-S,1)));
    }
    Player->Dressed();
}
// Hidden colliders are plain boxes, capsules and spheres gathered in one body per island.
struct FSolid
{
    FKAggregateGeom Shapes;
    void Box(FVector P,FVector Half,double Angle)
    {
        FKBoxElem E(Half.X*2,Half.Y*2,Half.Z*2);
        E.Center=P;
        E.Rotation=FRotator(0,FMath::RadiansToDegrees(Angle),0);
        Shapes.BoxElems.Add(E);
    }
    void Post(FVector Foot,double Height,double Radius)
    {
        // The rounded ends sit below the ground and above the top, so the full height is straight.
        FKSphylElem E(Radius,Height);
        E.Center=Foot+Z*Height*.5;
        Shapes.SphylElems.Add(E);
    }
    void Ball(FVector P,double Radius)
    {
        FKSphereElem E(Radius);
        E.Center=P;
        Shapes.SphereElems.Add(E);
    }
};
// The visible arch has the same envelope.
void Arch(FSolid& Solid,FVector P,double A,double Scale)
{
    const FVector Y=Radial(A+PI/2);
    for(int S:{-1,1})
    {
        const FVector Base=P+Y*(360*S*Scale);
        Solid.Box(Base+Z*315*Scale,FVector(96,96,340)*Scale,A);
        for(int J:{0,1,5,6}) Solid.Box(Base+Z*(J*103+35)*Scale,FVector(128,128,29)*Scale,A);
    }
    Solid.Box(P+Z*706*Scale,FVector(121,555,64)*Scale,A);
    Solid.Box(P+Z*810*Scale,FVector(152,598,48)*Scale,A);
}
}

void USolidComponent::Build(const FKAggregateGeom& Shapes)
{
    Setup=NewObject<UBodySetup>(this);
    Setup->CollisionTraceFlag=CTF_UseSimpleAsComplex;
    Setup->bNeverNeedsCookedCollisionData=true;
    Setup->AggGeom=Shapes;
    Setup->CreatePhysicsMeshes();
    SetMobility(EComponentMobility::Movable);
    SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    SetCollisionObjectType(ECC_WorldStatic);
    SetCollisionResponseToAllChannels(ECR_Block);
}
FBoxSphereBounds USolidComponent::CalcBounds(const FTransform& Where) const
{
    return Setup?FBoxSphereBounds(Setup->AggGeom.CalcAABB(Where)):FBoxSphereBounds(Where.GetLocation(),FVector(1),1);
}

AIslands::AIslands()
{
    PrimaryActorTick.bCanEverTick=true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Origin")));
}
UProceduralMeshComponent* AIslands::Part(FVector P)
{
    auto M=NewObject<UProceduralMeshComponent>(this);
    M->SetupAttachment(RootComponent);
    M->SetRelativeLocation(P);
    M->RegisterComponent();
    return M;
}

bool AIslands::Baked(const FString& Name,FVector P)
{
    // Terrain saved by USkyBake. The live mesh is the fallback when an asset is missing.
    auto Mesh=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Sky/Look/Land/%s.%s"),*Name,*Name));
    if(!Mesh || FParse::Param(FCommandLine::Get(),TEXT("SkyLive"))) return false;
    auto M=NewObject<UStaticMeshComponent>(this);
    M->SetMobility(EComponentMobility::Movable);
    M->SetStaticMesh(Mesh);
    M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    M->SetupAttachment(RootComponent);
    M->SetRelativeLocation(P);
    M->RegisterComponent();
    return true;
}

void AIslands::Scatter(const TCHAR* Name,const TArray<FTransform>& At,int32 Cull,bool Shadow,int Region)
{
    if(At.IsEmpty()) return;
    auto M=NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
    auto Mesh=Model(Name);
    M->SetMobility(EComponentMobility::Movable);
    M->SetStaticMesh(Mesh);
    M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    M->SetCastShadow(Shadow);
    M->SetupAttachment(RootComponent);
    if(Cull) M->SetCullDistances(Cull*7/10,Cull);
    // Each island has its own foliage palette.
    const TCHAR* Suffix[]={TEXT("A"),TEXT("B"),TEXT("C")};
    for(const TCHAR* Slot:{TEXT("Leaf"),TEXT("LeafCore")})
    {
        const int Index=Mesh->GetMaterialIndex(Slot);
        if(Index==INDEX_NONE) continue;
        const FString Tone=FString(Slot)+Suffix[Region];
        M->SetMaterial(Index,LoadObject<UMaterialInterface>(nullptr,*FString::Printf(TEXT("/Game/Sky/Look/%s.%s"),*Tone,*Tone)));
    }
    // Blades and petals are lit by the scene but are too fine to bounce light themselves.
    // Closed canopies would also hide the sky from their own leaves; the leaf material already carries that shading.
    const bool Canopy=Mesh->GetMaterialIndex(TEXT("Leaf"))!=INDEX_NONE && !FParse::Param(FCommandLine::Get(),TEXT("SkyDense"));
    if(!Shadow || Canopy) {M->bAffectDistanceFieldLighting=false;M->bAffectDynamicIndirectLighting=false;M->bVisibleInRayTracing=false;}
    M->RegisterComponent();
    M->AddInstances(At,false,true);
}

void AIslands::BeginPlay()
{
    Super::BeginPlay();
    auto Player=CastChecked<AWanderer>(GetWorld()->GetFirstPlayerController()->GetPawn());
    const double Began=FPlatformTime::Seconds();
    Dress(Player);
    // The light comes from the sun you can see: low, warm, and in front of you at the start.
    auto Sun=GetWorld()->SpawnActor<ADirectionalLight>();
    auto Light=CastChecked<UDirectionalLightComponent>(Sun->GetLightComponent());
    Light->SetMobility(EComponentMobility::Movable);
    Sun->SetActorRotation(FRotator(-24,205,0));
    Light->SetIntensity(6.2f);
    Light->SetSpecularScale(.55f);
    Light->SetLightColor(FLinearColor(1,.74f,.50f));
    Light->SetDynamicShadowDistanceMovableLight(26000);
    Light->SetDynamicShadowCascades(4);
    Light->SetCascadeDistributionExponent(2.6f);
    Light->SetEnableLightShaftBloom(true);
    Light->SetBloomScale(.055f);
    Light->SetBloomTint(FColor(255,196,140));
    auto Fog=GetWorld()->SpawnActor<AExponentialHeightFog>();
    auto F=Fog->GetComponent();
    F->SetMobility(EComponentMobility::Movable);
    Fog->SetActorLocation({0,0,-2500});
    F->SetFogDensity(.0075f);
    F->SetFogHeightFalloff(.08f);
    F->SetFogInscatteringColor(FLinearColor(.34f,.20f,.34f));
    F->SetDirectionalInscatteringColor(FLinearColor(.62f,.26f,.10f));
    F->SetDirectionalInscatteringExponent(6);
    F->SetStartDistance(3200);
    F->SetFogCutoffDistance(188000);
    F->SetVolumetricFog(true);

    FRandomStream R(14447);
    const FVector Origin(21000,5000,0);
    FSkin Heaven;
    Heaven.Grid(33,65,[&](int A,int B)
    {
        FSkin::FPoint O;
        const double P=PI*(A/32.-.5);
        O.P=Origin+260000*(Radial(2*PI*(B%64)/64)*FMath::Cos(P)+Z*FMath::Sin(P));
        return O;
    },true);
    auto Dome=Part();
    // The dome is the sky, so light rays must pass through it to the sky light.
    Dome->bVisibleInRayTracing=Dome->bAffectDynamicIndirectLighting=Dome->bAffectDistanceFieldLighting=false;
    Heaven.Finish(Dome,FParse::Param(FCommandLine::Get(),TEXT("SkyClear"))?Dawn:LOOK("Heaven"),false,false);
    UE_LOG(LogTemp,Display,TEXT("SKY_CLOUD %s"),*GetNameSafe(Dome->GetMaterial(0)));
    // Ambient light and reflections come from the painted sky.
    auto Air=GetWorld()->SpawnActor<ASkyLight>(FVector(21000,5000,9000),FRotator::ZeroRotator);
    Ambient=Air->GetLightComponent();
    Ambient->SetMobility(EComponentMobility::Movable);
    Ambient->bLowerHemisphereIsBlack=false;
    Ambient->SetIntensity(1.25f);
    auto Mist=[this](FVector P,float Scale,float Density,FLinearColor Glow)
    {
        auto Volume=NewObject<ULocalFogVolumeComponent>(this);
        Volume->SetupAttachment(RootComponent);
        Volume->SetRelativeLocation(P);
        Volume->SetRelativeScale3D(FVector(Scale));
        Volume->HeightFogExtinction=0;
        Volume->RadialFogExtinction=Density;
        Volume->FogEmissive=Glow;
        Volume->RegisterComponent();
    };
    for(int I=0;I<18;I++)
    {
        FVector P; double Wide;
        Shape::Horizon(R,I,P,Wide);
        if(Baked(FString::Printf(TEXT("Far%02d"),I),P)) continue;
        FSkin Far;
        Shape::Distant(Far,P,Wide,I+3);
        Far.Finish(Part(),LOOK("Land"),false,false);
    }

    for(int K=0;K<3;K++)
    {
        const FVector P=Centers[K];
        const double Radius=Radii[K];
        auto On=[&](FVector2D Q,double Sink=0){return P+FVector(Q.X,Q.Y,Shape::Ground(K,Q)-Sink);};
        auto Any=[&](double Reach){const double A=R.FRand()*2*PI;const double D=Reach*FMath::Sqrt(R.FRand());return FVector2D(FMath::Cos(A),FMath::Sin(A))*D*Shape::Rim(K,A);};
        auto Spin=[&](){return FRotator(0,R.FRandRange(0,360),0);};
        // What you see is what you stand on.
        FSkin Ground;
        Shape::Island(Ground,K);
        if(!Baked(FString::Printf(TEXT("Island%d"),K),P)) Ground.Finish(Part(),LOOK("Land"),false,true);
        for(const FSkin& Wedge:Ground.Wedges(P,16))
        {
            auto Floor=Part();
            Wedge.Finish(Floor,LOOK("Land"),true,false);
            Floor->SetVisibility(false);
        }
#if !UE_BUILD_SHIPPING
        {
            // Every spot on the island must stop a fall, at the height the plants use.
            int Tried=0,Held=0;
            double Worst=0;
            FString Where;
            for(double X=-Radius;X<=Radius;X+=137) for(double Y=-Radius;Y<=Radius;Y+=139)
            {
                const FVector2D Q(X,Y);
                if(Q.Size()>Shape::Rim(K,FMath::Atan2(Y,X))*.985) continue;
                FHitResult Hit;
                const FVector At=On(Q);
                ++Tried;
                if(!GetWorld()->LineTraceSingleByChannel(Hit,At+Z*400,At-Z*400,ECC_Pawn)) continue;
                ++Held;
                const double Off=FMath::Abs(Hit.ImpactPoint.Z-At.Z);
                if(Off>Worst){Worst=Off;Where=FString::Printf(TEXT("local=%s hit=%.0f ground=%.0f by=%s face=%d"),*Q.ToString(),Hit.ImpactPoint.Z-P.Z,At.Z-P.Z,*GetNameSafe(Hit.GetComponent()),Hit.FaceIndex);}
            }
            UE_LOG(LogTemp,Display,TEXT("SKY_FLOOR %s island=%d held=%d of %d worst=%.1f cm %s"),Held==Tried && Tried>1000 && Worst<45?TEXT("PASS"):TEXT("FAIL"),K,Held,Tried,Worst,*Where);
        }
#endif

        FSolid Solid;                        // hidden shapes that block the player and the camera
        TArray<FTransform> Arches,Columns,Trees[3],Bushes,Vines,Rocks[2],Glow[2],Grass[2],Blooms[3];
        TArray<FVector2D> Clear;             // places to keep open
        auto Gate=[&](FVector2D Q,double A,double Scale)
        {
            Arch(Solid,P+FVector(Q.X,Q.Y,0),A,Scale);
            Arches.Add(FTransform(FRotator(0,FMath::RadiansToDegrees(A),0),P+FVector(Q.X,Q.Y,0),FVector(Scale)));
            Clear.Add(Q);
            const FVector X=Radial(A),Y=Radial(A+PI/2);
            for(int S:{-1,1}) for(int J=0;J<3;J++)
                Vines.Add(FTransform(FRotator(0,FMath::RadiansToDegrees(A)+(J==1?180:0),0),P+FVector(Q.X,Q.Y,768*Scale)+(X*(J==1?133:-133)+Y*S*(440-J*85))*Scale,FVector(1,1.05,R.FRandRange(.75,1.55))*Scale));
        };
        for(int I=0;I<6;I++) Clear.Add(FVector2D(Fragment(K*6+I)-P));
        if(K==0) { Gate({680,0},0,1.33); Gate({-1600,-2650},-.55,.83); }
        if(K==1) Gate({750,-1500},-.5,1.2);
        if(K==2)
        {
            Gate({0,0},0,2.25);
            for(int S:{-1,1}) for(int J=-2;J<=2;J++)
            {
                const FVector Base=P+FVector(J*1180,S*1390,0);
                Solid.Post(Base,1640,176);
                Solid.Box(Base+Z*45,FVector(250,250,50),0);
                Columns.Add(FTransform(FRotator(0,J*36,0),Base));
                Glow[(J+2)%2].Add(FTransform(FRotator(0,J*51,0),Base+Z*1676,FVector(1.7,1.7,2.3)));
            }
            FSkin Steps;
            Shape::Steps(Steps,P);
            if(Baked(TEXT("Steps"),P)) {auto Floor=Part();Steps.Finish(Floor,LOOK("Stone"),true,false);Floor->SetVisibility(false);}
            else Steps.Finish(Part(),LOOK("Stone"),true,true);
            FFacets Rays;
            for(int J=0;J<52;J++)
            {
                FVector Axis(0,FMath::Cos(J*PI/26),FMath::Sin(J*PI/26));
                Rays.Oval(Axis*520,FVector(J%4==0?48:21),Gold,8,6);
                if(J%4==0)
                {
                    FVector Span=FVector::CrossProduct(Axis,FVector::ForwardVector)*26;
                    Rays.Tri(Axis*580-Span,Axis*580+Span,Axis*720,Gold);
                }
            }
            SunGate=Part(P+Z*825);
            Rays.Finish(SunGate,Beacon);
            SunGate->SetVisibility(false);
        }
        auto Open=[&](FVector2D Q,double Room){for(FVector2D C:Clear) if(FVector2D::DistSquared(C,Q)<Room*Room) return false;return Shape::Paved(K,Q)<.04 && Shape::Pond(K,Q)<.02;};

        TArray<FVector2D> Trunks;
        for(int I=0;I<420 && Trunks.Num()<46;I++)
        {
            const FVector2D Q=Any(.90);
            if(Q.Size()<Radius*.22 || !Open(Q,560)) continue;
            bool Tight=false;
            for(FVector2D T:Trunks) Tight|=FVector2D::DistSquared(T,Q)<430*430.;
            if(Tight) continue;
            Trunks.Add(Q);
            const double Scale=R.FRandRange(.62,1.35);
            Trees[I%3].Add(FTransform(FRotator(R.FRandRange(-3,3),R.FRandRange(0,360),R.FRandRange(-3,3)),On(Q,14),FVector(Scale,Scale,Scale*R.FRandRange(.92,1.14))));
            Solid.Post(On(Q,20),540*Scale,52*Scale);
        }
        for(int I=0;I<170;I++)
        {
            const FVector2D Q=Any(.95);
            if(Open(Q,300)) Bushes.Add(FTransform(Spin(),On(Q,12),FVector(R.FRandRange(.55,1.35))));
        }
        // Boulders gather along the lip and break up the falls.
        for(int I=0;I<74;I++)
        {
            const double A=R.FRand()*2*PI;
            const FVector2D Q=FVector2D(FMath::Cos(A),FMath::Sin(A))*Shape::Rim(K,A)*R.FRandRange(.80,.975);
            const bool Wet=Shape::Pond(K,Q)>.02;
            if((!Wet && !Open(Q,420)) || (Wet && I%3)) continue;
            const double Scale=R.FRandRange(.7,3.1);
            Rocks[I%2].Add(FTransform(FRotator(R.FRandRange(-25,25),R.FRandRange(0,360),R.FRandRange(-25,25)),On(Q,Scale*22),FVector(Scale,Scale,Scale*R.FRandRange(.7,1.1))));
            if(Scale>.95) Solid.Ball(On(Q,Scale*22),70*Scale);
        }
        for(int I=0;I<120;I++)
        {
            const FVector2D Q=Any(.93);
            if(Open(Q,260)) Rocks[I%2].Add(FTransform(FRotator(R.FRandRange(-40,40),R.FRandRange(0,360),0),On(Q,5),FVector(R.FRandRange(.10,.52))));
        }
        // Stone teeth under the island, and loose crags adrift around it.
        for(int I=0;I<26;I++)
        {
            const double A=I*2.4,S=R.FRandRange(2.6,6.4);
            Rocks[I%2].Add(FTransform(FRotator(0,R.FRandRange(0,360),0),P+Radial(A)*Radius*R.FRandRange(.18,.62)-Z*R.FRandRange(3000,4100),FVector(S,S,S*R.FRandRange(2.4,3.8))));
        }
        for(int I=0;I<15;I++)
        {
            const double A=I*2.4+K,S=R.FRandRange(1.2,4.6);
            if(K==1 && FMath::Abs(FMath::FindDeltaAngleRadians(Shape::FallAngle,A))<.8) continue;
            const FVector Q=P+Radial(A)*Radius*R.FRandRange(1.16,1.55)-Z*R.FRandRange(500,3100);
            Rocks[I%2].Add(FTransform(FRotator(R.FRandRange(-30,30),R.FRandRange(0,360),0),Q,FVector(S,S,S*1.25)));
            Solid.Ball(Q,82*S);
        }
        for(int J=0;J<16;J++)
        {
            const FVector2D Q=FVector2D(Radial(J*2.4))*Radius*.79;
            if(Shape::Pond(K,Q)>.1 || Shape::Paved(K,Q)>.3) continue;
            Glow[J%2].Add(FTransform(FRotator(0,J*77,0),On(Q,4),FVector(R.FRandRange(.8,1.9))));
        }
        for(int I=0;I<34000;I++)
        {
            const FVector2D Q=Any(.975);
            const double Lush=FMath::PerlinNoise2D(Q/760+FVector2D(K*31,7));
            const double Stone=Shape::Paved(K,Q);
            if(Stone>.42 || Shape::Pond(K,Q)>.03) continue;
            if(Lush<-.32 && I%3) continue;
            const double Edge=1-.45*FMath::Min(1.,Stone*2.4);
            const double Size=(1.05+.55*Lush)*R.FRandRange(.8,1.3)*Edge;
            const double Step=40,H=Shape::Ground(K,Q);
            const FVector Up=FVector(H-Shape::Ground(K,Q+FVector2D(Step,0)),H-Shape::Ground(K,Q+FVector2D(0,Step)),Step).GetSafeNormal();
            const FQuat Lean=FQuat::FindBetweenNormals(Z,FMath::Lerp(Z,Up,.8).GetSafeNormal())*FQuat(Z,R.FRand()*2*PI);
            const bool Tall=I%9==0 && Lush>.02;
            Grass[Tall].Add(FTransform(Lean,P+FVector(Q.X,Q.Y,H-1),FVector(1.25,1.25,1.15)*Size));
            const double Patch=FMath::PerlinNoise2D(Q/520+FVector2D(11,K*19+3));
            if(I%6==0 && Patch>.12) Blooms[int(FMath::Abs(FMath::PerlinNoise2D(Q/1300+FVector2D(K*5,2)))*14)%3].Add(FTransform(Lean,P+FVector(Q.X,Q.Y,H-1),FVector(R.FRandRange(.85,1.35))));
        }
        if(K==1)
        {
            FSkin Pool,Falls;
            Shape::Pool(Pool); Pool.Finish(Part(),LOOK("Pond"),false,false);
            Shape::Falls(Falls); Falls.Finish(Part(),LOOK("Cascade"),false,false);
            for(int J=0;J<5;J++)
            {
                const FVector Out=Radial(Shape::FallAngle+(J-2)*.17);
                Mist(P+Out*(Radius+620)-Z*3000,6,.16f,Ink(0xbfe9ff)*.30f);
                Mist(P+Out*(Radius+1250)-Z*7600,11,.45f,Ink(0xd8d0ff)*.34f);
            }
        }
        auto Hidden=NewObject<USolidComponent>(this);
        Hidden->Build(Solid.Shapes);
        Hidden->SetupAttachment(RootComponent);
        Hidden->RegisterComponent();
#if !UE_BUILD_SHIPPING
        {
            // Push the player's own body into every arch post, column and trunk from four sides. All of them must block.
            int Tried=0,Held=0,Inside=0;
            const auto Body=FCollisionShape::MakeCapsule(36,85);
            auto Poke=[&](FVector At,double Reach)
            {
                for(int J=0;J<4;J++)
                {
                    FHitResult Hit;
                    const FVector From=At+Radial(J*PI/2)*Reach;
                    // Starting inside a neighbouring boulder or trunk says nothing about this one.
                    if(Hidden->OverlapComponent(From,FQuat::Identity,Body)) {++Inside;continue;}
                    ++Tried;
                    const bool Block=Hidden->SweepComponent(Hit,From,At,FQuat::Identity,Body);
                    Held+=Block;
                    if(!Block) UE_LOG(LogTemp,Display,TEXT("SKY_GAP island=%d side=%d local=%s reach=%.0f"),K,J,*(At-P).ToString(),Reach);
                }
            };
            for(const FTransform& A:Arches) for(int S:{-1,1}) Poke(A.TransformPosition(FVector(0,360*S,300)),900);
            for(const FTransform& A:Columns) Poke(A.TransformPosition(FVector(0,0,300)),600);
            for(int J=0;J<3;J++) for(const FTransform& A:Trees[J]) Poke(A.GetLocation()+Z*120,300);
            UE_LOG(LogTemp,Display,TEXT("SKY_PROPS %s island=%d blocked=%d of %d skipped=%d shapes=%d"),Held==Tried && Tried>150?TEXT("PASS"):TEXT("FAIL"),K,Held,Tried,Inside,Solid.Shapes.GetElementCount());
        }
#endif

        Scatter(TEXT("Arch"),Arches,0,true,K);
        Scatter(TEXT("Column"),Columns,0,true,K);
        const TCHAR* Kinds[]={TEXT("TreeA"),TEXT("TreeB"),TEXT("TreeC")};
        for(int J=0;J<3;J++) Scatter(Kinds[J],Trees[J],0,true,K);
        Scatter(TEXT("Bush"),Bushes,16000,true,K);
        Scatter(TEXT("Ivy"),Vines,16000,true,K);
        Scatter(TEXT("RockA"),Rocks[0],0,true,K); Scatter(TEXT("RockB"),Rocks[1],0,true,K);
        Scatter(TEXT("CrystalA"),Glow[0],0,true,K); Scatter(TEXT("CrystalB"),Glow[1],0,true,K);
        Scatter(TEXT("GrassA"),Grass[0],7500,false,K); Scatter(TEXT("GrassB"),Grass[1],8500,false,K);
        Scatter(TEXT("Daisy"),Blooms[0],5500,false,K); Scatter(TEXT("Bell"),Blooms[1],5500,false,K); Scatter(TEXT("Star"),Blooms[2],5500,false,K);
        UE_LOG(LogTemp,Display,TEXT("SKY_SCENE island=%d trees=%d bushes=%d rocks=%d grass=%d flowers=%d"),K,Trunks.Num(),Bushes.Num(),Rocks[0].Num()+Rocks[1].Num(),Grass[0].Num()+Grass[1].Num(),Blooms[0].Num()+Blooms[1].Num()+Blooms[2].Num());
    }
    // Takeoff: two rings of air and a burst of bright motes, reused every launch.
    for(int J=0;J<2;J++)
    {
        FSkin Ring;
        Ring.Grid(2,2,[](int A,int B){FSkin::FPoint O;O.P=FVector(A*200-100,B*200-100,0);O.U=FVector2D(A,B);return O;});
        auto Part3=Part();
        Ring.Finish(Part3,LOOK("Gust"),false,false);
        Part3->SetVisibility(false);
        Gusts.Add(Part3->CreateDynamicMaterialInstance(0));
        Rings.Add(Part3);
    }
    FFacets Spark;
    for(int J=0;J<90;J++) Spark.Oval(Radial(J*2.4)*R.FRandRange(35,100)+Z*R.FRandRange(0,60),FVector(R.FRandRange(.25,.8)),Gold,4,2);
    Motes=Part();
    Spark.Finish(Motes,Beacon);
    Motes->SetVisibility(false);
    // Three distant flocks glide around the islands. Purely decorative, no collision.
    for(int K=0;K<3;K++)
    {
        FFacets Birds;
        for(int J=0;J<9;J++)
        {
            FVector P(-J*330.-90*(J%2),(J%2?-1:1)*((J+1)/2)*390.,60*FMath::Sin(J*1.9));
            for(int S:{-1,1})
            {
                Birds.Tri(P+FVector(70,0,0),P+FVector(-60,0,0),P+FVector(-30,S*150,48),Ink(0x4a4368));
                Birds.Tri(P+FVector(5,S*128,41),P+FVector(-60,S*128,41),P+FVector(-85,S*265,12),Ink(0x5b5078));
            }
        }
        auto Flock=Part();
        Birds.Finish(Flock,Dawn);
        Flock->SetCastShadow(false);
        Flocks.Add(Flock);
    }
    Plant();
    UE_LOG(LogTemp,Display,TEXT("SKY_WORLD three islands ready in %.2f s"),FPlatformTime::Seconds()-Began);
}

void AIslands::Tick(float Dt)
{
    Super::Tick(Dt);
    auto Wanderer=Cast<AWanderer>(GetWorld()->GetFirstPlayerController()->GetPawn());
    if(!Wanderer) return;
    Time+=Dt;
    UpdateJourney(Wanderer,Dt);
    VerifyJourney(Wanderer);
#if !UE_BUILD_SHIPPING
    // Pictures and timings start once the first view is complete.
    for(const TCHAR* Flag:{TEXT("SkyBench"),TEXT("SkyView"),TEXT("SkyTour"),TEXT("SkyShow"),TEXT("SkyWalk")})
    {
        const auto HUD=Cast<AHorizon>(GetWorld()->GetFirstPlayerController()->GetHUD());
        if(FParse::Param(FCommandLine::Get(),Flag) && (!HUD || !HUD->Settled || HUD->Veil>0)) return;
    }
    Profile(Wanderer);
    if(FParse::Param(FCommandLine::Get(),TEXT("SkyView")))
    {
        static int Frame=0;
        ++Frame;
        auto PC=GetWorld()->GetFirstPlayerController();
        if(Frame==180 || Frame==360)
        {
            auto Player=CastChecked<AWanderer>(PC->GetPawn());
            if(!Player->Flying()) Player->Toggle();
            Player->SetActorLocation(Frame==180?FVector(23100,-6000,4900):FVector(45300,23400,6400));
            PC->SetControlRotation(Frame==180?FRotator(-15,-37,0):FRotator(-14,0,0));
        }
        if(Frame==500) PC->SetControlRotation(FRotator(33,-50,0));
        if(Frame==150||Frame==320||Frame==490||Frame==600)
        {
            FString Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Vista%d.png"),Frame));
            FScreenshotRequest::RequestScreenshot(Path,false,false);
        }
        if(Frame==635) FPlatformMisc::RequestExit(false);
    }
    Tour(Wanderer);
    Show(Wanderer);
    Stroll(Wanderer);
#endif
    for(int I=0;I<Flocks.Num();I++)
    {
        double A=Time*(.045+.008*I)*(I==1?-1:1)+I*2.3, R=11500+I*2300;
        FVector P=Centers[I]+Radial(A)*R+Z*(4300+I*700+420*FMath::Sin(Time*.21+I));
        Flocks[I]->SetWorldLocationAndRotation(P,FRotator(3*FMath::Cos(Time*.21+I),FMath::RadiansToDegrees(A)+(I==1?-90:90),(I==1?-1:1)*9));
    }
    // Capture the sky once it has been drawn, then once more after its textures are fully loaded.
    if(++Drawn==3 || Drawn==90) Ambient->RecaptureSky();
    const float Age=Wanderer->SinceLaunch;
    for(int J=0;J<2;J++)
    {
        const float T=Age*1.25f-J*.16f;
        const bool Show=T>0 && T<1;
        Rings[J]->SetVisibility(Show);
        if(!Show) continue;
        Rings[J]->SetWorldLocation(Wanderer->LaunchFrom+Z*(6+J*95));
        Rings[J]->SetWorldScale3D(FVector(.6f+(J?3.6f:6.f)*(1-FMath::Square(1-T))));
        Gusts[J]->SetScalarParameterValue(TEXT("Power"),(J?.55f:.8f)*FMath::Square(1-T));
    }
    Motes->SetVisibility(Age<1.1f);
    if(Age<1.1f)
    {
        const float T=Age/1.1f;
        Motes->SetWorldLocationAndRotation(Wanderer->LaunchFrom+Z*(20+260*T-120*T*T),FRotator(0,T*70,0));
        Motes->SetWorldScale3D(FVector(.6f+4.2f*FMath::Sqrt(T),.6f+4.2f*FMath::Sqrt(T),1+5*T)*FMath::Max(.05f,1.f));
    }
}

FVector AIslands::Fragment(int I)
{
    const FVector Local[]={
        {-40,270,205},{1620,0,180},{-1950,-2400,275},{-3540,800,860},{950,3200,350},{4090,-850,1140},
        {-5510,5200,-1050},{-2030,1550,320},{740,-1500,280},{-2920,-2730,1720},{3700,1830,370},{1300,4750,1080},
        {-3400,130,300},{-1200,-1390,2440},{2900,950,380},{400,-3120,730},{3150,-2430,1240},{0,0,2670}
    };
    return Centers[I/6]+Local[I];
}

void AIslands::Plant()
{
    for(int I=0;I<18;I++)
    {
        const FVector Base=Fragment(I);
        Spots.Add(Base);
        auto Gem=Attach(this,RootComponent,TEXT("Shard"),FTransform(Base));
        Gem->SetCastShadow(false);
        auto Lamp=NewObject<UPointLightComponent>(this);
        Lamp->SetMobility(EComponentMobility::Movable);
        Lamp->SetupAttachment(Gem);
        Lamp->SetCastShadows(false);
        Lamp->SetIntensityUnits(ELightUnits::Unitless);
        Lamp->SetIntensity(9000);
        Lamp->SetAttenuationRadius(900);
        Lamp->SetLightColor(FLinearColor(1,.55f,.18f));
        Lamp->RegisterComponent();
        Gems.Add(Gem);
    }
    FFacets Swarm;
    FRandomStream R(235);
    for(int I=0;I<400;I++)
        Swarm.Oval({R.FRandRange(-3500,3500),R.FRandRange(-3500,3500),R.FRandRange(-1500,2100)},FVector(R.FRandRange(.8,2.6)),Ink(0xffce66),4,2);
    Dust=Part();
    Swarm.Finish(Dust,Beacon);
}

FVector AIslands::Guide(FVector From) const
{
    FVector Goal=Centers[2]+Z*750;
    double Min=MAX_dbl;
    for(int I=0;I<Gems.Num();I++) if(Gems[I]->IsVisible())
    {
        double D=FVector::DistSquared(From,Spots[I]);
        if(D<Min){Min=D; Goal=Spots[I];}
    }
    return Goal;
}
void AIslands::UpdateJourney(AWanderer* Player,float Dt)
{
    FVector Here=Player->GetActorLocation();
    if(!Runs) for(TActorIterator<ATrials> It(GetWorld());It;++It) {Runs=*It;break;}
    // During a mission the story waits: fragments are out of sight and cannot be collected.
    const bool Away=Runs && Runs->Active();
    if(Away!=Waiting) {Waiting=Away; for(auto Gem:Gems) Gem->SetHiddenInGame(Away,true);}
    if(Won && Flash>0)
    {
        Dust->SetWorldScale3D(FVector(.08+(4-Flash)*.24));
        Dust->SetWorldRotation(FRotator(0,Time*77,0));
    }
    else Dust->SetWorldScale3D(FVector(1));
    Dust->SetWorldLocation(Here+Z*FMath::Sin(Time*.7)*180);
    if(!Won || Flash<=0) Dust->SetWorldRotation(FRotator(0,Time*3,0));
    Flash=FMath::Max(0.f,Flash-Dt);
    int Region=0;
    for(int I=1;I<3;I++)
        if(FVector::Distance(Here,Centers[I])<FVector::Distance(Here,Centers[Region])) Region=I;
    const TCHAR* Names[]={TEXT("Sanctuary"),TEXT("Waterfall Haven"),TEXT("Ancient Temple")};
    Location=FVector::Distance(Here,Centers[Region])<9800?Names[Region]:TEXT("Open sky");
    for(int I=0;I<Gems.Num();I++)
    {
        if(!Gems[I]->IsVisible()) continue;
        Gems[I]->SetWorldLocationAndRotation(Spots[I]+Z*48*FMath::Sin(Time*2+I),FRotator(0,Time*70+I*17,0));
        if(!Away && !Player->Frozen && FVector::Dist(Here,Spots[I])<310)
        {
            Gems[I]->SetVisibility(false,true);
            Count++;
            Flash=1.9f;
            Player->Sound(3);
            UE_LOG(LogTemp,Display,TEXT("SKY_GEM id=%d total=%d"),I,Count);
        }
    }
    if(Count==18)
    {
        SunGate->SetVisibility(true);
        SunGate->SetRelativeRotation(FRotator(0,0,Time*15));
        SunGate->SetRelativeScale3D(FVector(1.+.045*FMath::Sin(Time*3)+(Won?Flash*.16:0.)));
    }
    if(!Away && !Player->Frozen && !Won && Count==18 && FVector::Distance(Here,Guide(Here))<520)
    {
        Won=true;
        Flash=4;
        Player->Sound(4);
        UE_LOG(LogTemp,Display,TEXT("SKY_COMPLETE 18/18"));
    }
}
void AIslands::Restart()
{
    Won=false; Count=0; Flash=0;
    SunGate->SetVisibility(false);
    for(auto Gem:Gems) Gem->SetVisibility(true,true);
    CastChecked<AWanderer>(GetWorld()->GetFirstPlayerController()->GetPawn())->ResetFlight();
}

void AIslands::Tour(AWanderer* Player)
{
#if !UE_BUILD_SHIPPING
    // Fixed viewpoints for judging the look, ending with a takeoff.
    if(!FParse::Param(FCommandLine::Get(),TEXT("SkyTour"))) return;
    struct FStop{FVector At;double Pitch,Yaw;};
    const FVector A=Centers[0],B=Centers[1],C=Centers[2];
    static const FStop Stops[]={
        {A+FVector(-1250,-60,240),-4,8},{A+FVector(-3300,700,520),-10,-14},{A+FVector(2900,-700,900),-16,158},{A+FVector(-9000,-5200,1500),-9,30},
        {B+FVector(1100,3600,1250),-17,208},{B+FVector(-1400,-400,260),-7,140},{B+FVector(-11500,7600,-900),4,-35},{B+FVector(9000,-7000,5200),-26,140},
        {C+FVector(-2900,-90,420),0,3},{C+FVector(2600,3300,1700),-17,232},{C+FVector(-10500,1500,3600),-16,-8},{A+FVector(9000,1000,4200),-12,-25}};
    constexpr int Num=UE_ARRAY_COUNT(Stops),Hold=70;
    static int Frame=0;
    int Only=-1;
    FParse::Value(FCommandLine::Get(),TEXT("SkyStop="),Only);
    if(Frame==0 && Only>=0) Frame=60+Only*Hold-1;
    ++Frame;
    auto PC=GetWorld()->GetFirstPlayerController();
    auto Shot=[](const FString& Name){FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/Name),false,false);};
    const int S=(Frame-60)/Hold,T=(Frame-60)%Hold;
    if(Frame>=60 && S<Num)
    {
        if(!Player->Flying()) Player->Toggle();
        Player->SetActorLocation(Stops[S].At);
        PC->SetControlRotation(FRotator(Stops[S].Pitch,Stops[S].Yaw,0));
        if(T==Hold-6) Shot(FString::Printf(TEXT("Tour%02d.png"),S));
        if(T==Hold-1 && Only>=0) FPlatformMisc::RequestExit(false);
    }
    const int L=Frame-60-Num*Hold;
    if(L==0) {Player->ResetFlight();PC->SetControlRotation(FRotator(-9,150,0));}
    if(L==70) Shot(TEXT("Stand.png"));
    if(L==80) Player->Toggle();
    for(int J:{4,10,18,30,50}) if(L==80+J) Shot(FString::Printf(TEXT("Launch%02d.png"),J));
    if(L>=80 && L<=170) UE_LOG(LogTemp,Display,TEXT("SKY_SHAKE %d %s %s fov=%.2f"),L-80,*Player->Tremor.ToString(),*Player->Jolt.ToString(),Player->Lens());
    if(L==180) FPlatformMisc::RequestExit(false);
#endif
}

void AIslands::Show(AWanderer* Player)
{
#if !UE_BUILD_SHIPPING
    // -SkyShow: photographs of the motion itself: launch, sprint, bank, dive, glide and a ring race.
    if(!FParse::Param(FCommandLine::Get(),TEXT("SkyShow"))) return;
    static int N=0;
    ++N;
    auto PC=GetWorld()->GetFirstPlayerController();
    auto HUD=CastChecked<AHorizon>(PC->GetHUD());
    auto Shot=[N=N](const TCHAR* Name){FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Show%s.png"),Name)),true,false);};
    if(N==1) HUD->Scenic=true;
    if(N==90) {Player->ResetFlight();PC->SetControlRotation(FRotator(-9,150,0));}
    if(N==150) Player->Toggle();
    if(N==154) Shot(TEXT("Impact"));
    if(N==159) Shot(TEXT("Melt"));
    if(N==172) Shot(TEXT("Launch"));
    if(N==200) {Player->Place(Centers[0]+FVector(-9000,-5200,1500),30,true);Player->Press(0);Player->Press(6);}
    if(N==262) Shot(TEXT("Sprint"));
    if(N>264 && N<300) PC->SetControlRotation(FRotator(-6,30+(N-264)*2.6,0));
    if(N==290) Shot(TEXT("Bank"));
    if(N==310) {Player->Place(Centers[2]+FVector(-9500,-3000,9000),20,true);PC->SetControlRotation(FRotator(-38,20,0));Player->Press(0);Player->Press(6);}
    if(N==370) Shot(TEXT("Dive"));
    if(N==380) {Player->Release(0);Player->Release(6);Player->Place(Centers[1]+FVector(5200,-5200,1500),130,true);Player->Press(8);}
    if(N==450) Shot(TEXT("Glide"));
    if(N==455) {Player->Release(8);Player->Place(Centers[1]+FVector(2600,-600,900),150,true);}
    if(N==520) Shot(TEXT("Hover"));
    if(N==525) {HUD->Scenic=false;HUD->Launch(0);}
    if(N==640) Shot(TEXT("Countdown"));
    if(N==710) {Player->Press(0);Player->Press(6);}
    if(N>712) {const FVector To=Runs->Goal()-Player->GetActorLocation();PC->SetControlRotation(To.Rotation());}
    if(N==770) Shot(TEXT("Race"));
    if(N==790) FPlatformMisc::RequestExit(false);
#endif
}

void AIslands::Stroll(AWanderer* Player)
{
#if !UE_BUILD_SHIPPING
    // -SkyWalk: photographs of the steps. Side on, then away from the camera, toward it, running, and the legs in flight.
    if(!FParse::Param(FCommandLine::Get(),TEXT("SkyWalk"))) return;
    static int N=0;
    ++N;
    auto PC=GetWorld()->GetFirstPlayerController();
    struct FPart{const TCHAR* Name;int Key;bool Run,Fly;};
    static const FPart Parts[]={{TEXT("Side"),3,false,false},{TEXT("Away"),0,false,false},{TEXT("Toward"),1,false,false},{TEXT("Run"),3,true,false},{TEXT("Fly"),3,false,true},{TEXT("Hover"),-1,false,true},{TEXT("PlayWalk"),0,false,false},{TEXT("PlayRun"),0,true,false}};
    if(N==1) {CastChecked<AHorizon>(PC->GetHUD())->Scenic=true;}
    const int P=(N-60)/90,T=(N-60)%90;
    if(N<60) return;
    if(P>=UE_ARRAY_COUNT(Parts)) {FPlatformMisc::RequestExit(false);return;}
    const auto& A=Parts[P];
    Player->CameraScale=P<6?.9f:1.f;       // the last two parts use the camera exactly as a player has it
    if(T==0) {Player->Place(A.Fly?Centers[0]+FVector(-4000,0,1500):FVector(0,0,45),0,A.Fly);PC->SetControlRotation(P<6?FRotator(A.Fly?-4:3,A.Fly?0:-30,0):FRotator(-11,0,0));}
    if(T==25) {if(A.Key>=0) Player->Press(A.Key);if(A.Run) Player->Press(6);}
    for(int J=0;J<6;J++) if(T==58+J*4) FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Walk%s%d.png"),A.Name,J)),false,false);
    if(T==88) {if(A.Key>=0) Player->Release(A.Key);if(A.Run) Player->Release(6);}
#endif
}

void AIslands::Profile(AWanderer* Player)
{
#if !UE_BUILD_SHIPPING
    if(!FParse::Param(FCommandLine::Get(),TEXT("SkyBench"))) return;
    static TArray<double> Times;
    static int N=0;
    static double Last=0, Start=0;
    double Now=FPlatformTime::Seconds();
    N++;
    // -SkyStill measures the opening view exactly as a player first sees it.
    const bool Still=FParse::Param(FCommandLine::Get(),TEXT("SkyStill"));
    if(N==40 && !Still)
    {
        Player->Toggle();
        Player->SetActorLocation(FVector(0,0,3900));
        Start=Now;
    }
    if(N>=40 && !Still)
    {
        // Follow a continuous camera rail above the three islands, using elapsed real time.
        double T=(Now-Start)*.195;
        double U=(1-FMath::Cos(T))*.5;
        FVector A=FMath::Lerp(Centers[0],Centers[1]+FVector(0,-20000,0),U);
        FVector B=FMath::Lerp(Centers[1]+FVector(0,-20000,0),Centers[2],U);
        FVector Eye=FMath::Lerp(A,B,U)+FVector(-6200,1510,3700);
        FRotator Gaze(-22,18*FMath::Sin(T),0);
        if(FParse::Param(FCommandLine::Get(),TEXT("SkyLow")))
        {
            // The harder route: a lap among the trees of each island, seven seconds apiece.
            const double S=Now-Start,Lap=7;
            const int K=int(S/Lap)%3;
            const double Turn=2*PI*FMath::Fmod(S,Lap)/Lap;
            const FVector2D Q=FVector2D(FMath::Cos(Turn),FMath::Sin(Turn))*.52*Shape::Rim(K,Turn);
            Eye=Centers[K]+FVector(Q.X,Q.Y,Shape::Ground(K,Q)+420);
            Gaze=FRotator(-6,FMath::RadiansToDegrees(Turn)+115,0);
        }
        Player->SetActorLocation(Eye);
        Player->GetController()->SetControlRotation(Gaze);
    }
    if(N==180)
    {
        FVector2D Size;
        GetWorld()->GetGameViewport()->GetViewportSize(Size);
        auto Percentage=IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"));
        UE_LOG(LogTemp,Display,TEXT("SKY_VIEW %.0fx%.0f scale=%.1f"),Size.X,Size.Y,Percentage?Percentage->GetFloat():0.f);
    }
    if((N==300 || N==650 || N==1000) && FParse::Param(FCommandLine::Get(),TEXT("SkyPeek"))) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Peek%d.png"),N),false,false);
    // The low route jumps between islands, which never happens in play. The half second after a jump is not counted.
    const bool Jumped=FParse::Param(FCommandLine::Get(),TEXT("SkyLow")) && FMath::Fmod(Now-Start,7.)<.5;
    if(N>180 && !Jumped) Times.Add((Now-Last)*1000);
    Last=Now;
    int Frames=2400;
    FParse::Value(FCommandLine::Get(),TEXT("SkyFrames="),Frames);
    if(Times.Num()>=FMath::Clamp(Frames,600,100000))
    {
        double Sum=0,Slow=0;
        int Spikes=0;
        FString Csv=TEXT("frame_ms\n");
        for(double M:Times){Sum+=M;Spikes+=M>33.33;Csv+=FString::Printf(TEXT("%.4f\n"),M);}
        FFileHelper::SaveStringToFile(Csv,*(FPaths::ProjectSavedDir()/TEXT("SkyFrames.csv")));
        Times.Sort();
        int Num=Times.Num(),Tail=Num/100;
        for(int I=Num-Tail;I<Num;I++) Slow+=Times[I];
        UE_LOG(LogTemp,Display,TEXT("SKY_PERF frames=%d avgFPS=%.2f low1=%.2f avgMs=%.2f p99Ms=%.2f maxMs=%.2f over33=%d"),
            Num,1000*Num/Sum,1000*Tail/Slow,Sum/Num,Times[Num-Tail-1],Times.Last(),Spikes);
        FPlatformMisc::RequestExit(false);
    }
#endif
}

void AIslands::VerifyJourney(AWanderer* Player)
{
#if !UE_BUILD_SHIPPING
    if(FParse::Param(FCommandLine::Get(),TEXT("SkyTraverse")))
    {
        // Fly the complete course from spawn using movement input and capsule collision.
        // Climb clear of the canopy between descents. Enter covered sites from the side.
        static TArray<FVector> Course;
        static int Next=0, Ticks=0, Ending=0, Laps=0;
        static double Start=FPlatformTime::Seconds();
        static double Last=Start, PeakMs=0;
        static int Pauses=0, Frames=0;
        const double Now=FPlatformTime::Seconds();
        if(Frames++>180)
        {
            PeakMs=FMath::Max(PeakMs,(Now-Last)*1000);
            Pauses+=Now-Last>.05;
        }
        Last=Now;
        auto PC=GetWorld()->GetFirstPlayerController();
        auto HUD=CastChecked<AHorizon>(PC->GetHUD());
        if(++Ticks<50) return;
        if(Course.IsEmpty())
        {
            Player->Toggle();
            for(int I=0;I<18;++I)
            {
                FVector Approach=Spots[I];
                if(I==8) Approach+=FVector(-890,486,0);
                if(I==2) Approach+=FVector(-720,440,0);
                FVector High=Approach;
                High.Z=Centers[I/6].Z+3400;
                if(I%6==0 && I>0)
                {
                    FVector Climb=Course.Last();
                    Climb.Z=High.Z;
                    Course.Add(Climb);
                }
                Course.Add(High);
                if(Approach!=Spots[I]) Course.Add(Approach);
                Course.Add(Spots[I]);
                if(Approach!=Spots[I]) Course.Add(Approach);
                Course.Add(High);
            }
            Course.Add(Centers[2]+FVector(-1350,0,3400));
            Course.Add(Centers[2]+FVector(-1350,0,750));
            Course.Add(Centers[2]+Z*750);
        }
        if(Won || Ending)
        {
            auto Tap=[&](int At,FKey Key){
                if(Ending==At || Ending==At+2)
                    PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),Key,Ending==At?IE_Pressed:IE_Released,Ending==At?1.f:0.f,false,FPlatformTime::Cycles64()));
            };
            ++Ending;
            if(Ending==15) UE_LOG(LogTemp,Display,TEXT("SKY_TRAVERSE %s 18 pickups and finale"),Count==18 && SunGate->IsVisible() && HUD->Page==EPage::End?TEXT("PASS"):TEXT("FAIL"));
            Tap(22,EKeys::Enter);
            if(Ending==40) UE_LOG(LogTemp,Display,TEXT("SKY_TRAVERSE %s Keep flying"),Won && !Player->Frozen && HUD->Page==EPage::Sky?TEXT("PASS"):TEXT("FAIL"));
            Tap(55,EKeys::Escape);
            Tap(62,EKeys::Down); Tap(70,EKeys::Down); Tap(78,EKeys::Down); Tap(86,EKeys::Down); Tap(95,EKeys::Enter);
            if(Ending==150)
            {
                UE_LOG(LogTemp,Display,TEXT("SKY_TRAVERSE %s restart from pause"),!Won && !Count && !SunGate->IsVisible() && HUD->Page==EPage::Sky && Player->GetActorLocation().Size()<100 && Gems[0]->IsVisible()?TEXT("PASS"):TEXT("FAIL"));
                ++Laps;
                UE_LOG(LogTemp,Display,TEXT("SKY_SOAK laps=%d elapsed=%.1fs frames=%d peakMs=%.2f over50=%d"),Laps,Now-Start,Frames,PeakMs,Pauses);
                int Requested=1;
                FParse::Value(FCommandLine::Get(),TEXT("SkyLaps="),Requested);
                if(Laps>=FMath::Clamp(Requested,1,20)) FPlatformMisc::RequestExit(false);
                else
                {
                    Course.Reset();
                    Next=Ticks=Ending=0;
                }
            }
            return;
        }
        FVector Here=Player->GetActorLocation();
        if(Next<Course.Num() && FVector::Dist(Here,Course[Next])<155) {++Next;Ticks=50;}
        if(Next>=Course.Num() || Ticks>3300)
        {
            UE_LOG(LogTemp,Error,TEXT("SKY_TRAVERSE FAIL waypoint %d at %s target %s total %d"),Next,*Here.ToString(),Next<Course.Num()?*Course[Next].ToString():TEXT("end"),Count);
            FPlatformMisc::RequestExit(false);
            return;
        }
        FVector Delta=Course[Next]-Here;
        if(Delta.Size2D()>120) PC->SetControlRotation(FRotator(-15,Delta.Rotation().Yaw,0));
        Player->AddMovementInput(Delta.GetSafeNormal(),FMath::Min(1.,Delta.Size()/450));
        return;
    }
    if(!FParse::Param(FCommandLine::Get(),TEXT("SkyJourney"))) return;
    static int Frame=0;
    ++Frame;
    auto Test=[](bool Ok,const TCHAR* What){
        UE_LOG(LogTemp,Display,TEXT("SKY_TEST %s %s"),Ok?TEXT("PASS"):TEXT("FAIL"),What);
    };
    if(Frame==40)
    {
        FHitResult Floor;
        for(FVector C:Centers)
            Test(GetWorld()->LineTraceSingleByChannel(Floor,C+FVector(470,100,1100),C+FVector(470,100,-300),ECC_Visibility),TEXT("island surface"));
        Player->SetActorLocation(FVector(0,0,8950));
        Player->Toggle();
        Player->Press(0); Player->Press(6);
    }
    if(Frame>=40 && Frame<2080)
    {
        FVector Destination=Centers[Frame<970?1:2]; Destination.Z=9000;
        FVector Delta=Destination-Player->GetActorLocation();
        Player->GetController()->SetControlRotation(Delta.Rotation());
        if(Delta.Size()<720) Player->Release(0);
        else if(Delta.Size()>1150) Player->Press(0);
        if(Frame==969 || Frame==2079)
        {
            UE_LOG(LogTemp,Display,TEXT("SKY_ROUTE remaining %.1f cm"),Delta.Size());
            Test(Delta.Size()<1300 && Player->Flying(),TEXT("inter-island flight"));
        }
    }
    if(Frame==2080){Player->Release(0); Player->Release(6);}
    if(Frame>=2130 && Frame<2310 && Frame%10==0)
    {
        int I=(Frame-2130)/10;
        bool Clear=!GetWorld()->OverlapBlockingTestByChannel(Spots[I],FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(36,85),FCollisionQueryParams(NAME_None,false,Player));
        if(!Clear) UE_LOG(LogTemp,Display,TEXT("SKY_BLOCKED %d"),I);
        Player->SetActorLocation(Spots[I]);
    }
    if(Frame==2310)
    {
        Test(Count==18 && !Won,TEXT("unique fragments before altar"));
        Player->SetActorLocation(Centers[2]+Z*750);
    }
    if(Frame==2330 && FParse::Param(FCommandLine::Get(),TEXT("SkyEnding")))
        FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Finale.png")),false,false);
    if(Frame==2340)
    {
        Test(Won,TEXT("temple finale"));
        Restart(); Test(!Won && Count==0 && Gems[0]->IsVisible(),TEXT("restart"));
        FPlatformMisc::RequestExit(false);
    }
#endif
}
