#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include <cmath>
#include <algorithm>
#include <iostream>
using TCHAR=char16_t;using int32=int32_t;using int64=int64_t;
#define BACKYARDMMO_API
#define TEXT(L) u##L
class FString:public std::u16string{
public:using std::u16string::u16string;FString(const std::u16string& Text):std::u16string(Text){}
 bool IsEmpty()const{return empty();}int32 Len()const{return static_cast<int32>(size());}void Reset(){clear();}FString&AppendChar(TCHAR C){push_back(C);return *this;}
 FString ToLower()const{FString Value=*this;for(auto& C:Value)if(C>=u'A'&&C<=u'Z')C+=u'a'-u'A';return Value;}
 FString TrimStartAndEnd()const{size_t A=0,B=size();while(A<B&&(*this)[A]<=u' ')++A;while(B>A&&(*this)[B-1]<=u' ')--B;return substr(A,B-A);}
};
template<class T>struct TArray:public std::vector<T>{using std::vector<T>::vector;void Add(const T& V){this->push_back(V);}int32 Num()const{return static_cast<int32>(this->size());}bool IsEmpty()const{return this->empty();}};
struct FMath{template<class T>static T Max(T A,T B){return std::max(A,B);}static bool IsFinite(double V){return std::isfinite(V);}static double FloorToDouble(double V){return std::floor(V);}};
