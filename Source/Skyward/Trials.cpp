#include "Trials.h"
#include "Facets.h"
#include "Flight.h"
#include "Horizon.h"
#include "Islands.h"
#include "Scenery.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
constexpr double Hoop=560, Drop=420;
constexpr float Skim=1000;           // a skim counts below ten metres
const TCHAR* Saved=TEXT("SkyMissions");
const FVector Z(0,0,1);
}

const TArray<FTrial>& ATrials::All()
{
    static TArray<FTrial> List;
    if(List.Num()) return List;
    const FVector A=Shape::Centers[0],B=Shape::Centers[1],C=Shape::Centers[2];
    auto Add=[](const TCHAR* Id,const TCHAR* Name,const TCHAR* Brief,ETrial Kind,FVector Start,TArray<FVector> Path,float Gold,float Silver,float Bronze,float Limit)
    {
        const double Yaw=Path.Num()?(Path[0]-Start).Rotation().Yaw:0;
        List.Add({Id,Name,Brief,Kind,Start,Yaw,MoveTemp(Path),Gold,Silver,Bronze,Limit});
    };
    // Rings around an island: angle, distance and height all vary, so each course has its own rhythm.
    auto Loop=[](FVector Mid,int Num,double From,double Turn,TFunctionRef<double(int)> Far,TFunctionRef<double(int)> High)
    {
        TArray<FVector> P;
        for(int I=0;I<Num;I++) P.Add(Mid+Radial(From+Turn*I)*Far(I)+Z*High(I));
        return P;
    };
    Add(TEXT("Circuit"),TEXT("Sanctuary Circuit"),TEXT("Ten rings around the first island."),ETrial::Rings,A+FVector(-9800,1800,900),
        Loop(A,10,PI,2*PI/10,[](int I){return 6700+500*FMath::Sin(I*1.7);},[](int I){return 900+520*FMath::Sin(I*1.25);}),13,17,26,90);
    Add(TEXT("Falls"),TEXT("Falls Weave"),TEXT("Swing in and out past the waterfall."),ETrial::Rings,B+Radial(-1.2)*11500+Z*900,
        Loop(B,12,-.75,2*PI/11,[](int I){return I%2?6500.:9000.;},[](int I){return 1200+(I%3-1)*750.;}),22.5f,29,44,110);
    Add(TEXT("Crown"),TEXT("Temple Crown"),TEXT("Climb the spiral above the temple."),ETrial::Rings,C+FVector(-8600,-2400,900),
        Loop(C,14,PI,2*PI/8,[](int I){return 6300-190.*I;},[](int I){return 1100+390.*I;}),18,23.5f,36,110);
    TArray<FVector> Long;
    for(int I=0;I<16;I++)
    {
        const double T=(I+1)/16.*2;
        const FVector P=T<1?FMath::Lerp(A,B,T):FMath::Lerp(B,C,T-1), D=(T<1?B-A:C-B).GetSafeNormal2D();
        Long.Add(P+FVector(-D.Y,D.X,0)*2600*FMath::Sin(I*1.35)+Z*(2600+900*FMath::Sin(I*.95)));
    }
    Add(TEXT("Tour"),TEXT("Grand Tour"),TEXT("Sixteen rings across all three islands."),ETrial::Rings,A+FVector(-3000,-1200,2800),Long,26,33,50,120);
    auto On=[](int K,double X,double Y){return Shape::Centers[K]+FVector(X,Y,Shape::Ground(K,FVector2D(X,Y))+130);};
    Add(TEXT("Courier"),TEXT("Sun Courier"),TEXT("Carry a sun parcel to Waterfall Haven. Slow down to hand it over."),ETrial::Courier,A+FVector(-3600,0,900),
        {On(0,-1200,0),On(1,2900,30)},16,21,32,90);
    Add(TEXT("Post"),TEXT("Island Post"),TEXT("Three deliveries, one on every island."),ETrial::Courier,A+FVector(-3600,0,900),
        {On(0,-1200,0),On(1,2900,30),On(2,-3600,0),On(0,-1200,0)},46,58,88,180);
    Add(TEXT("Skimmer"),TEXT("Meadow Skimmer"),TEXT("Glide as far as you can below ten metres. One minute."),ETrial::Skim,B+FVector(3300,-1200,700),{B+FVector(-900,-1200,400)},800,500,250,60);
    TArray<FVector> Down;
    const FVector Well=C+Radial(-2.2)*11500;
    for(int I=0;I<10;I++) Down.Add(FVector(Well.X,Well.Y,0)+Radial(I*.85)*3200+Z*(20000-2500*I));
    Add(TEXT("Skyfall"),TEXT("Skyfall"),TEXT("Dive from the high clouds to the cloud sea."),ETrial::Dive,Down[0]+FVector(0,-900,2600),Down,10.5f,14,22,60);
    return List;
}

