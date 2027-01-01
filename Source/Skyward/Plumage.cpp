// The traveler's pose, wings, wake and speed lines.
#include "Flight.h"
#include "Facets.h"
#include "Scenery.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
constexpr int Links=34;
const FVector Tip(-105,300,88);
float Smooth(float A,float B,float X) {return FMath::SmoothStep(A,B,X);}
}

void AWanderer::Dressed()
{
    // Every feather and scarf surface shares the airflow values set in Pose.
    TArray<UStaticMeshComponent*> Parts;
    GetComponents<UStaticMeshComponent>(Parts);
    for(auto P:Parts) for(int I=0;I<P->GetNumMaterials();I++)
    {
        auto Mat=P->GetMaterial(I);
        float Unused;
        if(Mat && Mat->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("Flutter")),Unused)) Plumes.Add(P->CreateDynamicMaterialInstance(I));
    }
    auto Streak=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Sky/Look/Streak.Streak"));
    ensure(Streak);
    // Thin threads of air on a cylinder around the flight path.
    FRandomStream R(77);
    FSkin Threads;
    for(int I=0;I<56;I++)
    {
        const double A=I*2.4,Far=R.FRandRange(260,1150),Long=R.FRandRange(500,1300),From=R.FRandRange(-2200,1500),Shift=R.FRand();
        const FVector Out(0,FMath::Cos(A),FMath::Sin(A)),Wide(0,-FMath::Sin(A),FMath::Cos(A));
        Threads.Grid(2,2,[&](int X,int Y)
        {
            FSkin::FPoint O;
            O.P=Out*Far+Wide*(Y?1:-1)*(1.0+Far*.0022)+FVector(From+X*Long,0,0);
            O.C=FLinearColor(.55f,1,float(Shift));
            O.U=FVector2D(Y,X);
            return O;
        });
    }
    Threads.Finish(Lines,TEXT("/Game/Sky/Look/Streak.Streak"),false,false);
    LineInk=Lines->CreateDynamicMaterialInstance(0);
    Lines->SetVisibility(false);
    TArray<FVector> V,N; TArray<int32> Tri; TArray<FVector2D> U; TArray<FLinearColor> C;
    for(int S=0;S<2;S++) for(int I=0;I<Links;I++) for(int J=0;J<2;J++)
    {
        const int Base=V.Num();
        V.Add(FVector(I,J,S)); N.Add(FVector::UpVector); U.Add(FVector2D(J,double(I)/Links)); C.Add(FLinearColor(0,0,0));
        if(J==1 && I+1<Links) Tri.Append({Base-1,Base+1,Base,Base,Base+1,Base+2});
    }
    Ribbon->CreateMeshSection_LinearColor(0,V,Tri,N,U,C,TArray<FProcMeshTangent>(),false,false);
    Ribbon->SetMaterial(0,Streak);
    Ribbon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Ribbon->SetCastShadow(false);
    Ribbon->SetVisibility(false);
}

