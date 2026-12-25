#include "Ringside.h"
#include "RingsideState.h"

void BuildHarbor(UProceduralMeshComponent& Mesh) {
    TArray<FVector> Positions;
    TArray<int32> Triangles;
    TArray<FVector2D> UV;
    constexpr int Sections=128;
    for(int Index=0;Index<=Sections;++Index) {
        double Fraction=double(Index)/Sections;
        double Angle=(Fraction-.5)*2*UE_DOUBLE_PI;
        FVector Base(18000*FMath::Cos(Angle),18000*FMath::Sin(Angle),0);
        double Longitude=1.-FMath::Abs(2.*FMath::Frac(Fraction*2.+.27)-1.);
        for(auto Pair:{FVector2D(80000,.002),FVector2D(8050,.002),FVector2D(-4500,.998),FVector2D(-80000,.998)}) {
            Positions.Add(Base+FVector(0,0,Pair.X));
            UV.Emplace(Longitude,Pair.Y);
        }
        if(Index) for(int Row=0;Row<3;++Row) {
            int Start=(Index-1)*4+Row;
            Triangles.Append({Start,Start+4,Start+1,Start+1,Start+4,Start+5});
        }
    }
    Mesh.CreateMeshSection(0,Positions,Triangles,{},UV,{},{},false);
}

void UpdateMarks(UProceduralMeshComponent& Mesh,const fl::Fight& Fight,const fl::Camera& Lens,const FTrainingMat& Floor,bool Clay) {
    using namespace fl;
    TArray<FVector> Positions,Normals;
    TArray<int32> Triangles;
    TArray<FColor> Colors;
    auto Commit=[&](int32 Section) {
        const auto* Existing=Mesh.GetProcMeshSection(Section);
        const int32 Held=Existing?Existing->ProcVertexBuffer.Num():0;
        if(Positions.IsEmpty()) {
            if(Held) Mesh.ClearMeshSection(Section);
        } else if(Held==Positions.Num()) Mesh.UpdateMeshSection(Section,Positions,Normals,{},Colors,{});
        else Mesh.CreateMeshSection(Section,Positions,Triangles,Normals,{},Colors,{},false);
        Positions.Reset();Normals.Reset();Triangles.Reset();Colors.Reset();
    };
    constexpr int Sides=10;
    if(!Clay) for(const auto& Drop:Fight.drops) {
        if(!Drop.radius) continue;
        bool Landed=Drop.position.y<=0;
        Vec Normal=Landed?up:-Lens.ray;
        Vec Tangent=Drop.velocity-Normal*dot(Drop.velocity,Normal);
        Vec Direction=unit(Tangent,Landed?right:Lens.axis);
        float Incidence=length(Tangent)/FMath::Max(.35f,FMath::Abs(Drop.velocity.y));
        float Radius=Drop.radius*(Landed?1.55f+.83f*sat(-Drop.velocity.y/5.f):1.f);
        float Extension=Landed?Radius*FMath::Min(2.3f,Incidence):FMath::Min(.006f,length(Tangent)*.0015f);
        Vec Center=Drop.position+(Landed?up*.001f:-Direction*Extension);
        Vec Across=cross(Normal,Direction)*Radius,Along=Direction*(Radius+Extension);
        int Start=Positions.Num();
        for(int Index=0;Index<Sides;++Index) {
            float Angle=2*pi*Index/Sides;
            Vec Point=Center+Across*FMath::Cos(Angle)+Along*FMath::Sin(Angle);
            auto& Vertex=Positions.Add_GetRef(Vector(toUnreal(Point))*100);
            if(Landed) Vertex.Z+=Floor.HeightAt(Vertex);
            Normals.Add(Vector(toUnreal(Normal)));
            Colors.Emplace(Landed?32:70,1,1,Landed?104:64);
            if(Index>=2) Triangles.Append({Start,Start+Index-1,Start+Index});
        }
    }
    Commit(0);
    if(!Clay) for(const auto& Drop:Fight.spray) {
        if(!Drop.radius) continue;
        const Vec Streak=Drop.velocity*(.5f/ticksPerSecond);
        const Vec Across=unit(cross(Lens.ray,Streak),Lens.axis)*(Drop.radius*.9f);
        const int Start=Positions.Num();
        const uint8 Fade=uint8(120*(1-ramp(12,45,float(Fight.frame-Drop.frame))));
        for(const Vec Point:{Drop.position-Across,Drop.position+Across,Drop.position+Streak+Across,Drop.position+Streak-Across}) {
            Positions.Add(Vector(toUnreal(Point))*100);
            Normals.Add(Vector(toUnreal(-Lens.ray)));
            Colors.Emplace(205,222,235,Fade);
        }
        Triangles.Append({Start,Start+1,Start+2,Start,Start+2,Start+3});
    }
    Commit(1);
}
