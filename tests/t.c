#include <windows.h>
#include <stdio.h>
int main(int c,char**v){ HMODULE m=LoadLibraryA(v[1]); int(*f)(void)=m?(void*)GetProcAddress(m,"f"):0; if(!f){printf("LOAD FAILED %lu\n",GetLastError());return 1;}
 const unsigned char*d=(void*)GetProcAddress(m,"f"); long long sum=0; MEMORY_BASIC_INFORMATION i; char*p=(char*)m; while(VirtualQuery(p,&i,sizeof i)&&i.AllocationBase==(void*)m){ if(i.State==MEM_COMMIT&&!(i.Protect&PAGE_GUARD)) for(size_t k=0;k<i.RegionSize;k+=512) sum+=((volatile unsigned char*)i.BaseAddress)[k]; p+=i.RegionSize; }
 char*r=sizeof(void*)==8?VirtualAlloc(0,1ull<<40,MEM_RESERVE,PAGE_NOACCESS):0; int ok=1; if(r){ char*q=VirtualAlloc(r+(1ull<<39),65536,MEM_COMMIT,PAGE_READWRITE); ok=q&&(q[5]=7)==7; MEMORY_BASIC_INFORMATION x; VirtualQuery(r,&x,sizeof x); ok&=x.State==MEM_RESERVE; VirtualQuery(q,&x,sizeof x); ok&=x.State==MEM_COMMIT&&x.RegionSize==65536; }
 DWORD old; unsigned char*w=(unsigned char*)f; VirtualProtect(w,1,PAGE_EXECUTE_READWRITE,&old); unsigned char o=w[0]; w[0]=0xcc; int own=w[0]==0xcc; w[0]=o; VirtualProtect(w,1,old,&old);
 printf("f=%d sum=%lld reserve=%s ok=%d own copy on write=%d\n",f(),sum,r?"1TB":"no",ok,own); fflush(stdout); if(c>2)Sleep(atoi(v[2])*1000); return 0; }
