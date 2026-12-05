#pragma once
// Only used by check_planet_widget.py in a temporary C++ test build.
#include "CoreMinimal.h"
#include <map>
#include <array>
#include <filesystem>
#include <cassert>
#include <string>
#include <functional>
#include <chrono>
using uint16=uint16_t; using SlateIndex=uint16_t;
template<class T>using TFunction=std::function<T>;
template<class T>struct TAttribute {T V; std::function<T()> GetValue; T Get()const{return GetValue?GetValue():V;} TAttribute(){} TAttribute(T v):V(v){} };
template<class... Args>struct TDelegate {std::function<void(Args...)> Fn; template<class L>void BindLambda(L f){Fn=f;}void ExecuteIfBound(Args... args){if(Fn)Fn(args...);} };
#define DECLARE_DELEGATE_OneParam(name,T) using name=TDelegate<T>
#define DECLARE_DELEGATE_ThreeParams(name,T,U,V) using name=TDelegate<T,U,V>
#define SLATE_BEGIN_ARGS(name) struct FArguments {FArguments()
#define SLATE_END_ARGS() };
#define SLATE_ARGUMENT(T,field) T _##field;
#define SLATE_ATTRIBUTE(T,field) TAttribute<T> _##field;
#define SLATE_EVENT(T,field) T _##field;
struct FVector2f {float X=0,Y=0; FVector2f()=default;FVector2f(float x,float y):X(x),Y(y){} explicit FVector2f(FVector2D p):X(p.X),Y(p.Y){} FVector2f operator+(FVector2f t)const{return {X+t.X,Y+t.Y};}FVector2f operator-(FVector2f t)const{return {X-t.X,Y-t.Y};} FVector2f operator*(float t)const{return {X*t,Y*t};} };
struct FVector4f {float X=0,Y=0,Z=0,W=0;FVector4f(float a,float b,float c,float d):X(a),Y(b),Z(c),W(d){}};
struct FBox2f {FVector2f Min,Max;FBox2f(FVector2f a={0,0},FVector2f b={1,1}):Min(a),Max(b){} };
struct FColor {uint8 R=255,G=255,B=255,A=255; static const FColor White;FColor()=default;FColor(uint8 r,uint8 g,uint8 b,uint8 a=255):R(r),G(g),B(b),A(a){} };
inline const FColor FColor::White{};
struct FLinearColor {float R=1,G=1,B=1,A=1; static const FLinearColor White,Black,Transparent;FLinearColor()=default;FLinearColor(float r,float g,float b,float a=1):R(r),G(g),B(b),A(a){}
 FLinearColor operator*(FLinearColor c)const{return {R*c.R,G*c.G,B*c.B,A*c.A};} FLinearColor operator*(float t)const{return {R*t,G*t,B*t,A*t};} FLinearColor operator+(FLinearColor c)const{return {R+c.R,G+c.G,B+c.B,A+c.A};} FLinearColor operator-(FLinearColor c)const{return {R-c.R,G-c.G,B-c.B,A-c.A};}
 FColor ToFColor(bool srgb)const{auto m=[=](float x)->uint8{return std::lround(255*std::pow(std::clamp(x,0.f,1.f),srgb?1/2.2f:1.f));};return {m(R),m(G),m(B),uint8(std::lround(255*std::clamp(A,0.f,1.f)))};} FColor ToFColorSRGB()const{return ToFColor(true);}
};
inline const FLinearColor FLinearColor::White{},FLinearColor::Black{0,0,0},FLinearColor::Transparent{0,0,0,0};
struct FText {FString S;static FText FromString(FString s){return {s};}};
struct FSlateFontInfo {int Size=10;};
struct FSlateBrush {FString Path;FBox2f UV;FVector2D Ext;const void*GetResourceObject()const{return this;}void SetUVRegion(FBox2f b){UV=b;}void SetImageSize(FVector2D p){Ext=p;}};
struct FSlateResourceHandle { FSlateBrush Brush; bool IsValid()const{return true;} };
struct FSlateFontMeasure {FVector2D Measure(FText t,FSlateFontInfo f,float scale=1)const{return {t.S.Len()*f.Size*.66*scale,f.Size*1.3*scale};}};
struct FSlateRenderer {FSlateFontMeasure*GetFontMeasureService(){static FSlateFontMeasure a;return &a;}FSlateResourceHandle GetResourceHandle(const FSlateBrush&b,FVector2f={},float=1){return {b};}};
struct FSlateApplication {static bool IsInitialized(){return true;}static FSlateApplication&Get(){static FSlateApplication s;return s;}FSlateRenderer*GetRenderer(){static FSlateRenderer r;return &r;} };
struct FCoreStyle {static FCoreStyle& Get(){static FCoreStyle s;return s;} const FSlateBrush*GetBrush(const char*)const{static FSlateBrush b; return &b;}};
struct FWidgetStyle {FLinearColor GetColorAndOpacityTint()const{return {};}};
struct FSlateLayoutTransform {FVector2D Pos;FSlateLayoutTransform(FVector2D p):Pos(p){}};
struct FSlateRenderTransform {};
struct FPaintGeometry {FVector2D Size,Pos;};
struct FGeometry { FVector2D Size,Offset;FVector2D GetLocalSize()const{return Size;}FVector2D AbsoluteToLocal(FVector2D p)const{return p-Offset;}FPaintGeometry ToPaintGeometry()const{return{Size,Offset};}FPaintGeometry ToPaintGeometry(FVector2D e,FSlateLayoutTransform t)const{return{e,t.Pos+Offset};}FSlateRenderTransform GetAccumulatedRenderTransform()const{return{};}};
struct FSlateRect{};
struct FPaintArgs{};
struct FCaptureLostEvent{};
struct FFocusEvent{};
enum class ESlateVertexRounding { Disabled,Enabled };
struct FSlateVertex {FVector2f Position;FColor Color;FVector2f UV;
 template<ESlateVertexRounding R>static FSlateVertex Make(const FSlateRenderTransform&,FVector2f p,FVector2f uv,FColor c,FColor s={}){return{p,c,uv};}
 template<ESlateVertexRounding R>static FSlateVertex Make(const FSlateRenderTransform&,FVector2f p,FVector4f uv,FColor c,FColor s={}){return{p,c,{uv.X,uv.Y}};}
};
enum class ESlateDrawEffect{None,NoPixelSnapping};
enum class EWidgetClipping{ClipToBounds};
enum class EInvalidateWidgetReason{Paint};
enum class EFocusCause{Mouse};
using FKey=int; namespace EKeys{enum Keys{Left=1,Right,Up,Down,A,D,W,S,LeftMouseButton,MiddleMouseButton,RightMouseButton,Home,End,Add,Subtract,Equals,Hyphen,PageUp,PageDown,SpaceBar,Escape,Zero,NumPadZero,One,Two,Three};}
struct FKeyEvent {FKey K=0;
 FKey GetKey()const{return K;}bool IsRepeat()const{return false;}};
