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
    for(int Bay=0;Bay<Bays;++Bay) {
        double Angle=Bay*2*UE_DOUBLE_PI/Bays;
        FVector Out(FMath::Cos(Angle),FMath::Sin(Angle),0),Right(-Out.Y,Out.X,0);
        auto Panel=[&](double Left,double Bottom,double End,double Top,double Depth,double V0,double V1,
                       FColor Tint=FColor::White,double U0=.002,double U1=.998) {
            int I=Points.Num();
            for(auto Corner:{FVector2D(Left,Bottom),FVector2D(End,Bottom),FVector2D(End,Top),FVector2D(Left,Top)}) {
                Points.Add(Out*(Radius-Depth)+Right*Corner.X+FVector::UpVector*Corner.Y);
                Normals.Add(-Out);
                Colors.Add(Tint);
            }
            UV.Append({{U0,V1},{U1,V1},{U1,V0},{U0,V0}});
            Faces.Append({I,I+1,I+2,I,I+2,I+3});
        };
        auto Timber=[&](double Left,double Bottom,double End,double Top,double Depth,uint8 Tone) {
            Panel(Left,Bottom,End,Top,Depth,.76,.99,FColor(Tone,Tone,Tone,176));
        };
        Timber(-Half,-5,Half,420,-1,46);
        Panel(-Half+.35,-3,Half-.35,148,0,.502,.748,FColor(255,255,255,167));
        const int Pad=Points.Num()-4;
        Normals[Pad]=Normals[Pad+3]=(-Out-Right*.16).GetSafeNormal();
        Normals[Pad+1]=Normals[Pad+2]=(-Out+Right*.16).GetSafeNormal();
        Timber(-Half,148,Half,157,1,242);
        Timber(-Half,157,Half,160,1,74);
        const int Slot=(Bay+3)%16;
        if(Slot<7) {
            Panel(-Half,160,Half,338,0,.002,.498,FColor::White,Slot/7.,(Slot+1)/7.);
        } else {
            Panel(-Half,160,Half,338,0,.013,.058,FColor(170,190,206),.04,.28);
            for(int Bar=-1;Bar<=1;++Bar) {
                double X=Bar*Half*.5;
                Timber(X-1.2,160,X+1.2,338,1,140);
            }
            for(int Z=201;Z<338;Z+=45) Timber(-Half,Z,Half,Z+2,1,122);
        }
        if(Slot==0||Slot>=7) Timber(-Half-3,156,-Half+3,348,2,185);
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
    Mesh.CreateMeshSection(0,Points,Faces,Normals,UV,Colors,{},false);
}

namespace {
constexpr int Cells=240,Stride=Cells+1;
constexpr double Pitch=1200./Cells;
constexpr double Unloaded=.38;
}