ATrials::ATrials()
{
    PrimaryActorTick.bCanEverTick=true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Origin")));
}

void ATrials::BeginPlay()
{
    Super::BeginPlay();
    auto Part=[this]()
    {
        auto M=NewObject<UProceduralMeshComponent>(this);
        M->SetupAttachment(RootComponent);
        M->RegisterComponent();
        M->SetVisibility(false);
        return M;
    };
    for(const TCHAR* Skin:{TEXT("/Game/Sky/Look/Ember.Ember"),TEXT("/Game/Sky/Look/Crystal.Crystal")})
    {
        FSkin Ring;
        Ring.Grid(65,17,[](int R,int J)
        {
            FSkin::FPoint O;
            const FVector Out=FVector(0,FMath::Cos(R*2*PI/64),FMath::Sin(R*2*PI/64));
            const double A=-(J%16)*2*PI/16,Thick=26+2.5*FMath::Cos(R*2*PI/64*16);
            O.P=Out*(Hoop+Thick*FMath::Cos(A))+FVector(Thick*FMath::Sin(A),0,0);
            O.C=FLinearColor(1,0,1);
            return O;
        },true);
        auto M=Part();
        Ring.Finish(M,Skin,false,false);
        Hoops.Add(M);
    }
    FSkin Light;
    for(int I=0;I<3;I++) Light.Grid(2,2,[&](int X,int Y)
    {
        FSkin::FPoint O;
        O.P=Radial(I*PI/3)*(Y?190:-190)+Z*X*5200;
        O.C=FLinearColor(X?0.f:.55f,0,0);
        O.U=FVector2D(Y,X);
        return O;
    });
    Shaft=Part();
    Light.Finish(Shaft,TEXT("/Game/Sky/Look/Streak.Streak"),false,false);
    FFacets Box;
    Box.Block(FVector::ZeroVector,FVector(15,19,13),Ink(0xffc55a));
    Box.Block(FVector::ZeroVector,FVector(16,4,14),Ink(0xe2553f));
    Box.Block(FVector::ZeroVector,FVector(4,20,14),Ink(0xe2553f));
    Parcel=Part();
    Box.Finish(Parcel,TEXT("/Game/Sky/Beacon.Beacon"));
    Best.Init(-1,All().Num());
    for(int I=0;I<Best.Num();I++) GConfig->GetFloat(Saved,All()[I].Id,Best[I],GGameUserSettingsIni);
}

