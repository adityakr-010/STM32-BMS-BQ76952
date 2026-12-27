#include "bms.h"
#include <stdio.h>
int main(int argc, char **argv) {
    FILE *log=argc>1?fopen(argv[1],"wb"):NULL;
    if(argc>1&&!log)return 1;
    Bms b={0}; int x[3],n=0,first=-1,q=0,h=-1,limit=0,last=-1,last_h=-1,source=0;
    while(fread(x,sizeof(x),1,stdin)==1){
        Sample s={.mv={x[0],x[0],x[0],x[0]},.stack=4*x[0],.ma=x[1],.dc={x[2],x[2],250}};
        step(&b,&s,n++*100,false,false);
        if(log){
            int state[]={soc_permille(&b),b.charge_ma,b.discharge_ma,b.peak_ma,b.charge_mw,b.discharge_mw,b.peak_mw,b.faults,b.mode,b.mask,b.h.capacity};
            if(fwrite(state,sizeof state,1,log)!=1)return 2;
        }
        if (b.faults) break;
        if(soh_permille(&b)>=0){last=n-1;last_h=soh_permille(&b);}
        if(first<0 && soh_permille(&b)>=0){
            first=n-1;
            h=soh_permille(&b);
#ifdef BASE
            q=b.h.capacity;
#else
            q=reported_capacity(&b);
#endif
            limit=b.discharge_ma;
#ifdef OLD
            source=b.loaded_mAh?2:1;
#else
            source=b.loaded_mAh?b.health_source:1;
#endif
        }
    }
    printf("%d %d %d %u %d %d %d %d %d\n",first,h,q,b.faults,n,limit,last,last_h,source);
}
