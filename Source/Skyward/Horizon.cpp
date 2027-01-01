#include "Horizon.h"
#include "Islands.h"
#include "Flight.h"
#include "Trials.h"
#include "CanvasItem.h"
#include "Engine/Engine.h"
#include "Engine/Canvas.h"
#include "EngineUtils.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "Camera/CameraComponent.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ConfigCacheIni.h"
#include "InputKeyEventArgs.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Engine/Font.h"
#include "PipelineStateCache.h"
#include "GraphicsKit.h"
#include "UObject/ConstructorHelpers.h"
#include "UnrealClient.h"

namespace
{
const TCHAR* Prefs=TEXT("Skyward");
const TCHAR* Quality[]={TEXT("Low"),TEXT("Medium"),TEXT("High"),TEXT("Ultra"),TEXT("Cinematic")};
const TCHAR* Presets[]={TEXT("Performance"),TEXT("Balanced"),TEXT("Ultra"),TEXT("Extreme"),TEXT("Cinematic")};
const TCHAR* Modes[]={TEXT("Fullscreen"),TEXT("Borderless"),TEXT("Windowed")};
const TCHAR* Smooths[]={TEXT("Off"),TEXT("Light"),TEXT("Cinematic")};
const TCHAR* Tabs[]={TEXT("Display"),TEXT("Graphics"),TEXT("Aim"),TEXT("Gameplay"),TEXT("Audio")};
const ESet First[]={ESet::Resolution,ESet::Preset,ESet::MouseX,ESet::Distance,ESet::Master,ESet::Num};
const TCHAR* Medals[]={TEXT("No medal"),TEXT("Bronze"),TEXT("Silver"),TEXT("Gold")};
const FLinearColor Cream(1,.94f,.80f), Gold(1,.66f,.21f), Deep(.017f,.020f,.062f,.90f), Soft(.62f,.60f,.72f), Night(.030f,.022f,.075f,1);
const FLinearColor Metal[]={FLinearColor(.25f,.24f,.33f),FLinearColor(.72f,.36f,.16f),FLinearColor(.74f,.79f,.88f),FLinearColor(1,.70f,.18f)};
int32 Cycle(int32 V,int32 N,int32 D){return ((V+D)%N+N)%N;}
float ScaleOf(UGameUserSettings* S)
{
    float Norm,Current,Lo,Hi;
    S->GetResolutionScaleInformationEx(Norm,Current,Lo,Hi);
    return Current<=0?100:Current;
}
struct FSlider {float* V; float Lo,Hi,Step;};
FSlider Slider(AWanderer* H,ESet S)
{
    switch(S)
    {
    case ESet::MouseX: return {&H->Aim.MouseX,.1f,3,.05f};
    case ESet::MouseY: return {&H->Aim.MouseY,.1f,3,.05f};
    case ESet::StickX: return {&H->Aim.StickX,.1f,3,.05f};
    case ESet::StickY: return {&H->Aim.StickY,.1f,3,.05f};
    case ESet::Curve: return {&H->Aim.Curve,1,3,.1f};
    case ESet::Distance: return {&H->CameraScale,.8f,1.5f,.05f};
    case ESet::Master: return {&H->Master,0,1,.05f};
    case ESet::Music: return {&H->Music,0,1,.05f};
    case ESet::Effects: return {&H->Effects,0,1,.05f};
    default: return {nullptr,0,1,.05f};
    }
}
// Order: light, mirror, shadow, texture, shape, plants, air, post, rays.
using GraphicsKit::Levels;
int32 Group(ESet S)
{
    auto G=GEngine->GetGameUserSettings();
    switch(S)
    {
    case ESet::Light: return G->GetGlobalIlluminationQuality();
    case ESet::Mirror: return G->GetReflectionQuality();
    case ESet::Shadow: return G->GetShadowQuality();
    case ESet::Texture: return G->GetTextureQuality();
    case ESet::Shape: return G->GetViewDistanceQuality();
    case ESet::Plants: return G->GetFoliageQuality();
    case ESet::Air: return G->GetVisualEffectQuality();
    case ESet::Post: return G->GetPostProcessingQuality();
    default: return -1;
    }
}
void Group(ESet S,int32 V)
{
    auto G=GEngine->GetGameUserSettings();
    switch(S)
    {
    case ESet::Light: G->SetGlobalIlluminationQuality(V); break;
    case ESet::Mirror: G->SetReflectionQuality(V); break;
    case ESet::Shadow: G->SetShadowQuality(V); break;
    case ESet::Texture: G->SetTextureQuality(V); break;
    case ESet::Shape: G->SetViewDistanceQuality(V); break;
    case ESet::Plants: G->SetFoliageQuality(V); break;
    case ESet::Air: G->SetVisualEffectQuality(V); break;
    case ESet::Post: G->SetPostProcessingQuality(V); break;
    default: break;
    }
}
using GraphicsKit::RayCard;
bool RaysOn=false;
}

AHorizon::AHorizon()
{
    // A runtime font asset: outlines are rendered at the exact pixel size, and the reference makes sure it is packaged.
    static ConstructorHelpers::FObjectFinder<UFont> Roboto(TEXT("/Engine/EngineFonts/Roboto.Roboto"));
    Face=Roboto.Object;
}

// ---------------------------------------------------------------- pages
void AHorizon::Open(EPage NewPage)
{
    Page=NewPage; Pick=0; Drag=-1;
    if(Page==EPage::Home || Page==EPage::Sky) Trail.Reset();
    if(Page==EPage::Home) Scenic=false;
    Hero->Frozen=Page!=EPage::Sky;
    for(int I=0;I<10;I++) Hero->Release(I);
    OpenedAt=FPlatformTime::Seconds();
    // A key that was already down must be let go before it can move the new menu.
    NavUp=NavDown=NavLeft=NavRight=FNav();
    auto PC=GetOwningPlayerController();
    PC->bShowMouseCursor=Hero->Frozen;
    if(Hero->Frozen) PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
    else PC->SetInputMode(FInputModeGameOnly());
    UE_LOG(LogTemp,Display,TEXT("SKY_PAGE %d"),int(Page));
}
void AHorizon::Deeper(EPage NewPage)
{
    const EPage From=Page;
    auto Kept=Trail;
    Open(NewPage);
    Trail=Kept;
    Trail.Push(From);
}
void AHorizon::Retreat()
{
    if(Trail.IsEmpty()) {if(Page==EPage::Pause) Open(EPage::Sky);return;}
    const EPage To=Trail.Pop();
    auto Kept=Trail;
    Open(To);
    Trail=Kept;
}
void AHorizon::Launch(int32 Mission)
{
    Runs->Begin(Mission);
    Open(EPage::Sky);
}

