#include "Flight.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/PlayerController.h"
#include "Components/CapsuleComponent.h"
#include "Islands.h"
#include "Horizon.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "ProceduralMeshComponent.h"
#include "InputKeyEventArgs.h"
#include "Trials.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/StaticMeshComponent.h"
#include "Misc/App.h"

ASkyMode::ASkyMode()
{
    DefaultPawnClass=AWanderer::StaticClass();
    HUDClass=AHorizon::StaticClass();
}

void ASkyMode::StartPlay()
{
    Super::StartPlay();
    GetWorld()->SpawnActor<AIslands>();
    GetWorld()->SpawnActor<ATrials>();
}

AWanderer::AWanderer()
{
    PrimaryActorTick.bCanEverTick=true;
    bUseControllerRotationYaw=false;
    GetCapsuleComponent()->InitCapsuleSize(36,85);
    auto M=GetCharacterMovement();
    M->bOrientRotationToMovement=true;
    M->RotationRate=FRotator(0,420,0);
    M->JumpZVelocity=600;
    M->AirControl=.65f;
    M->BrakingDecelerationFlying=4200;
    M->MaxAcceleration=3300;
    Boom=CreateDefaultSubobject<USpringArmComponent>("Boom");
    Boom->SetupAttachment(RootComponent);
    Boom->bUsePawnControlRotation=true;
    Boom->TargetArmLength=470;
    Boom->SocketOffset=FVector(0,0,48);
    Boom->bEnableCameraLag=true;
    Boom->CameraLagSpeed=10;
    Boom->bEnableCameraRotationLag=true;
    Boom->CameraRotationLagSpeed=45;
    Boom->CameraLagMaxDistance=260;
    View=CreateDefaultSubobject<UCameraComponent>("View");
    View->SetupAttachment(Boom,USpringArmComponent::SocketName);
    auto& Grade=View->PostProcessSettings;
    Grade.bOverride_ColorSaturation=Grade.bOverride_ColorContrast=true;
    Grade.ColorSaturation=FVector4(1.09,1.09,1.09,1);
    Grade.ColorContrast=FVector4(1.09,1.09,1.09,1);
    Grade.bOverride_VignetteIntensity=Grade.bOverride_BloomIntensity=true;
    Grade.VignetteIntensity=.28f;
    Grade.BloomIntensity=.55f;
    Grade.bOverride_AmbientOcclusionIntensity=Grade.bOverride_AmbientOcclusionRadius=true;
    Grade.AmbientOcclusionIntensity=.65f;
    Grade.AmbientOcclusionRadius=110;
    Body=CreateDefaultSubobject<UProceduralMeshComponent>("Mantle");
    Body->SetupAttachment(RootComponent);
    Left=CreateDefaultSubobject<UProceduralMeshComponent>("Port");
    Right=CreateDefaultSubobject<UProceduralMeshComponent>("Starboard");
    Left->SetupAttachment(Body);
    Right->SetupAttachment(Body);
    Ribbon=CreateDefaultSubobject<UProceduralMeshComponent>("Wake");
    Ribbon->SetupAttachment(RootComponent);
    Ribbon->SetUsingAbsoluteLocation(true);
    Ribbon->SetUsingAbsoluteRotation(true);
    Lines=CreateDefaultSubobject<UProceduralMeshComponent>("SpeedLines");
    Lines->SetupAttachment(RootComponent);
    Lines->SetUsingAbsoluteLocation(true);
    Lines->SetUsingAbsoluteRotation(true);
}

float AWanderer::Lens() const {return View->FieldOfView;}
bool AWanderer::Flying() const {return GetCharacterMovement()->IsFlying();}

