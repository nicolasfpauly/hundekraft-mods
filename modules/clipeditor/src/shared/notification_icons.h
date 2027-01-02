/* Generated from R246 save.svg and opfont.svg by stock-icons/generate.py. */
enum { NI_SYNTH, NI_DRUM, NI_FX, NI_LFO, NI_SEQ, NI_SEQD, NI_LIBRARY };
static const int16_t nf_segments[][5]={
/* Library and Clip Editor only emit the ear badge. */
{-448,-64,-448,-224,0},
{-448,-224,-384,-384,0},
{-384,-384,-288,-512,0},
{-288,-512,-160,-608,0},
{-160,-608,0,-640,0},
{0,-640,160,-608,0},
{160,-608,320,-512,0},
{320,-512,416,-384,0},
{416,-384,448,-192,0},
{448,-192,448,-32,0},
{448,-32,416,96,0},
{416,96,288,256,0},
{288,256,224,352,0},
{224,352,192,512,0},
{192,512,128,608,0},
{128,608,0,640,0},
{-224,-192,-192,-320,0},
{-192,-320,-96,-416,0},
{-96,-416,0,-448,0},
{0,-448,128,-416,0},
{128,-416,224,-320,0},
{224,-320,224,-192,0},
};
static const uint16_t nf_symbols[][3]={[NI_LIBRARY]={0,22,896}};
static inline void nf_badge(void *r,int kind,int x,int y,int width){
    static const uint8_t blue[]={105,142,255,255}, cyan[]={69,198,250,255},
        synth[]={96,136,255,255},drum[]={0,237,149,255};
    const uint8_t *colour=kind==NI_LIBRARY?cyan:kind==NI_DRUM?drum:kind==NI_SYNTH?synth:blue;
    const uint16_t *shape=nf_symbols[kind];
    for(int i=shape[0];i<shape[1];i++){
        const int16_t *v=nf_segments[i];
        if(v[4]==2){
            /* Solid 5.08 px dot. The wide circular stroke overlaps the centre. */
            const int cx=x+16*v[0],cy=y+16*v[1];
            for(int j=0;j<64;j+=4){
                const int16_t *a=nf_ring[j],*b=nf_ring[(j+4)&63];
                nf_line(r,cx+a[0]*1200/1024,cy+a[1]*1200/1024,
                        cx+b[0]*1200/1024,cy+b[1]*1200/1024,width*28/15,colour);
            }
            continue;
        }
        nf_line(r,x+16*v[0],y+16*v[1],x+16*v[2],y+16*v[3],
                v[4]?width*3/4:width,colour);
    }
}
