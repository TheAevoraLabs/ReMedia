#pragma once
#include <cstring>
#include <cstdio>
namespace remedia {
inline bool affected(const char* s){
 if(!s||strncmp(s,"ReCaver ",8))return false;
 unsigned major=0,minor=0;int used=0;
 if(sscanf(s+8,"%u.%u%n",&major,&minor,&used)!=2||used<3)return false;
 const char tail=s[8+used];if(tail!=' '&&tail!='.'&&tail!='\0'&&tail!='-')return false;
 return major==1&&minor<=4;
}
}
