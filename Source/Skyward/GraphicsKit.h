#pragma once
// Shared graphics presets for the Unreal projects in this folder. Header only: copy it beside a game module that links RHI and RenderCore.
// Pairs with DefaultScalability.ini and Renderer.ini from the same folder. See README.md.
#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"
#include "RHI.h"
#include "RHIStats.h"

namespace GraphicsKit
{
inline const TCHAR* Names[]={TEXT("Performance"),TEXT("Balanced"),TEXT("Ultra"),TEXT("Extreme"),TEXT("Cinematic")};
// light, reflections, shadows, textures, geometry, vegetation, effects, post, rays
inline constexpr int32 Levels[5][9]={{1,1,1,3,2,2,1,1,0},{2,2,2,3,3,3,2,2,0},{3,3,3,3,3,3,3,3,0},{4,3,3,3,4,4,4,3,1},{4,4,4,4,4,4,4,4,1}};

inline bool RayCard()
{
    static auto V=IConsoleManager::Get().FindConsoleVariable(TEXT("r.RayTracing"));
    return V && V->GetInt()!=0 && GRHISupportsRayTracing;
}
// Dedicated video memory in MiB, or 0 when unknown.
inline int64 Memory()
{
    if(!GDynamicRHI) return 0;
    FTextureMemoryStats S;
    RHIGetTextureMemoryStats(S);
    return FMath::Max<int64>(0,S.DedicatedVideoMemory>>20);
}
// A starting preset for a machine nobody has configured yet. Never raises above Ultra by itself.
inline int32 Suggest()
{
    const int64 M=Memory();
    return M<=0?1:M<6000?0:M<9500?1:2;
}
inline void Rays(bool On)
{
    // Must outrank the project default. A lower priority is ignored with only a log warning.
    if(auto V=IConsoleManager::Get().FindConsoleVariable(TEXT("r.Lumen.HardwareRayTracing"))) V->Set(On && RayCard()?1:0,ECVF_SetByGameOverride);
}
inline void Apply(int32 Preset)
{
    Preset=FMath::Clamp(Preset,0,4);
    const int32* L=Levels[Preset];
    auto G=GEngine->GetGameUserSettings();
    G->SetGlobalIlluminationQuality(L[0]); G->SetReflectionQuality(L[1]); G->SetShadowQuality(L[2]); G->SetTextureQuality(L[3]);
    G->SetViewDistanceQuality(L[4]); G->SetFoliageQuality(L[5]); G->SetVisualEffectQuality(L[6]); G->SetPostProcessingQuality(L[7]);
    G->SetShadingQuality(FMath::Min(L[7],3));
    G->SetAntiAliasingQuality(FMath::Min(L[7]+1,Preset==4?4:3));
    G->SetResolutionScaleValueEx(100);
    G->ApplyNonResolutionSettings();
    Rays(L[8]!=0);
}
// Reads the live values back, so a log can prove what the renderer is really using.
inline bool Report(int32 Preset)
{
    auto Live=[](const TCHAR* N){auto V=IConsoleManager::Get().FindConsoleVariable(N);return V?V->GetInt():-1;};
    const bool Want=Levels[Preset][8]!=0 && RayCard();
    const bool Ok=(Live(TEXT("r.Lumen.HardwareRayTracing"))!=0)==Want && Live(TEXT("sg.ShadowQuality"))==Levels[Preset][2] && Live(TEXT("sg.GlobalIlluminationQuality"))==Levels[Preset][0];
    UE_LOG(LogTemp,Display,TEXT("GRAPHICS %s preset=%s gpu=\"%s\" memory=%lld suggest=%s rays=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),Names[Preset],*GRHIAdapterName,Memory(),Names[Suggest()],Want);
    return Ok;
}
}
