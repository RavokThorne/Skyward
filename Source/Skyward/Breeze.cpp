#include "Flight.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWaveProcedural.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "TimerManager.h"

namespace
{
constexpr int Rate=24000;
USoundWaveProcedural* Stream(UObject* Owner)
{
    auto Wave=NewObject<USoundWaveProcedural>(Owner);
    Wave->SetSampleRate(Rate);
    Wave->NumChannels=1;
    Wave->Duration=INDEFINITELY_LOOPING_DURATION;
    return Wave;
}
}

void AWanderer::AirSound()
{
    if(!GetWorld()->AllowAudioPlayback()) return;
    if(!Wind) Wind=Stream(this);
    if(Wind->GetAvailableAudioByteCount()<Rate/2)
    {
        float Fall=FMath::Clamp(1.f-float(FVector::Dist(GetActorLocation(),{29600,-10200,900})/12000),0.f,1.f);
        float Speed=Frozen?0.f:FMath::Min(1.f,float(GetVelocity().Size()/Sprint));
        TArray<int16> Data;
        Data.Reserve(Rate/4);
        for(int I=0;I<Rate/4;I++)
        {
            float Noise=FMath::FRandRange(-1.f,1.f);
            Low+=.025f*(Noise-Low);
            Mid+=.25f*(Noise-Mid);
            double T=double(Sample++)/Rate;
            float Alpha=float(I+1)/(Rate/4);
            float Flow=FMath::Lerp(LastSpeed,Speed,Alpha);
            float Water=FMath::Lerp(LastFall,Fall,Alpha);
            double Wave=Low*(.21+.28*Flow)*(.76+.19*FMath::Sin(T*1.23)+.05*FMath::Cos(T*3))
                +Mid*(.012+.15*Water+.035*Flow);
            Data.Add(int16(29000*Wave));
        }
        LastSpeed=Speed; LastFall=Fall;
        Wind->QueueAudio(reinterpret_cast<const uint8*>(Data.GetData()),Data.Num()*2);
    }
    if(!AirLoop) AirLoop=UGameplayStatics::SpawnSound2D(this,Wind,1,1,0,nullptr,false,false);
    if(AirLoop) AirLoop->SetVolumeMultiplier(FMath::Max(.0001f,Master*Effects));
}

void AWanderer::Score(float Dt)
{
    // Original loop from Tools/Compose.py. The level eases toward the setting, so changes and startup never click.
    if(!GetWorld()->AllowAudioPlayback()) return;
    if(!ScoreLoop)
    {
        // Without an audio device the spawn fails. Wait before trying again, so a silent PC does no work and logs nothing per frame.
        const float Now=GetWorld()->GetRealTimeSeconds();
        if(Now<ScoreRetry) return;
        ScoreRetry=Now+10;
        auto Wave=LoadObject<USoundWave>(nullptr,TEXT("/Game/Sky/HighIsles.HighIsles"));
        if(!Wave) return;
        ScoreLoop=UGameplayStatics::SpawnSound2D(this,Wave,.0001f,1,0,nullptr,false,false);
        if(ScoreLoop) UE_LOG(LogTemp,Display,TEXT("SKY_MUSIC %s length=%.2f looping=%d"),*Wave->GetName(),Wave->GetDuration(),Wave->bLooping);
    }
    if(!ScoreLoop) return;
    ScoreLevel=FMath::FInterpConstantTo(ScoreLevel,Master*Music*(Frozen?.7f:1.f),FMath::Min(Dt,.1f),.35f);
    ScoreLoop->SetVolumeMultiplier(FMath::Max(.0001f,ScoreLevel));
}

void AWanderer::Sound(int32 Id)
{
    if(!GetWorld()->AllowAudioPlayback() || Master*Effects<.001f) return;
    auto Wave=Stream(this);
    const float Durations[]={.09f,.55f,.23f,1.1f,2.8f,1.7f};
    float D=Durations[Id],Noise=0,Deep=0,Thin=0;

    TArray<int16> Data;
    Data.Reserve(FMath::CeilToInt(Rate*D));
    for(int I=0;I<Rate*D;I++)
    {
        double T=double(I)/Rate, P=T/D;
        Noise+=.13f*(FMath::FRandRange(-1.f,1.f)-Noise);
        double V;
        if(Id==1 || Id==2) V=Noise*FMath::Sin(P*PI)*(Id==1?.96:.7);
        else if(Id==5)
        {
            // Takeoff: a soft thump, a rush of air that opens upward, two wing beats and a faint rising shimmer.
            const float White=FMath::FRandRange(-1.f,1.f);
            const double Open=.05+.40*FMath::SmoothStep(0.,.45,T)*FMath::Exp(-1.5*T);
            Deep+=float(Open)*(White-Deep);
            Thin+=.018f*(Deep-Thin);
            const auto Beat=[T](double At,double Wide){return FMath::Exp(-FMath::Square((T-At)/Wide));};
            const double Rush=FMath::Min(1.,T*14)*FMath::Exp(-2.5*T)+.75*Beat(.46,.085)+.5*Beat(.86,.10);
            const double Thump=FMath::Sin(2*PI*(44*T+7.5*(1-FMath::Exp(-13*T))))*FMath::Exp(-7.5*T)*FMath::Min(1.,T*260);
            const double Glint=(FMath::Sin(2*PI*(660*T+190*T*T))+.5*FMath::Sin(2*PI*(990*T+285*T*T)))*.022*FMath::SmoothStep(0.,.3,T)*FMath::Exp(-2.8*T);
            V=(.62*Thump+1.15*(Deep-Thin)*Rush+Glint)*FMath::Clamp((D-T)*8,0.,1.);
        }
        else
        {
            double Angle=2*PI*T*(Id==0?540:Id==3?890:442);
            V=(FMath::Sin(Angle)+.46*FMath::Sin(Angle*2.013)+.27*FMath::Sin(Angle*3.87))
                *FMath::Min(1.,T*130)*FMath::Exp(-5*P)*.19;
        }
        Data.Add(int16(FMath::Clamp(V,-1.,1.)*32760));
    }
    Wave->QueueAudio(reinterpret_cast<const uint8*>(Data.GetData()),Data.Num()*2);
    auto Cue=UGameplayStatics::SpawnSound2D(this,Wave,Master*Effects);
    if(Cue)
    {
        FTimerHandle Handle;
        GetWorldTimerManager().SetTimer(Handle,FTimerDelegate::CreateWeakLambda(Cue,[Cue](){Cue->Stop();}),D+.1f,false);
    }
}
