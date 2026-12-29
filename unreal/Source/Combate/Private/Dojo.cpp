#include "RingsideState.h"
#include "Motion.hpp"

namespace {

enum EDojoSection : int32 {
    SecWood  = 0,
    SecArt   = 1,
    SecGlow  = 2,
    SecMetal = 3,
    SecSky   = 4,
    SecRays  = 5,
    SecCount = 6,
};

struct FDojoMeshData {
    TArray<FVector> Points;
    TArray<FVector> Normals;
    TArray<FVector2D> UV;
    TArray<FColor> Colors;
    TArray<FProcMeshTangent> Tangents;
    TArray<int32> Faces;

    void Quad(const FVector& P0, const FVector& P1, const FVector& P2, const FVector& P3,
              const FVector2D& UV0, const FVector2D& UV1, const FVector2D& UV2, const FVector2D& UV3,
              FColor C0, FColor C1, FColor C2, FColor C3) {
        const FVector E1 = P1 - P0;
        const FVector E2 = P3 - P0;
        const FVector N = FVector::CrossProduct(E2, E1).GetSafeNormal();
        const FVector T = E1.GetSafeNormal();
        const int32 I = Points.Num();
        Points.Append({P0, P1, P2, P3});
        Normals.Append({N, N, N, N});
        UV.Append({UV0, UV1, UV2, UV3});
        Colors.Append({C0, C1, C2, C3});
        const FProcMeshTangent Tan(T, false);
        Tangents.Append({Tan, Tan, Tan, Tan});
        Faces.Append({I, I + 1, I + 2, I, I + 2, I + 3});
    }

    void Quad(const FVector& Center, const FVector& Across, const FVector& Rise,
              double U0, double V0, double U1, double V1,
              FColor Low, FColor High) {
        Quad(Center - Across - Rise, Center + Across - Rise, Center + Across + Rise, Center - Across + Rise,
             {U0, V1}, {U1, V1}, {U1, V0}, {U0, V0}, Low, Low, High, High);
    }

    void Quad(const FVector& Center, const FVector& Across, const FVector& Rise,
              double U0, double V0, double U1, double V1, FColor Tint) {
        Quad(Center, Across, Rise, U0, V0, U1, V1, Tint, Tint);
    }

    // World-scaled wood quad: TileSpan cm per UV repeat
    void WoodQuad(const FVector& Center, const FVector& Across, const FVector& Rise,
                  FColor Low, FColor High, double TileU = 200., double TileV = 240., bool SwapUV = false) {
        const double W = Across.Size() * 2.0;
        const double H = Rise.Size() * 2.0;
        const double U1 = W / TileU;
        const double V1 = H / TileV;
        if (!SwapUV) {
            Quad(Center - Across - Rise, Center + Across - Rise, Center + Across + Rise, Center - Across + Rise,
                 {0, V1}, {U1, V1}, {U1, 0}, {0, 0}, Low, Low, High, High);
        } else {
            Quad(Center - Across - Rise, Center + Across - Rise, Center + Across + Rise, Center - Across + Rise,
                 {0, 0}, {0, U1}, {V1, U1}, {V1, 0}, Low, Low, High, High);
        }
    }

    // Solid axis-aligned box mapped to a specific UV sub-rect (for atlas textures like stone/plaster/metal)
    void BoxUV(const FVector& MinP, const FVector& MaxP, double U0, double V0, double U1, double V1,
               FColor Tint, bool SkipBottom = false) {
        const FVector C = (MinP + MaxP) * 0.5;
        const FVector E = (MaxP - MinP) * 0.5;
        const FVector X(E.X, 0, 0), Y(0, E.Y, 0), Z(0, 0, E.Z);
        const FColor Dark(uint8(Tint.R * 0.78f), uint8(Tint.G * 0.78f), uint8(Tint.B * 0.78f), Tint.A);
        const FColor TopC(uint8(FMath::Min(255.f, Tint.R * 1.08f)), uint8(FMath::Min(255.f, Tint.G * 1.08f)),
                          uint8(FMath::Min(255.f, Tint.B * 1.08f)), Tint.A);
        Quad(C + X, -Y, Z, U0, V0, U1, V1, Dark, Tint);
        Quad(C - X,  Y, Z, U0, V0, U1, V1, Dark, Tint);
        Quad(C + Y,  X, Z, U0, V0, U1, V1, Dark, Tint);
        Quad(C - Y, -X, Z, U0, V0, U1, V1, Dark, Tint);
        Quad(C + Z,  X, -Y, U0, V0, U1, V1, TopC, TopC);
        if (!SkipBottom)
            Quad(C - Z, X, Y, U0, V0, U1, V1, Dark, Dark);
    }

    // Solid axis-aligned architectural timber box
    void Box(const FVector& MinP, const FVector& MaxP, FColor Tint,
             double TileU = 180., double TileV = 220., bool HorizontalGrain = false, bool SkipBottom = false) {
        const FVector C = (MinP + MaxP) * 0.5;
        const FVector E = (MaxP - MinP) * 0.5;
        const FVector X(E.X, 0, 0), Y(0, E.Y, 0), Z(0, 0, E.Z);
        const FColor Dark(uint8(Tint.R * 0.78f), uint8(Tint.G * 0.78f), uint8(Tint.B * 0.78f), Tint.A);
        const FColor TopC(uint8(FMath::Min(255.f, Tint.R * 1.08f)), uint8(FMath::Min(255.f, Tint.G * 1.08f)),
                          uint8(FMath::Min(255.f, Tint.B * 1.08f)), Tint.A);
        // +X face (normal +X): Across = +Y? Wait: Cross(Z, -Y) = +X -> Across = -Y, Rise = +Z
        // Verify: Cross(Z, Y) = -X; Cross(Z, -Y) = +X; Cross(Z, X) = +Y; Cross(Z, -X) = -Y.
        WoodQuad(C + X, -Y, Z, Dark, Tint, TileU, TileV, HorizontalGrain); // +X
        WoodQuad(C - X,  Y, Z, Dark, Tint, TileU, TileV, HorizontalGrain); // -X
        WoodQuad(C + Y,  X, Z, Dark, Tint, TileU, TileV, HorizontalGrain); // +Y
        WoodQuad(C - Y, -X, Z, Dark, Tint, TileU, TileV, HorizontalGrain); // -Y
        WoodQuad(C + Z,  X, -Y, TopC, TopC, TileU, TileV, !HorizontalGrain); // +Z (top)
        if (!SkipBottom)
            WoodQuad(C - Z, X, Y, Dark, Dark, TileU, TileV, !HorizontalGrain); // -Z (bottom)
    }

    // Solid oriented box (for rafters, brackets, inclined beams, staves)
    void OrientedBox(const FVector& Center, const FVector& AxisX, const FVector& AxisY, const FVector& AxisZ,
                     FColor Tint, double TileU = 180., double TileV = 220., bool SwapUV = false) {
        // Assumes AxisX x AxisY ~ +AxisZ (right-handed? Wait: in UE X=(1,0,0), Y=(0,1,0), XxY = +Z)
        // Cross(Z, -Y) = +X; Cross(Z, Y) = -X; Cross(Z, X) = +Y; Cross(Z, -X) = -Y; Cross(-Y, X) = +Z; Cross(Y, X) = -Z
        const FColor Dark(uint8(Tint.R * 0.78f), uint8(Tint.G * 0.78f), uint8(Tint.B * 0.78f), Tint.A);
        WoodQuad(Center + AxisX, -AxisY, AxisZ, Dark, Tint, TileU, TileV, SwapUV);
        WoodQuad(Center - AxisX,  AxisY, AxisZ, Dark, Tint, TileU, TileV, SwapUV);
        WoodQuad(Center + AxisY,  AxisX, AxisZ, Dark, Tint, TileU, TileV, SwapUV);
        WoodQuad(Center - AxisY, -AxisX, AxisZ, Dark, Tint, TileU, TileV, SwapUV);
        WoodQuad(Center + AxisZ,  AxisX, -AxisY, Tint, Tint, TileU, TileV, SwapUV);
        WoodQuad(Center - AxisZ,  AxisX,  AxisY, Dark, Dark, TileU, TileV, SwapUV);
    }

    void Cylinder(const FVector& Bottom, const FVector& Top, double R0, double R1, int32 Sides,
                  FColor Low, FColor High, bool Caps = true, double U0 = 0., double V0 = 0., double U1 = 1., double V1 = 1.) {
        const FVector Axis = Top - Bottom;
        const FVector Dir = Axis.GetSafeNormal();
        FVector U = FVector::CrossProduct(Dir, FMath::Abs(Dir.Z) < 0.9 ? FVector::UpVector : FVector::ForwardVector).GetSafeNormal();
        FVector V = FVector::CrossProduct(Dir, U).GetSafeNormal();
        for (int32 S = 0; S < Sides; ++S) {
            const double A0 = UE_DOUBLE_TWO_PI * S / Sides;
            const double A1 = UE_DOUBLE_TWO_PI * (S + 1) / Sides;
            const FVector D0 = U * FMath::Cos(A0) + V * FMath::Sin(A0);
            const FVector D1 = U * FMath::Cos(A1) + V * FMath::Sin(A1);
            const FVector P0 = Bottom + D0 * R0;
            const FVector P1 = Bottom + D1 * R0;
            const FVector P2 = Top + D1 * R1;
            const FVector P3 = Top + D0 * R1;
            // Verify outward winding: E1 = P1-P0 ~ +tangential, E2 = P3-P0 ~ +Dir.
            // Cross(Dir, tang) points INWARD if tang = D1-D0 (CCW around Dir), so reverse P0/P1 order!
            const double TU0 = FMath::Lerp(U0, U1, double(S) / Sides);
            const double TU1 = FMath::Lerp(U0, U1, double(S + 1) / Sides);
            Quad(P1, P0, P3, P2, {TU1, V1}, {TU0, V1}, {TU0, V0}, {TU1, V0}, Low, Low, High, High);
        }
        if (Caps) {
            // Top cap (normal +Dir)
            const int32 BaseT = Points.Num();
            const FVector Tan = U;
            Points.Add(Top); Normals.Add(Dir); UV.Emplace((U0 + U1) * 0.5, (V0 + V1) * 0.5);
            Colors.Add(High); Tangents.Emplace(Tan, false);
            for (int32 S = 0; S <= Sides; ++S) {
                const double A = UE_DOUBLE_TWO_PI * S / Sides;
                const FVector D = U * FMath::Cos(A) + V * FMath::Sin(A);
                Points.Add(Top + D * R1); Normals.Add(Dir);
                UV.Emplace(FMath::Lerp(U0, U1, 0.5 + 0.5 * FMath::Cos(A)), FMath::Lerp(V0, V1, 0.5 + 0.5 * FMath::Sin(A)));
                Colors.Add(High); Tangents.Emplace(Tan, false);
                if (S > 0) Faces.Append({BaseT, BaseT + S + 1, BaseT + S});
            }
            // Bottom cap (normal -Dir)
            const int32 BaseB = Points.Num();
            Points.Add(Bottom); Normals.Add(-Dir); UV.Emplace((U0 + U1) * 0.5, (V0 + V1) * 0.5);
            Colors.Add(Low); Tangents.Emplace(Tan, false);
            for (int32 S = 0; S <= Sides; ++S) {
                const double A = UE_DOUBLE_TWO_PI * S / Sides;
                const FVector D = U * FMath::Cos(A) + V * FMath::Sin(A);
                Points.Add(Bottom + D * R0); Normals.Add(-Dir);
                UV.Emplace(FMath::Lerp(U0, U1, 0.5 + 0.5 * FMath::Cos(A)), FMath::Lerp(V0, V1, 0.5 + 0.5 * FMath::Sin(A)));
                Colors.Add(Low); Tangents.Emplace(Tan, false);
                if (S > 0) Faces.Append({BaseB, BaseB + S, BaseB + S + 1});
            }
        }
    }
};

struct FDojoBuilder {
    FDojoMeshData Sec[SecCount];

