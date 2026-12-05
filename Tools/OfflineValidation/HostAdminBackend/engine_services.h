#pragma once
#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Containers/StringConv.h"
#include <limits>
#define UCLASS(...)
#define USTRUCT(...)
#define UPROPERTY(...)
#define GENERATED_BODY()
#define UE_LOG(...)
#define private public
class UBYMServerSubsystem;
class ABYMPlayerController;
class ABYMGameMode {};
enum ENetMode {NM_Standalone,NM_DedicatedServer,NM_ListenServer,NM_Client};
static double FixtureMonotonic=1000;
static int64 FixtureUnix=1806278400;
static bool FixtureGameThread=true;
static TArray<FString> FixtureLifecycleCalls;
inline bool IsInGameThread(){return FixtureGameThread;}
struct FPlatformTime{static double Seconds(){return FixtureMonotonic;}};
struct FDateTime{static FDateTime UtcNow(){return {};}int64 ToUnixTimestamp()const{return FixtureUnix;}int32 GetMillisecond()const{return 125;}};
struct FTSTicker{struct FDelegateHandle{bool IsValid()const{return false;}void Reset(){}};};
class UGameInstance{public:ABYMPlayerController* FirstLocal=nullptr;ABYMPlayerController* GetFirstLocalPlayerController()const{return FirstLocal;}UBYMServerSubsystem* Server=nullptr;template<class T>T* GetSubsystem()const{return static_cast<T*>(Server);}};
struct FPCReference{ABYMPlayerController* Value=nullptr;ABYMPlayerController* Get()const{return Value;}};
struct FConstPlayerControllerIterator{
 const TArray<FPCReference>* List=nullptr;int32 Index=0;
 explicit operator bool()const{return List&&List->IsValidIndex(Index);}
 FConstPlayerControllerIterator&operator++(){++Index;return *this;}
 const FPCReference* operator->()const{return &(*List)[Index];}
};
class UWorld{
public:bool GameWorld=true,HasMode=true;ENetMode NetMode=NM_ListenServer;TArray<FPCReference> Controllers;ABYMGameMode Mode;
 bool IsGameWorld()const{return GameWorld;}
 ENetMode GetNetMode()const{return NetMode;}
 template<class T>T* GetAuthGameMode()const{return HasMode?reinterpret_cast<T*>(const_cast<ABYMGameMode*>(&Mode)):nullptr;}
 FConstPlayerControllerIterator GetPlayerControllerIterator()const{return {&Controllers,0};}
};
class UGameInstanceSubsystem{
public:UWorld* World=nullptr;UGameInstance* GI=nullptr;
 virtual ~UGameInstanceSubsystem()=default;virtual void Deinitialize(){}
 UWorld* GetWorld()const{return World;}UGameInstance* GetGameInstance()const{return GI;}
};
class ABYMPlayerController{
public:bool Authority=true,Local=false,LocalPlayer=false,Menu=false;bool bAuthenticated=true;UWorld* World=nullptr;UGameInstance* GI=nullptr;
 FString AccountId,ConnectionKey,Status;int32 Kicks=0,Announcements=0;
 bool HasAuthority()const{return Authority;}bool IsLocalController()const{return Local;}void* GetLocalPlayer()const{return LocalPlayer?const_cast<ABYMPlayerController*>(this):nullptr;}
 bool IsMenuWorld()const{return Menu;}UWorld* GetWorld()const{return World;}UGameInstance* GetGameInstance()const{return GI;}
 FString GetAuthenticatedId()const{return AccountId;}FString GetServerConnectionKey()const{return ConnectionKey;}
 void AdminDisconnect(const FString& Reason){FixtureLifecycleCalls.Add(TEXT("kick"));++Kicks;Status=Reason;}
 void ClientStatus(const FString& Message){++Announcements;Status=Message;}
};
template<class T,class U>T* Cast(U* Value){return static_cast<T*>(Value);}
template<class T>bool IsValid(T* Value){return Value!=nullptr;}
struct FGuid{int32 Value=0;static FGuid NewGuid(){static int32 Next=0;return {++Next};}template<class T>FString ToString(T)const{return FString::Printf("fixture-id-%d",Value);}};
enum class EGuidFormats{Digits,DigitsWithHyphensLower};
namespace BYMPassword{inline void ClearString(FString& Text){Text.Reset();}}