void AWanderer::Pose(float Dt,float Side)
{
    auto M=GetCharacterMovement();
    const float Step=FMath::Min(Dt,.05f);
    const bool Air=Flying(), Coast=Air && Held[8], Fast=Air && Held[6];
    const FVector V=M->Velocity;
    const float Pace=V.Size(),Speed=FMath::Clamp(Pace/Sprint,0.f,1.25f);
    // How fast the traveler is really turning, smoothed.
    const float Yaw=GetActorRotation().Yaw;
    if(Step>1e-5f) TurnRate=FMath::FInterpTo(TurnRate,FMath::Clamp(FMath::FindDeltaAngleDegrees(LastYaw,Yaw)/Step,-260.f,260.f),Step,7);
    LastYaw=Yaw;

    // Hovering is upright. At speed the body lies along the flight path, head first.
    const float Along=Pace>1?float(V.Size2D()/Pace):0.f;
    float Want=Air?Smooth(250.f,1500.f,Pace):0.f;
    if(V.Z<0) Want*=Smooth(.05f,.25f,Along);        // a straight drop stays feet first, ready to land
    if(Coast) Want=FMath::Max(Want,.96f);
    Lean=FMath::FInterpTo(Lean,Want,Step,5);
    const float Climb=FMath::Atan2(V.Z,FMath::Max(1.,V.Size2D()));
    Bank=FMath::FInterpTo(Bank,Air?FMath::Clamp(TurnRate*.42f,-52.f,52.f)+Side*12:0.f,Step,5);
    const float Tilt=FMath::DegreesToRadians(76.f)*Lean-(Pace>200?Climb*Lean:0.f);
    const FVector Path=FMath::Lerp(FVector::ForwardVector,FVector(FMath::Cos(Climb),0,FMath::Sin(Climb)),double(Lean)).GetSafeNormal();
    const FQuat Goal=FQuat(Path,-FMath::DegreesToRadians(Bank))*FQuat(FVector::RightVector,Tilt);
    Body->SetRelativeRotation(FQuat::Slerp(Body->GetRelativeRotation().Quaternion(),Goal,1-FMath::Exp(-9.f*Step)));
    const float Stride=M->IsMovingOnGround()?FMath::Clamp(float(V.Size2D()/500.),0.f,1.f):0.f;
    Steps(Step,Air?5*FMath::Sin(Age*1.7f)*(1-Lean):0.f);

    // Wings are masses on springs. The beat, the turn, the climb and rough air all push on them.
    const float Beat=!Air?0:Coast?2.f:Fast?11.f:FMath::Lerp(6.f,5.f,Lean);
    const float Reach=!Air?0:Coast?3.f:Fast?15.f:12.f;
    FlapPhase=FMath::Fmod(FlapPhase+Beat*Step,2*PI);
    BuffetPhase=FMath::Fmod(BuffetPhase+(7+46*Speed)*Step,2*PI*64);
    Sweep=FMath::FInterpTo(Sweep,Air && !Coast?26.f*Smooth(.35f,1.f,Speed):0.f,Step,4);
    const float Rough=Speed*Speed;
    const bool Launching=Air && SinceLaunch<.75f;
    FVector Scale=FMath::VInterpTo(Left->GetRelativeScale3D(),FVector(Air?1.:.38),Dt,Launching?14:6);
    // "Up" for the wing beat turns with the body: over the head when hovering, off the back when level.
    const FVector Lift=FMath::Lerp(FVector::UpVector,-FVector::ForwardVector,double(Lean)).GetSafeNormal();
    float Swing=0;
    for(int J=0;J<2;J++)
    {
        const float S=J?1.f:-1.f;
        float Rest=68;
        if(Air)
        {
            Rest=-6*Lean+Reach*FMath::Sin(FlapPhase)+S*FMath::Clamp(TurnRate*.10f,-14.f,14.f)+FMath::Clamp(float(V.Z)*.005f,-15.f,11.f)
                +Rough*(9*FMath::PerlinNoise1D(Age*3.1f+S*7)+7*FMath::PerlinNoise1D(Age*12.7f+S*3));
            // One great downbeat as the traveler leaves the ground.
            if(Launching) Rest=FMath::Lerp(-46.f+88.f*Smooth(.08f,.38f,SinceLaunch),Rest,Smooth(.42f,.75f,SinceLaunch));
        }
        else Rest+=Stride*(Held[6]?9.f:4.f)*FMath::PerlinNoise1D(Age*(Held[6]?9.f:5.f)+S*5);
        const float Stiff=Launching?900.f:260.f, Damp=2*(Launching?.6f:.34f)*FMath::Sqrt(Stiff);
        for(int K=0;K<4;K++)
        {
            const float H=Step/4;
            WingSpeed[J]+=(Stiff*(Rest-WingAngle[J])-Damp*WingSpeed[J])*H;
            WingAngle[J]+=WingSpeed[J]*H;
        }
        Swing+=WingSpeed[J]*.5f;
        auto Wing=J?Right:Left;
        const FVector Out(0,S,0);
        const FQuat Flap(FVector::CrossProduct(Out,Lift).GetSafeNormal(),-FMath::DegreesToRadians(WingAngle[J]));
        const FQuat Back(FVector::CrossProduct(Out,FVector::UpVector).GetSafeNormal(),-FMath::DegreesToRadians(Sweep));
        Wing->SetRelativeScale3D(Scale);
        Wing->SetRelativeLocation(FMath::VInterpTo(Wing->GetRelativeLocation(),Air?FVector::ZeroVector:FVector(-26,17.*S,18),Dt,7));
        Wing->SetRelativeRotation(Flap*Back);
    }
    // Feather tips trail behind the beat and shiver with the airspeed.
    const FVector Trailing=Body->GetComponentQuat().RotateVector(Lift)*FMath::Clamp(Swing*.055f,-26.f,26.f);
    const float Flutter=Air?1.2f+(Coast?3.f:7.5f)*FMath::Min(Rough,1.2f)+(Fast?1.6f:0.f):.5f+2.4f*Stride*(Held[6]?1.f:.4f);
    for(auto& P:Plumes)
    {
        P->SetScalarParameterValue(TEXT("Flutter"),Flutter);
        P->SetScalarParameterValue(TEXT("Beat"),BuffetPhase);
        P->SetVectorParameterValue(TEXT("Trail"),FLinearColor(Trailing));
    }
}