int32 ATrials::Medal(int32 I,float V)
{
    const FTrial& T=All()[I];
    if(V<0) return 0;
    if(Metres(I)) return V>=T.Gold?3:V>=T.Silver?2:V>=T.Bronze?1:0;
    return V<=T.Gold?3:V<=T.Silver?2:V<=T.Bronze?1:0;
}
FString ATrials::Text(int32 I,float V)
{
    if(V<0) return TEXT("--");
    if(Metres(I)) return FString::Printf(TEXT("%.0f m"),V);
    const int Cs=FMath::RoundToInt(V*100);
    return FString::Printf(TEXT("%d:%02d.%02d"),Cs/6000,Cs/100%60,Cs%100);
}
FVector ATrials::Goal() const
{
    const auto& P=Now().Path;
    return P[FMath::Clamp(Step,0,P.Num()-1)];
}
FVector ATrials::Facing(int32 I) const
{
    const auto& P=Now().Path;
    const FVector From=I?P[I-1]:Now().Start;
    const FVector In=(P[I]-From).GetSafeNormal(),Out=I+1<P.Num()?(P[I+1]-P[I]).GetSafeNormal():In;
    return (In+Out).GetSafeNormal(1e-6,In);
}

void ATrials::Begin(int32 I)
{
    auto Hero=CastChecked<AWanderer>(GetWorld()->GetFirstPlayerController()->GetPawn());
    if(Stage==EStage::Off)
    {
        Home=Hero->GetActorLocation(); HomeYaw=Hero->GetControlRotation().Yaw; HomeFlying=Hero->Flying();
    }
    Index=I; Step=0; Clock=0; Low=0; Height=-1; Count=3; Since=99;
    Failed=Record=Carrying=false;
    Stage=EStage::Ready;
    Hero->Place(Now().Start,Now().Yaw,true);
    Hero->Pinned=true;
    Before=Now().Start;
    Mark();
    UE_LOG(LogTemp,Display,TEXT("SKY_TRIAL begin %s"),Now().Id);
}
void ATrials::Quit()
{
    if(Stage==EStage::Off) return;
    auto Hero=CastChecked<AWanderer>(GetWorld()->GetFirstPlayerController()->GetPawn());
    Stage=EStage::Off;
    Carrying=false;
    Hero->Pinned=false;
    Hero->Place(Home,HomeYaw,HomeFlying);
    Mark();
}
bool ATrials::Rescue()
{
    if(Stage!=EStage::Go) return false;
    // The clock keeps running, so leaving the course is never a shortcut.
    auto Hero=CastChecked<AWanderer>(GetWorld()->GetFirstPlayerController()->GetPawn());
    const FVector At=Step?Now().Path[Step-1]+Z*(Now().Kind==ETrial::Courier?400:0):Now().Start;
    Hero->Place(At,(Goal()-At).Rotation().Yaw,true);
    Before=At;
    return true;
}
void ATrials::Finish(bool Won)
{
    auto Hero=CastChecked<AWanderer>(GetWorld()->GetFirstPlayerController()->GetPawn());
    Stage=EStage::Done;
    Failed=!Won;
    Carrying=false;
    if(Won)
    {
        const float V=Score();
        Record=Best[Index]<0 || (Metres()?V>Best[Index]:V<Best[Index]);
        if(Record)
        {
            Best[Index]=V;
            GConfig->SetFloat(Saved,Now().Id,V,GGameUserSettingsIni);
            GConfig->Flush(false,GGameUserSettingsIni);
        }
    }
    Hero->Sound(Won?4:2);
    Mark();
    UE_LOG(LogTemp,Display,TEXT("SKY_TRIAL end %s won=%d score=%.2f medal=%d record=%d"),Now().Id,Won,Score(),Won?Medal(Index,Score()):0,Record);
}
void ATrials::Mark()
{
    // Only what is needed next is drawn: the live marker, and the one after it.
    const bool On=Stage==EStage::Ready || Stage==EStage::Go;
    const ETrial Kind=Now().Kind;
    const bool Ringed=Kind==ETrial::Rings || Kind==ETrial::Dive;
    const auto& P=Now().Path;
    for(int J=0;J<2;J++)
    {
        const int I=Step+J;
        const bool Show=On && Kind!=ETrial::Skim && P.IsValidIndex(I) && (Ringed || J==0);
        Hoops[J]->SetVisibility(Show);
        if(!Show) continue;
        Hoops[J]->SetWorldLocation(Ringed?P[I]:P[I]-Z*70);
        Hoops[J]->SetWorldRotation(Ringed?Facing(I).ToOrientationRotator():FRotator(90,0,0));
        Hoops[J]->SetWorldScale3D(FVector(Ringed?1:Drop/Hoop));
    }
    Shaft->SetVisibility(On && Kind==ETrial::Courier);
    Shaft->SetWorldLocation(Goal()-Z*130);
    Parcel->SetVisibility(On && Kind==ETrial::Courier);
}
void ATrials::Advance(AWanderer* Hero)
{
    ++Step;
    Since=0;
    if(Step>=Now().Path.Num()) {Finish(true);return;}
    Carrying=Now().Kind==ETrial::Courier;
    Hero->Sound(3);
    Mark();
}