TArray<FRow> AHorizon::Rows() const
{
    TArray<FRow> R;
    auto Add=[&R](EDo Do,const TCHAR* Name,int32 Arg=0){FRow Row; Row.Do=Do; Row.Name=Name; Row.Arg=Arg; R.Add(Row);};
    const bool Begun=Land && Land->Count>0;
    switch(Page)
    {
    case EPage::Home:
        Add(EDo::Play,Begun?TEXT("Continue"):TEXT("Play"));
        Add(EDo::Missions,TEXT("Missions")); Add(EDo::Settings,TEXT("Settings")); Add(EDo::Controls,TEXT("Controls"));
        if(Begun) Add(EDo::Restart,TEXT("New journey"));
        Add(EDo::Quit,TEXT("Quit"));
        break;
    case EPage::Pause:
        Add(EDo::Play,TEXT("Resume"));
        if(Runs && Runs->Active()) {Add(EDo::Again,TEXT("Restart mission")); Add(EDo::Leave,TEXT("Quit mission"));}
        else Add(EDo::Missions,TEXT("Missions"));
        Add(EDo::Settings,TEXT("Settings")); Add(EDo::Controls,TEXT("Controls"));
        if(!Runs || !Runs->Active()) Add(EDo::Restart,TEXT("Restart journey"));
        Add(EDo::Home,TEXT("Main menu")); Add(EDo::Quit,TEXT("Quit"));
        break;
    case EPage::End: Add(EDo::Play,TEXT("Keep flying")); Add(EDo::Missions,TEXT("Missions")); Add(EDo::Restart,TEXT("Restart journey")); Add(EDo::Home,TEXT("Main menu")); break;
    case EPage::Help: Add(EDo::Back,TEXT("Back")); break;
    case EPage::Confirm: Add(EDo::Keep,TEXT("Keep changes")); Add(EDo::Revert,TEXT("Revert")); break;
    case EPage::Missions:
        for(int I=0;I<ATrials::All().Num();I++) Add(EDo::Mission,ATrials::All()[I].Name,I);
        Add(EDo::Back,TEXT("Back"));
        break;
    case EPage::Result:
        Add(EDo::Again,TEXT("Try again"));
        if(Runs->Index+1<ATrials::All().Num()) Add(EDo::Next,TEXT("Next mission"));
        Add(EDo::List,TEXT("All missions")); Add(EDo::Leave,TEXT("Free flight"));
        break;
    case EPage::Options:
        for(int S=int(First[Tab]);S<int(First[Tab+1]);S++) if(ESet(S)!=ESet::Rays || RayCard()) R.Add(Setting(ESet(S)));
        Add(EDo::Back,TEXT("Back"));
        break;
    default: break;
    }
    return R;
}
void AHorizon::Act(EDo Do,int32 Arg,int32 Step)
{
    Hero->Sound(0);
    switch(Do)
    {
    case EDo::Play: Open(EPage::Sky); break;
    case EDo::Missions: Deeper(EPage::Missions); break;
    case EDo::Settings: Deeper(EPage::Options); break;
    case EDo::Controls: Deeper(EPage::Help); break;
    case EDo::Restart: Acknowledged=false; Scenic=false; Land->Restart(); Open(EPage::Sky); break;
    case EDo::Home: Runs->Quit(); Acknowledged=Land->Won; Open(EPage::Home); break;
    case EDo::Keep: FinishDisplay(true); break;
    case EDo::Revert: FinishDisplay(false); break;
    case EDo::Back: Retreat(); break;
    case EDo::Mission: Launch(Arg); break;
    case EDo::Again: Launch(Runs->Index); break;
    case EDo::Next: Launch(Runs->Index+1); break;
    case EDo::List: Runs->Quit(); Open(EPage::Pause); Deeper(EPage::Missions); break;
    case EDo::Leave: Runs->Quit(); Open(EPage::Sky); break;
    case EDo::Set: Shift(ESet(Arg),Step); break;
    case EDo::Quit: UKismetSystemLibrary::QuitGame(this,GetOwningPlayerController(),EQuitPreference::Quit,false); break;
    default: break;
    }
}

