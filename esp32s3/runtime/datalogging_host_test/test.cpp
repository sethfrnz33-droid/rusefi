#include <cassert>
#include <cstring>
#include <clocale>
#include <cstdio>
#include <cwchar>
#include "datalogging.h"
int main(){
    struct { char before = 'L'; char b[8]; char after = 'R'; } data;
    Logging log("test",data.b,sizeof(data.b));
    log.appendPrintf("%s", "abc"); assert(log.loggingSize()==3 && std::strcmp(data.b,"abc")==0);
    log.appendPrintf("%s", "DEFG"); assert(log.loggingSize()==7 && std::strcmp(data.b,"abcDEFG")==0);
    log.appendPrintf("%d", 12345); assert(log.remainingSize()==1 && std::strcmp(data.b,"abcDEFG")==0);
    log.reset(); log.appendPrintf("%s", "0123456789012"); assert(log.loggingSize()==7 && std::strcmp(data.b,"0123456")==0);
    log.append("X"); assert(log.remainingSize()==1 && std::strcmp(data.b,"0123456")==0);
    assert(data.before=='L' && data.after=='R');
    log.reset(); log.appendPrintf("%s","ok"); std::setlocale(LC_CTYPE,"C"); log.appendPrintf("%lc",(wint_t)0x100); assert(log.loggingSize()==2 && std::strcmp(data.b,"ok")==0);
    std::puts("PASS: exact-fit, truncation, repeated append, reset, guards, encoding failure");
}
