#include <stdlib.h>
#include <math.h>
#include <stdio.h>
#include "bms.c"
// Host experiment only. Each contiguous window starts with empty history.
void scan(int n,double *t,double *v,double *i,double *temp,int *code){
 Bms a={0}; int valid=0,starts=0,breaks=0,updates=0,anchors=0; double next=0; int minI=6000,maxI=0;
 for(int j=1;j<n;j++){
 double gap=t[j]-t[j-1];
 if(!(gap>=0 && gap<=15 && isfinite(temp[j]+temp[j-1]+i[j]+i[j-1]+v[j]+v[j-1]))){
 a=(Bms){0}; next=t[j]; breaks++;continue;}
 if(!gap) continue;
 if(next<t[j-1])next=t[j-1];
 for(;next<=t[j];next+=.1){
 double w=(next-t[j-1])/gap;
 #define rd(x) (x[j-1]+w*(x[j]-x[j-1]))
 int mv=lround(1000*rd(v)),ma=lround(1000*rd(i)),c=lround(10*rd(temp));
 Sample s={.mv={mv,mv,mv,mv},.stack=4*mv,.ma=ma,.dc={c,c,250}};
 // Exhaustively screen contiguous firmware-eligible windows. Never carry state across a fault.
 if(!a.window.active){minI=6000;maxI=0;}
 int prev=a.loaded_mAh;  step(&a,&s,a.now+100,0,0);
 if(a.faults){if(a.baseline)starts++;a=(Bms){0};}
 else if(a.window.active){
    if(-ma<minI)minI=-ma;
    if(-ma>maxI)maxI=-ma;
    if(a.loaded_mAh && !prev){
      valid++;printf("step,%.2f,%d,%u,%d,%d,%d,%u\n",next,code[j],reported_capacity(&a),soh_permille(&a),minI,maxI,a.health_source);
    }
 }
 }
 }
 printf("end,%d,%d,%d,%d,%d\n",valid,updates,anchors,starts,breaks);
}
int main(){int n;while(fread(&n,4,1,stdin)==1){
 double *p=malloc(n*4*sizeof(double)); int *q=malloc(n*sizeof(int));
 if(fread(p,8,4*n,stdin)!=4*n||fread(q,4,n,stdin)!=n)return 1;
 scan(n,p,p+n,p+2*n,p+3*n,q);free(p);free(q);}
}