struct FPointerEvent{FVector2D P;FKey K=EKeys::LeftMouseButton;float Delta=0;FKey GetEffectingButton()const{return K;}FVector2D GetScreenSpacePosition()const{return P;}float GetWheelDelta()const{return Delta;}};
struct FReply {bool OK=false;static FReply Handled(){return{true};}static FReply Unhandled(){return{};}template<class T>FReply&CaptureMouse(T t){return *this;}template<class T>FReply&SetUserFocus(T t,EFocusCause,bool){return *this;}FReply&ReleaseMouseCapture(){return *this;}};
struct FSlateWindowElementList {int Calls=0;int Boxes=0,Texts=0,Lines=0,Tris=0,Meshes=0;int MaxLayer=-1;
 void Add(int layer){++Calls;MaxLayer=std::max(MaxLayer,layer);}
};
struct SLeafWidget {virtual ~SLeafWidget()=default;virtual FVector2D ComputeDesiredSize(float)const{return{};}
 virtual void Tick(const FGeometry&,double,float){}
 virtual bool SupportsKeyboardFocus()const{return false;}
 virtual FReply OnKeyDown(const FGeometry&,const FKeyEvent&){return {};}
 virtual FReply OnKeyUp(const FGeometry&,const FKeyEvent&){return {};}
 virtual void OnFocusLost(const FFocusEvent&){}
 virtual int32 OnPaint(const FPaintArgs&,const FGeometry&,const FSlateRect&,FSlateWindowElementList&,int32,const FWidgetStyle&,bool)const{return 0;}
 virtual FReply OnMouseButtonDown(const FGeometry&,const FPointerEvent&){return {};}
 virtual FReply OnMouseButtonUp(const FGeometry&,const FPointerEvent&){return {};}
 virtual FReply OnMouseMove(const FGeometry&,const FPointerEvent&){return {};}
 virtual FReply OnMouseWheel(const FGeometry&,const FPointerEvent&){return {};}
 virtual void OnMouseCaptureLost(const FCaptureLostEvent&){} virtual void OnMouseLeave(const FPointerEvent&){} virtual FReply OnMouseButtonDoubleClick(const FGeometry&,const FPointerEvent&){return {};}
 void SetClipping(EWidgetClipping){}void Invalidate(EInvalidateWidgetReason){}bool HasMouseCapture()const{return true;}template<class T>T*SharedThis(T*t){return t;}
};
struct FSlateDrawElement {
 static void MakeBox(FSlateWindowElementList&l,int layer,FPaintGeometry g,const FSlateBrush*b,ESlateDrawEffect,FLinearColor col=FLinearColor::White){
 check(b&&std::isfinite(g.Size.X+g.Size.Y+g.Pos.X+g.Pos.Y+col.R+col.G+col.B+col.A));check(g.Size.X>=0&&g.Size.Y>=0);
 ++l.Boxes;l.Add(layer);}
 static void MakeText(FSlateWindowElementList&l,int layer,FPaintGeometry g,const FString&s,const FSlateFontInfo&f,ESlateDrawEffect,FLinearColor col){
 check(std::isfinite(g.Size.X+g.Size.Y+g.Pos.X+g.Pos.Y));++l.Texts;l.Add(layer);}
 static void MakeLines(FSlateWindowElementList&l,int layer,FPaintGeometry g,const TArray<FVector2f>&p,ESlateDrawEffect,FLinearColor col,bool,float w){
 for(auto pt:p)check(std::isfinite(pt.X+pt.Y));check(w>=0&&std::isfinite(w));++l.Lines;l.Add(layer);}
 static void MakeCustomVerts(FSlateWindowElementList&l,int layer,const FSlateResourceHandle& h,const TArray<FSlateVertex>&v,const TArray<SlateIndex>&i,void*,uint32,uint32,ESlateDrawEffect=ESlateDrawEffect::None){
 for(const auto& pt:v)
 {
     check(std::isfinite(pt.Position.X+pt.Position.Y+pt.UV.X+pt.UV.Y));
     check(pt.UV.X>=0 && pt.UV.X<=1 && pt.UV.Y>=0 && pt.UV.Y<=1);
 }
 check(v.size()<=65536 && i.size()%3==0);
 for(auto idx:i)check(idx<v.size());
 l.Tris+=i.size()/3;
 ++l.Meshes;
 l.Add(layer);
 }
};
