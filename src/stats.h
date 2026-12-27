static double elapsedTotal,slow[200000],peakMS,sectionMS[3];
static int measured,sectionN[3],peakTris;
static double triangles;
static int descending(const void *a,const void *b){
 double v=*(const double*)a-*(const double*)b;
 return v>0?-1:v<0?1:0;
}
static double lowFPS(double *d,int n){
 if(!n)return 0;
 qsort(d,n,sizeof(*d),descending);
 int k=(n+99)/100;double sum=0;
 for(int i=0;i<k;i++)sum+=d[i];
 return sum>0?k*1000./sum:0;
}
static void score(const Timing &t,int trial){
 int n=t.frames;double sections[3]={0},tri=0;int lengths[3]={0};
 for(int i=0;i<n;i++){
    double ms=Vault::spans[i];
    int k=i*3/n;
    sections[k]+=ms;lengths[k]++;
    if(ms>peakMS)peakMS=ms;
    if(Vault::loads[i]>peakTris)peakTris=Vault::loads[i];
    tri+=Vault::loads[i];slow[measured+i]=ms;
 }
 double low=lowFPS(slow+measured,n);
 measured+=n;elapsedTotal+=t.wall;triangles+=tri;
 fprintf(summaryFile,"Pass %d    %.2f fps    slowest 1%% %.2f fps    %.3f ms/frame    %.0f triangles/s    %u local texture bytes\n",
  trial,n*1000./t.wall,low,t.wall/n,tri*1000./t.wall,allocated);
 for(int j=0;j<3;j++){
    sectionMS[j]+=sections[j];sectionN[j]+=lengths[j];
    fprintf(summaryFile,"  %s %.2f fps\n",segments[city][j],sections[j]>0?lengths[j]*1000./sections[j]:0);
 }
 durable(summaryFile);
 note("SCORE trial=%d fps=%.4f low=%.4f tris_s=%.0f",trial,n*1000./t.wall,low,tri*1000./t.wall);
}