enum { Ahead, Back, West, East, Lift, Dive, Rush, Flight, Glide, Dash };
void AWanderer::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    auto PC=CastChecked<APlayerController>(Controller);
    auto Sub=ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer());
    auto Enhanced=CastChecked<UEnhancedInputComponent>(Input);
    Keys=NewObject<UInputMappingContext>(this);
    const FKey Keyboard[]={EKeys::W,EKeys::S,EKeys::A,EKeys::D,EKeys::SpaceBar,EKeys::LeftControl,EKeys::LeftShift,EKeys::F,EKeys::G,EKeys::E};
    const FKey Gamepad[]={EKeys::Invalid,EKeys::Invalid,EKeys::Invalid,EKeys::Invalid,EKeys::Gamepad_FaceButton_Bottom,
        EKeys::Gamepad_FaceButton_Right,EKeys::Gamepad_RightTrigger,EKeys::Gamepad_FaceButton_Top,EKeys::Gamepad_LeftTrigger,EKeys::Gamepad_FaceButton_Left};
    for(int32 I=0;I<10;++I)
    {
        auto A=NewObject<UInputAction>(Keys);
        Keys->MapKey(A,Keyboard[I]);
        if(Gamepad[I].IsValid()) Keys->MapKey(A,Gamepad[I]);
        Enhanced->BindAction(A,ETriggerEvent::Started,this,&AWanderer::Press,I);
        Enhanced->BindAction(A,ETriggerEvent::Completed,this,&AWanderer::Release,I);
        Enhanced->BindAction(A,ETriggerEvent::Canceled,this,&AWanderer::Release,I);
    }
    Sub->AddMappingContext(Keys,0);
    PC->SetControlRotation(FRotator(-11,0,0));
}

