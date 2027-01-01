#include "Scenery.h"
#include "Facets.h"
#include "PhysicsEngine/BodySetup.h"

void FSkin::Grid(int Rows,int Cols,TFunctionRef<FPoint(int,int)> At,bool Closed)
{
    const int Base=V.Num();
    TArray<bool> Skip;
    for(int R=0;R<Rows;R++) for(int K=0;K<Cols;K++)
    {
        const FPoint P=At(R,K);
        V.Add(P.P); C.Add(P.C); U.Add(P.U); N.Add(FVector::ZeroVector); Skip.Add(P.Skip);
    }
    auto Face=[&](int A,int B,int D)
    {
        if(Skip[A] && Skip[B] && Skip[D]) return;
        A+=Base;B+=Base;D+=Base;
        const FVector Normal=FVector::CrossProduct(V[B]-V[A],V[D]-V[A]);
        if(Normal.SizeSquared()<1e-4) return;
        I.Add(A);I.Add(D);I.Add(B);
        N[A]+=Normal;N[B]+=Normal;N[D]+=Normal;
    };
    for(int R=0;R+1<Rows;R++) for(int K=0;K+1<Cols;K++)
    {
        const int A=R*Cols+K,B=A+Cols;
        Face(A,B,B+1);
        Face(A,B+1,A+1);
    }
    if(Closed) for(int R=0;R<Rows;R++)
    {
        const int A=Base+R*Cols,B=A+Cols-1;
        N[A]=N[B]=N[A]+N[B];
    }
    for(int J=Base;J<N.Num();J++) N[J]=N[J].GetSafeNormal(1e-8,FVector::UpVector);
}
void FSkin::Finish(UProceduralMeshComponent* Mesh,const TCHAR* Material,bool Solid,bool Shadow) const
{
    Mesh->SetCollisionEnabled(Solid?ECollisionEnabled::QueryAndPhysics:ECollisionEnabled::NoCollision);
    if(Solid) Mesh->SetCollisionResponseToAllChannels(ECR_Block);
    Mesh->CreateMeshSection_LinearColor(0,V,I,N,U,C,TArray<FProcMeshTangent>(),Solid,false);
    auto Mat=LoadObject<UMaterialInterface>(nullptr,Material);
    ensure(Mat);
    Mesh->SetMaterial(0,Mat);
    Mesh->SetCastShadow(Shadow);
}

TArray<FSkin> FSkin::Wedges(FVector Mid,int Count) const
{
    TArray<FSkin> Out;
    Out.SetNum(Count);
    TArray<TMap<int32,int32>> Seen;
    Seen.SetNum(Count);
    for(int T=0;T<I.Num();T+=3)
    {
        const FVector Q=(V[I[T]]+V[I[T+1]]+V[I[T+2]])/3-Mid;
        const int W=FMath::Clamp(int((FMath::Atan2(Q.Y,Q.X)/(2*PI)+.5)*Count),0,Count-1);
        for(int J=0;J<3;J++)
        {
            const int32 Old=I[T+J];
            int32* New=Seen[W].Find(Old);
            if(!New)
            {
                New=&Seen[W].Add(Old,Out[W].V.Num());
                Out[W].V.Add(V[Old]);Out[W].N.Add(N[Old]);Out[W].C.Add(C[Old]);Out[W].U.Add(U[Old]);
            }
            Out[W].I.Add(*New);
        }
    }
    return Out;
}