void AWanderer::Steps(float Dt,float Bob)
{
    if(!Foot[0] || !Foot[1]) return;
    auto M=GetCharacterMovement();
    const bool Ground=M->IsMovingOnGround(),Air=Flying();
    const FVector Local=GetActorRotation().UnrotateVector(M->Velocity)*FVector(1,1,0);
    const float Pace=Local.Size(),Run=FMath::Clamp(Pace/980,0.f,1.f);
    Planted=FMath::FInterpTo(Planted,Ground?1.f:0.f,Dt,14);
    Aloft=FMath::FInterpTo(Aloft,Air?1.f:0.f,Dt,6);
    Pacing=FMath::FInterpTo(Pacing,Ground?Smooth(8.f,90.f,Pace):0.f,Dt,14);

    // A planted foot travels back under the body exactly as fast as the body travels over it, so it holds still on the ground.
    // Half the length of that travel, and the share of the cycle it takes, set how quickly the legs must turn over.
    const float Half=FMath::Lerp(11.f,41.f,FMath::Pow(Run,.45f)),Stance=FMath::Lerp(.62f,.25f,FMath::Sqrt(Run));
    if(Ground) Gait=FMath::Frac(Gait+Pace*Stance/(2*Half)*Dt);
    const FVector Way=Pace>1?Local/Pace:FVector::ForwardVector;
    // Lowest as a foot takes the weight, highest between steps.
    Bob+=Pacing*Planted*FMath::Lerp(1.5f,7.f,Run)*(1-FMath::Cos(4*PI*(Gait-Stance*.5f)));
    Body->SetRelativeLocation(FVector(0,0,Bob));

    // The slope underfoot, seen from the traveler.
    FVector Floor=Ground?GetActorRotation().UnrotateVector(M->CurrentFloor.HitResult.ImpactNormal):FVector::UpVector;
    if(Floor.Z<.7) Floor=FVector::UpVector;
    for(int J=0;J<2;J++)
    {
        const float S=J?1.f:-1.f,U=FMath::Frac(Gait+J*.5f);
        float X,Raise=0,Point;                   // along the way, off the ground, toes down in radians
        Down[J]=Ground && U<Stance;
        if(U<Stance)
        {
            const float T=U/Stance;
            X=Half*(1-2*T);
            Point=FMath::Lerp(-.22f,0.f,Smooth(0.f,.25f,T))+(.45f+.4f*Run)*Smooth(.6f,1.f,T);
        }
        else
        {
            const float T=(U-Stance)/(1-Stance);
            X=Half*(-1+2*Smooth(0.f,1.f,T))-Half*.5f*T*(1-T)*(1-2*T);
            Raise=FMath::Lerp(8.f,26.f,Run)*FMath::Sin(PI*FMath::Pow(T,.8f));
            Point=FMath::Lerp(.45f+.4f*Run,-.22f,Smooth(.1f,.9f,T));
        }
        // Side steps are kept short so the feet never cross.
        FVector Walk(Way.X*X*Pacing,Way.Y*X*.45*Pacing,Raise*Pacing);
        float Toe=Point*float(Way.X)*Pacing;
        const double Slope=FMath::Clamp(-(Floor.X*Walk.X+Floor.Y*(Walk.Y+13*S))/Floor.Z-36*(1/Floor.Z-1),-20.,20.);
        // Lift the ankle by however far the turned foot reaches below it, so neither heel nor toe sinks in.
        const float Reach=7*FMath::Sin(Toe)+5*FMath::Cos(Toe)+FMath::Sqrt(FMath::Square(15*FMath::Sin(Toe))+FMath::Square(6.5f*FMath::Cos(Toe)))-11.5f;
        Walk.Z+=Slope+FMath::Max(0.f,Reach)-Bob;
        Toe+=FMath::Atan2(Floor.X,Floor.Z);

        // In the air the legs hang loose, then trail straight with the toes pointed and a slow kick.
        const float Kick=FMath::Sin(Age*FMath::Lerp(1.9f,5.2f,Lean)+J*PI);
        const FVector Trail(FMath::Lerp(-3.f,-2.f,Lean)+Kick*FMath::Lerp(4.f,5.f,Lean),0,FMath::Lerp(2.f+2*Kick,0.f,Lean));
        // A jump or a fall: one knee up, ready to land.
        const FVector Tuck(J?-9:9,0,J?5:13);
        const float Loose=FMath::Max(0.f,1-Planted-Aloft),Sum=Planted+Aloft+Loose;
        const FVector At=FVector(0,13*S,-74)+(Walk*Planted+Trail*Aloft+Tuck*Loose)/Sum;
        Toe=(Toe*Planted+(FMath::Lerp(.45f,1.05f,Lean)+.10f*Kick)*Aloft+.35f*Loose)/Sum;

        // The knee bends forward whenever the ankle comes closer to the hip than a straight leg.
        const FVector Hip(0,13*S,-12);
        FVector Up=Hip-At;
        const double Far=FMath::Max(1.,Up.Size());
        Up/=Far;
        if(Far<62)
        {
            const double Bend=FMath::Acos(FMath::Clamp((32*32+Far*Far-30*30)/(2*32*Far),-1.,1.));
            const FVector Fore=(FVector::ForwardVector-Up*Up.X).GetSafeNormal();
            Up=Up*FMath::Cos(Bend)+Fore*FMath::Sin(Bend);
        }
        Shin[J]->SetRelativeLocationAndRotation(At,FQuat::FindBetweenNormals(FVector::UpVector,Up));
        Foot[J]->SetRelativeLocationAndRotation(At,FQuat(FVector::RightVector,Toe));
    }
}

