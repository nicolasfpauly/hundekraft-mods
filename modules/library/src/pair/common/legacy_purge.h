/* Only the private archive names produced by 0.7.0/1.
   The old .wav entries hold headerless PCM, not RIFF. */
enum {P_OFF,P_ASK,P_ERASE,P_SKIP};
static volatile int purge_state,purge_drawn;
static int purge_seen,purge_count,purge_left;
static volatile unsigned purge_swallow;
static int legacy_name(const char *s,int bytes){
    for(int i=0;i<2;i++){
        if(*s<'1'||*s>'9')return 0;
        int n=0;
        while(*s>='0'&&*s<='9'){s++;if(++n>10)return 0;}
        if(*s++!='-')return 0;
    }
    int n=eligible(s);
    return (n>4&&dx_same(s+n-4,".wav")&&bytes>=4&&!(bytes&1)&&bytes<=2*LIB_CB_MAX)||
           (n>5&&n<=LIB_NAME+5&&dx_same(s+n-5,".loop")&&bytes>=(int)sizeof lh+4);
}
static int legacy_scan(char *one){
    void *d=BOPEN(DX_BIN);
    if(!d)return 0;
    int count=0,t,z;
    const char *s;
    while((s=BNEXT(d,&t,&z))){
        if(t!=1||!legacy_name(s,z))continue;
        count++;
        if(one){dx_path(one,DX_BIN,s,"");break;}
    }
    BCLOSE(d);
    return count;
}
static void purge_offer(void){
    if(purge_seen||disk_active)return;
    purge_seen=1;
    purge_count=purge_left=legacy_scan(0);
    purge_drawn=0;
    if(purge_count)purge_state=P_ASK;
}
static int purge_input(const op1_input *in){
    if(in->type==OP1_IN_KEY&&in->code>=6&&in->code<=7){
        unsigned bit=1u<<(in->code-6);
        if(purge_swallow&bit){
            if(!in->pressed)purge_swallow&=~bit;
            return 1;
        }
        if(purge_state&&in->pressed){
            purge_swallow|=bit;
            if(purge_state==P_ASK&&purge_drawn){
                if(in->code==7)purge_state=P_SKIP;
                else if(in->shift||shift_held)purge_state=P_ERASE;
            }
            return 1;
        }
    }
    if(!purge_state)return 0;
    if(in->type==OP1_IN_KNOB)return 1;
    if(in->type!=OP1_IN_KEY||!in->pressed||in->code==KEY_SHIFT)return 0;
    if(in->code==KEY_TAPE||(in->code>=2&&in->code<=5)){
        purge_state=P_OFF;return 0;
    }
    return 1;
}
static void purge_step(void){
    if(!purge_state)return;
    if(disk_active||!lib.on||lib.page!=LP_LIST){purge_state=P_OFF;return;}
    if(purge_state==P_ASK)return;
    if(purge_state==P_ERASE){
        char path[120];
        if(!legacy_scan(path)||op1_file_unlink(path)!=0){
            op1_toast("purge stopped");purge_seen=0;
        }else if(--purge_left>0){op1_screen_redraw();return;}
        else op1_toast("archives cleared");
    }
    purge_state=P_OFF;op1_screen_redraw();
}