void ATrials::Tick(float Dt)
{
    Super::Tick(Dt);
    auto Hero=Cast<AWanderer>(GetWorld()->GetFirstPlayerController()->GetPawn());
    if(!Hero) return;
    Test(Hero,Dt);
    if(Hero->Frozen) return;
    Since+=Dt;
    Spin+=Dt;
    const FVector Here=Hero->GetActorLocation();
    if(Stage==EStage::Ready)
    {
        const int Was=FMath::CeilToInt(Count);
        Count-=Dt;
        if(FMath::CeilToInt(Count)!=Was) Hero->Sound(Count<=0?3:0);
        if(Count<=0)
        {
            Stage=EStage::Go;
            Hero->Pinned=false;
            Before=Here;
        }
    }
    if(Stage==EStage::Go)
    {
        const FTrial& T=Now();
        Clock+=Dt;
        const FVector Move=Here-Before;
        if(T.Kind==ETrial::Rings || T.Kind==ETrial::Dive)
        {
            // Swept against the ring's disc, so no speed can skip through it.
            const FVector Mid=Goal(),Way=Facing(Step);
            const double D0=FVector::DotProduct(Before-Mid,Way),D1=FVector::DotProduct(Here-Mid,Way);
            if(D0*D1<=0 && !FMath::IsNearlyEqual(D0,D1) && FVector::Dist(FMath::Lerp(Before,Here,D0/(D0-D1)),Mid)<Hoop) Advance(Hero);
        }
        else if(T.Kind==ETrial::Courier)
        {
            if(FVector::Dist(Here,Goal())<Drop && Hero->GetVelocity().Size()<1000) Advance(Hero);
        }
        else
        {
            FHitResult Floor;
            Height=-1;
            if(GetWorld()->LineTraceSingleByChannel(Floor,Here,Here-Z*3000,ECC_Visibility,FCollisionQueryParams(NAME_None,false,Hero))) Height=float(Floor.Distance)/100;
            if(Hero->Flying() && Hero->Held[8] && Height>=0 && Height*100<Skim) Low+=float(Move.Size2D())/100;
            if(Clock>=T.Limit) {Clock=T.Limit; Finish(true);}
        }
        if(Stage==EStage::Go && Clock>=T.Limit) Finish(false);
    }
    Before=Here;
    if(Shaft->IsVisible())
    {
        // The parcel waits at the first stop, then rides at the traveler's belt.
        if(Carrying) Parcel->SetWorldLocationAndRotation(Hero->Body->GetComponentTransform().TransformPosition(FVector(34,0,-22)),Hero->Body->GetComponentQuat());
        else Parcel->SetWorldLocationAndRotation(Goal()+Z*12*FMath::Sin(Spin*2),FRotator(0,Spin*60,0));
        Parcel->SetWorldScale3D(FVector(Carrying?1:2.4));
    }
}