void AWanderer::Trails(float Dt)
{
    if(!Ribbon->GetNumSections()) return;
    const bool Air=Flying();
    const float Speed=float(GetVelocity().Size()/Sprint);
    const float Power=Air?Smooth(.42f,.95f,Speed)+(Pulse>1.1f?.5f:0.f):0.f;
    // Wingtip ribbons.
    if(Dt>1e-4f)
    {
        for(int J=0;J<2;J++)
        {
            auto Wing=J?Right:Left;
            Wake[J].Insert(Wing->GetComponentTransform().TransformPosition(Tip*FVector(1,J?1:-1,1)),0);
            if(Wake[J].Num()>Links) Wake[J].SetNum(Links);
        }
        WakePower.Insert(Power,0);
        if(WakePower.Num()>Links) WakePower.SetNum(Links);
    }
    float Any=0;
    for(float P:WakePower) Any=FMath::Max(Any,P);
    Ribbon->SetVisibility((Any>.02f || Warm<30) && Wake[0].Num()>2);
    if(Ribbon->IsVisible())
    {
        const FVector Eye=View->GetComponentLocation();
        TArray<FVector> V,N; TArray<FVector2D> U; TArray<FLinearColor> C;
        for(int S=0;S<2;S++) for(int I=0;I<Links;I++)
        {
            const int K=FMath::Min(I,Wake[S].Num()-1);
            const FVector P=Wake[S][K],Along=(Wake[S][FMath::Max(0,K-1)]-Wake[S][FMath::Min(K+1,Wake[S].Num()-1)]);
            const float T=float(I)/(Links-1);
            const FVector Wide=FVector::CrossProduct(Along,Eye-P).GetSafeNormal()*(2.5+5*FMath::Sin(PI*FMath::Min(1.f,T+.1f)));
            for(int J=0;J<2;J++)
            {
                V.Add(P+Wide*(J?1:-1)); N.Add(FVector::UpVector); U.Add(FVector2D(J,T));
                C.Add(FLinearColor(.75f*WakePower[FMath::Min(K,WakePower.Num()-1)]*FMath::Square(1-T),0,0));
            }
        }
        Ribbon->SetWorldLocation(FVector::ZeroVector);
        Ribbon->UpdateMeshSection_LinearColor(0,V,N,U,C,TArray<FProcMeshTangent>(),false);
    }
    // Threads of air rushing past.
    LinePower=FMath::FInterpTo(LinePower,Air?Smooth(.62f,1.05f,Speed):0.f,Dt,5);
    LinePhase=FMath::Fmod(LinePhase+Dt*(1.2f+2.6f*Speed),1.f);
    const bool Warming=Warm<30;
    Lines->SetVisibility(LinePower>.02f || Warming);
    if(LinePower>.02f || Warming)
    {
        Lines->SetWorldLocationAndRotation(GetActorLocation(),GetVelocity().ToOrientationQuat());
        LineInk->SetScalarParameterValue(TEXT("Power"),LinePower);
        LineInk->SetScalarParameterValue(TEXT("Phase"),LinePhase);
    }
}
