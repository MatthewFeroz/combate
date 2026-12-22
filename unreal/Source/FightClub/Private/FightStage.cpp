#include "Ringside.h"
#include "RingsideState.h"

void UpdateMarks(UProceduralMeshComponent& Mesh,FMarkCache& Cache,const fl::Fight& Fight,const fl::Camera& Lens,const FTrainingMat& Floor,bool Clay) {
    using namespace fl;
    if(Clay||!Fight.nextDrop) {
        if(Mesh.GetNumSections()) Mesh.ClearAllMeshSections();
        Cache.LastFrame=Fight.frame;
        Cache.LastDropCount=Fight.nextDrop;
        Cache.LastClay=Clay;
        return;
    }
    if(!Fight.flowing&&Cache.LastDropCount==Fight.nextDrop&&Cache.LastFrame==Fight.frame&&Cache.LastClay==Clay&&Mesh.GetNumSections())
        return;
    Cache.LastFrame=Fight.frame;
    Cache.LastDropCount=Fight.nextDrop;
    Cache.LastClay=Clay;
    constexpr int Sides=10;
    static const float CosTable[Sides]={
        FMath::Cos(2*pi*0/Sides),FMath::Cos(2*pi*1/Sides),FMath::Cos(2*pi*2/Sides),FMath::Cos(2*pi*3/Sides),FMath::Cos(2*pi*4/Sides),
        FMath::Cos(2*pi*5/Sides),FMath::Cos(2*pi*6/Sides),FMath::Cos(2*pi*7/Sides),FMath::Cos(2*pi*8/Sides),FMath::Cos(2*pi*9/Sides)
    };
    static const float SinTable[Sides]={
        FMath::Sin(2*pi*0/Sides),FMath::Sin(2*pi*1/Sides),FMath::Sin(2*pi*2/Sides),FMath::Sin(2*pi*3/Sides),FMath::Sin(2*pi*4/Sides),
        FMath::Sin(2*pi*5/Sides),FMath::Sin(2*pi*6/Sides),FMath::Sin(2*pi*7/Sides),FMath::Sin(2*pi*8/Sides),FMath::Sin(2*pi*9/Sides)
    };
    auto& Positions=Cache.Positions;
    auto& Normals=Cache.Normals;
    auto& Triangles=Cache.Triangles;
    auto& Colors=Cache.Colors;
    Positions.Reset();Normals.Reset();Triangles.Reset();Colors.Reset();
    for(const auto& Drop:Fight.drops) {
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
        FVector UnNormal=Vector(toUnreal(Normal));
        FColor Tint(Landed?32:70,1,1,Landed?104:64);
        for(int Index=0;Index<Sides;++Index) {
            Vec Point=Center+Across*CosTable[Index]+Along*SinTable[Index];
            auto& Vertex=Positions.Add_GetRef(Vector(toUnreal(Point))*100);
            if(Landed) Vertex.Z+=Floor.HeightAt(Vertex);
            Normals.Add(UnNormal);
            Colors.Add(Tint);
            if(Index>=2) Triangles.Append({Start,Start+Index-1,Start+Index});
        }
    }
    if(Positions.IsEmpty()) Mesh.ClearAllMeshSections();
    else if(Mesh.GetNumSections()&&Mesh.GetProcMeshSection(0)->ProcVertexBuffer.Num()==Positions.Num())
        Mesh.UpdateMeshSection(0,Positions,Normals,{},Colors,{});
    else Mesh.CreateMeshSection(0,Positions,Triangles,Normals,{},Colors,{},false);
}
