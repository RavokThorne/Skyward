#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Horizon.generated.h"

enum class EPage : uint8 { Home, Sky, Pause, Options, Help, End, Confirm, Missions, Result };
// What a menu row does. Rows are found by action, never by position.
enum class EDo : uint8 { None, Play, Missions, Settings, Controls, Quit, Restart, Home, Keep, Revert, Back, Fly, Again, Next, List, Leave, Mission, Set };
enum class ESet : uint8
{
    Resolution, Window, Scale, Limit, VSync, Fps,
    Preset, Light, Mirror, Shadow, Texture, Shape, Plants, Air, Post, Rays, Blur, Focus, Grain,
    MouseX, MouseY, StickX, StickY, Curve, Invert, Smooth,
    Distance, Shake, Impact,
    Master, Music, Effects, Num
};

struct FRow
{
    EDo Do=EDo::None;
    FString Name, Value;
    float Fill=-1;              // 0..1 draws a slider
    int32 Arg=0;
    bool Is(ESet S) const {return Do==EDo::Set && Arg==int32(S);}
};

UCLASS()
class AHorizon : public AHUD
{
    GENERATED_BODY()
public:
    AHorizon();
    void DrawHUD() override;
    void Tick(float Dt) override;
    void Open(EPage NewPage);
    void Deeper(EPage NewPage);
    void Retreat();
    void Act(EDo Do,int32 Arg=0,int32 Step=1);
    void Launch(int32 Mission);
    TArray<FRow> Rows() const;
    FRow Setting(ESet S) const;
    void Shift(ESet S,int32 Step);
    void Slide(ESet S,float Fill);
    void Restore();
    void Save();
    void ApplyLook();
    void FinishDisplay(bool Keep);
    int32 RowAt(FVector2D P) const;
    FVector2D RowPoint(int32 Row,float Across) const;    // in pixels, for tests
    int32 Find(EDo Do,int32 Arg=-1) const;
    void ClickAt(FVector2D Pixels);
    void TestMenus();
    static void SetPreset(int32 Which);
    static int32 GetPreset();
    UPROPERTY() TObjectPtr<class UFont> Face;
    UPROPERTY() TObjectPtr<class AIslands> Land;
    UPROPERTY() TObjectPtr<class AWanderer> Hero;
    UPROPERTY() TObjectPtr<class ATrials> Runs;
    EPage Page=EPage::Home;
    TArray<EPage> Trail;
    int32 Written=0;             // text drawn in the last frame, for tests
    bool Settled=false;          // every shader the first view needs is ready
    float Veil=1;                // title cover shown until then
    float Share=0;               // how much of that work is done
    void Settle();
    int32 Pick=0, Tab=0, DisplayRow=0, Drag=-1;
    double RevertAt=0, OpenedAt=0;
    bool Acknowledged=false,Blur=false,Focus=false,Grain=false,Rays=false;
    bool Scenic=false, ShowFPS=false;
    float SmoothSeconds=1.f/60;
private:
    struct FNav {bool Was=true; double At=1e30;};
    bool Pulse(FNav& N,bool Down);
    FNav NavUp,NavDown,NavLeft,NavRight;
    void Block(float X,float Y,float W,float H,FLinearColor C);
    float Write(const FString& Text,float X,float Y,float Px,FLinearColor C,int32 Align=0,const TCHAR* Weight=TEXT("Regular"),int32 Spacing=0);
    void Gem(float X,float Y,float Size,FLinearColor C,float Thick=2.5f);
    void Play(float W,float H);
    void Menu(float W,float H);
    float U=1, Fade=1, Glide=0, High=900;
    FVector2D Last=FVector2D(-1,-1);
    struct FBox {float X=0,Y=0,W=0,H=0;};
    FBox Panel, List;            // List.H is the height of one row
    void Layout();
};