void FTrainingMat::Build(UProceduralMeshComponent& Mesh) {
    TArray<FVector2D> UV;
    TArray<int32> Faces;
    TArray<FColor> Colors;
    for(int Y=0;Y<=Cells;++Y) for(int X=0;X<=Cells;++X) {
        int I=Points.Add(FVector(X*Pitch-600,Y*Pitch-600,Unloaded));
        UV.Emplace(double(Y)/Cells,1.-double(X)/Cells);
        if(X&&Y) Faces.Append({I-Stride-1,I-1,I,I-Stride-1,I,I-Stride});
    }
    Normals.Init(FVector::UpVector,Points.Num());
    Colors.Init(FColor(200,210,215,179),Points.Num());
    Load.SetNumZeroed(Points.Num());
    Speed.SetNumZeroed(Points.Num());
    ActiveMinX=1;ActiveMaxX=0;ActiveMinY=1;ActiveMaxY=0;
    LoadMinX=1;LoadMaxX=0;LoadMinY=1;LoadMaxY=0;
    Mesh.CreateMeshSection(0,Points,Faces,Normals,UV,Colors,{},false);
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

void FTrainingMat::Update(UProceduralMeshComponent& Mesh,const fl::Fight& Fight) {
    if(Points.IsEmpty()||Frame==Fight.frame) return;
    const bool Reset=Frame<0||Fight.frame<Frame||Fight.frame-Frame>8;
    double Dt=Reset?0.:double(Fight.frame-Frame)/fl::ticksPerSecond;
    if(LoadMinX<=LoadMaxX&&LoadMinY<=LoadMaxY) {
        for(int Y=LoadMinY;Y<=LoadMaxY;++Y)
            FMemory::Memzero(&Load[Y*Stride+LoadMinX],size_t(LoadMaxX-LoadMinX+1)*sizeof(float));
    }
    int NewLoadMinX=Cells,NewLoadMaxX=0,NewLoadMinY=Cells,NewLoadMaxY=0;
    for(const auto& Player:Fight.player) {
        struct FSupport { FVector Center; double Width,Weight; };
        TArray<FSupport,TInlineAllocator<24>> Supports;
        double Total=0;
        auto Contact=[&](fl::Vec Point,double Gap,double Width,double Share) {
            double Weight=Share*(1.-FMath::SmoothStep(.002,.022,Gap));
            if(Weight<=0) return;
            Supports.Add({Vector(fl::toUnreal(Point))*100,Width,Weight});
            Total+=Weight;
        };
        const auto& Pose=Player.pose;
        for(int Side=0;Side<2;++Side) {
            int Bone=fl::Ankle+Side*fl::sideStride;
            auto Rotation=Pose.rotation[Bone];
            double Gap=Pose.at[Bone].y-fl::soleHeight(Rotation,Fight.rigs[Player.id],Side);
            for(float Offset:{-.02f,.105f})
                Contact(Pose.at[Bone]+Rotation.z*Offset,Gap,8,.5);
        }
        for(auto Zone:fl::targets(Player,Pose)) {
            for(auto Point:{Zone.from,Zone.to})
                Contact(Point,Point.y-Zone.radius,6+Zone.radius*75,Zone.radius*9);
        }
        const auto& Doll=Player.doll;
        double& Incoming=FallingSpeed[Player.id];
        double Acceleration=fl::gravity;
        if(!Reset&&Doll.active&&Doll.ground>=0)
            Acceleration+=FMath::Min(4.*fl::gravity,Incoming/Dt);
        Incoming=Doll.active&&Doll.ground<0?FMath::Max(0.f,-Doll.velocity.y):0.;
        for(const auto& Support:Supports) {
            const double Force=Player.stats().kg*Acceleration*Support.Weight/FMath::Max(1.,Total);
            const int CX=FMath::RoundToInt((Support.Center.X+600)/Pitch);
            const int CY=FMath::RoundToInt((Support.Center.Y+600)/Pitch);
            int Extent=FMath::CeilToInt(3*Support.Width/Pitch);
            int X0=FMath::Max(1,CX-Extent),X1=FMath::Min(Cells-1,CX+Extent);
            int Y0=FMath::Max(1,CY-Extent),Y1=FMath::Min(Cells-1,CY+Extent);
            if(X0>X1||Y0>Y1) continue;
            NewLoadMinX=FMath::Min(NewLoadMinX,X0);NewLoadMaxX=FMath::Max(NewLoadMaxX,X1);
            NewLoadMinY=FMath::Min(NewLoadMinY,Y0);NewLoadMaxY=FMath::Max(NewLoadMaxY,Y1);
            const double InvW2=1./FMath::Square(Support.Width);
            for(int Y=Y0;Y<=Y1;++Y) {
                int Row=Y*Stride;
                for(int X=X0;X<=X1;++X) {
                    int I=Row+X;
                    double R2=FVector::DistSquared2D(Points[I],Support.Center)*InvW2;
                    Load[I]+=float(Force*FMath::Exp(-.5*R2));
                }
            }
        }
    }
    Frame=Fight.frame;
    LoadMinX=NewLoadMinX;LoadMaxX=NewLoadMaxX;LoadMinY=NewLoadMinY;LoadMaxY=NewLoadMaxY;
    int MinX=NewLoadMinX,MaxX=NewLoadMaxX,MinY=NewLoadMinY,MaxY=NewLoadMaxY;
    if(ActiveMinX<=ActiveMaxX&&ActiveMinY<=ActiveMaxY) {
        MinX=FMath::Min(MinX,ActiveMinX);MaxX=FMath::Max(MaxX,ActiveMaxX);
        MinY=FMath::Min(MinY,ActiveMinY);MaxY=FMath::Max(MaxY,ActiveMaxY);
    }
    if(MinX>MaxX||MinY>MaxY) return;
    constexpr double Rate=58.,StiffnessNPerCm=720.,MaxCompressionCm=.65;
    double Decay=FMath::Exp(-Rate*Dt);
    int NextMinX=Cells,NextMaxX=0,NextMinY=Cells,NextMaxY=0;
    bool Moved=Reset;
    for(int Y=MinY;Y<=MaxY;++Y) {
        int Row=Y*Stride;
        for(int X=MinX;X<=MaxX;++X) {
            int I=Row+X;
            double Target=Unloaded-FMath::Min(MaxCompressionCm,double(Load[I])/StiffnessNPerCm);
            double PrevZ=Points[I].Z;
            double Offset=Reset?0.:PrevZ-Target;
            double Slope=Reset?0.:double(Speed[I])+Rate*Offset;
            double NewZ=Target+(Offset+Slope*Dt)*Decay;
            double NewSpeed=(Slope-Rate*(Offset+Slope*Dt))*Decay;
            if(FMath::Abs(NewZ-Unloaded)<1e-5&&FMath::Abs(NewSpeed)<1e-4&&Load[I]==0.f) {
                NewZ=Unloaded;
                NewSpeed=0.;
            } else {
                NextMinX=FMath::Min(NextMinX,X);NextMaxX=FMath::Max(NextMaxX,X);
                NextMinY=FMath::Min(NextMinY,Y);NextMaxY=FMath::Max(NextMaxY,Y);
            }
            if(NewZ!=PrevZ) Moved=true;
            Points[I].Z=NewZ;
            Speed[I]=float(NewSpeed);
        }
    }
    ActiveMinX=NextMinX;ActiveMaxX=NextMaxX;ActiveMinY=NextMinY;ActiveMaxY=NextMaxY;
    if(!Moved) return;
    int NMinX=FMath::Max(1,MinX-1),NMaxX=FMath::Min(Cells-1,MaxX+1);
    int NMinY=FMath::Max(1,MinY-1),NMaxY=FMath::Min(Cells-1,MaxY+1);
    for(int Y=NMinY;Y<=NMaxY;++Y) {
        int Row=Y*Stride;
        for(int X=NMinX;X<=NMaxX;++X) {
            int I=Row+X;
            Normals[I]=FVector(Points[I-1].Z-Points[I+1].Z,Points[I-Stride].Z-Points[I+Stride].Z,2*Pitch).GetSafeNormal();
        }
    }
    Mesh.UpdateMeshSection(0,Points,Normals,{},TArray<FColor>{},{});
}
