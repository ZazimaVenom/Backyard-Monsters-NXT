#include "BYMHostAdmin.h"
#include <cstdlib>
int Assertions=0;
#define CHECK(X) do{++Assertions;if(!(X)){std::cerr<<__LINE__<<": "<<#X<<'\n';std::exit(1);}}while(false)
int main()
{
    BYMHostAdmin::FCommand Command;FString Error;
    for(int32 Value=0;Value<32;++Value){FString Text=TEXT("announce first");Text.AppendChar(static_cast<TCHAR>(Value));Text+=TEXT("second");CHECK(!BYMHostAdmin::Parse(Text,Command,Error));CHECK(BYMHostAdmin::CleanText(Text,200)==TEXT("announce first second"));}
    for(int32 Value=127;Value<160;++Value){FString Text=TEXT("announce first");Text.AppendChar(static_cast<TCHAR>(Value));Text+=TEXT("second");CHECK(!BYMHostAdmin::Parse(Text,Command,Error));CHECK(BYMHostAdmin::CleanText(Text,200)==TEXT("announce first second"));}
    for(int32 Value:{0x2028,0x2029}){FString Text=TEXT("announce first");Text.AppendChar(static_cast<TCHAR>(Value));Text+=TEXT("second");CHECK(!BYMHostAdmin::Parse(Text,Command,Error));CHECK(BYMHostAdmin::CleanText(Text,200)==TEXT("announce first second"));}
    CHECK(BYMHostAdmin::Parse(TEXT("announce Café — 你好"),Command,Error));CHECK(BYMHostAdmin::JoinArguments(Command,0)==TEXT("Café — 你好"));CHECK(BYMHostAdmin::CleanText(TEXT("Café — 你好"),200)==TEXT("Café — 你好"));
    CHECK(!BYMHostAdmin::Parse(TEXT("ban Visitor \"   \""),Command,Error));
    std::cout<<Assertions<<" UTF-16 policy assertions passed\n";
}