void AWanderer::Toggle()
{
    auto M=GetCharacterMovement();
    if(Flying()) M->SetMovementMode(MOVE_Falling);
    else
    {
        const bool Ground=M->IsMovingOnGround();
        M->SetMovementMode(MOVE_Flying);
        M->Velocity.Z=Ground?1700:FMath::Max(M->Velocity.Z,650.);
        SinceLaunch=0;
        LaunchFrom=GetActorLocation()-FVector(0,0,85);
        Impact(Ground?1.f:.45f,Ground?.085f:.04f);
        Sound(5);
    }
}
void AWanderer::Press(int32 I)
{
    if(Frozen || Pinned) return;
    Held[I]=true;
    if(I==Flight) Toggle();
    if(I==Lift && !Flying()) Jump();
    if(I==Rush) Sound(1);
    if(I==Dash && Flying() && Pulse<=0)
    {
        Pulse=1.6f;
        GetCharacterMovement()->Velocity=GetControlRotation().Vector()*Burst;
        Impact(.3f,.025f);
        Sound(1);
    }
}
void AWanderer::Release(int32 I)
{
    Held[I]=false;
    if(I==Lift) StopJumping();
}
void AWanderer::Landed(const FHitResult& Hit)
{
    Super::Landed(Hit);
    Sound(2);
}
void AWanderer::Place(FVector At,double Yaw,bool Fly)
{
    auto M=GetCharacterMovement();
    M->StopMovementImmediately();
    SetActorLocationAndRotation(At,FRotator(0,Yaw,0),false,nullptr,ETeleportType::TeleportPhysics);
    M->SetMovementMode(Fly?MOVE_Flying:MOVE_Falling);
    Controller->SetControlRotation(FRotator(-11,Yaw,0));
    LastYaw=Yaw;
    Pulse=Momentum=TurnRate=0;
    SinceLaunch=99;
    for(auto& W:Wake) W.Reset();
    WakePower.Reset();
}
void AWanderer::ResetFlight()
{
    Place(FVector(0,0,45),0,false);
    Age=0;
}
void AWanderer::ApplyAim()
{
    Boom->bEnableCameraRotationLag=Aim.Smooth>0;
    Boom->CameraRotationLagSpeed=Aim.Smooth==2?17:45;
}
void AWanderer::Impact(float Power,float Hold)
{
    if(!Impacts) return;
    // A stronger pulse in progress is never cut short by a lighter one.
    if(ImpactAge<ImpactHold+.16f && Power<ImpactPower) return;
    ImpactPower=Power; ImpactHold=Hold; ImpactAge=0;
}
void AWanderer::TickImpact()
{
    // Runs on real time, so the freeze cannot lengthen itself.
    ImpactAge+=FMath::Min(float(FApp::GetDeltaTime()),.05f);
    const bool Hold=!Frozen && ImpactAge<ImpactHold;
    if(Hold!=Slowed)
    {
        Slowed=Hold;
        UGameplayStatics::SetGlobalTimeDilation(this,Hold?.04f:1.f);
    }
    Flash=Frozen?0.f:ImpactPower*(1-FMath::SmoothStep(ImpactHold,ImpactHold+.16f,ImpactAge));
    auto& Blend=View->PostProcessSettings.WeightedBlendables.Array;
    if(!Ink)
    {
        auto Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Sky/Look/Impact.Impact"));
        if(!Base) return;
        Ink=UMaterialInstanceDynamic::Create(Base,this);
        Blend.Add(FWeightedBlendable(0,Ink));
    }
    // Weight zero removes the pass completely, so it costs nothing outside the flash.
    // The first frames run it once at zero strength, so its shader is ready before the first takeoff.
    if(Blend.Num()) Blend[0].Weight=Flash>.004f || Warm++<20?1.f:0.f;
    Ink->SetScalarParameterValue(TEXT("Power"),Flash);
}
namespace
{
float StickResponse(float Raw,float Curve=1)
{
    // Map the edge of the dead zone continuously to zero, keeping full travel.
    // Full deflection is explicit. Fast float math can turn the divide into a reciprocal multiply that lands just under 1.
    const float Size=FMath::Abs(Raw);
    if(Size<=.15f) return 0.f;
    if(Size>=1.f) return FMath::Sign(Raw);
    return FMath::Sign(Raw)*FMath::Pow(FMath::Min((Size-.15f)/.85f,1.f),Curve);
}
}
void AWanderer::Tick(float Dt)
{
    Super::Tick(Dt);
    auto PC=Cast<APlayerController>(Controller);
    if(!PC) return;
    Probe(Dt);
    TickImpact();
    AirSound();
    Score(Dt);
    auto M=GetCharacterMovement();
    M->SetComponentTickEnabled(!Frozen);
    if(Frozen) return;
    Age+=Dt;
    Pulse=FMath::Max(0.f,Pulse-Dt);
    SinceLaunch+=Dt;
    FVector Pos=GetActorLocation();
    if(Pos.Z < -4800 || Pos.Z>24000 || Pos.Size2D()>110000)
    {
        for(TActorIterator<ATrials> It(GetWorld());It;++It) if(It->Rescue()) return;
        ResetFlight();
        return;
    }

    auto Stick=[PC,this](FKey K,float Curve)
    {
        float V=StickResponse(PC->GetInputAnalogKeyState(K),Curve);
        if(V==0) return 0.f;
        Pad=true;
        return V;
    };
    float X=0,Y=0;
    PC->GetInputMouseDelta(X,Y);
    if(X!=0 || Y!=0 || PC->IsInputKeyDown(EKeys::W)) Pad=false;
    const float Flip=Aim.Invert?-1.f:1.f;
    // Stick turning uses real time, so aiming stays even while an impact frame holds the world.
    const float Real=FMath::Min(float(FApp::GetDeltaTime()),.1f);
    FRotator Look=PC->GetControlRotation().GetNormalized();
    Look.Yaw+=Aim.MouseX*X*.125f+Aim.StickX*Stick(EKeys::Gamepad_RightX,Aim.Curve)*Real*165;
    Look.Pitch=FMath::Clamp(Look.Pitch+Flip*(Aim.MouseY*Y*.125f+Aim.StickY*Stick(EKeys::Gamepad_RightY,Aim.Curve)*Real*120),-73.,73.);
    PC->SetControlRotation(Look);
    bool Air=Flying(), Coast=Air && Held[Glide];
    float Throttle=Held[Ahead]-Held[Back]+Stick(EKeys::Gamepad_LeftY,1);
    float Side=Held[East]-Held[West]+Stick(EKeys::Gamepad_LeftX,1);
    float Up=Held[Lift]-Held[Dive];
    if(Pinned) {Throttle=Side=Up=0; M->Velocity=FVector::ZeroVector; Coast=false;}
    FRotator Flat(0,Look.Yaw,0);
    FVector Dir=(Air?Look:Flat).Vector()*Throttle + Flat.RotateVector(FVector::RightVector)*Side;
    if(Coast)
    {
        Dir=Flat.Vector()+Dir*.45-FVector(0,0,.13);
        M->Velocity.Z=FMath::FInterpTo(M->Velocity.Z,Up>0?420.:-185.,double(Dt),7.);
    }
    if(Air) Dir.Z+=Up;
    const FVector Aimed=Dir.GetSafeNormal();
    const double Pace=M->Velocity.Size();
    const bool Dashing=Pulse>1.36f;
    const float Base=Held[Rush]?Sprint:Coast?Soar:Cruise;
    // Height is energy: a dive builds speed that carries into the climb after it, and climbing spends it.
    const float Slope=Air && Pace>200?float(-M->Velocity.Z/Pace):0.f;
    Momentum=FMath::FInterpTo(Momentum,Coast?0.f:Slope*Base*(Slope>0?.42f:.20f),Dt,Slope>0?1.5f:.8f);
    M->MaxWalkSpeed=Held[Rush]?980:470;
    M->MaxFlySpeed=Dashing?Burst:Base+Momentum;
    M->MaxAcceleration=Air?(Held[Rush]?6200:5000):3600;
    if(Air && !Dashing && Pace>400 && !Aimed.IsNearlyZero() && FVector::DotProduct(Aimed,M->Velocity)>-.6*Pace)
    {
        // Carve turns instead of skidding: swing the velocity toward the aim without losing speed.
        const FVector Way=FMath::VInterpNormalRotationTo(M->Velocity/Pace,Aimed,Dt,Coast?80.f:115.f);
        M->Velocity=Way*Pace;
    }
    if(!Dashing && !Pinned) AddMovementInput(Aimed,FMath::Min(1.,Dir.Size()));
    if(Air && !Pinned && (Up<0 || (Coast && Up==0)))
    {
        FHitResult Floor;
        if(GetWorld()->LineTraceSingleByChannel(Floor,Pos,Pos-FVector(0,0,114),ECC_Visibility,FCollisionQueryParams(NAME_None,false,this))
            && Floor.Normal.Z>.62) M->SetMovementMode(MOVE_Falling);
    }
    const float Speed=FMath::Clamp(float(M->Velocity.Size()/Sprint),0.f,1.25f);
    // Takeoff jolt: a short dip and a rumble that dies away in under a second. It never touches the aim.
    const float Kick=FMath::Exp(-4.2f*SinceLaunch)*FMath::Clamp(1.4f-SinceLaunch,0.f,1.f);
    const double A=Shake?Kick:0, W=SinceLaunch;
    Tremor=FVector(-14*A*FMath::Sin(W*9),7*A*FMath::Sin(W*61),A*(9*FMath::Sin(W*73+1)-26*FMath::Sin(FMath::Min(W*7,PI))));
    Jolt=FRotator(A*(1.0*FMath::Sin(W*67+.5)+1.5*FMath::Sin(FMath::Min(W*7,PI))),A*.55*FMath::Sin(W*53),A*1.5*FMath::Sin(W*47));
    View->SetRelativeLocationAndRotation(Tremor,Jolt+FRotator(-8*Lean,0,0));
    // Limit sudden zoom steps on a hitch while retaining the full range.
    float CameraDt=FMath::Min(Dt,.05f);
    View->SetFieldOfView(FMath::Lerp(View->FieldOfView,78.f+FMath::Min(Speed,1.15f)*15+9*Kick,1.f-FMath::Exp(-4.f*CameraDt)));
    Boom->TargetArmLength=FMath::FInterpTo(Boom->TargetArmLength,CameraScale*(Air?690.f+90*Speed:470.f),CameraDt,3);
    // Sit higher in flight, so the level body and spread wings are seen from above rather than edge-on.
    Boom->SocketOffset.Z=FMath::FInterpTo(Boom->SocketOffset.Z,Air?48.+290*Lean:48.,CameraDt,3);
    Pose(Dt,Side);
    Trails(Dt);
}

