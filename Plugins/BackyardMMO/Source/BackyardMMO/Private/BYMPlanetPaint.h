#pragma once

#include "BYMPlanetProjection.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/RenderingCommon.h"
#include "Rendering/SlateRenderer.h"
#include "Rendering/SlateResourceHandle.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"

namespace BYMPlanet
{
    // Transformed triangles keep the disc, its lighting and the original grass
    // texture in Slate's own clipping/DPI space. No render target or scene capture.
    struct FMesh
    {
        const FGeometry& Geometry;
        FSlateWindowElementList& Elements;
        FLinearColor Tint;
        TArray<FSlateVertex> Vertices;
        TArray<SlateIndex> Indices;
        // The HUD keeps brush addresses stable. Re-resolve once per distinct
        // texture per paint, allowing the editor to reimport between frames.
        TMap<const FSlateBrush*, FSlateResourceHandle> Handles;

        FMesh(const FGeometry& InGeometry, FSlateWindowElementList& InElements, const FLinearColor& InTint)
            : Geometry(InGeometry), Elements(InElements), Tint(InTint) {}

        void Vertex(const FVector2D& P, const FLinearColor& Color, double U = .5, double V = .5)
        {
            Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(
                Geometry.GetAccumulatedRenderTransform(), FVector2f(P), FVector2f(float(U),float(V)),
                (Color * Tint).ToFColor(true), FColor::White));
        }

        void Quad(int32 A, int32 B, int32 C, int32 D)
        {
            Indices.Add(SlateIndex(A)); Indices.Add(SlateIndex(B)); Indices.Add(SlateIndex(C));
            Indices.Add(SlateIndex(A)); Indices.Add(SlateIndex(C)); Indices.Add(SlateIndex(D));
        }

        void Flush(int32 Layer, const FSlateBrush* Brush = nullptr)
        {
            if (Indices.IsEmpty()) return;
            FSlateRenderer* SlateRenderer = FSlateApplication::IsInitialized() ? FSlateApplication::Get().GetRenderer() : nullptr;
            if (SlateRenderer)
            {
                if (!Brush) Brush = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
                if (!Handles.Contains(Brush))
                    Handles.Add(Brush, SlateRenderer->GetResourceHandle(*Brush, FVector2f(1.f,1.f), 1.f));
                FSlateDrawElement::MakeCustomVerts(Elements, Layer, Handles.FindChecked(Brush),
                    Vertices, Indices, nullptr, 0, 0, ESlateDrawEffect::None);
            }
            Vertices.Reset();
            Indices.Reset();
        }

        void Band(const FVector2D& P, const FVector2D& Radius, double Inner, double Outer,
            FLinearColor Start, FLinearColor End, int32 Steps = 128, double Angle = 0.)
        {
            const double C = std::cos(Angle), S = std::sin(Angle);
            for (int32 I=0; I<=Steps; ++I)
            {
                const double A=4.*HalfPi*I/Steps, X=std::cos(A)*Radius.X, Y=std::sin(A)*Radius.Y;
                const FVector2D Direction(X*C-Y*S, Y*C+X*S);
                const int32 N=Vertices.Num();
                Vertex(P+Direction*Inner,Start);
                Vertex(P+Direction*Outer,End);
                if (I) Quad(N-2,N-1,N+1,N);
            }
        }

        void Glow(const FVector2D& P, double W, double H, FLinearColor Color, int32 Steps = 36, double Angle = 0.)
        {
            FLinearColor Clear = Color;
            Clear.A = 0.f;
            Band(P,FVector2D(W,H),0.,1.,Color,Clear,Steps,Angle);
        }

        // Every patch terminates exactly at a texture boundary. The imported
        // source is clamped, so UVs outside [0,1] would smear at tile edges.
        void Surface(const FView& View, const FVector2D& Center, const FSlateBrush* Grass,
            int32 Layer, double Time)
        {
            constexpr double Tile = 1200., StepX = 40., StepY = 24.;
            const FVector2D Min = Center - View.Extent, Max = Center + View.Extent;
            const double Drift = Time * .085;
            for (double TY=std::floor(Min.Y/Tile)*Tile; TY<Max.Y; TY+=Tile)
                for (double TX=std::floor(Min.X/Tile)*Tile; TX<Max.X; TX+=Tile)
                {
                    const int32 X0=FMath::Max(0,int32(std::floor((Min.X-TX)/StepX)));
                    const int32 Y0=FMath::Max(0,int32(std::floor((Min.Y-TY)/StepY)));
                    const int32 X1=FMath::Min(30,int32(std::ceil((Max.X-TX)/StepX)));
                    const int32 Y1=FMath::Min(50,int32(std::ceil((Max.Y-TY)/StepY)));
                    const int32 Stride=X1-X0+1;
                    for (int32 J=Y0; J<=Y1; ++J)
                        for (int32 I=X0; I<=X1; ++I)
                        {
                            const FVector2D Delta=FVector2D(TX+I*StepX,TY+J*StepY)-Center;
                            const double X=Delta.X/View.Extent.X, Y=Delta.Y/View.Extent.Y;
                            const double R=View.Distance(Delta);
                            const double Depth=std::cos(HalfPi*FMath::Min(1.,R));
                            const double Shade=.5+.5*std::sin(5.*X+3.*Y+Drift+std::sin(8.*Y-Drift));
                            const float Light=float(FMath::Clamp(.57+.43*Depth-.32*Y-.14*X-.1*Shade,.24,1.));
                            FLinearColor Color = Grass ? FLinearColor(Light,Light,Light) : FLinearColor(.12f*Light,.31f*Light,.035f*Light);
                            const int32 N=Vertices.Num();
                            Vertex(View.Project(Delta),Color,I/30.,J/50.);
                            if (I>X0 && J>Y0 && R<1.10) Quad(N-Stride-1,N-Stride,N,N-1);
                        }
                }
            Flush(Layer,Grass);
        }