// ---------------------------------------------------------------- settings
void AHorizon::SetPreset(int32 P)
{
    for(int I=0;I<8;I++) Group(ESet(int(ESet::Light)+I),Levels[P][I]);
    GEngine->GetGameUserSettings()->SetAntiAliasingQuality(FMath::Min(Levels[P][7]+1,P==4?4:3));
    RaysOn=Levels[P][8]!=0 && RayCard();
}
int32 AHorizon::GetPreset()
{
    for(int P=0;P<5;P++)
    {
        bool Same=!RayCard() || RaysOn==(Levels[P][8]!=0);
        for(int I=0;I<8;I++) Same&=Group(ESet(int(ESet::Light)+I))==Levels[P][I];
        if(Same) return P;
    }
    return -1;
}
void AHorizon::ApplyLook()
{
    auto& G=Hero->View->PostProcessSettings;
    G.bOverride_MotionBlurAmount=G.bOverride_FilmGrainIntensity=true;
    G.MotionBlurAmount=Blur?.35f:0;
    G.FilmGrainIntensity=Grain?.22f:0;
    // Gentle: only the far distance softens, and the traveler always stays sharp.
    G.bOverride_DepthOfFieldFstop=G.bOverride_DepthOfFieldFocalDistance=true;
    G.DepthOfFieldFocalDistance=Focus?1500:0;
    G.DepthOfFieldFstop=5.6f;
    if(auto V=IConsoleManager::Get().FindConsoleVariable(TEXT("r.Lumen.HardwareRayTracing"))) V->Set(Rays && RayCard()?1:0,ECVF_SetByGameOverride);   // must outrank the project default
}
void AHorizon::Restore()
{
    auto Read=[](const TCHAR* K,float& V,float Lo,float Hi){GConfig->GetFloat(Prefs,K,V,GGameUserSettingsIni);V=FMath::Clamp(V,Lo,Hi);};
    auto& A=Hero->Aim;
    // Earlier releases had one sensitivity for everything. It is the starting value for all four new ones.
    float Old=1;
    Read(TEXT("Sensitivity"),Old,.1f,3);
    A.MouseX=A.MouseY=A.StickX=A.StickY=Old;
    Read(TEXT("MouseX"),A.MouseX,.1f,3); Read(TEXT("MouseY"),A.MouseY,.1f,3);
    Read(TEXT("StickX"),A.StickX,.1f,3); Read(TEXT("StickY"),A.StickY,.1f,3);
    Read(TEXT("StickCurve"),A.Curve,1,3);
    GConfig->GetBool(Prefs,TEXT("InvertY"),A.Invert,GGameUserSettingsIni);
    GConfig->GetInt(Prefs,TEXT("CameraSmoothing"),A.Smooth,GGameUserSettingsIni);
    A.Smooth=FMath::Clamp(A.Smooth,0,2);
    Hero->ApplyAim();
    Read(TEXT("Master"),Hero->Master,0,1); Read(TEXT("Effects"),Hero->Effects,0,1); Read(TEXT("Music"),Hero->Music,0,1);
    Read(TEXT("CameraScale"),Hero->CameraScale,.8f,1.5f);
    GConfig->GetBool(Prefs,TEXT("FPS"),ShowFPS,GGameUserSettingsIni);
    GConfig->GetBool(Prefs,TEXT("Blur"),Blur,GGameUserSettingsIni);
    GConfig->GetBool(Prefs,TEXT("Focus"),Focus,GGameUserSettingsIni);
    GConfig->GetBool(Prefs,TEXT("Grain"),Grain,GGameUserSettingsIni);
    GConfig->GetBool(Prefs,TEXT("Rays"),Rays,GGameUserSettingsIni);
    GConfig->GetBool(Prefs,TEXT("Shake"),Hero->Shake,GGameUserSettingsIni);
    GConfig->GetBool(Prefs,TEXT("ImpactFrames"),Hero->Impacts,GGameUserSettingsIni);
    RaysOn=Rays;
    // A machine with no saved choice starts from its graphics card's memory. Existing choices are never changed.
    bool Known=false;
    float Any=0;
    GConfig->GetBool(Prefs,TEXT("Picked"),Known,GGameUserSettingsIni);
    if(!Known && FApp::CanEverRender() && !GConfig->GetFloat(Prefs,TEXT("CameraScale"),Any,GGameUserSettingsIni))
    {
        SetPreset(GraphicsKit::Suggest());
        Rays=RaysOn;
        GEngine->GetGameUserSettings()->ApplyNonResolutionSettings();
        UE_LOG(LogTemp,Display,TEXT("SKY_DETECT gpu=\"%s\" memory=%lld preset=%d"),*GRHIAdapterName,GraphicsKit::Memory(),GetPreset());
    }
    GConfig->SetBool(Prefs,TEXT("Picked"),true,GGameUserSettingsIni);
    ApplyLook();
}
void AHorizon::Save()
{
    auto F=[](const TCHAR* K,float V){GConfig->SetFloat(Prefs,K,V,GGameUserSettingsIni);};
    auto B=[](const TCHAR* K,bool V){GConfig->SetBool(Prefs,K,V,GGameUserSettingsIni);};
    const auto& A=Hero->Aim;
    F(TEXT("MouseX"),A.MouseX); F(TEXT("MouseY"),A.MouseY); F(TEXT("StickX"),A.StickX); F(TEXT("StickY"),A.StickY); F(TEXT("StickCurve"),A.Curve);
    B(TEXT("InvertY"),A.Invert); GConfig->SetInt(Prefs,TEXT("CameraSmoothing"),A.Smooth,GGameUserSettingsIni);
    F(TEXT("Master"),Hero->Master); F(TEXT("Effects"),Hero->Effects); F(TEXT("Music"),Hero->Music); F(TEXT("CameraScale"),Hero->CameraScale);
    B(TEXT("FPS"),ShowFPS); B(TEXT("Blur"),Blur); B(TEXT("Focus"),Focus); B(TEXT("Grain"),Grain); B(TEXT("Rays"),Rays);
    B(TEXT("Shake"),Hero->Shake); B(TEXT("ImpactFrames"),Hero->Impacts);
    GConfig->Flush(false,GGameUserSettingsIni);
    Hero->ApplyAim();
    ApplyLook();
}
FRow AHorizon::Setting(ESet S) const
{
    FRow R; R.Do=EDo::Set; R.Arg=int32(S);
    auto G=GEngine->GetGameUserSettings();
    auto Switch=[](bool On){return FString(On?TEXT("On"):TEXT("Off"));};
    static const TCHAR* Names[]={
        TEXT("Resolution"),TEXT("Display mode"),TEXT("Render scale"),TEXT("Frame limit"),TEXT("VSync"),TEXT("Show FPS"),
        TEXT("Preset"),TEXT("Global illumination"),TEXT("Reflections"),TEXT("Shadows"),TEXT("Textures"),TEXT("Geometry and distance"),TEXT("Vegetation"),TEXT("Volumetrics and effects"),TEXT("Post-processing"),TEXT("Hardware ray tracing"),TEXT("Motion blur"),TEXT("Depth of field"),TEXT("Film grain"),
        TEXT("Mouse, horizontal"),TEXT("Mouse, vertical"),TEXT("Controller, horizontal"),TEXT("Controller, vertical"),TEXT("Controller curve"),TEXT("Invert vertical look"),TEXT("Camera smoothing"),
        TEXT("Camera distance"),TEXT("Camera shake"),TEXT("Impact frames"),TEXT("Master volume"),TEXT("Music"),TEXT("Effects")};
    static_assert(UE_ARRAY_COUNT(Names)==int(ESet::Num));
    R.Name=Names[int(S)];
    const FSlider D=Slider(Hero,S);
    if(D.V)
    {
        R.Fill=(*D.V-D.Lo)/(D.Hi-D.Lo);
        R.Value=S==ESet::Curve?FString::Printf(TEXT("%.1f"),*D.V):FString::Printf(TEXT("%d%%"),FMath::RoundToInt(*D.V*100));
        return R;
    }
    switch(S)
    {
    case ESet::Resolution: {const auto V=G->GetScreenResolution(); R.Value=FString::Printf(TEXT("%d x %d"),V.X,V.Y); break;}
    case ESet::Window: R.Value=Modes[FMath::Clamp(int(G->GetFullscreenMode()),0,2)]; break;
    case ESet::Scale: R.Value=FString::Printf(TEXT("%.0f%%"),ScaleOf(G)); R.Fill=(ScaleOf(G)-50)/50; break;
    case ESet::Limit: R.Value=G->GetFrameRateLimit()>0?FString::Printf(TEXT("%.0f FPS"),G->GetFrameRateLimit()):TEXT("Unlimited"); break;
    case ESet::VSync: R.Value=Switch(G->IsVSyncEnabled()); break;
    case ESet::Fps: R.Value=Switch(ShowFPS); break;
    case ESet::Preset: {const int P=GetPreset(); R.Value=P<0?TEXT("Custom"):Presets[P]; break;}
    case ESet::Rays: R.Value=Switch(Rays); break;
    case ESet::Blur: R.Value=Switch(Blur); break;
    case ESet::Focus: R.Value=Switch(Focus); break;
    case ESet::Grain: R.Value=Switch(Grain); break;
    case ESet::Invert: R.Value=Switch(Hero->Aim.Invert); break;
    case ESet::Smooth: R.Value=Smooths[Hero->Aim.Smooth]; break;
    case ESet::Shake: R.Value=Switch(Hero->Shake); break;
    case ESet::Impact: R.Value=Switch(Hero->Impacts); break;
    default: R.Value=Quality[FMath::Clamp(Group(S),0,4)]; break;
    }
    return R;
}
void AHorizon::Slide(ESet S,float Fill)
{
    Fill=FMath::Clamp(Fill,0.f,1.f);
    if(S==ESet::Scale)
    {
        auto G=GEngine->GetGameUserSettings();
        const float Next=50+5*FMath::RoundToInt(Fill*10);
        if(FMath::IsNearlyEqual(Next,ScaleOf(G),.5f)) return;
        G->SetResolutionScaleValueEx(Next);
        G->ApplySettings(false);
        return;
    }
    const FSlider D=Slider(Hero,S);
    if(!D.V) return;
    const float Next=D.Lo+D.Step*FMath::RoundToInt(Fill*(D.Hi-D.Lo)/D.Step);
    if(FMath::IsNearlyEqual(Next,*D.V,D.Step*.1f)) return;
    *D.V=Next;
    Save();
}
void AHorizon::Shift(ESet S,int32 Step)
{
    auto G=GEngine->GetGameUserSettings();
    if(S==ESet::Scale) {Slide(S,(ScaleOf(G)-50+5*Step)/50);return;}
    const FSlider D=Slider(Hero,S);
    if(D.V) {Slide(S,(*D.V+D.Step*Step-D.Lo)/(D.Hi-D.Lo));return;}
    const TArray<FIntPoint> Sizes={{1280,720},{1920,1080},{2560,1440},{3840,2160}};
    const TArray<int> Limits={0,30,60,90,120,144};
    if(S==ESet::Resolution || S==ESet::Window)
    {
        G->ConfirmVideoMode();
        if(S==ESet::Resolution)
        {
            G->SetScreenResolution(Sizes[Cycle(Sizes.Find(G->GetScreenResolution()),Sizes.Num(),Step)]);
            if(G->GetFullscreenMode()==EWindowMode::WindowedFullscreen) G->SetFullscreenMode(EWindowMode::Windowed);
        }
        else G->SetFullscreenMode(EWindowMode::Type(Cycle(G->GetFullscreenMode(),3,Step)));
        DisplayRow=int(S);
        G->ApplyResolutionSettings(false);
        RevertAt=FPlatformTime::Seconds()+15.;
        Deeper(EPage::Confirm);
        return;
    }
    switch(S)
    {
    case ESet::Limit: G->SetFrameRateLimit(Limits[Cycle(Limits.Find(int(G->GetFrameRateLimit())),Limits.Num(),Step)]); break;
    case ESet::VSync: G->SetVSyncEnabled(!G->IsVSyncEnabled()); break;
    case ESet::Fps: ShowFPS=!ShowFPS; break;
    case ESet::Preset: {const int P=GetPreset(); SetPreset(P<0?2:Cycle(P,5,Step)); Rays=RaysOn; break;}
    case ESet::Rays: Rays=!Rays; RaysOn=Rays; break;
    case ESet::Blur: Blur=!Blur; break;
    case ESet::Focus: Focus=!Focus; break;
    case ESet::Grain: Grain=!Grain; break;
    case ESet::Invert: Hero->Aim.Invert=!Hero->Aim.Invert; break;
    case ESet::Smooth: Hero->Aim.Smooth=Cycle(Hero->Aim.Smooth,3,Step); break;
    case ESet::Shake: Hero->Shake=!Hero->Shake; break;
    case ESet::Impact: Hero->Impacts=!Hero->Impacts; break;
    default: Group(S,Cycle(Group(S),5,Step)); break;
    }
    if(S==ESet::Limit || S==ESet::VSync || (S>=ESet::Preset && S<=ESet::Post)) G->ApplySettings(false);
    Save();
}
void AHorizon::FinishDisplay(bool Keep)
{
    auto S=GEngine->GetGameUserSettings();
    if(Keep) S->ConfirmVideoMode();
    else { S->RevertVideoMode(); S->ApplyResolutionSettings(false); }
    S->SaveSettings();
    Retreat();
    Pick=FMath::Max(0,Find(EDo::Set,DisplayRow));
}

