#include <windows.h>
__attribute__((section(".rdata"))) const unsigned char data[60*1024*1024]={1,2,3,4,5}; const void *const table[4096]={[0 ... 4095]=data};
__declspec(dllexport) int f(void){return data[4]+(table[7]==data);} BOOL WINAPI DllMain(HINSTANCE h,DWORD r,void*p){return TRUE;}
