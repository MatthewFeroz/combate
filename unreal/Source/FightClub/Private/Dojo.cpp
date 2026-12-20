#include "RingsideState.h"
#include "Motion.hpp"

void BuildDojo(UProceduralMeshComponent& Mesh) {
    TArray<FVector> Points,Normals;
    TArray<FVector2D> UV;
    TArray<FColor> Colors;
    TArray<int32> Faces;
    constexpr int Bays=32;
    constexpr double Radius=fl::ringRadius*100.+39.;
    const double Half=Radius*FMath::Tan(UE_DOUBLE_PI/Bays);
    constexpr int OuterBays=80;
    const double OuterRadius=Half/FMath::Tan(UE_DOUBLE_PI/OuterBays);
    for(int Bay=0;Bay<Bays+OuterBays;++Bay) {
        bool Outer=Bay>=Bays;
        double Angle=Outer?(Bay-Bays)*2*UE_DOUBLE_PI/OuterBays:Bay*2*UE_DOUBLE_PI/Bays;
        double Wall=Outer?OuterRadius:Radius;
        FVector Out(FMath::Cos(Angle),FMath::Sin(Angle),0),Right(-Out.Y,Out.X,0);
        auto Panel=[&](double Left,double Bottom,double End,double Top,double Depth,double V0,double V1,
                       FColor Tint=FColor::White,double U0=.002,double U1=.998) {
            int I=Points.Num();
            for(auto Corner:{FVector2D(Left,Bottom),FVector2D(End,Bottom),FVector2D(End,Top),FVector2D(Left,Top)}) {
                Points.Add(Out*(Wall-Depth)+Right*Corner.X+FVector::UpVector*Corner.Y);
                Normals.Add(-Out);
                Colors.Add(Tint);
            }
            UV.Append({{U0,V1},{U1,V1},{U1,V0},{U0,V0}});
            Faces.Append({I,I+1,I+2,I,I+2,I+3});
        };
        auto Timber=[&](double Left,double Bottom,double End,double Top,double Depth,uint8 Tone) {
            Panel(Left,Bottom,End,Top,Depth,.76,.99,FColor(Tone,Tone,Tone,176));
        };
        if(Outer) {
            Timber(-Half,-7,Half,421,0,95);
            Panel(-Half,0,Half,149,.3,.503,.746,FColor(122,134,143,200));
            Panel(-Half,162,Half,338,.3,.013,.058,FColor(188,165,126,220),.04,.28);
            Timber(-Half,149,Half,162,1,144);
            Timber(-Half,338,Half,354,1,151);
            Timber(-Half,-2,-Half+6,354,1.5,92);
            Timber(-1.5,162,1.5,338,1,83);
            for(int Z=204;Z<338;Z+=44) Timber(-Half,Z,Half,Z+2,1,83);
            continue;
        }
        Timber(-Half,-5,Half,420,-1,24);
        auto Pad=[&](double Bottom,double Top,uint8 Low,uint8 High) {
            Panel(-Half+.45,Bottom,Half-.45,Top,0,.746-Top*.00163,.746-Bottom*.00163);
            int I=Points.Num()-4;
            Colors[I]=Colors[I+1]=FColor(Low,Low,Low,200);
            Colors[I+2]=Colors[I+3]=FColor(High,High,High,200);
            Normals[I]=Normals[I+3]=(-Out-Right*.12).GetSafeNormal();
            Normals[I+1]=Normals[I+2]=(-Out+Right*.12).GetSafeNormal();
        };
        Pad(0,14,30,118);
        Pad(14,133,118,167);
        Pad(133,148,167,60);
        Timber(-Half,147,Half,151,1,38);
        Timber(-Half,151,Half,158,3,142);
        Timber(-Half,158,Half,159,3.2,252);
        Timber(-Half,159,Half,162,1,65);
        const int Slot=(Bay+3)%16;
        if(Slot<7) {
            Panel(-Half,162,Half,338,0,.002,.498,FColor(120,139,150,222),Slot/7.,(Slot+1)/7.);
            const int Mural=Points.Num()-4;
            Normals[Mural]=Normals[Mural+3]=(-Out*Radius+Right*Half).GetSafeNormal();
            Normals[Mural+1]=Normals[Mural+2]=(-Out*Radius-Right*Half).GetSafeNormal();
            Colors[Mural]=Colors[Mural+1]=FColor(56,73,87,222);
        } else {
            Panel(-Half,162,Half,338,0,.013,.058,FColor(245,215,167,220),.04,.28);
            const int Screen=Points.Num()-4;
            Colors[Screen]=Colors[Screen+1]=FColor(86,103,117,220);
            for(int Bar=-1;Bar<=1;++Bar) {
                double X=Bar*Half*.5;
                Timber(X-1.4,162,X+1.4,338,.8,22);
                Timber(X-1,162,X+1,338,2,90);
            }
            for(int Z=204;Z<338;Z+=44) Timber(-Half,Z,Half,Z+2,2.2,72);
        }
        if(Slot==0||Slot>=7) {
            Timber(-Half-5,159,-Half+5,348,2.5,27);
            Timber(-Half-3.5,159,-Half+3.5,348,4,104);
            Timber(-Half-3.5,159,-Half-2.7,348,4.1,191);
        }
        Timber(-Half,338,Half,354,2,205);
        for(int Z=356;Z<420;Z+=8) Timber(-Half,Z,Half,Z+6,0,128);
        int I=Points.Num();
        Points.Append({Out*Radius-Right*Half+FVector(0,0,420),Out*Radius+Right*Half+FVector(0,0,420),FVector(0,0,420)});
        UV.Append({{0,.76},{1,.76},{.5,.99}});
        for(int K=0;K<3;++K) {
            Normals.Add(-FVector::UpVector);
            Colors.Emplace(78,78,78,220);
        }
        Faces.Append({I,I+1,I+2});
    }
    auto Backing=[&](FVector Center,FVector Across,FVector Rise) {
        int I=Points.Num();
        FVector Normal=FVector::CrossProduct(Rise,Across).GetSafeNormal();
        Points.Append({Center-Across-Rise,Center+Across-Rise,Center+Across+Rise,Center-Across+Rise});
        UV.Append({{.002,.99},{.998,.99},{.998,.76},{.002,.76}});
        for(int K=0;K<4;++K) {
            Normals.Add(Normal);
            Colors.Emplace(113,106,100,210);
        }
        Faces.Append({I,I+1,I+2,I,I+2,I+3});
    };
    constexpr double Extent=3200.;
    const FVector X(Extent,0,0),Y(0,Extent,0),Z(0,0,1610),Middle(0,0,1590);
    Backing(Middle+X,Y,Z);
    Backing(Middle-X,-Y,Z);
    Backing(Middle+Y,-X,Z);
    Backing(Middle-Y,X,Z);
    Backing(Middle+Z,X,Y);
    Backing(Middle-Z,X,-Y);
    const FVector Cap(OuterRadius+Half,0,0),Side(0,OuterRadius+Half,0);
    Backing(FVector(0,0,421),Cap,Side);
    Backing(FVector(0,0,-6),Cap,-Side);
    Mesh.CreateMeshSection(0,Points,Faces,Normals,UV,Colors,{},false);
}