void ATrials::Test(AWanderer* Hero,float Dt)
{
#if !UE_BUILD_SHIPPING
    // -SkyTrials: check every course for obstacles, then fly each one with real key input, then try the menus.
    if(!FParse::Param(FCommandLine::Get(),TEXT("SkyTrials"))) return;
    static int N=0,Phase=0,Which=0,Wait=0,Gems=0;
    static FVector Left;
    auto PC=GetWorld()->GetFirstPlayerController();
    auto HUD=CastChecked<AHorizon>(PC->GetHUD());
    auto Say=[](bool Ok,const FString& What){UE_LOG(LogTemp,Display,TEXT("SKY_TRIAL %s %s"),Ok?TEXT("PASS"):TEXT("FAIL"),*What);};
    static TMap<FKey,bool> Down;
    auto Key=[&](FKey K,bool On)
    {
        if(Down.FindOrAdd(K)==On) return;
        Down[K]=On;
        PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,On?IE_Pressed:IE_Released,On?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    auto Free=[&](){TArray<FKey> Ks; Down.GetKeys(Ks); for(FKey K:Ks) Key(K,false);};
    AIslands* Land=HUD->Land;
    if(++N<60 || !Land) return;
    if(N==60)
    {
        const auto Body=FCollisionShape::MakeCapsule(36,85);
        FCollisionQueryParams Skip(NAME_None,false,Hero);
        for(int I=0;I<All().Num();I++)
        {
            const FTrial& T=All()[I];
            int Bad=0;
            double Lowest=1e9,Highest=-1e9;
            FVector From=T.Start;
            for(FVector P:T.Path)
            {
                FHitResult Hit;
                Lowest=FMath::Min(Lowest,P.Z); Highest=FMath::Max(Highest,FMath::Max(P.Z,T.Start.Z));
                Bad+=P.Size2D()>105000;
                if(T.Kind==ETrial::Courier || T.Kind==ETrial::Skim)
                {
                    if(T.Kind==ETrial::Skim) P=T.Start;
                    if(GetWorld()->OverlapBlockingTestByChannel(P,FQuat::Identity,ECC_Pawn,Body,Skip)) {++Bad;UE_LOG(LogTemp,Display,TEXT("SKY_TRIAL blocked stop %s"),*P.ToString());}
                }
                else if(GetWorld()->SweepSingleByChannel(Hit,From,P,FQuat::Identity,ECC_Pawn,Body,Skip)) {++Bad;UE_LOG(LogTemp,Display,TEXT("SKY_TRIAL blocked leg at %s by %s"),*Hit.ImpactPoint.ToString(),*GetNameSafe(Hit.GetComponent()));}
                From=P;
            }
            Say(!Bad && Lowest>-4300 && Highest<23500,FString::Printf(TEXT("%s course is clear and inside the limits"),T.Id));
        }
        // Take one fragment first. Missions must never change the story.
        Hero->Place(Land->Spots[0],0,true);
        return;
    }
    if(N==70)
    {
        Gems=Land->Count;
        Left=Hero->GetActorLocation();
        Say(Gems==1,TEXT("story fragment held before the missions"));
        Best.Init(-1,All().Num());
        HUD->Launch(0);
        return;
    }
    if(N<72) return;
    const FTrial& T=Now();
    if(Phase==0)
    {
        if(Stage==EStage::Ready)
        {
            static int Held=-1;
            if(Count<1.5f && Held!=Which) Held=Which,Say(Hero->GetVelocity().Size()<1 && FVector::Dist(Hero->GetActorLocation(),T.Start)<5,FString::Printf(TEXT("%s countdown holds the start"),T.Id));
            return;
        }
        if(Stage==EStage::Go)
        {
            const FVector Here=Hero->GetActorLocation();
            FVector To=Goal();
            if(T.Kind==ETrial::Skim)
            {
                // Circle low around the middle of the meadow, tapping rise to hold height.
                const FVector Mid=Shape::Centers[1]+FVector(1200,-900,0);
                const double A=FMath::Atan2(Here.Y-Mid.Y,Here.X-Mid.X)+.75;
                To=Mid+Radial(A)*1900;
                PC->SetControlRotation(FRotator(0,(To-Here).Rotation().Yaw,0));
                Key(EKeys::G,true);
                Key(EKeys::SpaceBar,Height>=0 && Height<8.4f);
            }
            else
            {
                if(T.Kind==ETrial::Courier && FVector::Dist2D(Here,To)>2500) To.Z=FMath::Max(To.Z,Here.Z<To.Z+1500?To.Z+2200:To.Z+1500);
                const FVector D=To-Here;
                const double Off=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(D.GetSafeNormal(),Hero->GetVelocity().GetSafeNormal()),-1.,1.)));
                FRotator Look=D.Rotation();
                Look.Pitch=FMath::Clamp(Look.Pitch,-73.,73.);
                PC->SetControlRotation(Look);
                const bool Near=T.Kind==ETrial::Courier && D.Size()<2600;
                Key(EKeys::W,!Near || D.Size()>500 || Hero->GetVelocity().Size()<300);
                Key(EKeys::LeftShift,!Near && (Off<48 || Hero->GetVelocity().Size()<1500));
                Key(EKeys::LeftControl,T.Kind==ETrial::Dive && Look.Pitch<-60);
            }
            return;
        }
        Free();
        if(Stage==EStage::Done && ++Wait==20)
        {
            Wait=0;
            Say(!Failed && Best[Which]==Score() && Record,FString::Printf(TEXT("%s flown to the end, %s, medal %d"),T.Id,*Text(Which,Score()),Medal(Which,Score())));
            float Kept=-1;
            GConfig->GetFloat(Saved,T.Id,Kept,GGameUserSettingsIni);
            Say(FMath::IsNearlyEqual(Kept,Best[Which],.01f),FString::Printf(TEXT("%s best result saved"),T.Id));
            Say(HUD->Page==EPage::Result,FString::Printf(TEXT("%s result page"),T.Id));
            if(++Which<All().Num()) HUD->Launch(Which);
            else {Phase=1; HUD->Launch(0);}
        }
        return;
    }
    if(Phase==1)
    {
        // Restart in the middle of a run, a worse run, then quit from the pause menu.
        ++Wait;
        if(Wait==230) {Key(EKeys::W,true);}
        if(Wait==260) {Free();Say(Stage==EStage::Go && Clock>0,TEXT("mission under way"));HUD->Open(EPage::Pause);}
        if(Wait==270) {const float C=Clock;Say(Hero->Frozen && C>0,TEXT("pause stops the mission"));Step=3;HUD->Act(EDo::Again);}
        if(Wait==272) Say(Stage==EStage::Ready && Step==0 && Clock==0 && HUD->Page==EPage::Sky,TEXT("restart returns to the start"));
        if(Wait==470) {const float Old=Best[0];Clock=Old+1;Step=Now().Path.Num()-1;Advance(Hero);Say(!Record && Best[0]==Old,TEXT("a slower run keeps the best result"));}
        if(Wait==490) {HUD->Launch(1);}
        if(Wait==700) {Hero->SetActorLocation(FVector(0,0,-5000));}
        if(Wait==703) Say(Stage==EStage::Go && FVector::Dist(Hero->GetActorLocation(),Now().Start)<200,TEXT("leaving the sky returns to the course"));
        if(Wait==710) {Clock=Now().Limit+1;}
        if(Wait==715) Say(Stage==EStage::Done && Failed && !Record,TEXT("time limit ends the mission"));
        if(Wait==720) {HUD->Launch(2);}
        if(Wait==730) {HUD->Open(EPage::Pause);HUD->Act(EDo::Leave);}
        if(Wait==733)
        {
            Say(Stage==EStage::Off && HUD->Page==EPage::Sky && !Hero->Pinned && FVector::Dist(Hero->GetActorLocation(),Left)<60,TEXT("quit returns to where you were"));
            Say(Land->Count==Gems && !Land->Won,TEXT("story progress unchanged by every mission"));
            FPlatformMisc::RequestExit(false);
        }
    }
#endif
}
