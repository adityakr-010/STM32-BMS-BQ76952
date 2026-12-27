#include "bms.h"
#include "cal.h"
#include <stdio.h>
int main(){for(int mode=0;mode<2;mode++)for(int k=0;k<=100;k++){int t=mode?150+k*3:230; if(t>=450)continue; int z=mode?50:k; int v=OCV_MV[1][z]; if(v<=3000)continue; Bms b={0}; Sample s={0}; for(int i=0;i<4;i++)s.mv[i]=v; s.stack=4*v; for(int i=0;i<3;i++)s.dc[i]=t; for(int i=0;i<=6001;i++)step(&b,&s,i*100,0,0); printf("%d,%d,%d,%d,%d,%d,%d\n",mode,z,t,b.charge_ma,b.discharge_ma,b.discharge_mw,soc_permille(&b));}}