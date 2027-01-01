#include "Bake.h"
#include "Facets.h"
#include "Scenery.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#if WITH_EDITOR
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

static bool Store(const FString& Name,const FSkin& Skin,const TCHAR* Material,FVector Origin,float Field)
{
    const FString Path=TEXT("/Game/Sky/Look/Land/")+Name;
    auto Package=CreatePackage(*Path);
    Package->FullyLoad();
    auto Mesh=FindObject<UStaticMesh>(Package,*Name);
    if(!Mesh) Mesh=NewObject<UStaticMesh>(Package,*Name,RF_Public|RF_Standalone);
    Mesh->SetNumSourceModels(1);
    auto& Build=Mesh->GetSourceModel(0).BuildSettings;
    Build.bRecomputeNormals=false;
    Build.bRecomputeTangents=true;
    Build.bUseMikkTSpace=false;
    Build.bGenerateLightmapUVs=false;
    Build.DistanceFieldResolutionScale=Field;
    Mesh->GetStaticMaterials().Reset();
    Mesh->GetStaticMaterials().Add(FStaticMaterial(LoadObject<UMaterialInterface>(nullptr,Material),TEXT("Land"),TEXT("Land")));
    auto Nanite=Mesh->GetNaniteSettings();
    Nanite.bEnabled=true;
    Mesh->SetNaniteSettings(Nanite);
    auto D=Mesh->CreateMeshDescription(0);
    FStaticMeshAttributes A(*D);
    A.Register();
    auto P=A.GetVertexPositions();
    auto N=A.GetVertexInstanceNormals();
    auto C=A.GetVertexInstanceColors();
    auto U=A.GetVertexInstanceUVs();
    const auto Group=D->CreatePolygonGroup();
    A.GetPolygonGroupMaterialSlotNames()[Group]=TEXT("Land");
    TArray<FVertexInstanceID> Ids;
    for(int I=0;I<Skin.V.Num();I++)
    {
        const auto V=D->CreateVertex();
        P[V]=FVector3f(Skin.V[I]-Origin);
        const auto E=D->CreateVertexInstance(V);
        N[E]=FVector3f(Skin.N[I]);
        // The mesh builder encodes to sRGB on the way in. Decode first, so the stored bytes match the live mesh.
        C[E]=FVector4f(FLinearColor::FromSRGBColor(Skin.C[I].ToFColor(false)));
        U.Set(E,0,FVector2f(Skin.U[I]));
        Ids.Add(E);
    }
    for(int I=0;I<Skin.I.Num();I+=3) D->CreateTriangle(Group,{Ids[Skin.I[I]],Ids[Skin.I[I+1]],Ids[Skin.I[I+2]]});
    Mesh->CommitMeshDescription(0);
    Mesh->SetLightMapResolution(4);
    Mesh->Build(true);
    Mesh->PostEditChange();
    Package->MarkPackageDirty();
    FSavePackageArgs Args;
    Args.TopLevelFlags=RF_Public|RF_Standalone;
    const bool Ok=UPackage::SavePackage(Package,Mesh,*FPackageName::LongPackageNameToFilename(Path,FPackageName::GetAssetPackageExtension()),Args);
    UE_LOG(LogTemp,Display,TEXT("SKY_BAKE %s %s vertices=%d triangles=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),*Name,Skin.V.Num(),Skin.I.Num()/3);
    return Ok;
}
#endif

int32 USkyBake::Run()
{
    int32 Done=0;
#if WITH_EDITOR
    const TCHAR* Land=TEXT("/Game/Sky/Look/Land.Land");
    for(int K=0;K<3;K++)
    {
        FSkin S;
        Shape::Island(S,K);
        Done+=Store(FString::Printf(TEXT("Island%d"),K),S,Land,Shape::Centers[K],2);
    }
    FRandomStream R(14447);
    for(int I=0;I<18;I++)
    {
        FVector P; double Radius;
        Shape::Horizon(R,I,P,Radius);
        FSkin S;
        Shape::Distant(S,P,Radius,I+3);
        Done+=Store(FString::Printf(TEXT("Far%02d"),I),S,Land,P,1);
    }
    FSkin S;
    Shape::Steps(S,Shape::Centers[2]);
    Done+=Store(TEXT("Steps"),S,TEXT("/Game/Sky/Look/Stone.Stone"),Shape::Centers[2],1);
#endif
    return Done;
}