namespace Shape
{
const FVector Centers[3]={FVector(1200,0,-100),FVector(34200,-14600,1900),FVector(51100,23500,4800)};
const double Radii[3]={5100,6300,5350};

static double Ease(double A,double B,double X)
{
    const double T=FMath::Clamp((X-A)/(B-A),0.,1.);
    return T*T*(3-2*T);
}
static double Soft(double X,double Y,double Seed) { return FMath::PerlinNoise2D(FVector2D(X+Seed*17.3+.37,Y-Seed*9.1+.61)); }
static double Turn(double Angle) { return FMath::Abs(FMath::FindDeltaAngleRadians(FallAngle,Angle)); }
static double Segment(FVector2D Q,FVector2D A,FVector2D B)
{
    const FVector2D D=B-A;
    const double T=FMath::Clamp(FVector2D::DotProduct(Q-A,D)/D.SizeSquared(),0.,1.);
    return FVector2D::Distance(Q,A+D*T);
}
static double Box(FVector2D Q,double X,double Y) { return FVector2D(FMath::Max(0.,FMath::Abs(Q.X)-X),FMath::Max(0.,FMath::Abs(Q.Y)-Y)).Size(); }

double Rim(int K,double A)
{
    const double W=K==1?Ease(.45,.75,Turn(A)):1;   // an even edge where the falls pour over
    return Radii[K]*(1+W*(.045*FMath::Sin(3*A+K*2)+.030*FMath::Sin(7*A+K)+.014*FMath::Sin(19*A+K*5)));
}
double Pond(int K,FVector2D Q)
{
    if(K!=1) return 0;
    const double E=FVector2D((Q.X+2700)/2720,(Q.Y-1600)/1760).Size()+.07*Soft(Q.X/420,Q.Y/420,4);
    const double Basin=1-Ease(.62,1.03,E);
    const double R=Q.Size(), Channel=(1-Ease(.36,.47,Turn(FMath::Atan2(Q.Y,Q.X))))*Ease(2900,3900,R);
    return FMath::Max(Basin,Channel*.8);
}
double Paved(int K,FVector2D Q)
{
    double D=1e6;
    if(K==0)
    {
        const double Path=Box(FVector2D(Q.X-700,Q.Y-55*FMath::Sin(Q.X/620)),3150,190);
        D=FMath::Min3(Path,(Q-FVector2D(680,0)).Size()-820,(Q-FVector2D(-1200,0)).Size()-430);
        D=FMath::Min3(D,Segment(Q,{-1000,0},{-1500,-2500})-105,(Q-FVector2D(-1600,-2650)).Size()-520);
    }
    if(K==1) D=FMath::Min3((Q-FVector2D(750,-1500)).Size()-760,Segment(Q,{750,-1500},{-900,250})-120,Segment(Q,{750,-1500},{3300,300})-120);
    if(K==2) D=FMath::Min3(Box(Q,2750,1750),Box(Q,4300,190),(Q.Size()-1500));
    D+=60*Soft(Q.X/330,Q.Y/330,K);
    return 1-Ease(0,150,D);
}
double Ground(int K,FVector2D Q)
{
    const double R=Q.Size(),A=FMath::Atan2(Q.Y,Q.X),T=R/Rim(K,A);
    double Keep=1-Paved(K,Q);
    if(K==0) Keep*=Ease(300,1250,FMath::Abs(Q.Y))*Ease(500,1200,(Q-FVector2D(-1600,-2650)).Size());
    if(K==1) Keep*=Ease(700,1500,(Q-FVector2D(750,-1500)).Size());
    if(K==2) Keep*=Ease(0,900,Box(Q,2750,1750));
    // Rolling knolls and a raised, broken lip that rounds over into the cliff.
    double H=Keep*(FMath::Max(0.,85+190*Soft(Q.X/1500,Q.Y/1500,K+1)+55*Soft(Q.X/520,Q.Y/520,K+5))+9*Soft(Q.X/150,Q.Y/150,K));
    H+=Ease(.74,.90,T)*(110+130*Soft(4*FMath::Cos(A)*1.9,4*FMath::Sin(A)*1.9,K+9))*FMath::Min(1.,Keep+.15);
    H-=190*FMath::Square(Ease(.90,1.0,T));
    if(K==1)
    {
        const double E=FVector2D((Q.X+2700)/2720,(Q.Y-1600)/1760).Size();
        const double Dry=Ease(1.02,1.35,E)*(1-(1-Ease(.44,.62,Turn(A)))*Ease(2700,3500,R));
        const double Bank=FMath::Max(H,-6.)+4;
        H=FMath::Lerp(4.,T>.9?H:Bank,Dry);
        H-=Pond(K,Q)*135;
    }
    return H;
}
// One continuous sheet from the middle of the meadow, over the lip and down to the hanging tip.
static void Land(FSkin& Skin,FVector P,int Seed,int Inner,int Outer,int Cols,double Depth,TFunctionRef<double(double)> RimAt,TFunctionRef<double(FVector2D)> GroundAt,TFunctionRef<double(FVector2D)> PavedAt,double Size,bool Fall)
{
    Skin.Grid(Inner+Outer,Cols+1,[&](int R,int J)
    {
        FSkin::FPoint O;
        const double A=2*PI*(J%Cols)/Cols,Edge=RimAt(A);
        const FVector Out=Radial(A);
        if(R<Inner)
        {
            const double T=FMath::Pow(double(R)/(Inner-1),.86);
            const FVector2D Q(Out.X*Edge*T,Out.Y*Edge*T);
            O.P=P+FVector(Q.X,Q.Y,GroundAt(Q));
            const double Stone=PavedAt(Q);
            const double Worn=FMath::Clamp(4*Stone*(1-Stone),0.,1.)*.75+Ease(.25,.62,Soft(Q.X/900,Q.Y/900,Seed+2))*.62;
            O.C=FLinearColor(Stone,FMath::Max(Worn,Ease(.86,.99,T)*.55),1);
            return O;
        }
        const double S=double(R-Inner+1)/Outer;
        const double Deep=Depth*(1+.16*FMath::Sin(2*A+Seed)+.10*FMath::Sin(5*A+Seed*2));
        const double Down=FMath::Pow(S,1.25)*Deep;
        const FVector2D Lip(Out.X*Edge,Out.Y*Edge);
        double Wide=FMath::Pow(FMath::Max(0.,1-S),.60)*(1+.10*FMath::Sin(S*PI)*FMath::Sin(4*A+Seed));
        // Ledges: rock steps out and back as it goes down.
        Wide+=.035*FMath::Sin(S*31+3*FMath::Sin(A*3+Seed))*(1-S)*Ease(0,.12,S);
        FVector Q=Out*Edge*Wide+FVector(0,0,GroundAt(Lip)-Down);
        const FVector W=(Q+FVector(Seed*913.,Seed*377.,0))/Size;
        const double Ridge=1-2*FMath::Abs(FMath::PerlinNoise3D(FVector(W.X*3.1,W.Y*3.1,W.Z*1.7)));
        const double Rough=.105*Ridge+.10*FMath::PerlinNoise3D(W*1.7)+.040*FMath::PerlinNoise3D(W*8.3)+.018*FMath::PerlinNoise3D(W*19.);
        double Push=Rough*Size*Ease(0,.10,S)*FMath::Min(1.,3*(1-S));
        if(Fall) Push=FMath::Lerp(FMath::Min(Push,-60*Ease(0,.05,S)),Push,Ease(.44,.62,Turn(A)));
        Q+=Out*Push+FVector(0,0,Push*.25);
        O.P=P+Q;
        O.C=FLinearColor(0,.6,FMath::Lerp(1.,.62,Ease(.25,.95,S)));
        return O;
    },true);
}
void Island(FSkin& Skin,int K)
{
    Land(Skin,Centers[K],K+1,96,64,384,5600,[K](double A){return Rim(K,A);},[K](FVector2D Q){return Ground(K,Q);},[K](FVector2D Q){return Paved(K,Q);},Radii[K],K==1);
}
void Distant(FSkin& Skin,FVector P,double Radius,int Seed)
{
    Land(Skin,P,Seed,34,34,128,Radius*(.42+.13*(Seed%4)),
        [=](double A){return Radius*(1+.24*FMath::Sin(2*A+Seed)+.11*FMath::Sin(3*A+Seed*3)+.05*FMath::Sin(7*A+Seed));},
        [=](FVector2D Q){return Radius*(.04+.62*FMath::Square(FMath::Max(0.,Soft(Q.X/Radius*1.7,Q.Y/Radius*1.7,Seed)+.28))+.05*Soft(Q.X/Radius*7,Q.Y/Radius*7,Seed))*(1-Ease(.6,1,Q.Size()/Radius));},
        [](FVector2D){return 0.;},Radius,false);
}
void Horizon(FRandomStream& R,int I,FVector& P,double& Radius)
{
    // The draw order is fixed: everything planted later continues the same random sequence.
    const double Up=R.FRandRange(-3300,12500);
    const double Out=R.FRandRange(72000,124000);
    P=FVector(21000,5000,0)+Radial(I*2.4)*Out+FVector(0,0,Up);
    Radius=R.FRandRange(2200,8200);
}
void Steps(FSkin& Skin,FVector P)
{
    Skin.Grid(29,121,[&](int A,int B)
    {
        // Seven round steps with softened edges.
        FSkin::FPoint O;
        const int Step=A/4,Side=A%4;
        const double Wide=A==28?0:1010-Step*89, Low=Step*31., High=Low+31;
        const double Reach=A==28?0:Side<2?Wide:Side==2?Wide-7:Wide-14, Rise=A==28?217:Side==0?Low:Side==1?High-7:Side==2?High-2:High;
        O.P=P+Radial(-2*PI*(B%120)/120)*Reach+FVector(0,0,Rise+2);
        O.C=FLinearColor(1,0,Side==0?.55f:1);
        return O;
    },true);
}
void Pool(FSkin& Skin)
{
    Skin.Grid(110,170,[](int R,int J)
    {
        FSkin::FPoint O;
        const double A=1.25+2.75*J/169.,T=.02+.985*R/109.;
        const FVector2D Q=FVector2D(FMath::Cos(A),FMath::Sin(A))*Rim(1,A)*T;
        const double Bed=Ground(1,Q);
        O.P=Centers[1]+FVector(Q.X,Q.Y,Water);
        O.Skip=Bed>Water+4 || (T>.95 && Turn(A)>.47);
        O.C=FLinearColor(FMath::Clamp((Water-Bed)/115.,0.,1.),0,0);
        return O;
    });
}
void Falls(FSkin& Skin)
{
    // Overlapping sheets, each a free-falling arc from the lip. UV: across the sheet, metres fallen.
    static const double Lanes[][3]={{-.33,.050,0},{-.235,.030,60},{-.145,.062,0},{-.05,.022,90},{.035,.070,0},{.15,.034,50},{.225,.026,0},{.325,.058,20},{-.13,.036,170},{.05,.040,190},{.30,.028,160}};
    for(int S=0;S<11;S++)
    {
        const double Mid=Lanes[S][0],Half=Lanes[S][1],Push=Lanes[S][2];
        Skin.Grid(46,18,[&](int R,int J)
        {
            FSkin::FPoint O;
            const double X=J/17.,D=FMath::Clamp(Mid+Half*(X*2-1)*(1+.5*R/45.),-.46,.46),A=FallAngle+D,T=R/45.;
            const double Metres=105*T*T;
            const FVector Out=Radial(A);
            O.P=Centers[1]+Out*(Rim(1,A)*1.004+Push*FMath::Min(1.,T*8)+1500*T+60*T*FMath::Sin(X*9+S))+FVector(0,0,Water-1-Metres*100);
            O.C=FLinearColor(1,1,S*.09);
            O.U=FVector2D(X,Metres);
            return O;
        });
    }
}
}