namespace {
constexpr int Cells=240,Stride=Cells+1;
constexpr double Pitch=1200./Cells;
constexpr double Unloaded=.38;

FColor TatamiTint(const FVector& Point) {
    const double Across=Point.X*.857-Point.Y*.515;
    const double Height=(Point.X*.515+Point.Y*.857+fl::ringRadius*100.+39.)*.532;
    auto Lattice=[](double Distance,double Span,double Width) {
        const double Offset=FMath::Abs(FMath::Fmod(Distance+Span*12.,Span)-.5*Span);
        return FMath::SmoothStep(0.,Width,Offset);
    };
    const double Daylight=FMath::SmoothStep(140.,184.,Height)*(1.-FMath::SmoothStep(322.,361.,Height))
        *(1.-FMath::SmoothStep(255.,446.,FMath::Abs(Across)));
    const double Screen=Daylight*(.42+.58*Lattice(Across,97.,14.))*(.76+.24*Lattice(Height-6.,44.,8.));
    const double Border=1.-.45*FMath::SmoothStep(348.,485.,Point.Size2D());
    return FColor((52+112*Screen)*Border,(75+78*Screen)*Border,(88+43*Screen)*Border,202);
}
}

void FTrainingMat::Build(UProceduralMeshComponent& Mesh) {
    TArray<FVector2D> UV;
    TArray<int32> Faces;
    Weave.Reserve(Stride*Stride);
    Points.Reserve(Stride*Stride);
    UV.Reserve(Stride*Stride);
    Faces.Reserve(6*Cells*Cells);
    for(int Y=0;Y<=Cells;++Y) for(int X=0;X<=Cells;++X) {
        int I=Points.Add(FVector(X*Pitch-600,Y*Pitch-600,Unloaded));
        Weave.Add(TatamiTint(Points[I]));
        UV.Emplace(double(Y)/Cells,1.-double(X)/Cells);
        if(X&&Y) Faces.Append({I-Stride-1,I-1,I,I-Stride-1,I,I-Stride});
    }
    Normals.Init(FVector::UpVector,Points.Num());
    Speed.SetNumZeroed(Points.Num());
    Mesh.CreateMeshSection(0,Points,Faces,Normals,UV,Weave,{},false);
}