// ---------------------------------------------------------------- pointer and keys
void AHorizon::Layout()
{
    const float Top=(High-900)/2;
    const bool Wide=Page==EPage::Options || Page==EPage::Missions;
    Panel={56,Top+54,Wide?1060.f:560.f,792};
    const float X=Panel.X+36, W=Panel.W-72;
    if(Page==EPage::Options) List={X,Top+226,W,41};
    else if(Page==EPage::Missions) List={X,Top+206,560,58};
    else if(Page==EPage::Help) List={X,Top+756,W,54};
    else if(Page==EPage::Result) List={X,Top+548,W,56};
    else if(Page==EPage::Home) List={X,Top+366,W,60};
    else List={X,Top+300,W,60};
}
int32 AHorizon::RowAt(FVector2D P) const
{
    if(P.X<List.X || P.X>=List.X+List.W || P.Y<List.Y) return INDEX_NONE;
    const int32 Row=FMath::FloorToInt((P.Y-List.Y)/List.H);
    return P.Y-List.Y-Row*List.H<List.H-4 && Row<Rows().Num()?Row:INDEX_NONE;
}
FVector2D AHorizon::RowPoint(int32 Row,float Across) const {return FVector2D(List.X+List.W*Across,List.Y+List.H*(Row+.45f))*U;}
int32 AHorizon::Find(EDo Do,int32 Arg) const
{
    return Rows().IndexOfByPredicate([=](const FRow& R){return R.Do==Do && (Arg<0 || R.Arg==Arg);});
}
namespace
{
// The control on the right of a settings row, relative to the row's right edge.
constexpr float TrackFrom=430, TrackTo=130, ArrowFrom=330;
}
void AHorizon::ClickAt(FVector2D Pixels)
{
    Layout();
    const FVector2D P=Pixels/U;
    if(Page==EPage::Options && P.Y>=List.Y-52 && P.Y<List.Y-12)
    {
        const int32 T=FMath::FloorToInt((P.X-List.X)/(List.W/5));
        if(T>=0 && T<5 && T!=Tab) {Tab=T;Pick=0;Hero->Sound(0);}
        return;
    }
    const int32 Row=RowAt(P);
    if(Row==INDEX_NONE) return;
    Pick=Row;
    const FRow R=Rows()[Row];
    const float Right=List.X+List.W;
    if(R.Do==EDo::Set && R.Fill>=0)
    {
        if(P.X<Right-TrackFrom-14) return;
        Drag=R.Arg;
        Slide(ESet(R.Arg),(P.X-(Right-TrackFrom))/(TrackFrom-TrackTo));
    }
    else Act(R.Do,R.Arg,R.Do==EDo::Set && P.X<Right-ArrowFrom/2?-1:1);
}
bool AHorizon::Pulse(FNav& N,bool Down)
{
    const double Now=FPlatformTime::Seconds();
    if(!Down) {N.Was=false;return false;}
    if(!N.Was) {N.Was=true;N.At=Now+.36;return true;}
    if(Now>=N.At) {N.At=Now+.075;return true;}
    return false;
}
void AHorizon::Tick(float Dt)
{
    Super::Tick(Dt);
    auto PC=GetOwningPlayerController();
    if(!PC) return;
    if(!Land)
    {
        Hero=Cast<AWanderer>(PC->GetPawn());
        if(!Hero) return;
        for(TActorIterator<ATrials> It(GetWorld());It;++It){Runs=*It;break;}
        if(!Runs) return;
        for(TActorIterator<AIslands> It(GetWorld());It;++It){Land=*It;break;}
        if(!Land) return;
        Restore();
        int32 Preset=-1;
        if(FParse::Value(FCommandLine::Get(),TEXT("SkyPreset="),Preset)) {SetPreset(FMath::Clamp(Preset,0,4)); Rays=RaysOn; GEngine->GetGameUserSettings()->ApplySettings(false); ApplyLook();}
        bool Fast=false;
        for(const TCHAR* Flag:{TEXT("SkyTest"),TEXT("SkyJourney"),TEXT("SkyView"),TEXT("SkyTour"),TEXT("SkyBench"),TEXT("SkyTraverse"),TEXT("SkyTrials"),TEXT("SkyShow"),TEXT("SkyWalk")}) Fast|=FParse::Param(FCommandLine::Get(),Flag);
        Open(Fast?EPage::Sky:EPage::Home);
        Scenic=FParse::Param(FCommandLine::Get(),TEXT("SkyTour"));
        const auto Live=IConsoleManager::Get().FindConsoleVariable(TEXT("r.Lumen.HardwareRayTracing"));
        const bool Match=Live && (Live->GetInt()!=0)==(Rays && RayCard());
        UE_LOG(LogTemp,Display,TEXT("SKY_LOOK preset=%d rays=%d raycard=%d"),GetPreset(),Rays,RayCard());
        UE_LOG(LogTemp,Display,TEXT("SKY_RAYS %s renderer follows the menu"),Match?TEXT("PASS"):TEXT("FAIL"));
    }
    Settle();
    if(!Settled) return;
    TestMenus();
    auto Any=[PC](std::initializer_list<FKey> Ks){for(FKey K:Ks) if(PC->WasInputKeyJustPressed(K)) return true;return false;};
    const bool Escape=Any({EKeys::Escape,EKeys::Gamepad_Special_Right});
    if(Page==EPage::Sky)
    {
        SmoothSeconds=FMath::FInterpTo(SmoothSeconds,float(FApp::GetDeltaTime()),float(FApp::GetDeltaTime()),4);
        if(Any({EKeys::H,EKeys::Gamepad_DPad_Up})) Scenic=!Scenic;
        if(Runs->Stage==EStage::Done && Runs->Since>0) Open(EPage::Result);
        else if(!Runs->Active() && Land->Won && !Acknowledged){Acknowledged=true;Open(EPage::End);}
        else if(Escape) Open(EPage::Pause);
        return;
    }
    if(Page==EPage::Confirm && FPlatformTime::Seconds()>=RevertAt){FinishDisplay(false);return;}
    if(Escape || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right))
    {
        if(Page==EPage::Confirm) FinishDisplay(false);
        else if(Page==EPage::Result) Act(EDo::List);
        else if(Page==EPage::End) Open(EPage::Sky);
        else Retreat();
        return;
    }
    const auto Items=Rows();
    const int Count=Items.Num();
    Pick=FMath::Clamp(Pick,0,Count-1);
    const float SY=PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftY),SX=PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
    auto Down=[PC](FKey A,FKey B,FKey C){return PC->IsInputKeyDown(A)||PC->IsInputKeyDown(B)||PC->IsInputKeyDown(C);};
    const bool Up=Pulse(NavUp,Down(EKeys::Up,EKeys::W,EKeys::Gamepad_DPad_Up)||SY>.55f), Dn=Pulse(NavDown,Down(EKeys::Down,EKeys::S,EKeys::Gamepad_DPad_Down)||SY<-.55f);
    const bool Lt=Pulse(NavLeft,Down(EKeys::Left,EKeys::A,EKeys::Gamepad_DPad_Left)||SX<-.55f), Rt=Pulse(NavRight,Down(EKeys::Right,EKeys::D,EKeys::Gamepad_DPad_Right)||SX>.55f);
    if(Up||Dn){Pick=Cycle(Pick,Count,Up?-1:1);Hero->Sound(0);}
    if(Page==EPage::Options)
    {
        const bool Q=Any({EKeys::Q,EKeys::Gamepad_LeftShoulder}),E=Any({EKeys::E,EKeys::Gamepad_RightShoulder,EKeys::Tab});
        if(Q||E){Tab=Cycle(Tab,5,Q?-1:1);Pick=0;Hero->Sound(0);return;}
    }
    if((Lt||Rt) && Items[Pick].Do==EDo::Set) {Act(EDo::Set,Items[Pick].Arg,Lt?-1:1);return;}
    if(Any({EKeys::Enter,EKeys::Gamepad_FaceButton_Bottom})) {Act(Items[Pick].Do,Items[Pick].Arg,1);return;}
    float X,Y;
    if(!PC->GetMousePosition(X,Y)) return;
    if(PC->WasInputKeyJustPressed(EKeys::LeftMouseButton)) ClickAt(FVector2D(X,Y));
    else if(!PC->IsInputKeyDown(EKeys::LeftMouseButton)) Drag=-1;
    else if(Drag>=0) Slide(ESet(Drag),(X/U-(List.X+List.W-TrackFrom))/(TrackFrom-TrackTo));
}

