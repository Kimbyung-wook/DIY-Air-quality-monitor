/* 격자 라우터 (0.1 mm, 겹침을 허용한 뒤 값을 올려 풀어 가는 PathFinder 방식). route_pcb.py가 컴파일하고 부름.
 * 입력: W H L NN NW / 폭 반지름 NW개 / 묶음마다: 기본 폭 번호, 좁힌 폭 번호, 판(plane) 여부 / 도형 (묶음 층 종류 x0 y0 x1 y1 r 간격 그룹 구멍반지름)
 * 종류 0 = SMD 패드, 1 = 구멍 패드, 2 = 막힘 (구리 간격), 3 = 금지 영역 (간격 0), 4 = 비도금 구멍
 * 출력: V 묶음 x y | S 묶음 층 폭번호 x0 y0 x1 y1 | U 묶음 그룹 (못 이음) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define G 0.1
#define CLR 0.2
#define VR 0.3
#define VH 0.15
#define H2H 0.45
#define EPS 0.012
#define MAXW 6
typedef struct {int net,lay,kind,grp; double x0,y0,x1,y1,r,clr,hole;} Shape;
typedef struct {int c; unsigned char l,w,via;} Cell;   /* 지나간 칸 */
static int W,H,L,NN,NW,N,NS; static double hw[MAXW];
static Shape *sh; static int *mainw,*neck,*plane;
static int *own[MAXW][4],*ownv; static unsigned short *occ[MAXW][4],*occv; static float *hist[4],*histv;
static Cell **path; static int *plen; static int *unr;
static int *mark; static int mk=0;
static double sdist(Shape*s,double x,double y){double dx=fmax(fmax(s->x0-x,x-s->x1),0),dy=fmax(fmax(s->y0-y,y-s->y1),0);
  double d=sqrt(dx*dx+dy*dy); if(d==0){d=-fmin(fmin(x-s->x0,s->x1-x),fmin(y-s->y0,s->y1-y));} return d-s->r;}
static void claim(int*a,int c,int net){ if(a[c]==0)a[c]=net; else if(a[c]!=net)a[c]=-1; }
static void statics(void){
  for(int i=0;i<NS;i++){Shape*s=&sh[i]; double R=1.3+s->r; int cx0=(int)((s->x0-R)/G),cx1=(int)((s->x1+R)/G)+1,cy0=(int)((s->y0-R)/G),cy1=(int)((s->y1+R)/G)+1;
    if(cx0<0)cx0=0; if(cy0<0)cy0=0; if(cx1>=W)cx1=W-1; if(cy1>=H)cy1=H-1;
    int id=s->kind<=1&&s->net>0?s->net:-1;
    for(int y=cy0;y<=cy1;y++)for(int x=cx0;x<=cx1;x++){int c=y*W+x; double d=sdist(s,x*G,y*G);
      for(int l=0;l<L;l++){ if(!(s->lay>>l&1))continue;
        for(int w=0;w<NW;w++) if(d<hw[w]+s->clr+(s->kind==3?0:EPS)) claim(own[w][l],c,id);
      }
      double vd=VR+s->clr+(s->kind==3?0:EPS);
      if(s->kind==0){ if(d<VR+0.05)claim(ownv,c,-1); else if(d<vd)claim(ownv,c,id);}        /* 패드 위 비아 금지 (땜납이 빠짐) */
      else if(d<vd)claim(ownv,c,s->kind==1?-1:-1);
      if(s->hole>0){double hx=(s->x0+s->x1)/2,hy=(s->y0+s->y1)/2; if(hypot(x*G-hx,y*G-hy)<s->hole+VH+H2H+EPS)claim(ownv,c,-1);}
    }}
}
static int DN[MAXW][MAXW+1],*DO[MAXW][MAXW+1],VN[MAXW+1],*VO[MAXW+1];
static int disc(double r,int**o){int n=0,k=(int)(r/G)+1; *o=malloc(sizeof(int)*(2*k+1)*(2*k+1)*2); for(int y=-k;y<=k;y++)for(int x=-k;x<=k;x++)if(hypot(x*G,y*G)<r-1e-9){(*o)[2*n]=x;(*o)[2*n+1]=y;n++;} return n;}
static void stamp1(unsigned short*a,int c,int n,int*o,int d){int cx=c%W,cy=c/W; for(int i=0;i<n;i++){int x=cx+o[2*i],y=cy+o[2*i+1]; if(x<0||y<0||x>=W||y>=H)continue; int q=y*W+x; if(mark[q]==mk)continue; mark[q]=mk; a[q]+=d;}}
static void stamp(int net,int d){ Cell*p=path[net]; int n=plen[net];
  for(int l=0;l<L;l++)for(int w=0;w<NW;w++){mk++; for(int i=0;i<n;i++){ if(p[i].via)stamp1(occ[w][l],p[i].c,VN[w],VO[w],d); else if(p[i].l==l)stamp1(occ[w][l],p[i].c,DN[p[i].w][w],DO[p[i].w][w],d);}}
  for(int l=0;l<L;l++){mk++; for(int i=0;i<n;i++) if(!p[i].via&&p[i].l==l)stamp1(occv,p[i].c,VN[p[i].w],VO[p[i].w],d);}
  mk++; for(int i=0;i<n;i++) if(p[i].via)stamp1(occv,p[i].c,VN[MAXW],VO[MAXW],d);
}
/* 힙 */
static int *hp; static float *hk; static int hn;
static void push(int v,float k){int i=++hn; while(i>1&&hk[i/2]>k){hk[i]=hk[i/2];hp[i]=hp[i/2];i/=2;} hk[i]=k;hp[i]=v;}
static int pop(float*k){int v=hp[1];*k=hk[1]; float kk=hk[hn];int vv=hp[hn];hn--; int i=1; while(2*i<=hn){int j=2*i; if(j<hn&&hk[j+1]<hk[j])j++; if(hk[j]>=kk)break; hk[i]=hk[j];hp[i]=hp[j];i=j;} hk[i]=kk;hp[i]=vv; return v;}
static float *dist; static int *from; static unsigned char *dirn; static int *seen; static int sk=0; static unsigned char *tgt; static int *ownvia; static int ok_=0;
static const int DX[8]={1,1,0,-1,-1,-1,0,1},DY[8]={0,1,1,1,0,-1,-1,-1};
static int hard=0; static double pres=0.5; static double VIAC=12,TURN=0.6,WRONG=1.3,NECK=2.5;
static float cellcost(int net,int l,int c,int*pw){ int w=mainw[net],o=own[w][l][c]; double m=1;
  if(o!=0&&o!=net){w=neck[net];o=own[w][l][c]; if(o!=0&&o!=net)return -1; m=NECK;}
  if(hard&&occ[w][l][c]){w=neck[net];o=own[w][l][c];m=NECK; if((o!=0&&o!=net)||occ[w][l][c])return -1;}
  *pw=w; return (float)(m*(1+hist[l][c])*(1+pres*occ[w][l][c])); }