void AWanderer::Probe(float Dt)
{
#if !UE_BUILD_SHIPPING
    if(!FParse::Param(FCommandLine::Get(),TEXT("SkyTest"))) return;
    static int32 N=0;
    ++N;
    auto PC=CastChecked<APlayerController>(Controller);
    auto Key=[PC](FKey K,bool Down){
        PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    auto Check=[this](bool Ok,const TCHAR* Label){
        UE_LOG(LogTemp,Display,TEXT("SKY_TEST %s %s pos=%s speed=%.0f"),Ok?TEXT("PASS"):TEXT("FAIL"),Label,*GetActorLocation().ToString(),GetVelocity().Size());
    };
    static float TopLean=0,LowWing=1e9f,HighWing=-1e9f,Peak=0;
    static int Held0=0,Flashes=0;
    static bool Lit=false;
    // Steps: how often each foot comes down, how far it reaches, and how much a planted foot slides over the ground.
    static int Plants[2]={};
    static float Slip=0,Went=0,Most=0,Least=0;
    static FVector Was[2];
    static bool WasDown[2]={true,true};
    for(int J=0;J<2;J++)
    {
        const FVector At=Foot[J]->GetComponentLocation();
        const float X=GetActorTransform().InverseTransformPosition(At).X;
        Most=FMath::Max(Most,X); Least=FMath::Min(Least,X);
        if(Down[J] && WasDown[J]) {Slip+=FVector::Dist2D(At,Was[J]); Went+=GetVelocity().Size2D()/60;}
        Plants[J]+=Down[J] && !WasDown[J];
        Was[J]=At; WasDown[J]=Down[J];
    }
    auto Mark=[&]{Plants[0]=Plants[1]=0;Slip=Went=Most=Least=0;};
    auto Stepped=[&](const TCHAR* Label){
        UE_LOG(LogTemp,Display,TEXT("SKY_STEPS %s plants=%d,%d reach=%.0f..%.0f slip=%.1f of %.1f cm"),Label,Plants[0],Plants[1],Least,Most,Slip,Went);
        Check(Plants[0]>=1 && Plants[1]>=1 && Most>18 && Least< -18 && Went>20 && Slip<.2f*Went,Label);
    };
    if(N==76) Mark();
    if(N==59) Check(StickResponse(.15f)==0 && StickResponse(.151f)<.002f &&
        StickResponse(-1)==-1 && StickResponse(1)==1 && StickResponse(1,2.5f)==1 && StickResponse(.6f,2)<StickResponse(.6f,1),TEXT("smooth stick threshold, endpoints and curve"));
    if(N==60){Check(GetCharacterMovement()->IsMovingOnGround(),TEXT("ground")); Key(EKeys::W,true);}
    if(N==110){Check(GetActorLocation().X>150,TEXT("walk"));Stepped(TEXT("feet step while walking forward"));Key(EKeys::W,false);}
    if(N==116){Impacts=true;Key(EKeys::F,true);}
    if(N>=117 && N<150)
    {
        // Impact frames: a short hold, one flash, and then nothing left behind.
        Held0+=Slowed;
        Flashes+=Flash>.5f && !Lit;
        Lit=Flash>.5f;
        Peak=FMath::Max(Peak,Flash);
    }
    if(N==120) Key(EKeys::F,false);
    if(N==150)
    {
        Check(Flying() && Held0>=3 && Held0<=7 && Flashes==1 && Peak>.95f && Flash==0 && !Slowed && GetWorld()->GetWorldSettings()->TimeDilation==1,TEXT("impact frames on launch: one flash, short hold"));
        Check(GetActorLocation().Z>230,TEXT("launch"));
        Key(EKeys::SpaceBar,true);
    }
    if(N==220)
    {
        Check(Flying()&&GetActorLocation().Z>1400,TEXT("ascend"));
        Check(Lean<.05f || Body->GetUpVector().Z>.9,TEXT("upright while rising"));
        SetActorLocation(FVector(-3000,0,2600));
        PC->SetControlRotation(FRotator::ZeroRotator);
        Key(EKeys::SpaceBar,false);Key(EKeys::W,true);Key(EKeys::LeftShift,true);
    }
    if(N>255 && N<=300) {LowWing=FMath::Min(LowWing,WingAngle[0]);HighWing=FMath::Max(HighWing,WingAngle[0]);}
    if(N==300)
    {
        Check(GetVelocity().Size()>4000,TEXT("sprint"));
        const double Tipped=FMath::RadiansToDegrees(FMath::Acos(Body->GetUpVector().Z));
        UE_LOG(LogTemp,Display,TEXT("SKY_POSE lean=%.1f deg wing %.1f..%.1f"),Tipped,LowWing,HighWing);
        Check(Tipped>70 && Tipped<95,TEXT("nearly horizontal in flight"));
        Check(HighWing-LowWing>25,TEXT("wings beat while sprinting"));
        Check(Plumes.Num()>=3 && LinePower>.3f && Ribbon->IsVisible(),TEXT("feather flutter, speed lines and wingtip trails"));
        Check(View->FieldOfView>88 && Boom->TargetArmLength>660 && Boom->bDoCollisionTest,TEXT("flight camera"));
        PC->SetControlRotation(FRotator(0,50,0));
    }
    if(N==318) Check(Bank>12,TEXT("banks into a turn"));
    if(N==330) {PC->SetControlRotation(FRotator(-60,0,0));SetActorLocation(FVector(-9000,0,14000));}
    if(N==400) {Check(GetVelocity().Size()>5400 && GetVelocity().Z< -3500,TEXT("dive builds speed"));PC->SetControlRotation(FRotator(35,0,0));}
    if(N==448) Check(GetVelocity().Size()>4550 && GetVelocity().Z>800,TEXT("speed carries into the climb"));
    if(N==450)
    {
        Key(EKeys::LeftShift,false);Key(EKeys::W,false);
        SetActorLocation(FVector(-1500,0,1500));
        PC->SetControlRotation(FRotator::ZeroRotator);
        Key(EKeys::G,true);
    }
    if(N==490){Check(Flying()&&GetVelocity().Z<0&&GetVelocity().Size2D()>1500,TEXT("glide"));Key(EKeys::G,false);SetActorLocation(FVector(-1100,0,1100));Key(EKeys::LeftControl,true);}
    if(N==620){Check(GetCharacterMovement()->IsMovingOnGround(),TEXT("land"));Check(Body->GetUpVector().Z>.97,TEXT("upright after landing"));Key(EKeys::LeftControl,false);Impacts=false;ImpactAge=99;Key(EKeys::Gamepad_FaceButton_Top,true);}
    if(N>620 && N<631 && (Slowed || Flash>0)) Check(false,TEXT("impact frames stay off"));
    if(N==631){Check(Flying(),TEXT("controller flight, impact frames off"));Key(EKeys::Gamepad_FaceButton_Top,false);Key(EKeys::Gamepad_FaceButton_Left,true);}
    if(N==636){Check(GetVelocity().Size()>4800 && Pulse>0,TEXT("dash"));Key(EKeys::Gamepad_FaceButton_Left,false);Impacts=true;}
    if(N==637)
    {
        // Separate aim settings and invert, measured on the real camera angle.
        Aim=FAim(); Aim.StickX=.5f; Aim.StickY=2; Aim.Curve=1; Aim.Invert=true; ApplyAim();
        PC->SetControlRotation(FRotator::ZeroRotator);
        for(FKey K:{EKeys::Gamepad_RightX,EKeys::Gamepad_RightY}) PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,1.f,1.f/60,1,FPlatformTime::Cycles64()));
    }
    if(N==641)
    {
        const FRotator R=PC->GetControlRotation().GetNormalized();
        UE_LOG(LogTemp,Display,TEXT("SKY_AIM yaw=%.2f pitch=%.2f"),R.Yaw,R.Pitch);
        Check(R.Yaw>.5 && R.Pitch< -1 && FMath::IsNearlyEqual(-R.Pitch/R.Yaw,2*120/(.5*165),.15),TEXT("separate stick axes and inverted look"));
        for(FKey K:{EKeys::Gamepad_RightX,EKeys::Gamepad_RightY}) PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,0.f,1.f/60,1,FPlatformTime::Cycles64()));
        Aim=FAim(); ApplyAim();
        SetActorLocation(FVector(0,0,-5000));
    }
    if(N==720)
    {
        Check(GetCharacterMovement()->IsMovingOnGround() && GetActorLocation().Size()<100 && Pulse==0,TEXT("respawn"));
        // Face away from the eastern side of the Sanctuary arch pillar.
        SetActorLocation(FVector(2260,479,2));
        PC->SetControlRotation(FRotator::ZeroRotator);
    }
    if(N==780)
    {
        Check(Boom->IsCollisionFixApplied() && View->GetComponentLocation().X>2010,TEXT("arch camera obstruction"));
        PC->SetControlRotation(FRotator(0,180,0));
    }
    if(N==840)
    {
        Check(!Boom->IsCollisionFixApplied() && View->GetComponentLocation().X>2670,TEXT("camera restored"));
        ResetFlight();
    }
    if(N==900) Key(EKeys::S,true);
    if(N==935) Mark();
    if(N==975) {Check(GetActorLocation().X< -250,TEXT("walk back"));Stepped(TEXT("feet step while walking back"));Key(EKeys::S,false);Key(EKeys::W,true);Key(EKeys::LeftShift,true);}
    if(N==1020) Mark();
    if(N==1065) {Check(GetVelocity().Size2D()>900,TEXT("run"));Stepped(TEXT("feet step while running"));Key(EKeys::W,false);Key(EKeys::LeftShift,false);}
    if(N==1110)
    {
        const FVector L=Body->GetComponentTransform().InverseTransformPosition(Foot[0]->GetComponentLocation()),R=Body->GetComponentTransform().InverseTransformPosition(Foot[1]->GetComponentLocation());
        Check(FMath::Abs(L.X)<1 && FMath::Abs(R.X)<1 && FMath::Abs(L.Z-R.Z)<8 && Down[0]|Down[1],TEXT("feet together when standing"));
        FPlatformMisc::RequestExit(false);
    }
#endif
}