// ---------------------------------------------------------------- drawing
void AHorizon::Block(float X,float Y,float W,float H,FLinearColor C)
{
    C.A*=Fade;
    // Whole pixels, so neighbouring blocks neither overlap nor leave a seam.
    const float L=FMath::RoundToFloat(X*U),T=FMath::RoundToFloat(Y*U);
    DrawRect(C,L,T,FMath::Max(1.f,FMath::RoundToFloat((X+W)*U)-L),FMath::Max(1.f,FMath::RoundToFloat((Y+H)*U)-T));
}
float AHorizon::Write(const FString& Text,float X,float Y,float Px,FLinearColor C,int32 Align,const TCHAR* Weight,int32 Spacing)
{
    if(!Face || Text.IsEmpty()) return 0;
    const FSlateFontInfo Font(Face,FMath::Max(4.f,FMath::RoundToFloat(Px*U*1.5f)/2.f),FName(Weight));
    C.A*=Fade;
    float Wide=Text.Len()*Px*.5f;
    if(FSlateApplication::IsInitialized()) if(auto R=FSlateApplication::Get().GetRenderer()) Wide=R->GetFontMeasureService()->Measure(Text,Font).X/U;
    FCanvasTextItem Item(FVector2D((X-(Align==1?Wide/2:Align==2?Wide:0))*U,Y*U),FText::FromString(Text),Font,C);
    Item.HorizSpacingAdjust=Spacing*U;
    Canvas->DrawItem(Item);
    Written+=Item.DrawnSize.X>0;
    return Wide;
}
void AHorizon::Gem(float X,float Y,float Size,FLinearColor C,float Thick)
{
    C.A*=Fade;
    for(int I=0;I<4;I++)
        DrawLine((X+Size*FMath::Cos(I*PI/2))*U,(Y+Size*FMath::Sin(I*PI/2))*U,(X+Size*FMath::Cos((I+1)*PI/2))*U,(Y+Size*FMath::Sin((I+1)*PI/2))*U,C,Thick*U);
}
void AHorizon::Settle()
{
    // Objects whose shaders are still being prepared are not drawn, so a fresh start would show an empty sky.
    if(Settled) {Veil=FMath::Max(0.f,Veil-float(FMath::Min(.05,FApp::GetDeltaTime()))/.7f); return;}
    static const double Began=FPlatformTime::Seconds();
    static int32 Frames=0,Quiet=0,Most=0;
    ++Frames;
    const bool Draws=FApp::CanEverRender();
    const int32 Left=Draws?int32(PipelineStateCache::NumActivePrecacheRequests()):0;
    Most=FMath::Max(Most,Left);
    Quiet=Left?0:Quiet+1;
    const double Took=FPlatformTime::Seconds()-Began;
    // Forty frames also covers the hidden first use of the flight effects. The first start after
    // installing prepares everything once and can take half a minute; later starts take a few seconds. Never hold a player past 90.
    if(Most>0) Share=FMath::Max(Share,1-float(Left)/Most);
    if(Draws && (Frames<40 || Quiet<12) && Took<90) return;
    Settled=true;
    if(!Draws) Veil=0;
    UE_LOG(LogTemp,Display,TEXT("SKY_READY %s seconds=%.2f frames=%d most=%d left=%d"),Left?TEXT("FAIL"):TEXT("PASS"),Took,Frames,Most,Left);
}
void AHorizon::DrawHUD()
{
    Super::DrawHUD();
    if(!Canvas||!Land||!Hero) return;
    U=FMath::Min(Canvas->SizeX/1600.f,Canvas->SizeY/900.f);
    if(U<=0) return;
    High=Canvas->SizeY/U;
    Fade=1;
    Written=0;
    if(Page==EPage::Sky) Play(Canvas->SizeX/U,High);
    else Menu(Canvas->SizeX/U,High);
    if(Veil<=0) return;
    const float Wide=Canvas->SizeX/U;
    Fade=1;
    Block(0,0,Wide,High,FLinearColor(.012f,.010f,.040f,Settled?FMath::SmoothStep(0.f,1.f,Veil):1.f));
    if(Settled) return;
    Gem(Wide/2,High/2-34,16+3*FMath::Sin(float(FPlatformTime::Seconds())*3),Gold);
    Write(TEXT("Lighting the sky"),Wide/2,High/2+8,20,Cream,1);
    Block(Wide/2-130,High/2+50,260,4,FLinearColor(1,.94f,.8f,.18f));
    Block(Wide/2-130,High/2+50,260*Share,4,Gold);
    if(FPlatformTime::Seconds()-GStartTime>14) Write(TEXT("The first start prepares your graphics card. Later starts are quick."),Wide/2,High/2+74,16,Cream,1);
}
void AHorizon::Play(float W,float H)
{
    if(Scenic) return;
    const FLinearColor Glass(.017f,.020f,.062f,.62f);
    if(ShowFPS) {Block(W-128,26,92,34,Glass);Write(FString::Printf(TEXT("%.0f FPS"),1.f/FMath::Max(.001f,SmoothSeconds)),W-82,33,17,Cream,1,TEXT("Bold"));}
    const bool Mission=Runs->Active();
    const FVector Here=Hero->GetActorLocation();
    if(Mission)
    {
        const FTrial& T=Runs->Now();
        const bool Metres=Runs->Metres();
        const int32 Best=Runs->Best[Runs->Index]<0?0:ATrials::Medal(Runs->Index,Runs->Best[Runs->Index]);
        Block(36,34,370,96,Glass); Block(36,34,4,96,Gold);
        Write(T.Name,58,44,23,Cream,0,TEXT("Bold"));
        const TCHAR* Unit=T.Kind==ETrial::Courier?TEXT("Stop"):TEXT("Ring");
        Write(Metres?FString::Printf(TEXT("Best  %s"),*ATrials::Text(Runs->Index,Runs->Best[Runs->Index])):FString::Printf(TEXT("%s %d of %d"),Unit,FMath::Min(Runs->Step+1,T.Path.Num()),T.Path.Num()),58,74,18,Gold);
        // The medal still within reach.
        const float Score=Runs->Score();
        int32 Reach=Metres?FMath::Min(3,ATrials::Medal(Runs->Index,Score)+1):FMath::Max(ATrials::Medal(Runs->Index,Score),1);
        const float Mark=Reach==3?T.Gold:Reach==2?T.Silver:T.Bronze;
        Gem(66,109,6,Metal[Reach],3);
        Write(FString::Printf(TEXT("%s  %s"),Medals[Reach],*ATrials::Text(Runs->Index,Mark)),80,99,16,Soft);
        if(Best) Gem(382,56,8,Metal[Best],4);
        Block(W/2-96,28,192,Metres?86:58,Glass);
        Write(Metres?ATrials::Text(Runs->Index,Score):ATrials::Text(Runs->Index,Runs->Clock),W/2,33,36,Cream,1,TEXT("Bold"));
        if(Metres) Write(FString::Printf(TEXT("%.0f s left"),FMath::Max(0.f,T.Limit-Runs->Clock)),W/2,82,17,Gold,1);
        if(Runs->Stage==EStage::Ready)
        {
            Write(FString::FromInt(FMath::CeilToInt(Runs->Count)),W/2,H*.26f,120,Cream,1,TEXT("Bold"));
            Block(W/2-350,H*.26f+150,700,46,Glass);
            Write(T.Brief,W/2,H*.26f+160,20,Cream,1);
        }
        else if(Runs->Clock<.9f) Write(TEXT("Go"),W/2,H*.26f,96,Gold,1,TEXT("Bold"));
        if(Metres && Runs->Stage==EStage::Go)
        {
            // Height ladder: the filled part is where metres count.
            const bool Good=Runs->Height>=0 && Runs->Height<10 && Hero->Held[8];
            Block(W/2-150,H-150,300,40,Glass);
            Write(Runs->Height<0?TEXT("Over open sky"):!Hero->Held[8]?TEXT("Hold glide"):FString::Printf(TEXT("%.1f m  %s"),Runs->Height,Good?TEXT("counting"):TEXT("too high")),W/2,H-142,20,Good?Gold:Cream,1,TEXT("Bold"));
        }
        if(T.Kind==ETrial::Courier && Runs->Stage==EStage::Go && FVector::Dist(Here,Runs->Goal())<1500 && Hero->GetVelocity().Size()>1000)
        {
            Block(W/2-170,150,340,40,Glass);
            Write(TEXT("Slow down to hand it over"),W/2,158,20,Gold,1,TEXT("Bold"));
        }
        if(Runs->Since<1.1f) {Fade=1-Runs->Since/1.1f; Write(T.Kind==ETrial::Courier?TEXT("Parcel aboard"):TEXT("Through"),W/2,150+Runs->Since*-20,24,Gold,1,TEXT("Bold")); Fade=1;}
    }
    else
    {
        Block(36,34,340,82,Glass); Block(36,34,4,82,Gold);
        Gem(70,75,13,Gold);
        Write(Land->Location,98,45,23,Cream,0,TEXT("Bold"));
        Write(Land->Won?TEXT("The sky is yours"):Land->Count==18?TEXT("Enter the temple halo"):FString::Printf(TEXT("%d of 18 sun fragments"),Land->Count),98,77,18,Gold);
    }
    if(Mission?!Runs->Metres():!Land->Won)
    {
        const FVector Delta=(Mission?Runs->Goal():Land->Guide(Here))-Here;
        const double Turn=FMath::FindDeltaAngleDegrees(Hero->GetControlRotation().Yaw,Delta.Rotation().Yaw);
        const float Y=Mission?96:34, X=W/2+FMath::Clamp(float(Turn)*3,-270.f,270.f);
        Block(W/2-290,Y+14,580,2,FLinearColor(1,.94f,.8f,.25f));
        for(int T=-90;T<=90;T+=30) Block(W/2+T*3-1,Y+10,2,10,FLinearColor(1,.94f,.8f,.3f));
        Gem(X,Y+15,10,Gold,3.5f);
        const FString Hint=FString::Printf(TEXT("%s%d m%s"),Delta.Z>500?TEXT("higher   "):Delta.Z< -500?TEXT("lower   "):TEXT(""),FMath::RoundToInt(float(Delta.Size())/100),FMath::Abs(Turn)>100?TEXT("   behind you"):TEXT(""));
        const float Wide=Hint.Len()*9.f+24;
        Block(X-Wide/2,Y+30,Wide,26,Glass);
        Write(Hint,X,Y+33,16,Cream,1,TEXT("Bold"));
    }
    const bool Pad=Hero->Pad;
    if(!Mission && (Hero->Age<33 || Hero->GetVelocity().Size()<25))
    {
        const FString Hint=Hero->Flying()?
            (Pad?TEXT("A  rise      B  descend      LT  glide      RT  sprint      X  dash"):TEXT("Space  rise      Ctrl  descend      G  glide      Shift  sprint      E  dash")):
            (Pad?TEXT("Left stick  move      A  jump      Y  take flight"):TEXT("WASD  move      Space  jump      Shift  run      F  take flight"));
        Block(W/2-350,H-84,700,44,Glass);
        Write(Hint,W/2,H-73,18,Cream,1);
    }
    if(!Mission && Land->Flash>0)
    {
        Fade=FMath::Min(1.f,Land->Flash*1.4f);
        Block(W/2-160,128,320,46,Glass);
        Write(Land->Won?TEXT("The sky awakens"):TEXT("Sun fragment found"),W/2,138,21,Gold,1,TEXT("Bold"));
        Fade=1;
    }
    if(Hero->Flying())
    {
        // Speed, with the dash charge beneath it.
        const float Pace=float(Hero->GetVelocity().Size());
        Block(W-236,H-112,200,76,Glass);
        const float Wide=Write(FString::Printf(TEXT("%.0f"),Pace*.036f),W-220,H-108,34,Cream,0,TEXT("Bold"));
        Write(TEXT("km/h"),W-214+Wide,H-92,16,Soft);
        Write(Hero->Held[8]?TEXT("glide"):Hero->Held[6]?TEXT("sprint"):TEXT(""),W-52,H-92,16,Gold,2);
        Block(W-220,H-60,168,3,FLinearColor(1,1,1,.16f)); Block(W-220,H-60,168*FMath::Clamp(Pace/AWanderer::Burst,0.f,1.f),3,Cream);
        Block(W-220,H-50,168,3,FLinearColor(1,1,1,.16f)); Block(W-220,H-50,168*(1-Hero->Pulse/1.6f),3,Gold);
    }
}
void AHorizon::Menu(float W,float H)
{
    Layout();
    const float In=FMath::Clamp(float(FPlatformTime::Seconds()-OpenedAt)/.16f,0.f,1.f), Ease=1-FMath::Square(1-In);
    const auto Items=Rows();
    Pick=FMath::Clamp(Pick,0,FMath::Max(0,Items.Num()-1));
    // Darkness gathers behind the panel and leaves the view open on the right.
    const float Reach=Panel.X+Panel.W+260;
    for(int I=0;I<96;I++) Block(Reach*I/96,0,Reach/96,H,FLinearColor(.012f,.010f,.040f,.50f*FMath::Square(1-I/96.f)));
    Fade=Ease;
    Block(Panel.X,Panel.Y,Panel.W,Panel.H,Deep);
    Block(Panel.X,Panel.Y,Panel.W,3,Gold);
    const float X=List.X,Top=Panel.Y+30,Right=List.X+List.W;
    const TCHAR* Title=TEXT("Paused");
    FString Line;
    switch(Page)
    {
    case EPage::Home: Line=TEXT("Follow the light above the clouds."); break;
    case EPage::Options: Title=TEXT("Settings"); break;
    case EPage::Help: Title=TEXT("Controls"); break;
    case EPage::Missions: Title=TEXT("Missions"); break;
    case EPage::End: Title=TEXT("Sky restored"); Line=TEXT("All 18 fragments found. The sun returns to the temple."); break;
    case EPage::Confirm: Title=TEXT("Keep display?"); Line=FString::Printf(TEXT("Reverting in %d seconds"),FMath::Max(0,int(FMath::CeilToInt(RevertAt-FPlatformTime::Seconds())))); break;
    case EPage::Result: Title=Runs->Now().Name; break;
    default: Line=Runs->Active()?FString(Runs->Now().Name):FString::Printf(TEXT("%d of 18 sun fragments"),Land->Count); break;
    }
    if(Page==EPage::Home)
    {
        Write(TEXT("THE HIGH ISLES"),X,Top+4,16,Gold,0,TEXT("Bold"),5);
        // Hand-lettered single-stroke title on a six by eight grid.
        const TCHAR* Paths[]={TEXT("601002133464665808"),TEXT("0800 0560 2368"),TEXT("003460 3438"),TEXT("0018345860"),TEXT("083068 1555"),TEXT("08004061634404 3468"),TEXT("08004062664808")};
        for(int I=0;I<7;I++)
        {
            FVector2D Prev=FVector2D::ZeroVector;
            bool Join=false;
            for(const TCHAR* C=Paths[I];*C;)
            {
                if(*C==' '){Join=false;C++;continue;}
                FVector2D P(X+4+I*60+(C[0]-'0')*6.6f,Top+76+(C[1]-'0')*9);
                FLinearColor Tone=Cream; Tone.A*=Fade;
                if(Join) DrawLine(Prev.X*U,Prev.Y*U,P.X*U,P.Y*U,Tone,4.6f*U);
                Prev=P;Join=true;C+=2;
            }
        }
        Write(Line,X,Top+196,20,Soft);
    }
    else
    {
        Gem(X+10,Top+34,11,Gold,3);
        Write(Title,X+38,Top+4,Page==EPage::Result?40:46,Cream,0,TEXT("Bold"));
        if(!Line.IsEmpty()) Write(Line,X,Top+92,20,Soft);
    }
    if(Page==EPage::Options)
    {
        for(int T=0;T<5;T++)
        {
            const float Wide=List.W/5,TX=X+T*Wide;
            Write(Tabs[T],TX+Wide/2,List.Y-46,20,T==Tab?Cream:Soft,1,T==Tab?TEXT("Bold"):TEXT("Regular"));
            Block(TX+8,List.Y-16,Wide-16,T==Tab?3:1,T==Tab?Gold:FLinearColor(1,1,1,.16f));
        }
    }
    if(Page==EPage::Help)
    {
        const TCHAR* Keys[][3]={{TEXT("Move"),TEXT("W A S D"),TEXT("Left stick")},{TEXT("Look"),TEXT("Mouse"),TEXT("Right stick")},{TEXT("Take flight or fold wings"),TEXT("F"),TEXT("Y")},{TEXT("Jump or rise"),TEXT("Space"),TEXT("A")},{TEXT("Descend and land"),TEXT("Ctrl"),TEXT("B")},{TEXT("Run or sprint"),TEXT("Shift"),TEXT("RT")},{TEXT("Glide"),TEXT("Hold G"),TEXT("Hold LT")},{TEXT("Dash"),TEXT("E"),TEXT("X")},{TEXT("Hide or show HUD"),TEXT("H"),TEXT("D-pad up")},{TEXT("Pause"),TEXT("Esc"),TEXT("Menu")}};
        Write(TEXT("Keyboard"),X+290,Top+96,15,Gold,0,TEXT("Bold")); Write(TEXT("Controller"),X+392,Top+96,15,Gold,0,TEXT("Bold"));
        for(int I=0;I<10;I++)
        {
            const float Y=Top+128+I*44;
            Block(X,Y+36,List.W,1,FLinearColor(1,1,1,.08f));
            Write(Keys[I][0],X,Y+4,20,Cream); Write(Keys[I][1],X+290,Y+4,20,Soft); Write(Keys[I][2],X+392,Y+4,20,Soft);
        }
        Write(TEXT("Dive to build speed, then pull up to spend it."),X,Top+584,18,Gold);
    }
    if(Page==EPage::Result)
    {
        const int32 I=Runs->Index,M=Runs->Failed?0:ATrials::Medal(I,Runs->Score());
        const FTrial& T=Runs->Now();
        Write(Runs->Failed?TEXT("Time is up"):ATrials::Text(I,Runs->Score()),X,Top+100,72,Runs->Failed?Soft:Cream,0,TEXT("Bold"));
        Gem(X+14,Top+222,12,Metal[M],6);
        Write(FString::Printf(TEXT("%s%s"),Medals[M],Runs->Record?TEXT("   New best"):TEXT("")),X+40,Top+206,25,M?Metal[M]:Soft,0,TEXT("Bold"));
        Write(FString::Printf(TEXT("Best   %s"),*ATrials::Text(I,Runs->Best[I])),X,Top+256,20,Soft);
        const float Marks[]={T.Gold,T.Silver,T.Bronze};
        for(int J=0;J<3;J++) {Gem(X+8+J*160,Top+318,7,Metal[3-J],4); Write(ATrials::Text(I,Marks[J]),X+26+J*160,Top+306,19,Cream);}
    }
    // Pointer.
    float MX=0,MY=0;
    if(GetOwningPlayerController()->GetMousePosition(MX,MY) && (MX!=Last.X||MY!=Last.Y))
    {
        const int32 Row=RowAt(FVector2D(MX,MY)/U);
        if(Row!=INDEX_NONE && Drag<0) Pick=Row;
        Last=FVector2D(MX,MY);
    }
    const float Dt=FMath::Min(float(FApp::GetDeltaTime()),.05f);
    const float Aim=List.Y+Pick*List.H;
    Glide=In<1 || FMath::Abs(Glide-Aim)>400?Aim:FMath::FInterpTo(Glide,Aim,Dt,26);
    const bool Settings=Page==EPage::Options;
    if(Items.Num())
    {
        Block(X,Glide,List.W,List.H-4,Settings?FLinearColor(1,.66f,.21f,.17f):Gold);
        if(Settings) Block(X,Glide,3,List.H-4,Gold);
    }
    for(int I=0;I<Items.Num();I++)
    {
        const FRow& R=Items[I];
        const float Y=List.Y+I*List.H;
        const bool On=I==Pick;
        const float Px=Settings?20:Page==EPage::Missions?23:26;
        const float TY=Y+(List.H-4-Px*1.22f)/2;
        const FLinearColor Ink=On && !Settings?Night:Cream;
        Write(R.Name,X+20,TY,Px,Ink,0,On?TEXT("Bold"):TEXT("Regular"));
        if(R.Do==EDo::Mission)
        {
            const float V=Runs->Best[R.Arg];
            Write(ATrials::Text(R.Arg,V),Right-52,TY+2,20,On?Night:Soft,2);
            Gem(Right-26,Y+(List.H-4)/2,8,On && V<0?Night:Metal[ATrials::Medal(R.Arg,V)],4);
        }
        if(R.Do!=EDo::Set) continue;
        const float CY=Y+(List.H-4)/2;
        if(R.Fill>=0)
        {
            const float A=Right-TrackFrom,Wide=TrackFrom-TrackTo;
            Block(A,CY-2,Wide,4,FLinearColor(1,1,1,.18f));
            Block(A,CY-2,Wide*R.Fill,4,Gold);
            Block(A+Wide*R.Fill-5,CY-10,10,20,On?Cream:Soft);
            Write(R.Value,Right-20,TY,Px,Cream,2);
        }
        else
        {
            const FLinearColor Arrow=On?Gold:FLinearColor(1,1,1,.25f);
            Write(TEXT("<"),Right-ArrowFrom,TY,Px,Arrow,0,TEXT("Bold"));
            Write(TEXT(">"),Right-20,TY,Px,Arrow,2,TEXT("Bold"));
            Write(R.Value,Right-(ArrowFrom+20)/2,TY,Px,Cream,1);
        }
    }
    if(Page==EPage::Missions)
    {
        // Details of the highlighted mission.
        const float DX=Right+44,DW=Panel.X+Panel.W-36-DX;
        const int32 I=Items[Pick].Do==EDo::Mission?Items[Pick].Arg:-1;
        int32 Won=0,Golds=0;
        for(int J=0;J<ATrials::All().Num();J++) {const int M=ATrials::Medal(J,Runs->Best[J]);Won+=M>0;Golds+=M==3;}
        Write(FString::Printf(TEXT("%d of %d medals, %d gold"),Won,ATrials::All().Num(),Golds),Panel.X+Panel.W-36,Top+22,19,Gold,2);
        Block(DX-22,List.Y,1,List.H*8,FLinearColor(1,1,1,.14f));
        if(I>=0)
        {
            const FTrial& T=ATrials::All()[I];
            const TCHAR* Kinds[]={TEXT("Ring race"),TEXT("Delivery"),TEXT("Low glide"),TEXT("Dive")};
            Write(Kinds[int(T.Kind)],DX,List.Y+4,18,Gold,0,TEXT("Bold"));
            // Wrap the short description by hand; the panel has a fixed width.
            TArray<FString> Words; FString(T.Brief).ParseIntoArray(Words,TEXT(" "));
            FString Row; float Y=List.Y+38;
            for(const FString& Word:Words)
            {
                if((Row.Len()+Word.Len())*10.2f>DW) {Write(Row,DX,Y,21,Cream);Row.Reset();Y+=30;}
                Row+=(Row.IsEmpty()?TEXT(""):TEXT(" "))+Word;
            }
            Write(Row,DX,Y,21,Cream);
            const float Marks[]={T.Gold,T.Silver,T.Bronze};
            for(int J=0;J<3;J++)
            {
                const float MYY=List.Y+196+J*44;
                Gem(DX+10,MYY+13,8,Metal[3-J],4);
                Write(Medals[3-J],DX+34,MYY,20,Soft);
                Write(ATrials::Text(I,Marks[J]),DX+DW,MYY,20,Cream,2);
            }
            Block(DX,List.Y+334,DW,1,FLinearColor(1,1,1,.14f));
            Write(TEXT("Your best"),DX,List.Y+350,20,Soft);
            Write(ATrials::Text(I,Runs->Best[I]),DX+DW,List.Y+346,26,Cream,2,TEXT("Bold"));
        }
    }
    const float Foot=Panel.Y+Panel.H-32;
    if(Settings) Write(Hero->Pad?TEXT("LB RB  tabs      Left right  adjust      B  back"):TEXT("Q E  tabs      Left right or drag  adjust      Esc  back"),X,Foot,16,Soft);
    else if(Page!=EPage::Help) Write(Hero->Pad?TEXT("A  select      B  back"):TEXT("Enter or click  select      Esc  back"),X,Foot,16,Soft);
}