static int *glist; /* 그룹 */
static void addp(int net,Cell q){ if(plen[net]%4096==0)path[net]=realloc(path[net],sizeof(Cell)*(plen[net]+4096)); path[net][plen[net]++]=q; }
static void padcells(Shape*s,void(*f)(int,int),int arg){ (void)arg; int any=0; double in=0.1;
  while(!any&&in>-0.06){ int cx0=(int)(s->x0/G)-12,cx1=(int)(s->x1/G)+12,cy0=(int)(s->y0/G)-12,cy1=(int)(s->y1/G)+12;
    for(int y=cy0<0?0:cy0;y<=cy1&&y<H;y++)for(int x=cx0<0?0:cx0;x<=cx1&&x<W;x++) if(sdist(s,x*G,y*G)<=-in){any=1; for(int l=0;l<L;l++)if(s->lay>>l&1)f(l,y*W+x);}
    in-=0.05; } }
static int *src; static int nsrc;
static void fsrc(int l,int c){src[nsrc++]=l*N+c;}
static int curt; static void ftgt(int l,int c){tgt[l*N+c]=curt;}
static double bx0,bx1,by0,by1; static void fbox(int l,int c){(void)l;int x=c%W,y=c/W;if(x<bx0)bx0=x;if(x>bx1)bx1=x;if(y<by0)by0=y;if(y>by1)by1=y;}
static float hh(int c){double x=c%W,y=c/W,dx=fmax(fmax(bx0-x,x-bx1),0),dy=fmax(fmax(by0-y,y-by1),0);return (float)(fmax(dx,dy)+0.4142*fmin(dx,dy));}
static int route(int net,int*grp,int ng){ /* grp: 그룹 번호들 */
  plen[net]=0; int fail=0; unsigned char*done=calloc(ng,1); ok_++; nsrc=0;
  int pl=plane[net]&&!hard;
  for(int round=0;round<ng;round++){
    if(!pl){ if(round==0){ done[0]=1; for(int i=0;i<NS;i++)if(sh[i].net==net&&sh[i].grp==grp[0]&&sh[i].kind<=1)padcells(&sh[i],fsrc,0); continue; } }
    else { /* 판이 있는 묶음: 그룹마다 가까운 비아나 구멍 패드까지 */
      if(done[round])continue; int tht=0; for(int i=0;i<NS;i++)if(sh[i].net==net&&sh[i].grp==grp[round]&&sh[i].kind==1)tht=1; done[round]=1; if(tht)continue;
      nsrc=0; for(int i=0;i<NS;i++)if(sh[i].net==net&&sh[i].grp==grp[round]&&sh[i].kind<=1)padcells(&sh[i],fsrc,0); }
    int left=0; bx0=by0=1e9;bx1=by1=-1e9; if(!pl)for(int g=0;g<ng;g++)if(!done[g]){left++;curt=1;for(int i=0;i<NS;i++)if(sh[i].net==net&&sh[i].grp==grp[g]&&sh[i].kind<=1){padcells(&sh[i],ftgt,0);padcells(&sh[i],fbox,0);}}
    if(pl){bx0=by0=0;bx1=W;by1=H;}
    if(pl){curt=1;for(int i=0;i<NS;i++)if(sh[i].net==net&&sh[i].kind==1)padcells(&sh[i],ftgt,0);}
    if(!pl&&!left)break;
    sk++; hn=0; for(int i=0;i<nsrc;i++){int v=src[i]; if(seen[v]==sk)continue; seen[v]=sk; dist[v]=0;from[v]=-1;dirn[v]=9;push(v,hh(v%N));}
    int hit=-1; int maxh=N*L*4;
    while(hn){ float k; int v=pop(&k); if(k>dist[v]+hh(v%N)+1e-3)continue; int l=v/N,c=v%N; if(tgt[v]&&from[v]!=-1){hit=v;break;}
      if(pl&&from[v]!=-1&&dirn[v]==8){hit=v;break;}
      int cx=c%W,cy=c/W;
      for(int d=0;d<8;d++){int x=cx+DX[d],y=cy+DY[d]; if(x<0||y<0||x>=W||y>=H)continue; int q=y*W+x,u=l*N+q,w; float cc=cellcost(net,l,q,&w); if(cc<0)continue;
        double st=(d&1)?1.4142:1.0; int hz=(d%4==0),vt=(d%4==2); if((l==0&&vt)||(l==L-1&&hz))st*=WRONG;
        double nd=dist[v]+cc*st; if(dirn[v]<8&&dirn[v]!=d){int t=abs(dirn[v]-d);if(t>4)t=8-t;nd+=TURN*t;}
        if(seen[u]!=sk||nd<dist[u]-1e-4){seen[u]=sk;dist[u]=nd;from[u]=v;dirn[u]=d;if(hn<maxh)push(u,nd+hh(q));} }
      if((ownv[c]==0||ownv[c]==net)&&(ownvia[c]!=ok_)&&!(hard&&occv[c])){ double vc=VIAC*(1+histv[c])*(1+pres*occv[c]);
        for(int m=0;m<L;m++){if(m==l)continue; int w; if((own[neck[net]][m][c]!=0&&own[neck[net]][m][c]!=net)||(hard&&occ[neck[net]][m][c]))continue; (void)w; int u=m*N+c; double nd=dist[v]+vc; if(seen[u]!=sk||nd<dist[u]-1e-4){seen[u]=sk;dist[u]=nd;from[u]=v;dirn[u]=8;if(hn<maxh)push(u,nd+hh(c));}}}
    }
    if(pl){curt=0;for(int i=0;i<NS;i++)if(sh[i].net==net&&sh[i].kind==1)padcells(&sh[i],ftgt,0);}
    if(hit<0){ fail++; if(!pl){curt=0;for(int g=0;g<ng;g++)if(!done[g])for(int i=0;i<NS;i++)if(sh[i].net==net&&sh[i].grp==grp[g]&&sh[i].kind<=1)padcells(&sh[i],ftgt,0); fail=left; if(!hard)break; /* 다른 무리에서 새 나무 */ nsrc=0; for(int g=0;g<ng;g++)if(!done[g]){done[g]=1;for(int i=0;i<NS;i++)if(sh[i].net==net&&sh[i].grp==grp[g]&&sh[i].kind<=1)padcells(&sh[i],fsrc,0);break;}} continue; }
    int hl=hit/N,hc=hit%N; addp(net,(Cell){-1,0,0,0}); /* 구분자 */
    for(int v=hit;v!=-1;v=from[v]){int l=v/N,c=v%N,w; if(cellcost(net,l,c,&w)<0)w=neck[net]; addp(net,(Cell){c,l,w,0}); if(!pl)src[nsrc++]=v;
      if(from[v]!=-1&&from[v]/N!=l){addp(net,(Cell){c,l,w,1}); if(!pl)for(int m=0;m<L;m++)if(own[neck[net]][m][c]==0||own[neck[net]][m][c]==net)src[nsrc++]=m*N+c;
        int k=(int)((2*VH+H2H)/G)+1; for(int y=-k;y<=k;y++)for(int x=-k;x<=k;x++)if((x||y)&&hypot(x*G,y*G)<2*VH+H2H+EPS){int X=c%W+x,Y=c/W+y;if(X>=0&&Y>=0&&X<W&&Y<H)ownvia[Y*W+X]=ok_;}}}
    if(!pl){ for(int g=0;g<ng;g++)if(!done[g]){int in=0; for(int i=0;i<NS;i++)if(sh[i].net==net&&sh[i].grp==grp[g]&&sh[i].kind<=1&&(sh[i].lay>>hl&1)&&sdist(&sh[i],(hc%W)*G,(hc/W)*G)<=0.06)in=1;
        if(in){done[g]=1; curt=0; for(int i=0;i<NS;i++)if(sh[i].net==net&&sh[i].grp==grp[g]&&sh[i].kind<=1){padcells(&sh[i],ftgt,0);padcells(&sh[i],fsrc,0);}}} }
    else { /* 판: 새 비아도 다음 그룹의 목표가 됨은 생략 */ }
  }
  free(done); return fail;
}
static void fixsep(int net){ (void)net; }
int main(int ac,char**av){ FILE*f=fopen(av[1],"r"); int iters=atoi(av[3]); srand(ac>4?atoi(av[4]):1); if(ac>5)WRONG=atof(av[5]); if(ac>6)VIAC=atof(av[6]);
  if(fscanf(f,"%d %d %d %d %d",&W,&H,&L,&NN,&NW)!=5)return 1; N=W*H; for(int i=0;i<NW;i++)fscanf(f,"%lf",&hw[i]);
  mainw=calloc(NN+1,4);neck=calloc(NN+1,4);plane=calloc(NN+1,4); for(int i=1;i<=NN;i++)fscanf(f,"%d %d %d",&mainw[i],&neck[i],&plane[i]);
  fscanf(f,"%d",&NS); sh=malloc(sizeof(Shape)*NS); for(int i=0;i<NS;i++){Shape*s=&sh[i];fscanf(f,"%d %d %d %lf %lf %lf %lf %lf %lf %d %lf",&s->net,&s->lay,&s->kind,&s->x0,&s->y0,&s->x1,&s->y1,&s->r,&s->clr,&s->grp,&s->hole);} fclose(f);
  for(int l=0;l<L;l++){for(int w=0;w<NW;w++){own[w][l]=calloc(N,4);occ[w][l]=calloc(N,2);} hist[l]=calloc(N,4);} ownv=calloc(N,4);occv=calloc(N,2);histv=calloc(N,4);mark=calloc(N,4);ownvia=calloc(N,4);
  hp=malloc(4*(N*L*4+16));hk=malloc(4*(N*L*4+16));dist=malloc(4*N*L);from=malloc(4*N*L);dirn=malloc(N*L);seen=calloc(N*L,4);tgt=calloc(N*L,1);src=malloc(4*N*8);
  path=calloc(NN+1,sizeof(Cell*));plen=calloc(NN+1,4);unr=calloc(NN+1,4);
  statics();
  for(int a=0;a<NW;a++){for(int b=0;b<NW;b++)DN[a][b]=disc(hw[a]+hw[b]+CLR+EPS,&DO[a][b]); VN[a]=disc(hw[a]+VR+CLR+EPS,&VO[a]);} VN[MAXW]=disc(2*VR+CLR+EPS,&VO[MAXW]);
  int **grp=calloc(NN+1,sizeof(int*)),*ng=calloc(NN+1,4); for(int i=0;i<NS;i++){Shape*s=&sh[i]; if(s->kind>1||s->net<=0)continue; int n=s->net,k; for(k=0;k<ng[n];k++)if(grp[n][k]==s->grp)break; if(k==ng[n]){grp[n]=realloc(grp[n],4*(k+1));grp[n][k]=s->grp;ng[n]++;}}
  int *ord=malloc(4*NN),best=1<<30; Cell**bp=calloc(NN+1,sizeof(Cell*));int*bl=calloc(NN+1,4),*bu=calloc(NN+1,4); int *conf=calloc(NN+1,4); for(int i=1;i<=NN;i++)conf[i]=1;
  for(int it=0;it<iters;it++){
    int m=0; for(int i=1;i<=NN;i++)if(ng[i]>1&&conf[i])ord[m++]=i; for(int i=m-1;i>0;i--){int j=rand()%(i+1),t=ord[i];ord[i]=ord[j];ord[j]=t;}
    if(it==0){ /* 짧은 것 먼저가 아니라 무작위, 첫 판은 겹침을 거의 무시 */ }
    for(int i=0;i<m;i++){int n=ord[i]; stamp(n,-1); unr[n]=route(n,grp[n],ng[n]); int k=0; for(int j=0;j<plen[n];j++)if(path[n][j].c>=0)path[n][k++]=path[n][j]; else if(k){path[n][k++]=(Cell){-1,0,0,0};} /* 구분자 유지 */
      /* 구분자는 stamp에서 건너뛰도록 c=0,via=0,l=255 */ for(int j=0;j<k;j++)if(path[n][j].c<0){path[n][j].c=0;path[n][j].l=255;} plen[n]=k; stamp(n,1);}
    int tc=0,tu=0,len=0,nv=0,cn=0; for(int n=1;n<=NN;n++){ conf[n]=0; tu+=unr[n]; for(int j=0;j<plen[n];j++){Cell*q=&path[n][j]; if(q->l==255)continue; len++; if(q->via){nv++; if(occv[q->c]>1){conf[n]++;histv[q->c]+=0.6;}} else if(occ[q->w][q->l][q->c]>1){conf[n]++;hist[q->l][q->c]+=0.25;}} if(conf[n]){tc+=conf[n];cn++;} if(unr[n])conf[n]+=0; }
    int score=tu*100000+tc; if(score<best||(score==best)){best=score; for(int n=1;n<=NN;n++){bl[n]=plen[n];bu[n]=unr[n];bp[n]=realloc(bp[n],sizeof(Cell)*(plen[n]+1));memcpy(bp[n],path[n],sizeof(Cell)*plen[n]);}}
    if(it%10==0||!tc)fprintf(stderr,"%d: 못 이음 %d, 겹친 칸 %d (묶음 %d), 길이 %.0f mm, 비아 %d\n",it,tu,tc,cn,len*G,nv); fflush(stderr);
    if(!tc)break; pres=fmin(pres*1.15,400);
  }
  /* 남은 겹침: 겹친 묶음을 하나씩 빼고, 겹치지 않는 길만 허용해 다시 이음 */
  for(int n=1;n<=NN;n++){stamp(n,-1);} for(int n=1;n<=NN;n++){plen[n]=bl[n];path[n]=realloc(path[n],sizeof(Cell)*((plen[n]/4096+1)*4096));memcpy(path[n],bp[n],sizeof(Cell)*bl[n]);unr[n]=bu[n];stamp(n,1);}
  for(int n=1;n<=NN;n++)if(plane[n]==2){ stamp(n,-1); hard=1; unr[n]=route(n,grp[n],ng[n]); hard=0; for(int j=0;j<plen[n];j++)if(path[n][j].c<0){path[n][j].c=0;path[n][j].l=255;} stamp(n,1); fprintf(stderr,"GND 마무리: 따로 남은 무리 %d\n",unr[n]);}
  f=fopen(av[2],"w"); fprintf(f,"B %d\n",best);
  for(int n=1;n<=NN;n++){ if(unr[n])fprintf(f,"U %d %d\n",n,unr[n]); int cf=0; for(int j=0;j<plen[n];j++){Cell*q=&path[n][j]; if(q->l==255)continue; if(q->via?occv[q->c]>1:occ[q->w][q->l][q->c]>1){cf++; fprintf(f,"X %d %d %d %d\n",n,q->l,q->c%W,q->c/W);}}
    int p=-1; for(int j=0;j<plen[n];j++){Cell*q=&path[n][j]; if(q->l==255){p=-1;continue;} if(q->via){fprintf(f,"V %d %d %d\n",n,q->c%W,q->c/W);continue;}
      if(p>=0&&path[n][p].l==q->l&&path[n][p].c!=q->c){Cell*a=&path[n][p]; double ha=hw[a->w],hb=hw[q->w]; fprintf(f,"S %d %d %d %d %d %d %d\n",n,q->l,ha<hb?a->w:q->w,a->c%W,a->c/W,q->c%W,q->c/W);} p=j;} }
  fclose(f); return 0; }