double FTrainingMat::HeightAt(const FVector& Point) const {
    if(Points.IsEmpty()) return 0;
    double X=FMath::Clamp((Point.X+600)/Pitch,0.,Cells-1.);
    double Y=FMath::Clamp((Point.Y+600)/Pitch,0.,Cells-1.);
    int I=int(Y)*Stride+int(X);
    double U=X-int(X),V=Y-int(Y);
    return Points[I].Z*(1-FMath::Max(U,V))+Points[I+Stride+1].Z*FMath::Min(U,V)
        +Points[I+1].Z*FMath::Max(0.,U-V)+Points[I+Stride].Z*FMath::Max(0.,V-U);
}

void FTrainingMat::Update(UProceduralMeshComponent& Mesh,const fl::Fight& Fight,
    const FFighterSkeleton& First,const FFighterSkeleton& Second) {
    if(Points.IsEmpty()||Frame==Fight.frame) return;
    const bool Reset=Frame<0||Fight.frame<Frame||Fight.frame-Frame>8;
    double Dt=Reset?0.:double(Fight.frame-Frame)/fl::ticksPerSecond;
    Load.Init(0.f,Points.Num());
    for(int Slot:{0,1}) {
        const auto& Player=Fight.player[Slot];
        struct FSupport { FVector Center; double Width,Weight; };
        TArray<FSupport,TInlineAllocator<24>> Supports;
        double Total=0;
        auto SupportAt=[&](FVector Point,double Width,double Weight) {
            if(Weight<=0) return;
            Supports.Add({Point,Width,Weight});
            Total+=Weight;
        };
        for(const auto& Sole:(Slot?Second:First).SoleContact) {
            SupportAt(Sole[0].Center,6.5,Sole[0].Load);
            SupportAt(Sole[1].Center,7.,Sole[1].Load);
        }
        for(auto Zone:fl::targets(Player,Fight.displayPose(Slot))) {
            for(auto Point:{Zone.from,Zone.to}) {
                double LoadFraction=1.-FMath::SmoothStep(.002,.022,double(Point.y-Zone.radius));
                SupportAt(Vector(fl::toUnreal(Point))*100,6+Zone.radius*75,Zone.radius*9*LoadFraction);
            }
        }
        const auto& Doll=Player.doll;
        double& Incoming=FallingSpeed[Slot];
        double Acceleration=fl::gravity;
        if(!Reset&&Doll.active&&Doll.ground>=0)
            Acceleration+=FMath::Min(4.*fl::gravity,Incoming/Dt);
        Incoming=Doll.active&&Doll.ground<0?FMath::Max(0.f,-Doll.velocity.y):0.;
        for(const auto& Support:Supports) {
            const double Force=Player.stats().kg*Acceleration*Support.Weight/FMath::Max(1.,Total);
            const int CX=FMath::RoundToInt((Support.Center.X+600)/Pitch);
            const int CY=FMath::RoundToInt((Support.Center.Y+600)/Pitch);
            int Extent=FMath::CeilToInt(3*Support.Width/Pitch);
            for(int Y=FMath::Max(1,CY-Extent);Y<=FMath::Min(Cells-1,CY+Extent);++Y)
                for(int X=FMath::Max(1,CX-Extent);X<=FMath::Min(Cells-1,CX+Extent);++X) {
                    int I=Y*Stride+X;
                    double R2=FVector::DistSquared2D(Points[I],Support.Center)/FMath::Square(Support.Width);
                    Load[I]+=Force*FMath::Exp(-.5*R2);
                }
        }
    }
    Frame=Fight.frame;
    constexpr double Rate=58.,StiffnessNPerCm=720.,MaxCompressionCm=.65;
    double Decay=FMath::Exp(-Rate*Dt);
    Surface=Weave;
    for(int I=0;I<Points.Num();++I) {
        if(Load[I]>1.f) {
            const float Occlusion=1.f-.57f*Load[I]/(Load[I]+79.f);
            auto& Color=Surface[I];
            Color.R*=Occlusion;
            Color.G*=Occlusion;
            Color.B*=Occlusion;
        }
        double Target=Unloaded-FMath::Min(MaxCompressionCm,Load[I]/StiffnessNPerCm);
        double Offset=Reset?0.:Points[I].Z-Target;
        double Slope=Reset?0.:Speed[I]+Rate*Offset;
        Points[I].Z=Target+(Offset+Slope*Dt)*Decay;
        Speed[I]=(Slope-Rate*(Offset+Slope*Dt))*Decay;
    }
    for(int I=Stride+1;I<Points.Num()-Stride-1;++I)
        Normals[I]=FVector(Points[I-1].Z-Points[I+1].Z,Points[I-Stride].Z-Points[I+Stride].Z,2*Pitch).GetSafeNormal();
    Mesh.UpdateMeshSection(0,Points,Normals,{},Surface,{});
}