// ---------------------------------------------------------------- scripted checks
void AHorizon::TestMenus()
{
#if !UE_BUILD_SHIPPING
    const bool DisplayTest=FParse::Param(FCommandLine::Get(),TEXT("SkyDisplay"));
    if(!DisplayTest && !FParse::Param(FCommandLine::Get(),TEXT("SkyMenu"))) return;
    static int N=0;
    ++N;
    auto PC=GetOwningPlayerController();
    auto Send=[&](FKey Key,bool On){PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),Key,On?IE_Pressed:IE_Released,On?1.f:0.f,false,FPlatformTime::Cycles64()));};
    auto Tap=[&](int At,FKey Key){if(N==At||N==At+2) Send(Key,N==At);};
    auto Check=[&](int At,EPage Expected){
        if(N==At) UE_LOG(LogTemp,Display,TEXT("SKY_MENU %s expected=%d actual=%d"),Expected==Page?TEXT("PASS"):TEXT("FAIL"),int(Expected),int(Page));
    };
    auto Say=[](const TCHAR* Tag,bool Ok,const TCHAR* What){UE_LOG(LogTemp,Display,TEXT("%s %s %s"),Tag,Ok?TEXT("PASS"):TEXT("FAIL"),What);};
    auto Shot=[](const FString& Name){FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/Name),false,false);};
    Check(29,EPage::Home);
    if(DisplayTest)
    {
        auto S=GEngine->GetGameUserSettings();
        static FIntPoint Original=S->GetScreenResolution();
        static auto Mode=S->GetFullscreenMode();
        auto Click=[&](EDo Do,int32 Arg=-1,float Across=.96f){Layout();const int32 I=Find(Do,Arg);if(I>=0) ClickAt(RowPoint(I,Across));Drag=-1;};
        if(N==40) ClickAt(FVector2D::ZeroVector);
        Check(43,EPage::Home);
        if(N==45) Click(EDo::Settings);
        Check(51,EPage::Options);
        if(N==55 && Page==EPage::Options)
        {
            Layout();
            ClickAt(FVector2D(List.X+List.W*.7f,List.Y-30)*U);
            Say(TEXT("SKY_DISPLAY"),Tab==3,TEXT("tab by pointer"));
            const float Before=Hero->CameraScale;
            const float Right=List.X+List.W,Y=RowPoint(Find(EDo::Set,int(ESet::Distance)),0).Y;
            ClickAt(FVector2D((Right-TrackTo)*U,Y));
            const bool Full=FMath::IsNearlyEqual(Hero->CameraScale,1.5f);
            ClickAt(FVector2D((Right-TrackFrom)*U,Y));
            Say(TEXT("SKY_DISPLAY"),Full && FMath::IsNearlyEqual(Hero->CameraScale,.8f),TEXT("slider by pointer reaches both ends"));
            Hero->CameraScale=Before; Save(); Drag=-1;
            const bool Was=Hero->Shake;
            Click(EDo::Set,int(ESet::Shake),.96f);
            const bool Flipped=Was!=Hero->Shake;
            Click(EDo::Set,int(ESet::Shake),.72f);
            Say(TEXT("SKY_DISPLAY"),Flipped && Was==Hero->Shake,TEXT("pointer adjustment"));
            Tab=0;
        }
        if(N==60 && Page==EPage::Options) Click(EDo::Set,int(ESet::Resolution));
        Check(72,EPage::Confirm);
        if(N==79) Shot(TEXT("Display.png"));
        if(N==82 && Page==EPage::Confirm) RevertAt=FPlatformTime::Seconds()-1;
        if(N==94) Say(TEXT("SKY_DISPLAY"),Page==EPage::Options && S->GetScreenResolution()==Original && S->GetFullscreenMode()==Mode,TEXT("timeout rollback"));
        if(N==104 && Page==EPage::Options) Click(EDo::Set,int(ESet::Window));
        Check(119,EPage::Confirm);
        Tap(122,EKeys::Escape);
        if(N==135) Say(TEXT("SKY_DISPLAY"),Page==EPage::Options && S->GetFullscreenMode()==Mode,TEXT("mode rollback"));
        if(N==140 && Page==EPage::Options) Click(EDo::Set,int(ESet::Resolution));
        if(N==155 && Page==EPage::Confirm) Click(EDo::Keep);
        if(N==180)
        {
            auto NewSize=S->GetScreenResolution();
            S->LoadSettings(true);
            Say(TEXT("SKY_DISPLAY"),Page==EPage::Options && NewSize!=Original && S->GetScreenResolution()==NewSize,TEXT("resolution persisted"));
            FPlatformMisc::RequestExit(false);
        }
        return;
    }
    if(N==55) {Shot(TEXT("MenuHome.png"));if(FApp::CanEverRender()) Say(TEXT("SKY_MENU"),Written>=6,TEXT("menu text is drawn"));}
    Tap(60,EKeys::Down); Tap(66,EKeys::Down); Tap(80,EKeys::Enter); Check(92,EPage::Options);
    if(N==94) Say(TEXT("SKY_MENU"),Tab==0,TEXT("settings open on the first tab"));
    Tap(96,EKeys::E);
    if(N==100) Say(TEXT("SKY_MENU"),Tab==1,TEXT("next tab by key"));
    Tap(102,EKeys::Gamepad_LeftShoulder);
    if(N==106) Say(TEXT("SKY_MENU"),Tab==0,TEXT("previous tab by controller"));
    if(N==108 && Page==EPage::Options)
    {
        // Every setting: change it, reload it from disk, and put it back.
        for(int I=int(ESet::Scale);I<int(ESet::Num);I++)
        {
            const ESet S=ESet(I);
            if(S==ESet::Rays && !RayCard()) {UE_LOG(LogTemp,Display,TEXT("SKY_SETTING skipped: no ray tracing on this renderer"));continue;}
            const FRow Before=Setting(S);
            const int32 Step=Before.Fill>.95f?-1:1;
            const int32 Old=S==ESet::Preset?GetPreset():0;
            Shift(S,Step);
            const FString Saved=Setting(S).Value;
            GConfig->Flush(true,GGameUserSettingsIni);
            GEngine->GetGameUserSettings()->LoadSettings(true);
            Restore();
            const bool Passed=Before.Value!=Saved && Setting(S).Value==Saved;
            Shift(S,-Step);
            const bool Back=Setting(S).Value==Before.Value || (S==ESet::Preset && Old<0);
            UE_LOG(LogTemp,Display,TEXT("SKY_SETTING %s %s: %s -> %s -> %s"),Passed && Back?TEXT("PASS"):TEXT("FAIL"),*Before.Name,*Before.Value,*Saved,*Setting(S).Value);
        }
        // An old single sensitivity must become the start value of all four new ones.
        const FAim Kept=Hero->Aim;
        for(const TCHAR* K:{TEXT("MouseX"),TEXT("MouseY"),TEXT("StickX"),TEXT("StickY")}) GConfig->RemoveKey(Prefs,K,GGameUserSettingsIni);
        GConfig->SetFloat(Prefs,TEXT("Sensitivity"),1.7f,GGameUserSettingsIni);
        Restore();
        const auto& A=Hero->Aim;
        Say(TEXT("SKY_SETTING"),FMath::IsNearlyEqual(A.MouseX,1.7f) && A.MouseX==A.MouseY && A.MouseX==A.StickX && A.MouseX==A.StickY,TEXT("old sensitivity carried over"));
        GConfig->SetFloat(Prefs,TEXT("Sensitivity"),1,GGameUserSettingsIni);
        Hero->Aim=Kept; Save();
        for(int P=0;P<5;P++) {SetPreset(P); Say(TEXT("SKY_SETTING"),GetPreset()==P,Presets[P]);}
        SetPreset(2); Rays=RaysOn; GEngine->GetGameUserSettings()->ApplySettings(false); Save();
    }
    for(int T=0;T<5;T++) {if(N==340+T*24 && Page==EPage::Options) {Tab=T;Pick=1;} if(N==355+T*24) Shot(FString::Printf(TEXT("MenuTab%d.png"),T));}
    if(N<470) {return;}
    static int Base=470;
    const int B=Base;
    Tap(B,EKeys::Escape); Check(B+8,EPage::Home);
    Tap(B+12,EKeys::Gamepad_DPad_Down); Tap(B+22,EKeys::Gamepad_DPad_Down); Tap(B+32,EKeys::Gamepad_DPad_Down);
    Tap(B+42,EKeys::Gamepad_FaceButton_Bottom); Check(B+52,EPage::Help);
    if(N==B+66) Shot(TEXT("MenuHelp.png"));
    Tap(B+72,EKeys::Escape); Check(B+80,EPage::Home);
    Tap(B+84,EKeys::Down); Tap(B+94,EKeys::Enter); Check(B+104,EPage::Missions);
    if(N==B+118) Shot(TEXT("MenuMissions.png"));
    Tap(B+124,EKeys::Escape); Check(B+132,EPage::Home);
    Tap(B+136,EKeys::Enter); Check(B+146,EPage::Sky);
    Tap(B+150,EKeys::Escape); Check(B+160,EPage::Pause);
    if(N==B+174) Shot(TEXT("MenuPause.png"));
    Tap(B+180,EKeys::Gamepad_FaceButton_Bottom); Check(B+190,EPage::Sky);
    Tap(B+194,EKeys::H);
    if(N==B+202) Say(TEXT("SKY_MENU"),Scenic,TEXT("hide HUD"));
    Tap(B+206,EKeys::Gamepad_DPad_Up);
    if(N==B+214) {Say(TEXT("SKY_MENU"),!Scenic,TEXT("show HUD")); Launch(3);}
    if(N==B+270) Shot(TEXT("PlayReady.png"));
    if(N==B+440) {Shot(TEXT("PlayMission.png"));}
    if(N==B+446) {Runs->Step=99;Runs->Clock=33.4f;Runs->Stage=EStage::Go;Runs->Rig();}
    Check(B+452,EPage::Result);
    if(N==B+470) Shot(TEXT("MenuResult.png"));
    if(N==B+480) FPlatformMisc::RequestExit(false);
#endif
}