        void Sky(const FView& View, const FVector2D& Size, const FVector2D& Center, double Time, int32 Layer)
        {
            const FLinearColor Night(.0015f,.0025f,.009f), Dusk(.016f,.035f,.082f);
            Vertex(FVector2D(0,0),Night); Vertex(FVector2D(Size.X,0),Night);
            Vertex(Size,Dusk); Vertex(FVector2D(0,Size.Y),Dusk);
            Quad(0,1,2,3);
            Glow(FVector2D(.73*Size.X,.31*Size.Y),.55*Size.X,.25*Size.Y,FLinearColor(.04f,.09f,.19f,.45f),64,-.22);
            Glow(FVector2D(.15*Size.X,.22*Size.Y),.40*Size.X,.27*Size.Y,FLinearColor(.08f,.035f,.068f,.38f));
            for (int32 I=1; I<=185; ++I)
            {
                const double Parallax = .001 + (I%3)*.0015;
                const double X=I*.754877666-Center.X*Parallax/Size.X+Time*.0004;
                const double Y=I*.569840291-Center.Y*Parallax/Size.Y;
                const FVector2D P((X-std::floor(X))*Size.X,(Y-std::floor(Y))*Size.Y);
                const float Pulse=float(.57+.32*std::sin(Time*(.8+.13*(I%7))+I*23.));
                const double R=.75+(I%5)*.24;
                Glow(P,R,R,FLinearColor(.7f,.87f,1.f,Pulse),6);
                if (I%17==0)
                {
                    Glow(P,5.,.8,FLinearColor(.45f,.74f,1.f,Pulse*.6f),4);
                    Glow(P,.8,4.,FLinearColor(.75f,.89f,1.f,Pulse*.8f),4);
                }
            }
            const double Streak=std::fmod(Time+5.,13.);
            if(Streak<1.25)
            {
                const double T=Streak/1.25;
                const FVector2D P(Size.X*(.92-.25*T),Size.Y*(.025+.12*T));
                const float Fade=float(std::sin(T*2.*HalfPi));
                Glow(P,Size.X*.044,1.4,FLinearColor(.55f,.79f,1.f,.52f*Fade),8,-.25);
                Glow(P,4.,3.,FLinearColor(.84f,.93f,1.f,Fade),10);
            }
            Band(View.Pivot,View.Radius,.995,1.115,FLinearColor(.12f,.43f,1.f,.32f),FLinearColor(.05f,.18f,.65f,0.),192);
            Band(View.Pivot,View.Radius,.995,1.029,FLinearColor(.34f,.79f,1.f,.9f),FLinearColor(.1f,.48f,1.f,0.),192);
            Flush(Layer);
        }

        void Atmosphere(const FView& View, double Time, int32 Layer)
        {
            Band(View.Pivot,View.Radius,.89,.985,FLinearColor(.07f,.31f,.52f,0.f),FLinearColor(.16f,.49f,.83f,.38f),192);
            Band(View.Pivot,View.Radius,.985,1.,FLinearColor(.16f,.49f,.83f,.38f),FLinearColor(.81f,.97f,1.f,.96f),192);
            Band(View.Pivot,View.Radius,1.,1.005,FLinearColor(.88f,.98f,1.f,.95f),FLinearColor(.57f,.91f,1.f,0.f),192);
            const double Angle=-1.925+.037*std::sin(Time*.079);
            const FVector2D Sun=View.Pivot+FVector2D(View.Radius.X*std::cos(Angle),View.Radius.Y*std::sin(Angle));
            const double R=View.Radius.Y*(.95+.025*std::sin(Time*1.7));
            Glow(Sun,.49*R,.40*R,FLinearColor(1.f,.43f,.04f,.36f),72);
            Glow(Sun,.28*R,.24*R,FLinearColor(1.f,.63f,.06f,.52f),64);
            Glow(Sun,.16*R,.16*R,FLinearColor(1.f,.86f,.31f,.94f),64);
            Glow(Sun,.46*R,.028*R,FLinearColor(1.f,.87f,.45f,.68f),48,-.19);
            for (int32 I=0; I<6; ++I)
                Glow(Sun,R*(.13+.04*std::sin(Time*.38+I*5.)),.006*R,FLinearColor(1.f,1.f,.78f,.68f),8,Time*.021+I*.524);
            Glow(Sun,.067*R,.067*R,FLinearColor(1.f,1.f,.90f,1.f));
            Band(Sun,FVector2D(.026*R,.026*R),0.,1.,FLinearColor::White,FLinearColor(1.f,1.f,.88f,.92f),32);
            for (int32 I=1; I<4; ++I)
            {
                const FVector2D P=Sun+(Sun-View.Pivot)*(.091*I);
                Glow(P,.018*R*I,.018*R*I,FLinearColor(1.f,.32f,.035f,.23f),24);
            }
            Flush(Layer);
        }
    };
}