    void Commit(UProceduralMeshComponent& Mesh) {
        for (int32 S = 0; S < SecCount; ++S) {
            if (!Sec[S].Points.IsEmpty())
                Mesh.CreateMeshSection(S, Sec[S].Points, Sec[S].Faces, Sec[S].Normals,
                                       Sec[S].UV, Sec[S].Colors, Sec[S].Tangents, false);
        }
    }
};

// Palette colors (A channel = roughness for Wood/Art/Metal, emissive glow intensity for Glow)
constexpr FColor CedarDark(68, 52, 42, 165);       // Heavy charred/stained structural cedar columns & beams
constexpr FColor CedarMid(118, 86, 62, 148);       // Architectural rails, kumiko frames, steps
constexpr FColor CedarWarm(158, 118, 84, 118);     // Warm hinoki trim & bevels
constexpr FColor FloorWood(116, 86, 62, 118);      // Oil-rubbed satin hinoki dojo floor planks (no specular blowout on reverse angles)
constexpr FColor EngawaWood(102, 74, 52, 132);     // Darker lacquered perimeter engawa deck
constexpr FColor CurbWood(82, 58, 42, 108);        // Crafted circular ring curb
constexpr FColor BrassGold(218, 174, 96, 64);      // Brushed antique brass inlay & finials
constexpr FColor IronDark(42, 46, 52, 112);        // Forged iron lantern rods & fittings
constexpr FColor StonePlinth(94, 98, 104, 224);    // Dark granite column plinths & lanterns
constexpr FColor BambooLeaf(38, 56, 44, 215);      // Moonlit bamboo foliage

// Shoji & Lantern glow colors (A = emissive intensity 0..255; tuned below ACES clip so paper fiber & warm/cool hue stay rich!)
constexpr FColor ShojiWarmLow(196, 134, 72, 92);
constexpr FColor ShojiWarmHigh(244, 186, 112, 126);
constexpr FColor ShojiCoolLow(78, 114, 158, 86);
constexpr FColor ShojiCoolHigh(124, 166, 212, 118);
constexpr FColor LanternCoreLow(255, 148, 56, 186);
constexpr FColor LanternCoreHigh(255, 214, 140, 228);

// Helper: add a framed Shoji screen panel with fine kumiko latticework
void AddShojiBay(FDojoBuilder& B, const FVector& Center, const FVector& Right, const FVector& Up,
                 double HalfW, double HalfH, int32 Cols, int32 Rows, bool CoolTwilight, bool DoubleSided = false) {
    const FVector Out = FVector::CrossProduct(Up, Right).GetSafeNormal(); // Inward normal
    const FColor Low = CoolTwilight ? ShojiCoolLow : ShojiWarmLow;
    const FColor High = CoolTwilight ? ShojiCoolHigh : ShojiWarmHigh;
    // Glowing washi paper recessed 1.5 cm behind lattice
    B.Sec[SecGlow].Quad(Center - Out * 1.5, Right * HalfW, Up * HalfH, 0, 0, HalfW / 90., HalfH / 90., Low, High);
    if (DoubleSided) {
        B.Sec[SecGlow].Quad(Center - Out * 4.5, -Right * HalfW, Up * HalfH, 0, 0, HalfW / 90., HalfH / 90., Low, High);
    }
    // Outer frame rails + vertical/horizontal kumiko bars
    auto Bar = [&](double X0, double X1, double Y0, double Y1, double Depth, FColor Col) {
        const FVector BC = Center + Right * ((X0 + X1) * 0.5) + Up * ((Y0 + Y1) * 0.5) + Out * (Depth * 0.5 - 1.0);
        B.Sec[SecWood].OrientedBox(BC, Out * (Depth * 0.5), Right * ((X1 - X0) * 0.5), Up * ((Y1 - Y0) * 0.5),
                                   Col, 140., 180., (X1 - X0) > (Y1 - Y0));
    };
    // Perimeter wooden stiles
    Bar(-HalfW, -HalfW + 5.5, -HalfH, HalfH, 4.0, CedarMid);
    Bar(HalfW - 5.5, HalfW, -HalfH, HalfH, 4.0, CedarMid);
    Bar(-HalfW, HalfW, -HalfH, -HalfH + 6.5, 4.0, CedarMid);
    Bar(-HalfW, HalfW, HalfH - 6.5, HalfH, 4.0, CedarMid);
    // Vertical kumiko mullions
    for (int32 C = 1; C < Cols; ++C) {
        const double X = FMath::Lerp(-HalfW + 5.5, HalfW - 5.5, double(C) / Cols);
        const bool Major = (Cols >= 4 && C == Cols / 2);
        const double HW = Major ? 2.6 : 1.1;
        Bar(X - HW, X + HW, -HalfH + 6.5, HalfH - 6.5, Major ? 3.5 : 2.2, Major ? CedarMid : CedarDark);
    }
    // Horizontal kumiko transoms
    for (int32 R = 1; R < Rows; ++R) {
        const double Y = FMath::Lerp(-HalfH + 6.5, HalfH - 6.5, double(R) / Rows);
        Bar(-HalfW + 5.5, HalfW - 5.5, Y - 1.0, Y + 1.0, 2.2, CedarDark);
    }
}

// Standing traditional wooden floor lantern (Andon)
void AddFloorAndon(FDojoBuilder& B, const FVector& BasePos) {
    const double W = 25.0;
    const double H = 136.0;
    // Tiered dark cedar plinth base
    B.Sec[SecWood].Box(BasePos + FVector(-W - 5, -W - 5, 0), BasePos + FVector(W + 5, W + 5, 8), CedarDark, 120., 120.);
    B.Sec[SecWood].Box(BasePos + FVector(-W - 1, -W - 1, 8), BasePos + FVector(W + 1, W + 1, 16), CedarMid, 120., 120.);
    // 4 corner posts rising to cap
    for (double SX : {-1.0, 1.0}) for (double SY : {-1.0, 1.0}) {
        const FVector P = BasePos + FVector(SX * (W - 2.5), SY * (W - 2.5), 0);
        B.Sec[SecWood].Box(P + FVector(-2.6, -2.6, 16), P + FVector(2.6, 2.6, H - 6), CedarDark, 100., 140.);
    }
    // Decorative mid & top wooden rails + crossbars
    for (double Z : {34.0, 74.0, 114.0, H - 8.0}) {
        B.Sec[SecWood].Box(BasePos + FVector(-W, -W, Z), BasePos + FVector(W, -W + 3.2, Z + 3.2), CedarMid, 120., 120., true);
        B.Sec[SecWood].Box(BasePos + FVector(-W, W - 3.2, Z), BasePos + FVector(W, W, Z + 3.2), CedarMid, 120., 120., true);
        B.Sec[SecWood].Box(BasePos + FVector(-W, -W, Z), BasePos + FVector(-W + 3.2, W, Z + 3.2), CedarMid, 120., 120., true);
        B.Sec[SecWood].Box(BasePos + FVector(W - 3.2, -W, Z), BasePos + FVector(W, W, Z + 3.2), CedarMid, 120., 120., true);
    }
    // Glowing warm washi inner shade (all 4 sides facing outward)
    const double SW = W - 4.0;
    const FVector SC = BasePos + FVector(0, 0, (20.0 + H - 10.0) * 0.5);
    const double SH = (H - 30.0) * 0.5;
    B.Sec[SecGlow].Quad(SC + FVector(SW, 0, 0), FVector(0, -SW, 0), FVector(0, 0, SH), 0, 0, 1, 2, LanternCoreLow, LanternCoreHigh);
    B.Sec[SecGlow].Quad(SC + FVector(-SW, 0, 0), FVector(0, SW, 0), FVector(0, 0, SH), 0, 0, 1, 2, LanternCoreLow, LanternCoreHigh);
    B.Sec[SecGlow].Quad(SC + FVector(0, SW, 0), FVector(SW, 0, 0), FVector(0, 0, SH), 0, 0, 1, 2, LanternCoreLow, LanternCoreHigh);
    B.Sec[SecGlow].Quad(SC + FVector(0, -SW, 0), FVector(-SW, 0, 0), FVector(0, 0, SH), 0, 0, 1, 2, LanternCoreLow, LanternCoreHigh);
    // Overhanging pitched wooden lantern roof cap + brass finial
    B.Sec[SecWood].Box(BasePos + FVector(-W - 7, -W - 7, H - 6), BasePos + FVector(W + 7, W + 7, H), CedarDark, 120., 120.);
    B.Sec[SecWood].Box(BasePos + FVector(-W + 4, -W + 4, H), BasePos + FVector(W - 4, W - 4, H + 5), CedarMid, 120., 120.);
    B.Sec[SecMetal].Cylinder(BasePos + FVector(0, 0, H + 5), BasePos + FVector(0, 0, H + 11), 3.0, 1.2, 8, BrassGold, BrassGold);
}

// Hanging ceiling box lantern (Chōchin / Hanging Andon)
void AddHangingLantern(FDojoBuilder& B, const FVector& BottomCenter, double CeilingZ) {
    const double W = 23.0;
    const double H = 56.0;
    // Forged iron suspension rod up to ceiling beam
    B.Sec[SecMetal].Cylinder(BottomCenter + FVector(0, 0, H + 4), FVector(BottomCenter.X, BottomCenter.Y, CeilingZ),
                             1.4, 1.4, 8, IronDark, IronDark, false);
    // Bottom & top dark cedar frames with brass corner accents
    B.Sec[SecWood].Box(BottomCenter + FVector(-W - 3, -W - 3, 0), BottomCenter + FVector(W + 3, W + 3, 5), CedarDark, 100., 100.);
    B.Sec[SecWood].Box(BottomCenter + FVector(-W - 4, -W - 4, H - 4), BottomCenter + FVector(W + 4, W + 4, H + 2), CedarDark, 100., 100.);
    B.Sec[SecMetal].Box(BottomCenter + FVector(-W + 8, -W + 8, H + 2), BottomCenter + FVector(W - 8, W - 8, H + 5), BrassGold);
    for (double SX : {-1.0, 1.0}) for (double SY : {-1.0, 1.0}) {
        const FVector P = BottomCenter + FVector(SX * (W - 1.5), SY * (W - 1.5), 0);
        B.Sec[SecWood].Box(P + FVector(-2.0, -2.0, 5), P + FVector(2.0, 2.0, H - 4), CedarDark, 100., 100.);
    }
    // Mid lattice band
    const double ZM = H * 0.5;
    B.Sec[SecWood].Box(BottomCenter + FVector(-W, -W, ZM - 1.2), BottomCenter + FVector(W, -W + 2.4, ZM + 1.2), CedarMid, 100., 100., true);
    B.Sec[SecWood].Box(BottomCenter + FVector(-W, W - 2.4, ZM - 1.2), BottomCenter + FVector(W, W, ZM + 1.2), CedarMid, 100., 100., true);
    B.Sec[SecWood].Box(BottomCenter + FVector(-W, -W, ZM - 1.2), BottomCenter + FVector(-W + 2.4, W, ZM + 1.2), CedarMid, 100., 100., true);
    B.Sec[SecWood].Box(BottomCenter + FVector(W - 2.4, -W, ZM - 1.2), BottomCenter + FVector(W, W, ZM + 1.2), CedarMid, 100., 100., true);
    // Warm glowing washi shade
    const double SW = W - 2.8;
    const FVector SC = BottomCenter + FVector(0, 0, H * 0.5);
    const double SH = (H - 10.0) * 0.5;
    B.Sec[SecGlow].Quad(SC + FVector(SW, 0, 0), FVector(0, -SW, 0), FVector(0, 0, SH), 0, 0, 1, 1, LanternCoreLow, LanternCoreHigh);
    B.Sec[SecGlow].Quad(SC + FVector(-SW, 0, 0), FVector(0, SW, 0), FVector(0, 0, SH), 0, 0, 1, 1, LanternCoreLow, LanternCoreHigh);
    B.Sec[SecGlow].Quad(SC + FVector(0, SW, 0), FVector(SW, 0, 0), FVector(0, 0, SH), 0, 0, 1, 1, LanternCoreLow, LanternCoreHigh);
    B.Sec[SecGlow].Quad(SC + FVector(0, -SW, 0), FVector(-SW, 0, 0), FVector(0, 0, SH), 0, 0, 1, 1, LanternCoreLow, LanternCoreHigh);
    // Bottom warm glow panel so looking up shows warm light
    B.Sec[SecGlow].Quad(BottomCenter + FVector(0, 0, 4.8), FVector(SW, 0, 0), FVector(0, SW, 0), 0, 0, 1, 1, LanternCoreHigh);
}

// Traditional wooden weapon rack (Bo staves & Bokken stand)
void AddWeaponRack(FDojoBuilder& B, const FVector& BasePos, double YawDeg) {
    const double Rad = FMath::DegreesToRadians(YawDeg);
    const FVector Fwd(FMath::Cos(Rad), FMath::Sin(Rad), 0);
    const FVector Right(-Fwd.Y, Fwd.X, 0);
    const FVector Up = FVector::UpVector;
    // Two upright stands spaced 120 cm apart
    for (double Side : {-58.0, 58.0}) {
        const FVector P = BasePos + Right * Side;
        // Foot sled
        B.Sec[SecWood].OrientedBox(P + Up * 3.5, Fwd * 22.0, Right * 4.5, Up * 3.5, CedarDark, 120., 120.);
        // Upright post
        B.Sec[SecWood].OrientedBox(P + Up * 64.0, Fwd * 4.0, Right * 3.8, Up * 60.0, CedarDark, 120., 120.);
        // Pegs for staves
        for (int32 K = 0; K < 4; ++K) {
            const double Z = 36.0 + K * 24.0;
            B.Sec[SecWood].OrientedBox(P + Fwd * 6.5 + Up * Z, Fwd * 5.0, Right * 2.5, Up * 2.2, CedarMid, 100., 100.);
        }
    }
    // Lower cross-stretcher bar
    B.Sec[SecWood].OrientedBox(BasePos + Up * 16.0, Fwd * 3.0, Right * 62.0, Up * 4.5, CedarDark, 140., 140., true);
    // 4 horizontal wooden training staves (Bo & Bokken) resting on the pegs
    for (int32 K = 0; K < 4; ++K) {
        const double Z = 40.5 + K * 24.0;
        const double HalfLen = (K < 2) ? 94.0 : 72.0;
        const FColor WoodTone = (K % 2 == 0) ? CedarWarm : FColor(186, 154, 114, 110);
        B.Sec[SecWood].Cylinder(BasePos + Fwd * 7.5 - Right * HalfLen + Up * Z,
                                BasePos + Fwd * 7.5 + Right * HalfLen + Up * Z,
                                1.7, 1.7, 8, WoodTone, WoodTone);
        // Brass tsuba/wrap accent on upper bokken
        if (K >= 2) {
            B.Sec[SecMetal].Cylinder(BasePos + Fwd * 7.5 - Right * 42.0 + Up * Z,
                                     BasePos + Fwd * 7.5 - Right * 38.0 + Up * Z,
                                     3.0, 3.0, 8, BrassGold, BrassGold);
        }
    }
}

// Ceremonial O-Daiko (Japanese Taiko Drum on X-stand)
void AddTaikoDrum(FDojoBuilder& B, const FVector& BasePos, double YawDeg) {
    const double Rad = FMath::DegreesToRadians(YawDeg);
    const FVector Fwd(FMath::Cos(Rad), FMath::Sin(Rad), 0); // Drum face direction
    const FVector Right(-Fwd.Y, Fwd.X, 0);
    const FVector Up = FVector::UpVector;
    // Wooden stand base & crossed legs
    B.Sec[SecWood].OrientedBox(BasePos + Up * 4.0, Fwd * 42.0, Right * 48.0, Up * 4.0, CedarDark, 120., 120.);
    for (double SX : {-34.0, 34.0}) {
        const FVector LegA = (Right * 0.55 + Up * 0.83).GetSafeNormal();
        const FVector LegB = (-Right * 0.55 + Up * 0.83).GetSafeNormal();
        const FVector PerpA = FVector::CrossProduct(Fwd, LegA).GetSafeNormal();
        const FVector PerpB = FVector::CrossProduct(Fwd, LegB).GetSafeNormal();
        B.Sec[SecWood].OrientedBox(BasePos + Fwd * SX + Up * 42.0, Fwd * 4.5, PerpA * 4.5, LegA * 48.0, CedarDark, 100., 100.);
        B.Sec[SecWood].OrientedBox(BasePos + Fwd * SX + Up * 42.0, Fwd * 4.5, PerpB * 4.5, LegB * 48.0, CedarDark, 100., 100.);
    }
    // Bulging lacquered drum barrel (3 segments along Fwd)
    const FVector DrumCenter = BasePos + Up * 76.0;
    const FColor Lacquer(132, 42, 30, 74); // Deep crimson-mahogany lacquer
    const int32 Sides = 20;
    B.Sec[SecWood].Cylinder(DrumCenter - Fwd * 44.0, DrumCenter - Fwd * 22.0, 36.0, 44.0, Sides, Lacquer, Lacquer, false);
    B.Sec[SecWood].Cylinder(DrumCenter - Fwd * 22.0, DrumCenter + Fwd * 22.0, 44.0, 44.0, Sides, Lacquer, Lacquer, false);
    B.Sec[SecWood].Cylinder(DrumCenter + Fwd * 22.0, DrumCenter + Fwd * 44.0, 44.0, 36.0, Sides, Lacquer, Lacquer, false);
    // Brass stud bands near both drumheads
    B.Sec[SecMetal].Cylinder(DrumCenter - Fwd * 41.0, DrumCenter - Fwd * 37.0, 37.8, 39.2, Sides, BrassGold, BrassGold, false);
    B.Sec[SecMetal].Cylinder(DrumCenter + Fwd * 37.0, DrumCenter + Fwd * 41.0, 39.2, 37.8, Sides, BrassGold, BrassGold, false);
    // Stretched parchment drumheads (SecArt, U=0.504..0.746, V=0.754..0.996)
    auto AddHead = [&](const FVector& Center, const FVector& Normal) {
        const FVector U = Right;
        const FVector V = Up;
        const int32 Base = B.Sec[SecArt].Points.Num();
        const double UC = 0.625, VC = 0.875, UR = 0.120;
        const FColor DrumTint(242, 236, 224, 168);
        B.Sec[SecArt].Points.Add(Center); B.Sec[SecArt].Normals.Add(Normal);
        B.Sec[SecArt].UV.Emplace(UC, VC); B.Sec[SecArt].Colors.Add(DrumTint);
        B.Sec[SecArt].Tangents.Emplace(U, false);
        for (int32 S = 0; S <= Sides; ++S) {
            const double A = UE_DOUBLE_TWO_PI * S / Sides;
            const double CA = FMath::Cos(A), SA = FMath::Sin(A);
            B.Sec[SecArt].Points.Add(Center + (U * CA + V * SA) * 35.8);
            B.Sec[SecArt].Normals.Add(Normal);
            B.Sec[SecArt].UV.Emplace(UC + UR * CA, VC - UR * SA);
            B.Sec[SecArt].Colors.Add(DrumTint);
            B.Sec[SecArt].Tangents.Emplace(U, false);
            if (S > 0) {
                if (FVector::DotProduct(Normal, Fwd) > 0)
                    B.Sec[SecArt].Faces.Append({Base, Base + S, Base + S + 1});
                else
                    B.Sec[SecArt].Faces.Append({Base, Base + S + 1, Base + S});
            }
        }
    };
    AddHead(DrumCenter + Fwd * 44.2, Fwd);
    AddHead(DrumCenter - Fwd * 44.2, -Fwd);
    // Wooden bachi drumsticks resting cleanly atop the drum barrel
    const FColor BachiWood(212, 182, 136, 118);
    B.Sec[SecWood].Cylinder(DrumCenter + Up * 45.2 - Right * 24.0 - Fwd * 10.0,
                            DrumCenter + Up * 45.2 + Right * 22.0 + Fwd * 14.0, 1.8, 1.5, 8, BachiWood, BachiWood);
    B.Sec[SecWood].Cylinder(DrumCenter + Up * 45.2 - Right * 20.0 + Fwd * 14.0,
                            DrumCenter + Up * 45.2 + Right * 24.0 - Fwd * 10.0, 1.8, 1.5, 8, BachiWood, BachiWood);
}

// Carved stone garden lantern (Tōrō) for exterior courtyard
void AddStoneLantern(FDojoBuilder& B, const FVector& BasePos) {
    // Stepped granite base + pillar
    B.Sec[SecArt].Cylinder(BasePos, BasePos + FVector(0, 0, 18), 38, 30, 8, StonePlinth, StonePlinth, true, 0.76, 0.76, 0.99, 0.99);
    B.Sec[SecArt].Cylinder(BasePos + FVector(0, 0, 18), BasePos + FVector(0, 0, 96), 14, 12, 8, StonePlinth, StonePlinth, true, 0.76, 0.76, 0.99, 0.99);
    B.Sec[SecArt].Cylinder(BasePos + FVector(0, 0, 96), BasePos + FVector(0, 0, 112), 24, 30, 6, StonePlinth, StonePlinth, true, 0.76, 0.76, 0.99, 0.99);
    // Warm glowing firebox core
    B.Sec[SecGlow].Cylinder(BasePos + FVector(0, 0, 112), BasePos + FVector(0, 0, 146), 17, 17, 6, LanternCoreLow, LanternCoreHigh, false);
    // Stone corner mullions around firebox
    for (int32 K = 0; K < 6; ++K) {
        const double A = UE_DOUBLE_TWO_PI * K / 6.0;
        const FVector P = BasePos + FVector(FMath::Cos(A) * 20.0, FMath::Sin(A) * 20.0, 112);
        B.Sec[SecArt].Cylinder(P, P + FVector(0, 0, 34), 2.8, 2.8, 4, StonePlinth, StonePlinth, false, 0.76, 0.76, 0.99, 0.99);
    }
    // Broad pyramidal stone roof cap + lotus bud finial
    B.Sec[SecArt].Cylinder(BasePos + FVector(0, 0, 146), BasePos + FVector(0, 0, 176), 46, 10, 6, StonePlinth, StonePlinth, true, 0.76, 0.76, 0.99, 0.99);
    B.Sec[SecArt].Cylinder(BasePos + FVector(0, 0, 176), BasePos + FVector(0, 0, 192), 8, 2, 6, StonePlinth, StonePlinth, true, 0.76, 0.76, 0.99, 0.99);
}

// Stylized moonlit bamboo clump with garden boulders & mossy mound for courtyard views
void AddBambooGrove(FDojoBuilder& B, const FVector& Center, int32 Stalks, uint32 Seed) {
    FRandomStream Rng(Seed);
    // Low mossy garden earth mound & dark zen boulders anchoring the bamboo stalks
    const FColor MossDark(34, 48, 38, 228);
    const FColor BoulderDark(58, 64, 70, 220);
    B.Sec[SecArt].Cylinder(Center + FVector(0, 0, -12), Center + FVector(0, 0, 16), 215.0, 145.0, 12, MossDark, MossDark, true, 0.76, 0.76, 0.99, 0.99);
    for (int32 R = 0; R < 3; ++R) {
        const double RA = Rng.FRandRange(0.f, UE_DOUBLE_TWO_PI);
        const double RD = Rng.FRandRange(40.f, 140.f);
        const double RW = Rng.FRandRange(28.f, 52.f);
        const double RH = Rng.FRandRange(24.f, 44.f);
        const FVector RP = Center + FVector(FMath::Cos(RA) * RD, FMath::Sin(RA) * RD, -4.0);
        B.Sec[SecArt].Cylinder(RP, RP + FVector(0, 0, RH), RW, RW * 0.55, 7, BoulderDark, BoulderDark, true, 0.76, 0.76, 0.99, 0.99);
    }
    for (int32 I = 0; I < Stalks; ++I) {
        const double Angle = Rng.FRandRange(0.f, UE_DOUBLE_TWO_PI);
        const double Dist = Rng.FRandRange(12.f, 175.f);
        const double H = Rng.FRandRange(330.f, 540.f);
        const double LeanX = Rng.FRandRange(-32.f, 32.f);
        const double LeanY = Rng.FRandRange(-32.f, 32.f);
        const double Rad = Rng.FRandRange(3.2f, 5.2f);
        const FVector P0 = Center + FVector(FMath::Cos(Angle) * Dist, FMath::Sin(Angle) * Dist, 4.0);
        const FVector P1 = P0 + FVector(LeanX * 0.45, LeanY * 0.45, H * 0.55);
        const FVector P2 = P0 + FVector(LeanX, LeanY, H);
        const FColor StalkLow(40, 58, 42, 168);
        const FColor StalkHi(66, 90, 62, 148);
        B.Sec[SecArt].Cylinder(P0, P1, Rad, Rad * 0.85, 6, StalkLow, StalkHi, false, 0.76, 0.76, 0.99, 0.99);
        B.Sec[SecArt].Cylinder(P1, P2, Rad * 0.85, Rad * 0.50, 6, StalkHi, StalkLow, false, 0.76, 0.76, 0.99, 0.99);
        // Subtle bamboo node rings along lower & mid culm
        for (int32 N = 1; N <= 4; ++N) {
            const double T = N * 0.19;
            const FVector NP = FMath::Lerp(P0, P1, FMath::Min(1.0, T * 1.8));
            B.Sec[SecArt].Cylinder(NP - FVector(0, 0, 1.2), NP + FVector(0, 0, 1.2), Rad * 1.16, Rad * 1.16, 6, StalkHi, StalkHi, false, 0.76, 0.76, 0.99, 0.99);
        }
        // Graceful slender drooping bamboo leaf sprays (narrow tapered blades instead of blocky cards!)
        for (int32 L = 0; L < 6; ++L) {
            const double T = 0.25 + 0.13 * L;
            const FVector LeafC = FMath::Lerp(P1, P2, T);
            const double LA = Rng.FRandRange(0.f, UE_DOUBLE_TWO_PI);
            const FVector LDir(FMath::Cos(LA), FMath::Sin(LA), 0);
            const FVector LRight(-LDir.Y, LDir.X, 0);
            const double Len = Rng.FRandRange(28.f, 48.f);
            const double Wid = Rng.FRandRange(3.5f, 6.2f);
            const FVector Slope = (LDir * 0.88 - FVector::UpVector * 0.44).GetSafeNormal();
            const FVector Mid = LeafC + Slope * (Len * 0.45);
            const FVector Tip = LeafC + Slope * Len - FVector::UpVector * 5.0;
            // Tapered diamond-blade leaf (double-sided)
            B.Sec[SecArt].Quad(LeafC, Mid + LRight * Wid, Tip, Mid - LRight * Wid,
                               {0.76, 0.76}, {0.99, 0.76}, {0.99, 0.99}, {0.76, 0.99},
                               BambooLeaf, BambooLeaf, BambooLeaf, BambooLeaf);
            B.Sec[SecArt].Quad(LeafC, Mid - LRight * Wid, Tip, Mid + LRight * Wid,
                               {0.76, 0.76}, {0.99, 0.76}, {0.99, 0.99}, {0.76, 0.99},
                               BambooLeaf, BambooLeaf, BambooLeaf, BambooLeaf);
        }
    }
}

} // namespace

void BuildDojo(UProceduralMeshComponent& Mesh) {
    FDojoBuilder B;

    // =========================================================================
    // 1. TATAMI-TO-HARDWOOD FLUSH TRIM (r = 285 cm) & OUTER RING CURB (r = 494 cm)
    // =========================================================================
    constexpr double TatamiEdge = fl::tatamiRadius * 100.0;  // 285 cm (matches simulation tatamiRadius!)
    constexpr double RingIn = fl::ringRadius * 100.0 + 39.0; // 494 cm (exact outer combat boundary)
    constexpr double CurbIn = RingIn + 2.0;                  // 496 cm
    constexpr double CurbTopIn = RingIn + 10.0;              // 504 cm
    constexpr double CurbTopOut = RingIn + 30.0;             // 524 cm
    constexpr double CurbOut = RingIn + 40.0;                // 534 cm
    constexpr double FoundationZ = -4.0;
    constexpr double FloorZ = 0.52;                          // Flush with tatami (0.38 cm) so fighters step smoothly onto hardwood!
    constexpr double CurbH = 8.0;
    constexpr int32 RingSegs = 48;

    for (int32 S = 0; S < RingSegs; ++S) {
        const double A0 = UE_DOUBLE_TWO_PI * S / RingSegs;
        const double A1 = UE_DOUBLE_TWO_PI * (S + 1) / RingSegs;
        const FVector D0(FMath::Cos(A0), FMath::Sin(A0), 0);
        const FVector D1(FMath::Cos(A1), FMath::Sin(A1), 0);
        const double U0 = double(S) * 0.35;
        const double U1 = double(S + 1) * 0.35;
        auto RingStrip = [&](FDojoMeshData& Target, double RA, double ZA, double RB, double ZB, FColor C0, FColor C1) {
            // Upward/inward normal: E1 = (D1-D0)*RA (CCW), E2 = D0*(RB-RA) (outward) -> Cross(E2, E1) = +Z!
            Target.Quad(D0 * RA + FVector(0, 0, ZA), D1 * RA + FVector(0, 0, ZA),
                        D1 * RB + FVector(0, 0, ZB), D0 * RB + FVector(0, 0, ZB),
                        {U0, 0.0}, {U1, 0.0}, {U1, 0.25}, {U0, 0.25}, C0, C0, C1, C1);
        };
        const FColor CurbDark(62, 46, 36, 118);
        // Flush low-profile dark cedar & brushed brass transition trim separating padded tatami from 2x-impact hardwood
        RingStrip(B.Sec[SecWood], TatamiEdge + 1.0, 0.36, TatamiEdge + 5.0, 0.88, CurbDark, CurbWood);
        RingStrip(B.Sec[SecMetal], TatamiEdge + 5.0, 0.90, TatamiEdge + 8.5, 0.90, BrassGold, BrassGold);
        RingStrip(B.Sec[SecWood], TatamiEdge + 8.5, 0.88, TatamiEdge + 14.0, FloorZ, CurbWood, CurbDark);
        // Outer arena perimeter curb marking the ringRadius edge (494 cm)
        RingStrip(B.Sec[SecWood], CurbIn, FloorZ, CurbTopIn, CurbH, CurbDark, CurbWood);
        RingStrip(B.Sec[SecWood], CurbTopIn, CurbH, CurbTopOut, CurbH, CurbWood, CurbWood);
        RingStrip(B.Sec[SecMetal], CurbTopIn + 7.5, CurbH + 0.35, CurbTopIn + 12.0, CurbH + 0.35, BrassGold, BrassGold);
        RingStrip(B.Sec[SecWood], CurbTopOut, CurbH, CurbOut, FloorZ, CurbWood, CurbDark);
    }

    // =========================================================================
    // 2. POLISHED HINOKI HARDWOOD DOJO FLOOR (TatamiEdge -> Engawa Inner Edge)
    // =========================================================================
    // Grand Hall Interior: X in [-1180, +1180], Y in [-1320, +1320]
    // Main Floor: X in [-860, +860], Y in [-980, +980], Z = FloorZ (0.52 cm)
    // Fighters can step directly off the 2.85 m tatami mat onto the gleaming hardwood zone (2.85 m .. 4.55 m)!
    constexpr double HallX = 1180.0;
    constexpr double HallY = 1320.0;
    constexpr double FloorX = 860.0;
    constexpr double FloorY = 980.0;
    constexpr double EngawaZ = 24.0;
    constexpr double WallTopZ = 490.0;

    // Build radial-to-rectangular seamless hardwood plank floor starting right at TatamiEdge + 12 cm (297 cm)
    // out to (±FloorX, ±FloorY) so the inner tatami circle stays crisp and the entire outer arena is real planked hardwood!
    auto RectBoundaryAtAngle = [&](double Angle) -> FVector2D {
        const double CX = FMath::Cos(Angle), SY = FMath::Sin(Angle);
        const double TX = (FMath::Abs(CX) > 1e-6) ? (FloorX / FMath::Abs(CX)) : 1e9;
        const double TY = (FMath::Abs(SY) > 1e-6) ? (FloorY / FMath::Abs(SY)) : 1e9;
        const double T = FMath::Min(TX, TY);
        return FVector2D(CX * T, SY * T);
    };
    TArray<double> FloorAngles;
    FloorAngles.Reserve(RingSegs + 4);
    for (int32 S = 0; S < RingSegs; ++S) FloorAngles.Add(UE_DOUBLE_TWO_PI * S / RingSegs);
    for (double SX : {-1.0, 1.0}) for (double SY : {-1.0, 1.0}) {
        double A = FMath::Atan2(SY * FloorY, SX * FloorX);
        if (A < 0) A += UE_DOUBLE_TWO_PI;
        FloorAngles.Add(A);
    }
    FloorAngles.Sort();
    TArray<double> CleanAngles;
    for (double A : FloorAngles) {
        if (CleanAngles.IsEmpty() || A - CleanAngles.Last() > 1e-4) CleanAngles.Add(A);
    }
    const int32 NA = CleanAngles.Num();
    for (int32 I = 0; I < NA; ++I) {
        const double A0 = CleanAngles[I];
        const double A1 = CleanAngles[(I + 1) % NA];
        const FVector PIn0(FMath::Cos(A0) * (TatamiEdge + 10.0), FMath::Sin(A0) * (TatamiEdge + 10.0), FloorZ);
        const FVector PIn1(FMath::Cos(A1) * (TatamiEdge + 10.0), FMath::Sin(A1) * (TatamiEdge + 10.0), FloorZ);
        const FVector2D Out0 = RectBoundaryAtAngle(A0);
        const FVector2D Out1 = RectBoundaryAtAngle(A1);
        const FVector POut0(Out0.X, Out0.Y, FloorZ);
        const FVector POut1(Out1.X, Out1.Y, FloorZ);
        // World-space plank UVs (1 UV unit = 200 cm across planks, 260 cm along planks -> zero stretching!)
        auto PlankUV = [](const FVector& P) { return FVector2D(P.X / 200.0, P.Y / 260.0); };
        const FColor CIn = FloorWood;
        const FColor COut(uint8(FloorWood.R * 0.78f), uint8(FloorWood.G * 0.78f), uint8(FloorWood.B * 0.80f), 128);
        B.Sec[SecWood].Quad(PIn0, PIn1, POut1, POut0,
                            PlankUV(PIn0), PlankUV(PIn1), PlankUV(POut1), PlankUV(POut0),
                            CIn, CIn, COut, COut);
    }

    // =========================================================================
    // 3. RAISED WOODEN ENGAWA (PERIMETER GALLERY + STEPPED RISERS)
    // =========================================================================
    // Two architectural timber steps rising from FloorZ (1.6) -> 12.8 -> EngawaZ (24.0)
    // Step 1 rim: (±FloorX, ±FloorY) to (±(FloorX+32), ±(FloorY+32)) at Z=12.8
    // Main Engawa deck: (±(FloorX+32), ±(FloorY+32)) to (±(HallX+18), ±(HallY+18)) at Z=24.0
    auto AddPerimeterRing = [&](double InX, double InY, double OutX, double OutY, double ZLow, double ZHigh, FColor Col) {
        // 4 solid mitered box strips forming a closed rectangular perimeter platform
        // +X strip (full Y)
        B.Sec[SecWood].Box(FVector(InX, -OutY, ZLow), FVector(OutX, OutY, ZHigh), Col, 180., 240., false, true);
        // -X strip (full Y)
        B.Sec[SecWood].Box(FVector(-OutX, -OutY, ZLow), FVector(-InX, OutY, ZHigh), Col, 180., 240., false, true);
        // +Y strip (between -InX and +InX)
        B.Sec[SecWood].Box(FVector(-InX, InY, ZLow), FVector(InX, OutY, ZHigh), Col, 180., 240., true, true);
        // -Y strip (between -InX and +InX)
        B.Sec[SecWood].Box(FVector(-InX, -OutY, ZLow), FVector(InX, -InY, ZHigh), Col, 180., 240., true, true);
    };
    AddPerimeterRing(FloorX, FloorY, FloorX + 34.0, FloorY + 34.0, FoundationZ, 12.8, CedarMid);
    AddPerimeterRing(FloorX + 34.0, FloorY + 34.0, HallX + 30.0, HallY + 30.0, FoundationZ, EngawaZ, EngawaWood);
    // Subtle dark timber nosing accent on top step edge
    AddPerimeterRing(FloorX + 32.0, FloorY + 32.0, FloorX + 42.0, FloorY + 42.0, EngawaZ - 1.5, EngawaZ + 0.8, CedarDark);

    // Exterior timber veranda extending outside the side open garden bays (Y = ±1320..±1520, X = -520..+520)
    for (double SY : {-1.0, 1.0}) {
        const double Y0 = SY > 0 ? HallY : -(HallY + 210.0);
        const double Y1 = SY > 0 ? (HallY + 210.0) : -HallY;
        B.Sec[SecWood].Box(FVector(-520.0, Y0, 4.0), FVector(520.0, Y1, EngawaZ), EngawaWood, 180., 240., true);
        // Stone veranda foundation strip beneath exterior deck
        B.Sec[SecArt].BoxUV(FVector(-525.0, Y0 + (SY > 0 ? 18.0 : 0.0), -80.0),
                            FVector(525.0, Y1 - (SY > 0 ? 0.0 : 18.0), 4.0), 0.76, 0.76, 0.99, 0.99, StonePlinth);
    }

    // =========================================================================
    // 4. STRUCTURAL TIMBER POSTS (HASHIRA) & HORIZONTAL RAILS (NAGESHI)
    // =========================================================================
    constexpr double PillarHalf = 14.0; // 28 x 28 cm heavy dark cedar columns
    constexpr double WainTopZ = 138.0;
    constexpr double LintelZ = 376.0;
    const double YPosts[] = {-1320.0, -990.0, -660.0, -495.0, 495.0, 660.0, 990.0, 1320.0};
    const double XPosts[] = {-1180.0, -790.0, -395.0, 0.0, 395.0, 790.0, 1180.0};

    auto AddPillar = [&](double PX, double PY, double Z0 = EngawaZ, double Z1 = WallTopZ + 12.0) {
        // Carved stone plinth base (soseki)
        B.Sec[SecArt].BoxUV(FVector(PX - 19, PY - 19, Z0), FVector(PX + 19, PY + 19, Z0 + 12), 0.76, 0.76, 0.99, 0.99, StonePlinth);
        // Heavy dark cedar column
        B.Sec[SecWood].Box(FVector(PX - PillarHalf, PY - PillarHalf, Z0 + 12),
                           FVector(PX + PillarHalf, PY + PillarHalf, Z1), CedarDark, 140., 220.);
        // Brass decorative nail covers (kugikakushi) at wainscot & lintel joints facing inward
        for (double Z : {WainTopZ + 6.0, LintelZ + 7.0}) {
            const FVector Off(PX > 600 ? -PillarHalf - 1.5 : (PX < -600 ? PillarHalf + 1.5 : 0.0),
                              PY > 600 ? -PillarHalf - 1.5 : (PY < -600 ? PillarHalf + 1.5 : 0.0), Z);
            B.Sec[SecMetal].Box(FVector(PX, PY, 0) + Off - FVector(3.2, 3.2, 3.2),
                                FVector(PX, PY, 0) + Off + FVector(3.2, 3.2, 3.2), BrassGold);
        }
    };

    // Back (+X) and Front (-X) wall pillars
    for (double PY : YPosts) {
        AddPillar(HallX, PY);
        AddPillar(-HallX, PY);
    }
    // Side (-Y and +Y) wall pillars (skip corners already added)
    for (double PX : XPosts) {
        if (FMath::Abs(PX) > HallX - 50.0) continue;
        AddPillar(PX, -HallY);
        AddPillar(PX, HallY);
    }

    // Continuous horizontal perimeter rails (baseboard, wainscot rail, lintel kamoi, top plate keta)
    auto AddWallRails = [&](double X0, double X1, double Y0, double Y1) {
        B.Sec[SecWood].Box(FVector(X0, Y0, EngawaZ), FVector(X1, Y1, EngawaZ + 14.0), CedarDark, 180., 180., true);
        B.Sec[SecWood].Box(FVector(X0, Y0, WainTopZ), FVector(X1, Y1, WainTopZ + 12.0), CedarMid, 180., 180., true);
        B.Sec[SecWood].Box(FVector(X0, Y0, LintelZ), FVector(X1, Y1, LintelZ + 14.0), CedarDark, 180., 180., true);
        B.Sec[SecWood].Box(FVector(X0, Y0, WallTopZ - 14.0), FVector(X1, Y1, WallTopZ + 12.0), CedarDark, 180., 180., true);
    };
    AddWallRails(HallX - 18.0, HallX + 18.0, -HallY, HallY);
    AddWallRails(-HallX - 18.0, -HallX + 18.0, -HallY, HallY);
    // Side wall rails (split around open center courtyard bays X in [-380, +380] for lower wainscot!)
    for (double SY : {-1.0, 1.0}) {
        const double Y0 = SY * HallY - 18.0, Y1 = SY * HallY + 18.0;
        // Upper lintel & wall plate run continuously across entire side wall
        B.Sec[SecWood].Box(FVector(-HallX, Y0, LintelZ), FVector(HallX, Y1, LintelZ + 14.0), CedarDark, 180., 180., true);
        B.Sec[SecWood].Box(FVector(-HallX, Y0, WallTopZ - 14.0), FVector(HallX, Y1, WallTopZ + 12.0), CedarDark, 180., 180., true);
        // Lower wainscot rails only on closed outer bays
        B.Sec[SecWood].Box(FVector(-HallX, Y0, EngawaZ), FVector(-395.0, Y1, EngawaZ + 14.0), CedarDark, 180., 180., true);
        B.Sec[SecWood].Box(FVector(-HallX, Y0, WainTopZ), FVector(-395.0, Y1, WainTopZ + 12.0), CedarMid, 180., 180., true);
        B.Sec[SecWood].Box(FVector(395.0, Y0, EngawaZ), FVector(HallX, Y1, EngawaZ + 14.0), CedarDark, 180., 180., true);
        B.Sec[SecWood].Box(FVector(395.0, Y0, WainTopZ), FVector(HallX, Y1, WainTopZ + 12.0), CedarMid, 180., 180., true);
    }

    // Helper for wainscoting panel (Art section U=0.002..0.248, V=0.502..0.748)
    auto AddWainscot = [&](const FVector& Center, const FVector& Right, const FVector& Up, double HalfW, double HalfH) {
        const FColor Low(185, 195, 208, 212);
        const FColor High(238, 242, 248, 206);
        B.Sec[SecArt].Quad(Center, Right * HalfW, Up * HalfH, 0.004, 0.504, 0.246, 0.746, Low, High);
    };

    // =========================================================================
    // 5. HERO BACK WALL (+X = +HallX): THE GRAND KAMIZA (HONOR ALCOVE)
    // =========================================================================
    // Center Tokonoma Honor Alcove (Y in [-495, +495])
    // Raised lacquered Tokonoma dais platform
    B.Sec[SecWood].Box(FVector(HallX - 92.0, -490.0, EngawaZ), FVector(HallX + 12.0, 490.0, EngawaZ + 22.0), CedarDark, 180., 220., true);
    B.Sec[SecWood].Box(FVector(HallX - 96.0, -494.0, EngawaZ + 20.0), FVector(HallX + 12.0, 494.0, EngawaZ + 25.0), CedarMid, 180., 220., true);
    // Lower dark indigo-slate slatted wainscot behind Tokonoma dais
    for (int32 W = 0; W < 3; ++W) {
        const double Y0 = FMath::Lerp(-481.0, 481.0, double(W) / 3.0);
        const double Y1 = FMath::Lerp(-481.0, 481.0, double(W + 1) / 3.0);
        AddWainscot(FVector(HallX - 4.0, (Y0 + Y1) * 0.5, (EngawaZ + 25.0 + WainTopZ) * 0.5),
                    FVector(0, 1, 0), FVector(0, 0, 1), (Y1 - Y0) * 0.5, (WainTopZ - (EngawaZ + 25.0)) * 0.5);
    }
    // Recessed Kyoto plaster surround behind Tokonoma art (Z = 150..376, Y = -485..+485)
    B.Sec[SecArt].Quad(FVector(HallX + 6.0, 0.0, (WainTopZ + 12.0 + LintelZ) * 0.5),
                       FVector(0, 485.0, 0), FVector(0, 0, (LintelZ - (WainTopZ + 12.0)) * 0.5),
                       0.758, 0.758, 0.992, 0.992, FColor(178, 174, 166, 226), FColor(218, 214, 206, 222));

    // MASTER SUMI-E MOUNTAIN & RISING SUN MURAL (Y in [-336, +336], Z in [156, 366] -> 672 x 210 cm, aspect 3.20!)
    // Perfectly flat single quad with crisp timber frame — ZERO vertex-shading seams!
    const double MuralHalfW = 336.0;
    const double MuralZ0 = 156.0, MuralZ1 = 366.0;
    const double MuralZC = (MuralZ0 + MuralZ1) * 0.5;
    const double MuralHalfH = (MuralZ1 - MuralZ0) * 0.5;
    B.Sec[SecArt].Quad(FVector(HallX + 1.0, 0.0, MuralZC),
                       FVector(0, MuralHalfW, 0), FVector(0, 0, MuralHalfH),
                       0.002, 0.002, 0.998, 0.496, FColor(218, 222, 226, 216), FColor(246, 244, 238, 212));
    // Crafted dark-cedar frame & subtle brass corner plates around mural
    B.Sec[SecWood].Box(FVector(HallX - 7.0, -MuralHalfW - 9.0, MuralZ0 - 7.0), FVector(HallX + 6.0, MuralHalfW + 9.0, MuralZ0), CedarDark, 140., 140., true);
    B.Sec[SecWood].Box(FVector(HallX - 7.0, -MuralHalfW - 9.0, MuralZ1), FVector(HallX + 6.0, MuralHalfW + 9.0, MuralZ1 + 7.0), CedarDark, 140., 140., true);
    B.Sec[SecWood].Box(FVector(HallX - 7.0, -MuralHalfW - 9.0, MuralZ0), FVector(HallX + 6.0, -MuralHalfW, MuralZ1), CedarDark, 140., 140.);
    B.Sec[SecWood].Box(FVector(HallX - 7.0, MuralHalfW, MuralZ0), FVector(HallX + 6.0, MuralHalfW + 9.0, MuralZ1), CedarDark, 140., 140.);

    // TWIN HANGING CALLIGRAPHY SCROLLS (Kakejiku): '武' on left (-416), '道' on right (+416)
    auto AddScroll = [&](double CenterY, double U0, double U1) {
        const double HalfW = 54.0;
        const double Z0 = 172.0, Z1 = 354.0;
        const double ZC = (Z0 + Z1) * 0.5;
        const double X = HallX - 3.5;
        // Silk & washi scroll body
        B.Sec[SecArt].Quad(FVector(X, CenterY, ZC), FVector(0, HalfW, 0), FVector(0, 0, (Z1 - Z0) * 0.5),
                           U0, 0.504, U1, 0.746, FColor(225, 222, 216, 208), FColor(248, 245, 238, 204));
        // Ebony wooden dowel rollers top & bottom + brushed brass end-caps
        for (double Z : {Z0 - 2.0, Z1 + 2.0}) {
            B.Sec[SecWood].Cylinder(FVector(X - 1.5, CenterY - HalfW - 4.0, Z),
                                    FVector(X - 1.5, CenterY + HalfW + 4.0, Z), 2.8, 2.8, 8, CedarDark, CedarDark);
            B.Sec[SecMetal].Cylinder(FVector(X - 1.5, CenterY - HalfW - 8.0, Z),
                                     FVector(X - 1.5, CenterY - HalfW - 4.0, Z), 3.1, 3.1, 8, BrassGold, BrassGold);
            B.Sec[SecMetal].Cylinder(FVector(X - 1.5, CenterY + HalfW + 4.0, Z),
                                     FVector(X - 1.5, CenterY + HalfW + 8.0, Z), 3.1, 3.1, 8, BrassGold, BrassGold);
        }
    };
    AddScroll(-416.0, 0.502, 0.638); // '武'
    AddScroll( 416.0, 0.642, 0.778); // '道'

    // Continuous cool twilight carved ranma transom spanning cleanly above the Kamiza lintel (Z = 390..476)
    AddShojiBay(B, FVector(HallX, 0.0, 433.0), FVector(0, 1, 0), FVector(0, 0, 1), 481.0, 42.0, 12, 2, true, true);

    // Outer Back Wall Bays (Y in [-1320,-495] and [+495,+1320]): Wainscot + Warm Backlit Shoji + Cool Transoms
    const TPair<double, double> OuterBackBays[] = {
        {-1306.0, -1004.0}, {-976.0, -674.0}, {-646.0, -509.0},
        { 509.0,  646.0},   { 674.0,  976.0}, {1004.0, 1306.0}
    };
    for (const auto& Bay : OuterBackBays) {
        const double CY = (Bay.Key + Bay.Value) * 0.5;
        const double HW = (Bay.Value - Bay.Key) * 0.5;
        AddWainscot(FVector(HallX - 2.0, CY, (EngawaZ + 14.0 + WainTopZ) * 0.5),
                    FVector(0, 1, 0), FVector(0, 0, 1), HW, (WainTopZ - (EngawaZ + 14.0)) * 0.5);
        const int32 Cols = HW > 100.0 ? 4 : 2;
        AddShojiBay(B, FVector(HallX, CY, (WainTopZ + 12.0 + LintelZ) * 0.5),
                    FVector(0, 1, 0), FVector(0, 0, 1), HW, (LintelZ - (WainTopZ + 12.0)) * 0.5, Cols, 5, false, true);
        AddShojiBay(B, FVector(HallX, CY, 433.0),
                    FVector(0, 1, 0), FVector(0, 0, 1), HW, 42.0, Cols, 2, true, true);
    }

    // =========================================================================
    // 6. SIDE WALLS (Y = ±HallY): BACKLIT SHOJI + OPEN MOONLIT GARDEN PORTALS
    // =========================================================================
    for (double SY : {-1.0, 1.0}) {
        const double WY = SY * HallY;
        const FVector Right(-SY, 0, 0); // Looking from inside toward ±Y wall: Right = (-SY, 0, 0) -> Cross(Z, Right) = (0, -SY, 0) INWARD!
        const FVector Up = FVector::UpVector;
        // Closed outer bays: X in [-1166..-804], [-776..-409], [409..776], [804..1166]
        const TPair<double, double> ClosedSideBays[] = {
            {-1166.0, -804.0}, {-776.0, -409.0}, {409.0, 776.0}, {804.0, 1166.0}
        };
        for (const auto& Bay : ClosedSideBays) {
            const double CX = (Bay.Key + Bay.Value) * 0.5;
            const double HW = (Bay.Value - Bay.Key) * 0.5;
            AddWainscot(FVector(CX, WY - SY * 2.0, (EngawaZ + 14.0 + WainTopZ) * 0.5),
                        Right, Up, HW, (WainTopZ - (EngawaZ + 14.0)) * 0.5);
            AddShojiBay(B, FVector(CX, WY, (WainTopZ + 12.0 + LintelZ) * 0.5),
                        Right, Up, HW, (LintelZ - (WainTopZ + 12.0)) * 0.5, 4, 5, false, true);
            AddShojiBay(B, FVector(CX, WY, 433.0), Right, Up, HW, 42.0, 4, 2, true, true);
        }
        // Center 2 OPEN Courtyard Bays (X in [-381..+381]):
        // Upper twilight transoms above lintel stay intact
        AddShojiBay(B, FVector(-197.0, WY, 433.0), Right, Up, 184.0, 42.0, 4, 2, true, true);
        AddShojiBay(B, FVector( 197.0, WY, 433.0), Right, Up, 184.0, 42.0, 4, 2, true, true);
        // Partially slid-open shoji doors framing the garden view at X = ±310!
        for (double SX : {-1.0, 1.0}) {
            AddShojiBay(B, FVector(SX * 320.0, WY - SY * 8.0, (EngawaZ + LintelZ) * 0.5),
                        Right, Up, 62.0, (LintelZ - EngawaZ) * 0.5, 2, 7, false, true);
        }
        // Low veranda railing posts outside open courtyard bays
        for (double PX : {-395.0, 0.0, 395.0}) {
            B.Sec[SecWood].Box(FVector(PX - 9, WY + SY * 188 - 9, EngawaZ),
                               FVector(PX + 9, WY + SY * 188 + 9, LintelZ + 16.0), CedarDark, 140., 220.);
        }
        // Exterior veranda eave beam
        B.Sec[SecWood].Box(FVector(-420.0, WY + SY * 188 - 10, LintelZ),
                           FVector(420.0, WY + SY * 188 + 10, LintelZ + 22.0), CedarDark, 160., 160., true);
    }

    // =========================================================================
    // 7. FRONT / CAMERA-SIDE WALL (-X = -HallX): GRAND DOJO ENTRANCE PORTAL
    // =========================================================================
    {
        const FVector Right(0, -1, 0); // Looking from inside toward -X wall: Cross(Z, -Y) = +X (inward)
        const FVector Up = FVector::UpVector;
        // Center Entrance Double Slatted Doors (Y in [-481, +481])
        // Recessed timber entrance doors (Y in [-230, +230], Z in [24, 376])
        B.Sec[SecWood].Box(FVector(-HallX - 10.0, -230.0, EngawaZ), FVector(-HallX + 4.0, 230.0, LintelZ), CedarDark, 160., 240.);
        // Fine vertical slatted cedar door stiles (kōshido)
        for (double Y = -210.0; Y <= 210.0; Y += 28.0) {
            B.Sec[SecWood].Box(FVector(-HallX + 3.0, Y - 3.0, EngawaZ + 14.0),
                               FVector(-HallX + 8.5, Y + 3.0, LintelZ - 6.0), CedarMid, 120., 200.);
        }
        // Center door meeting stile & forged-iron ring handles
        B.Sec[SecWood].Box(FVector(-HallX + 3.0, -7.0, EngawaZ), FVector(-HallX + 10.0, 7.0, LintelZ), CedarDark, 120., 200.);
        for (double SY : {-22.0, 22.0}) {
            B.Sec[SecMetal].Box(FVector(-HallX + 9.0, SY - 4.0, 148.0), FVector(-HallX + 14.0, SY + 4.0, 168.0), IronDark);
            B.Sec[SecMetal].Box(FVector(-HallX + 11.0, SY - 2.0, 154.0), FVector(-HallX + 15.0, SY + 2.0, 162.0), BrassGold);
        }
        // Flanking entrance bays (Y in [-481,-230] and [230,481])
        for (double SY : {-1.0, 1.0}) {
            const double CY = SY * 355.5;
            const double HW = 125.5;
            AddWainscot(FVector(-HallX + 2.0, CY, (EngawaZ + 14.0 + WainTopZ) * 0.5),
                        Right, Up, HW, (WainTopZ - (EngawaZ + 14.0)) * 0.5);
            AddShojiBay(B, FVector(-HallX, CY, (WainTopZ + 12.0 + LintelZ) * 0.5),
                        Right, Up, HW, (LintelZ - (WainTopZ + 12.0)) * 0.5, 3, 5, false, true);
        }
        // Upper twilight transoms above entrance
        AddShojiBay(B, FVector(-HallX, 0.0, 433.0), Right, Up, 480.0, 42.0, 10, 2, true, true);
        // Outer front wall bays matching the back wall
        for (const auto& Bay : OuterBackBays) {
            const double CY = (Bay.Key + Bay.Value) * 0.5;
            const double HW = (Bay.Value - Bay.Key) * 0.5;
            AddWainscot(FVector(-HallX + 2.0, CY, (EngawaZ + 14.0 + WainTopZ) * 0.5),
                        Right, Up, HW, (WainTopZ - (EngawaZ + 14.0)) * 0.5);
            const int32 Cols = HW > 100.0 ? 4 : 2;
            AddShojiBay(B, FVector(-HallX, CY, (WainTopZ + 12.0 + LintelZ) * 0.5),
                        Right, Up, HW, (LintelZ - (WainTopZ + 12.0)) * 0.5, Cols, 5, false, true);
            AddShojiBay(B, FVector(-HallX, CY, 433.0), Right, Up, HW, 42.0, Cols, 2, true, true);
        }
    }

    // =========================================================================
    // 8. GRAND EXPOSED TIMBER ROOF TRUSSES & COFFERED CLERESTORY CEILING
    // =========================================================================
    constexpr double BeamZ = 486.0;
    constexpr double ClereZ0 = 640.0;
    constexpr double ClereZ1 = 720.0;
    constexpr double ClereX = 520.0;
    constexpr double ClereY = 620.0;

    // Major transverse dark-cedar tie-beams (Hari) spanning across X (trimmed inside roof envelope)
    for (double BY : {-990.0, -660.0, -495.0, 495.0, 660.0, 990.0}) {
        B.Sec[SecWood].Box(FVector(-HallX + 12.0, BY - 13.0, BeamZ), FVector(HallX - 12.0, BY + 13.0, BeamZ + 32.0), CedarDark, 180., 220., true);
        // Stepped bracket corbels (Hijiki) at both wall ends
        for (double SX : {-1.0, 1.0}) {
            B.Sec[SecWood].Box(FVector(SX * (HallX - 95.0) - (SX > 0 ? 0.0 : 95.0), BY - 10.0, BeamZ - 26.0),
                               FVector(SX * (HallX - 95.0) + (SX > 0 ? 95.0 : 0.0), BY + 10.0, BeamZ), CedarMid, 120., 120., true);
        }
    }
    // Major longitudinal beams spanning across Y (framing the central high clerestory opening, trimmed inside roof)
    for (double BX : {-790.0, -ClereX, ClereX, 790.0}) {
        B.Sec[SecWood].Box(FVector(BX - 13.0, -HallY + 48.0, BeamZ + 12.0), FVector(BX + 13.0, HallY - 48.0, BeamZ + 44.0), CedarDark, 180., 220., false);
    }
    // Secondary tie-beams closing the clerestory frame along Y = ±ClereY
    for (double BY : {-ClereY, ClereY}) {
        B.Sec[SecWood].Box(FVector(-ClereX - 18.0, BY - 14.0, ClereZ0 - 16.0),
                           FVector(ClereX + 18.0, BY + 14.0, ClereZ0 + 8.0), CedarDark, 180., 220., true);
    }
    for (double BX : {-ClereX, ClereX}) {
        B.Sec[SecWood].Box(FVector(BX - 14.0, -ClereY - 18.0, ClereZ0 - 16.0),
                           FVector(BX + 14.0, ClereY + 18.0, ClereZ0 + 8.0), CedarDark, 180., 220., false);
    }

    // Sloped coffered dark-cedar interior ceiling planes rising from perimeter WallTopZ (490) to ClereZ0 (640)
    const FColor CeilDark(66, 52, 42, 178);
    const FColor CeilMid(84, 66, 52, 168);
    auto AddSlopedCeiling = [&](const FVector& A0, const FVector& A1, const FVector& B1, const FVector& B0) {
        // Points ordered so Cross(B0-A0, A1-A0) faces DOWNWARD/INWARD
        const double W = (A1 - A0).Size() / 220.0;
        const double H = (B0 - A0).Size() / 220.0;
        B.Sec[SecWood].Quad(A0, A1, B1, B0, {0, H}, {W, H}, {W, 0}, {0, 0}, CeilDark, CeilDark, CeilMid, CeilMid);
    };
    // +X sloped ceiling skirt (facing -X, -Z)
    AddSlopedCeiling(FVector(HallX + 10, -HallY - 10, WallTopZ), FVector(HallX + 10, HallY + 10, WallTopZ),
                     FVector(ClereX, ClereY, ClereZ0), FVector(ClereX, -ClereY, ClereZ0));
    // -X sloped ceiling skirt (facing +X, -Z)
    AddSlopedCeiling(FVector(-HallX - 10, HallY + 10, WallTopZ), FVector(-HallX - 10, -HallY - 10, WallTopZ),
                     FVector(-ClereX, -ClereY, ClereZ0), FVector(-ClereX, ClereY, ClereZ0));
    // +Y sloped ceiling skirt (facing -Y, -Z)
    AddSlopedCeiling(FVector(HallX + 10, HallY + 10, WallTopZ), FVector(-HallX - 10, HallY + 10, WallTopZ),
                     FVector(-ClereX, ClereY, ClereZ0), FVector(ClereX, ClereY, ClereZ0));
    // -Y sloped ceiling skirt (facing +Y, -Z)
    AddSlopedCeiling(FVector(-HallX - 10, -HallY - 10, WallTopZ), FVector(HallX + 10, -HallY - 10, WallTopZ),
                     FVector(ClereX, -ClereY, ClereZ0), FVector(-ClereX, -ClereY, ClereZ0));

    // Raised Central Clerestory Skylight Band (Z = 640..720) with cool moonlit twilight shoji windows!
    const double ClereMidZ = (ClereZ0 + ClereZ1) * 0.5;
    const double ClereHalfH = (ClereZ1 - ClereZ0) * 0.5;
    AddShojiBay(B, FVector(ClereX, 0, ClereMidZ), FVector(0, 1, 0), FVector(0, 0, 1), ClereY, ClereHalfH, 8, 2, true, true);
    AddShojiBay(B, FVector(-ClereX, 0, ClereMidZ), FVector(0, -1, 0), FVector(0, 0, 1), ClereY, ClereHalfH, 8, 2, true, true);
    AddShojiBay(B, FVector(0, ClereY, ClereMidZ), FVector(-1, 0, 0), FVector(0, 0, 1), ClereX, ClereHalfH, 6, 2, true, true);
    AddShojiBay(B, FVector(0, -ClereY, ClereMidZ), FVector(1, 0, 0), FVector(0, 0, 1), ClereX, ClereHalfH, 6, 2, true, true);
    // Coffered top ceiling cap over clerestory (Z = 722, facing down)
    B.Sec[SecWood].WoodQuad(FVector(0, 0, ClereZ1 + 2.0), FVector(ClereX + 20.0, 0, 0), FVector(0, ClereY + 20.0, 0),
                            CeilDark, CeilDark, 220., 220.);
    // Coffered crisscross ribs inside the clerestory cap
    for (double RY : {-310.0, 0.0, 310.0})
        B.Sec[SecWood].Box(FVector(-ClereX, RY - 10.0, ClereZ1 - 14.0), FVector(ClereX, RY + 10.0, ClereZ1 + 4.0), CedarDark, 160., 160., true);
    for (double RX : {-260.0, 0.0, 260.0})
        B.Sec[SecWood].Box(FVector(RX - 10.0, -ClereY, ClereZ1 - 14.0), FVector(RX + 10.0, ClereY, ClereZ1 + 4.0), CedarDark, 160., 160., false);

    // =========================================================================
    // 9. DOJO FLAIR & ENVIRONMENTAL STORYTELLING PROPS
    // =========================================================================
    // 4 Standing Floor Andon Lanterns flanking Kamiza & Entrance on the raised engawa
    AddFloorAndon(B, FVector(HallX - 205.0, -545.0, EngawaZ));
    AddFloorAndon(B, FVector(HallX - 205.0,  545.0, EngawaZ));
    AddFloorAndon(B, FVector(-HallX + 205.0, -545.0, EngawaZ));
    AddFloorAndon(B, FVector(-HallX + 205.0,  545.0, EngawaZ));

    // 8 Hanging Box Ceiling Lanterns (symmetrically framing upper perimeter of gameplay & wide shots!)
    AddHangingLantern(B, FVector( 845.0, -455.0, 382.0), BeamZ + 20.0);
    AddHangingLantern(B, FVector( 845.0,  455.0, 382.0), BeamZ + 20.0);
    AddHangingLantern(B, FVector( 845.0, -990.0, 388.0), BeamZ + 20.0);
    AddHangingLantern(B, FVector( 845.0,  990.0, 388.0), BeamZ + 20.0);
    AddHangingLantern(B, FVector(-845.0, -455.0, 382.0), BeamZ + 20.0);
    AddHangingLantern(B, FVector(-845.0,  455.0, 382.0), BeamZ + 20.0);
    AddHangingLantern(B, FVector(   0.0, -990.0, 392.0), BeamZ + 20.0);
    AddHangingLantern(B, FVector(   0.0,  990.0, 392.0), BeamZ + 20.0);

    // Ceremonial O-Daiko (Taiko Drum) on dark cedar stand on back-right engawa (visible in gameplay & wide shots!)
    AddTaikoDrum(B, FVector(HallX - 185.0, 745.0, EngawaZ), -145.0);

    // Traditional Wooden Weapon Racks (Bo & Bokken) on back-left & front-right engawa
    AddWeaponRack(B, FVector(HallX - 165.0, -765.0, EngawaZ), 180.0);
    AddWeaponRack(B, FVector(-HallX + 165.0, 765.0, EngawaZ), 0.0);

    // Low Lacquered Cedar Spectator Benches on side engawas
    for (double SY : {-1.0, 1.0}) {
        for (double SX : {-620.0, 620.0}) {
            const FVector BC(SX, SY * (HallY - 145.0), EngawaZ);
            B.Sec[SecWood].Box(BC + FVector(-115, -24, 34), BC + FVector(115, 24, 42), CedarDark, 160., 160., true);
            B.Sec[SecWood].Box(BC + FVector(-95, -20, 0), BC + FVector(-82, 20, 34), CedarDark, 120., 120.);
            B.Sec[SecWood].Box(BC + FVector(82, -20, 0), BC + FVector(95, 20, 34), CedarDark, 120., 120.);
        }
    }

    // Subtle Tokonoma flanking stone/ceramic vessel & ikebana accents on the Kamiza dais
    for (double SY : {-430.0, 430.0}) {
        const FVector Base(HallX - 48.0, SY, EngawaZ + 25.0);
        // Lacquered pedestal block
        B.Sec[SecWood].Box(Base + FVector(-18, -18, 0), Base + FVector(18, 18, 8), CedarDark, 100., 100.);
        // Sculpted dark stoneware vase
        const FColor Ceramic(38, 44, 50, 72);
        B.Sec[SecArt].Cylinder(Base + FVector(0, 0, 8), Base + FVector(0, 0, 26), 9.0, 15.0, 12, Ceramic, Ceramic, true, 0.76, 0.76, 0.99, 0.99);
        B.Sec[SecArt].Cylinder(Base + FVector(0, 0, 26), Base + FVector(0, 0, 46), 15.0, 6.5, 12, Ceramic, Ceramic, true, 0.76, 0.76, 0.99, 0.99);
        B.Sec[SecMetal].Cylinder(Base + FVector(0, 0, 45), Base + FVector(0, 0, 48), 7.2, 7.2, 12, BrassGold, BrassGold, false);
        // Graceful sculptural ikebana branch & blossom accents rising from each vase
        const double DirY = (SY > 0) ? -1.0 : 1.0;
        const FVector Stem0 = Base + FVector(0, 0, 46);
        const FVector Stem1 = Stem0 + FVector(-6, DirY * 14, 24);
        const FVector Stem2 = Stem1 + FVector(-10, DirY * 22, 22);
        const FVector Branch = Stem1 + FVector(-4, -DirY * 14, 16);
        B.Sec[SecWood].Cylinder(Stem0, Stem1, 1.5, 1.1, 6, CedarDark, CedarDark);
        B.Sec[SecWood].Cylinder(Stem1, Stem2, 1.1, 0.6, 6, CedarDark, CedarDark);
        B.Sec[SecWood].Cylinder(Stem1, Branch, 1.0, 0.6, 6, CedarDark, CedarDark);
        const FColor Blossom(196, 74, 58, 160);
        for (const FVector& Bud : {Stem2, Branch, FMath::Lerp(Stem1, Stem2, 0.55)}) {
            B.Sec[SecArt].Cylinder(Bud - FVector(0, 0, 2.5), Bud + FVector(0, 0, 2.5), 3.2, 3.2, 7, Blossom, Blossom, true, 0.76, 0.76, 0.99, 0.99);
        }
    }

    // =========================================================================
    // 10. SUBTLE VOLUMETRIC TWILIGHT LIGHT SHAFTS (M_DojoRays)
    // =========================================================================
    // Soft diagonal atmospheric rays slanting down from the open side bays & clerestory
    // Carefully positioned behind/above the fighters so fighter silhouettes stay crystal-clear!
    auto AddLightShaft = [&](const FVector& TopC, const FVector& BottomC, const FVector& Across, FColor Tint) {
        B.Sec[SecRays].Quad(BottomC - Across, BottomC + Across, TopC + Across, TopC - Across,
                            {0, 1}, {1, 1}, {1, 0}, {0, 0}, Tint, Tint, Tint, Tint);
    };
    const FColor CoolRay(155, 195, 235, 36);
    const FColor WarmRay(255, 204, 138, 30);
    // Clerestory moonlight shafts high above center-back
    AddLightShaft(FVector(-320, -460, 695), FVector(280, -140, 110), FVector(0, 125, 0), CoolRay);
    AddLightShaft(FVector(-120, -520, 695), FVector(460, -210, 110), FVector(0, 145, 0), CoolRay);
    // Soft warm-gold evening shaft streaming diagonally from left open courtyard bay
    AddLightShaft(FVector(120, -1240, 365), FVector(520, -680, 45), FVector(165, 0, 0), WarmRay);
    AddLightShaft(FVector(120,  1240, 365), FVector(520,  680, 45), FVector(165, 0, 0), CoolRay);

    // =========================================================================
    // 11. EXTERIOR DOJO PAVILION, TIERED KAWARA ROOF & ZEN COURTYARD
    //     (Fixes Matthew's debug/wide overview shot completely!)
    // =========================================================================
    // Cut-stone foundation plinth (Ishigaki) under the entire dojo pavilion
    B.Sec[SecArt].BoxUV(FVector(-HallX - 75, -HallY - 75, -90.0), FVector(HallX + 75, HallY + 75, FoundationZ),
                        0.76, 0.76, 0.99, 0.99, FColor(102, 106, 112, 232));
    // Exterior plaster & timber lower wall shell (so exterior views look finished & solid!)
    const FColor ExtPlaster(195, 190, 178, 224);
    // +X and -X exterior lower wall cladding below shoji
    B.Sec[SecArt].Quad(FVector(HallX + 18.0, 0, (EngawaZ + WainTopZ) * 0.5),
                       FVector(0, -HallY, 0), FVector(0, 0, (WainTopZ - EngawaZ) * 0.5),
                       0.758, 0.758, 0.992, 0.992, ExtPlaster);
    B.Sec[SecArt].Quad(FVector(-HallX - 18.0, 0, (EngawaZ + WainTopZ) * 0.5),
                       FVector(0, HallY, 0), FVector(0, 0, (WainTopZ - EngawaZ) * 0.5),
                       0.758, 0.758, 0.992, 0.992, ExtPlaster);
    // Exterior backing behind Kamiza alcove center (X = HallX + 18, Y in [-495, +495], Z in [WainTopZ, LintelZ])
    B.Sec[SecArt].Quad(FVector(HallX + 18.0, 0, (WainTopZ + LintelZ) * 0.5),
                       FVector(0, -495.0, 0), FVector(0, 0, (LintelZ - WainTopZ) * 0.5),
                       0.758, 0.758, 0.992, 0.992, ExtPlaster);
    // Exterior side lower walls (outer closed bays)
    for (double SY : {-1.0, 1.0}) {
        for (double SX : {-1.0, 1.0}) {
            B.Sec[SecArt].Quad(FVector(SX * 788.0, SY * (HallY + 18.0), (EngawaZ + WainTopZ) * 0.5),
                               FVector(SY * 392.0, 0, 0), FVector(0, 0, (WainTopZ - EngawaZ) * 0.5),
                               0.758, 0.758, 0.992, 0.992, ExtPlaster);
        }
    }

    // Authentic Tiered Japanese Hip-and-Gable Roof (Irimoya) in Dark Kawara Clay Tiles!
    constexpr double EaveX = HallX + 260.0; // Dramatic 2.6m overhanging timber eaves!
    constexpr double EaveY = HallY + 260.0;
    constexpr double EaveZ = 474.0;
    constexpr double MidRoofX = ClereX + 150.0;
    constexpr double MidRoofY = ClereY + 150.0;
    constexpr double MidRoofZ = 668.0;
    constexpr double RidgeZ = 960.0;
    constexpr double RidgeY = 480.0;

    auto AddRoofSlope = [&](const FVector& A0, const FVector& A1, const FVector& B1, const FVector& B0, int32 TilesX, int32 TilesY) {
        // Sub-tile kawara texture cleanly by subdividing into tile patches (keeps UV inside 0.252..0.498 x 0.502..0.748)
        const FColor RoofLow(162, 172, 186, 152);
        const FColor RoofHigh(212, 220, 232, 142);
        for (int32 IX = 0; IX < TilesX; ++IX) {
            const double FX0 = double(IX) / TilesX, FX1 = double(IX + 1) / TilesX;
            const FVector Bottom0 = FMath::Lerp(A0, A1, FX0);
            const FVector Bottom1 = FMath::Lerp(A0, A1, FX1);
            const FVector Top0 = FMath::Lerp(B0, B1, FX0);
            const FVector Top1 = FMath::Lerp(B0, B1, FX1);
            for (int32 IY = 0; IY < TilesY; ++IY) {
                const double FY0 = double(IY) / TilesY, FY1 = double(IY + 1) / TilesY;
                const FVector P0 = FMath::Lerp(Bottom0, Top0, FY0);
                const FVector P1 = FMath::Lerp(Bottom1, Top1, FY0);
                const FVector P2 = FMath::Lerp(Bottom1, Top1, FY1);
                const FVector P3 = FMath::Lerp(Bottom0, Top0, FY1);
                // Outward-facing roof slope: Cross(P3-P0, P1-P0) should point OUTWARD & UPWARD
                B.Sec[SecArt].Quad(P0, P1, P2, P3,
                                   {0.254, 0.746}, {0.496, 0.746}, {0.496, 0.504}, {0.254, 0.504},
                                   RoofLow, RoofLow, RoofHigh, RoofHigh);
            }
        }
        // Underside dark timber soffit of overhanging eaves
        B.Sec[SecWood].Quad(A1, A0, B0, B1, {0, 0}, {4, 0}, {4, 2}, {0, 2}, CedarDark, CedarDark, CedarDark, CedarDark);
    };

    // Lower Tier Roof Slopes (4 trapezoidal hip skirts from EaveZ=458 up to MidRoofZ=655)
    // Verify outward normals:
    // +X slope: A0=(+EX,+EY,EZ), A1=(+EX,-EY,EZ), B1=(+MX,-MY,MZ), B0=(+MX,+MY,MZ)
    // E1 = (0,-2EY,0), E2 = (-dX,0,+dZ). Cross(E2, E1) = (-dX,0,dZ) x (0,-1,0) = (+dZ, 0, +dX) -> OUTWARD +X and UP +Z!
    AddRoofSlope(FVector( EaveX,  EaveY, EaveZ), FVector( EaveX, -EaveY, EaveZ),
                 FVector( MidRoofX, -MidRoofY, MidRoofZ), FVector( MidRoofX,  MidRoofY, MidRoofZ), 8, 2);
    AddRoofSlope(FVector(-EaveX, -EaveY, EaveZ), FVector(-EaveX,  EaveY, EaveZ),
                 FVector(-MidRoofX,  MidRoofY, MidRoofZ), FVector(-MidRoofX, -MidRoofY, MidRoofZ), 8, 2);
    AddRoofSlope(FVector(-EaveX,  EaveY, EaveZ), FVector( EaveX,  EaveY, EaveZ),
                 FVector( MidRoofX,  MidRoofY, MidRoofZ), FVector(-MidRoofX,  MidRoofY, MidRoofZ), 8, 2);
    AddRoofSlope(FVector( EaveX, -EaveY, EaveZ), FVector(-EaveX, -EaveY, EaveZ),
                 FVector(-MidRoofX, -MidRoofY, MidRoofZ), FVector( MidRoofX, -MidRoofY, MidRoofZ), 8, 2);

    // Upper Tier Clerestory Crown Roof (above ClereZ1 = 720 up to RidgeZ = 960)
    const double UpEaveX = ClereX + 180.0, UpEaveY = ClereY + 180.0, UpEaveZ = ClereZ1 - 6.0;
    AddRoofSlope(FVector( UpEaveX,  UpEaveY, UpEaveZ), FVector( UpEaveX, -UpEaveY, UpEaveZ),
                 FVector( 0.0, -RidgeY, RidgeZ), FVector( 0.0,  RidgeY, RidgeZ), 5, 2);
    AddRoofSlope(FVector(-UpEaveX, -UpEaveY, UpEaveZ), FVector(-UpEaveX,  UpEaveY, UpEaveZ),
                 FVector( 0.0,  RidgeY, RidgeZ), FVector( 0.0, -RidgeY, RidgeZ), 5, 2);
    AddRoofSlope(FVector(-UpEaveX,  UpEaveY, UpEaveZ), FVector( UpEaveX,  UpEaveY, UpEaveZ),
                 FVector( 0.0,  RidgeY, RidgeZ), FVector( 0.0,  RidgeY, RidgeZ), 4, 2);
    AddRoofSlope(FVector( UpEaveX, -UpEaveY, UpEaveZ), FVector(-UpEaveX, -UpEaveY, UpEaveZ),
                 FVector( 0.0, -RidgeY, RidgeZ), FVector( 0.0, -RidgeY, RidgeZ), 4, 2);

    // Timber eave fascia bands & dark roof ridge beam with gilded finials (Onigawara)
    B.Sec[SecWood].Box(FVector(-EaveX - 8, -EaveY - 8, EaveZ - 16), FVector(EaveX + 8, -EaveY + 8, EaveZ + 4), CedarDark, 180., 180., true);
    B.Sec[SecWood].Box(FVector(-EaveX - 8,  EaveY - 8, EaveZ - 16), FVector(EaveX + 8,  EaveY + 8, EaveZ + 4), CedarDark, 180., 180., true);
    B.Sec[SecWood].Box(FVector(-EaveX - 8, -EaveY - 8, EaveZ - 16), FVector(-EaveX + 8, EaveY + 8, EaveZ + 4), CedarDark, 180., 180., false);
    B.Sec[SecWood].Box(FVector( EaveX - 8, -EaveY - 8, EaveZ - 16), FVector( EaveX + 8, EaveY + 8, EaveZ + 4), CedarDark, 180., 180., false);
    // Main roof ridge beam & twin gilded crest finials
    B.Sec[SecWood].Box(FVector(-18, -RidgeY - 24, RidgeZ - 10), FVector(18, RidgeY + 24, RidgeZ + 28), CedarDark, 140., 140.);
    for (double SY : {-1.0, 1.0}) {
        B.Sec[SecMetal].Box(FVector(-12, SY * (RidgeY + 20) - 16, RidgeZ + 10),
                            FVector(12, SY * (RidgeY + 20) + 16, RidgeZ + 64), BrassGold);
    }

    // =========================================================================
    // 12. ZEN GRAVEL COURTYARD, STONE LANTERNS, BAMBOO GROVES & TORII GATE
    // =========================================================================
    // Raked zen gravel courtyard extending 62m x 62m around the pavilion at Z = -28 cm
    // Draws continuously beneath the stone foundation plinth (Z=-90..FoundationZ) so there is ZERO dark gap around the base!
    constexpr double CourtExt = 6200.0;
    constexpr int32 CourtTiles = 14;
    const double CStep = (CourtExt * 2.0) / CourtTiles;
    const FColor GravelTint(138, 144, 154, 240);
    for (int32 IX = 0; IX < CourtTiles; ++IX) for (int32 IY = 0; IY < CourtTiles; ++IY) {
        const double X0 = -CourtExt + IX * CStep, X1 = X0 + CStep;
        const double Y0 = -CourtExt + IY * CStep, Y1 = Y0 + CStep;
        // Fade outer edges darker into twilight ground
        auto FadeAt = [&](double X, double Y) {
            const double R = FMath::Sqrt(X * X + Y * Y);
            const float K = 1.0f - 0.72f * FMath::SmoothStep(2400.0, CourtExt, R);
            return FColor(uint8(GravelTint.R * K), uint8(GravelTint.G * K), uint8(GravelTint.B * K), GravelTint.A);
        };
        B.Sec[SecArt].Quad(FVector(X0, Y1, -28.0), FVector(X1, Y1, -28.0), FVector(X1, Y0, -28.0), FVector(X0, Y0, -28.0),
                           {0.004, 0.996}, {0.496, 0.996}, {0.496, 0.754}, {0.004, 0.754},
                           FadeAt(X0, Y1), FadeAt(X1, Y1), FadeAt(X1, Y0), FadeAt(X0, Y0));
    }

    // Dark twilight forest-valley ground skirt extending from courtyard out to Sky Dome horizon (R = 27500 cm)
    {
        constexpr int32 GroundSegs = 48;
        const FColor DarkEarth(16, 24, 34, 250);
        for (int32 S = 0; S < GroundSegs; ++S) {
            const double A0 = UE_DOUBLE_TWO_PI * S / GroundSegs;
            const double A1 = UE_DOUBLE_TWO_PI * (S + 1) / GroundSegs;
            const FVector D0(FMath::Cos(A0), FMath::Sin(A0), 0);
            const FVector D1(FMath::Cos(A1), FMath::Sin(A1), 0);
            // Sample dark indigo wainscot band (0.04..0.20, 0.54..0.70) so directional sun stays deep twilight slate!
            B.Sec[SecArt].Quad(D0 * 5800.0 + FVector(0, 0, -42.0), D1 * 5800.0 + FVector(0, 0, -42.0),
                               D1 * 27500.0 + FVector(0, 0, -320.0), D0 * 27500.0 + FVector(0, 0, -320.0),
                               {0.04, 0.54}, {0.20, 0.54}, {0.20, 0.70}, {0.04, 0.70},
                               DarkEarth, DarkEarth, DarkEarth, DarkEarth);
        }
    }

    // Exterior Stepping Stone Approach Path leading from entrance (-X) out through courtyard
    for (int32 Step = 0; Step < 14; ++Step) {
        const double SX = -HallX - 240.0 - Step * 240.0;
        const double SY = (Step % 2 == 0) ? -22.0 : 22.0;
        B.Sec[SecArt].BoxUV(FVector(SX - 82, SY - 115, -34.0), FVector(SX + 82, SY + 115, -22.0),
                            0.76, 0.76, 0.99, 0.99, FColor(96, 102, 110, 212));
    }

    // Traditional Dark-Timber & Vermilion-Accented Entrance Torii Gate at X = -3400 cm
    {
        const double GX = -3400.0;
        const double Span = 340.0;
        const double GH = 560.0;
        const FColor ToriiDark(54, 42, 36, 172);
        const FColor ToriiRed(148, 48, 34, 152);
        // Stone plinths + twin columns
        for (double SY : {-Span, Span}) {
            B.Sec[SecArt].Cylinder(FVector(GX, SY, -32), FVector(GX, SY, 42), 36, 30, 10, StonePlinth, StonePlinth, true, 0.76, 0.76, 0.99, 0.99);
            B.Sec[SecWood].Cylinder(FVector(GX, SY, 42), FVector(GX, SY, GH), 24, 20, 12, ToriiRed, ToriiRed);
        }
        // Lower tie-beam (Nuki) & upper lintel (Kasagi) with upturned dark cap
        B.Sec[SecWood].Box(FVector(GX - 14, -Span - 110, GH - 115), FVector(GX + 14, Span + 110, GH - 78), ToriiRed, 160., 160., true);
        B.Sec[SecWood].Box(FVector(GX - 22, -Span - 160, GH - 14), FVector(GX + 22, Span + 160, GH + 22), ToriiRed, 160., 160., true);
        B.Sec[SecWood].Box(FVector(GX - 28, -Span - 185, GH + 20), FVector(GX + 28, Span + 185, GH + 44), ToriiDark, 160., 160., true);
        // Center strut + small brass accent tablet
        B.Sec[SecWood].Box(FVector(GX - 16, -24, GH - 78), FVector(GX + 16, 24, GH - 14), ToriiDark, 100., 100.);
        B.Sec[SecMetal].Box(FVector(GX - 19, -18, GH - 68), FVector(GX + 19, 18, GH - 24), BrassGold);
    }

    // Carved Stone Garden Lanterns (Yukimi-dōrō) visible through BOTH open side courtyard bays & along front path!
    AddStoneLantern(B, FVector(120.0, -HallY - 380.0, -28.0));
    AddStoneLantern(B, FVector(120.0,  HallY + 380.0, -28.0));
    AddStoneLantern(B, FVector(-2200.0, -480.0, -28.0));
    AddStoneLantern(B, FVector(-2200.0,  480.0, -28.0));

    // Moonlit Bamboo Groves outside the open side courtyard bays & flanking the courtyard
    AddBambooGrove(B, FVector(-140.0, -HallY - 560.0, -28.0), 14, 101);
    AddBambooGrove(B, FVector( 340.0, -HallY - 620.0, -28.0), 12, 202);
    AddBambooGrove(B, FVector(-140.0,  HallY + 560.0, -28.0), 14, 303);
    AddBambooGrove(B, FVector( 340.0,  HallY + 620.0, -28.0), 12, 404);
    AddBambooGrove(B, FVector(HallX + 750.0, -900.0, -28.0), 14, 505);
    AddBambooGrove(B, FVector(HallX + 750.0,  900.0, -28.0), 14, 606);

    // Low traditional tile-capped perimeter courtyard enclosure walls (4 sides with open Torii gate portal at -X!)
    const FColor WallStucco(122, 126, 134, 232);
    for (double S : {-1.0, 1.0}) {
        // Side courtyard walls along X (-3400 to +3800)
        B.Sec[SecArt].BoxUV(FVector(-3400.0, S * 3800.0 - 24.0, -30.0), FVector(3800.0, S * 3800.0 + 24.0, 210.0),
                            0.76, 0.76, 0.99, 0.99, WallStucco);
        B.Sec[SecWood].Box(FVector(-3420.0, S * 3800.0 - 40.0, 206.0), FVector(3820.0, S * 3800.0 + 40.0, 232.0), CedarDark, 240., 240., true);
        // Front courtyard walls flanking the Torii Gate at X = -3400
        const double Y0 = S > 0 ? 480.0 : -3800.0;
        const double Y1 = S > 0 ? 3800.0 : -480.0;
        B.Sec[SecArt].BoxUV(FVector(-3424.0, Y0, -30.0), FVector(-3376.0, Y1, 210.0),
                            0.76, 0.76, 0.99, 0.99, WallStucco);
        B.Sec[SecWood].Box(FVector(-3440.0, Y0 - 10.0, 206.0), FVector(-3360.0, Y1 + 10.0, 232.0), CedarDark, 240., 240., false);
    }
    // Back courtyard enclosure wall behind the dojo at X = +3800
    B.Sec[SecArt].BoxUV(FVector(3776.0, -3800.0, -30.0), FVector(3824.0, 3800.0, 210.0),
                        0.76, 0.76, 0.99, 0.99, WallStucco);
    B.Sec[SecWood].Box(FVector(3760.0, -3820.0, 206.0), FVector(3840.0, 3820.0, 232.0), CedarDark, 240., 240., false);
    // Additional corner courtyard bamboo clusters for lush exterior framing
    AddBambooGrove(B, FVector(-2950.0, -2800.0, -28.0), 14, 707);
    AddBambooGrove(B, FVector(-2950.0,  2800.0, -28.0), 14, 808);
    AddBambooGrove(B, FVector( 2850.0, -2800.0, -28.0), 14, 909);
    AddBambooGrove(B, FVector( 2850.0,  2800.0, -28.0), 14, 1010);

    // =========================================================================
    // 13. FULL 360° ATMOSPHERIC TWILIGHT MOUNTAIN SKY DOME (ZERO BLACK VOID!)
    // =========================================================================
    {
        constexpr double SkyR = 28000.0;
        constexpr int32 AzSegs = 72;
        constexpr int32 ElSegs = 24;
        // Elevation from -25 deg (below horizon) to +90 deg (zenith)
        // Map elevation to V in T_DojoSky.tga where V=0 is zenith (+90°), V=0.64 is horizon (0°), V=1.0 is nadir (-35°)
        auto ElevToV = [](double Deg) -> double {
            if (Deg >= 0.0) return 0.64 * (1.0 - Deg / 90.0);
            return FMath::Clamp(0.64 + (-Deg / 35.0) * 0.36, 0.64, 0.998);
        };
        const int32 Base = B.Sec[SecSky].Points.Num();
        for (int32 IE = 0; IE <= ElSegs; ++IE) {
            const double Deg = FMath::Lerp(-32.0, 89.5, double(IE) / ElSegs);
            const double Rad = FMath::DegreesToRadians(Deg);
            const double CR = SkyR * FMath::Cos(Rad);
            const double Z = SkyR * FMath::Sin(Rad);
            const double V = ElevToV(Deg);
            for (int32 IA = 0; IA <= AzSegs; ++IA) {
                const double U = double(IA) / AzSegs;
                const double A = U * UE_DOUBLE_TWO_PI;
                const FVector P(CR * FMath::Cos(A), CR * FMath::Sin(A), Z);
                B.Sec[SecSky].Points.Add(P);
                B.Sec[SecSky].Normals.Add(-P.GetSafeNormal());
                B.Sec[SecSky].UV.Emplace(U, V);
                B.Sec[SecSky].Colors.Add(FColor::White);
                B.Sec[SecSky].Tangents.Emplace(FVector(-FMath::Sin(A), FMath::Cos(A), 0), false);
            }
        }
        const int32 RingStride = AzSegs + 1;
        for (int32 IE = 0; IE < ElSegs; ++IE) {
            for (int32 IA = 0; IA < AzSegs; ++IA) {
                const int32 I0 = Base + IE * RingStride + IA;
                const int32 I1 = I0 + 1;
                const int32 I2 = I0 + RingStride + 1;
                const int32 I3 = I0 + RingStride;
                B.Sec[SecSky].Faces.Append({I0, I1, I2, I0, I2, I3});
            }
        }
    }

    B.Commit(Mesh);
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
    const double Daylight=FMath::SmoothStep(120.,188.,Height)*(1.-FMath::SmoothStep(328.,380.,Height))
        *(1.-FMath::SmoothStep(280.,475.,FMath::Abs(Across)));
    const double Screen=Daylight*(.48+.52*Lattice(Across,97.,14.))*(.78+.22*Lattice(Height-6.,44.,8.));
    const double Border=1.-.38*FMath::SmoothStep(210.,fl::tatamiRadius*100.,Point.Size2D());
    // Subtle warm lantern wash toward Kamiza (+X) and cool skylight pool in center
    const double WarmKamiza=FMath::SmoothStep(110.,fl::tatamiRadius*100.,Point.X)*.18;
    return FColor(FMath::Clamp((62+114*Screen+56*WarmKamiza)*Border,0.,255.),
                  FMath::Clamp((82+80*Screen+28*WarmKamiza)*Border,0.,255.),
                  FMath::Clamp((94+44*Screen)*Border,0.,255.),202);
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
            const float Occlusion=1.f-.85f*FMath::Square(Load[I]/(Load[I]+40.f));
            auto& Color=Surface[I];
            Color.R*=Occlusion;
            Color.G*=Occlusion;
            Color.B*=Occlusion;
        }
        // Only the padded tatami circle compresses; hardwood outside tatamiRadius stays rigid
        const double Cushion=1.-FMath::SmoothStep(fl::tatamiRadius*100.-8.,fl::tatamiRadius*100.+4.,Points[I].Size2D());
        double Target=Unloaded-FMath::Min(MaxCompressionCm,Load[I]/StiffnessNPerCm)*Cushion;
        double Offset=Reset?0.:Points[I].Z-Target;
        double Slope=Reset?0.:Speed[I]+Rate*Offset;
        Points[I].Z=Target+(Offset+Slope*Dt)*Decay;
        Speed[I]=(Slope-Rate*(Offset+Slope*Dt))*Decay;
    }
    for(int I=Stride+1;I<Points.Num()-Stride-1;++I)
        Normals[I]=FVector(Points[I-1].Z-Points[I+1].Z,Points[I-Stride].Z-Points[I+Stride].Z,2*Pitch).GetSafeNormal();
    Mesh.UpdateMeshSection(0,Points,Normals,{},Surface,{});
}
