#include <math.h>
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspgu.h>

PSP_MODULE_INFO("Wall Kickers PSP", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#define SCREEN_W 480
#define SCREEN_H 272
#define BUF_W 512
#define FRAME_SIZE (BUF_W * SCREEN_H)
#define GRAVITY 0.28f
#define JUMP_X 3.8f
#define JUMP_Y -6.1f

typedef struct { float x, y, z; } Vertex;

static unsigned int __attribute__((aligned(16))) display_list[262144];
static float player_x, player_y, velocity_x, velocity_y;
static int attached_wall, score, best_score;
static int animation_tick;
static float camera_y;
static int hit_flash;
static int bananas_collected;
static unsigned int banana_mask;
static int game_state; /* 0 menu, 1 playing, 2 paused, 3 game over */
static unsigned int previous_buttons;

static const unsigned char digits[10][5] = {
    {7,5,5,5,7}, {2,6,2,2,7}, {7,1,7,4,7}, {7,1,7,1,7},
    {5,5,7,1,1}, {7,4,7,1,7}, {7,4,7,5,7}, {7,1,1,1,1},
    {7,5,7,5,7}, {7,5,7,1,7}
};

static void rect(float x, float y, float w, float h, unsigned int color) {
    Vertex *v = (Vertex *)sceGuGetMemory(4 * sizeof(Vertex));
    v[0].x=x; v[0].y=y; v[0].z=0;
    v[1].x=x+w; v[1].y=y; v[1].z=0;
    v[2].x=x; v[2].y=y+h; v[2].z=0;
    v[3].x=x+w; v[3].y=y+h; v[3].z=0;
    sceGuColor(color);
    sceGuDrawArray(GU_TRIANGLE_STRIP, GU_VERTEX_32BITF | GU_TRANSFORM_2D, 4, 0, v);
}

static void circle(float cx, float cy, float radius, unsigned int color) {
    Vertex *v = (Vertex *)sceGuGetMemory(34 * sizeof(Vertex));
    int i;
    v[0].x=cx; v[0].y=cy; v[0].z=0;
    for (i=0; i<=32; ++i) {
        float a=(float)i*6.2831853f/32.0f;
        v[i+1].x=cx+cosf(a)*radius;
        v[i+1].y=cy+sinf(a)*radius;
        v[i+1].z=0;
    }
    sceGuColor(color);
    sceGuDrawArray(GU_TRIANGLE_FAN, GU_VERTEX_32BITF | GU_TRANSFORM_2D, 34, 0, v);
}

static void number(int value, float x, float y, float scale, unsigned int color) {
    char buf[12];
    int n=0, i;
    if (value < 0) value=0;
    if (value == 0) buf[n++]='0';
    while (value > 0 && n < 10) { buf[n++]=(char)('0'+value%10); value/=10; }
    for (i=n-1; i>=0; --i) {
        int d=buf[i]-'0', row, col;
        for (row=0; row<5; ++row)
            for (col=0; col<3; ++col)
                if (digits[d][row] & (1 << (2-col)))
                    rect(x+(float)col*scale, y+(float)row*scale, scale-0.4f, scale-0.4f, color);
        x += scale*4.0f;
    }
}

static void reset_game(void) {
    player_x=42.0f; player_y=135.0f; camera_y=0.0f;
    velocity_x=velocity_y=0.0f;
    attached_wall=0; score=0; hit_flash=0; bananas_collected=0; banana_mask=0; game_state=1;
}

static void update_game(SceCtrlData pad) {
    unsigned int pressed=pad.Buttons & ~previous_buttons;
    previous_buttons=pad.Buttons;


    /* Golden banana collectibles, drawn in world space with the camera. */
    if (game_state!=0) {
        int i;
        for (i=0; i<14; ++i) {
            float by=95.0f+(float)i*150.0f-camera_y;
            float bx=((i&1)==0)?300.0f:180.0f;
            if (!(banana_mask & (1u<<i)) && by>-20.0f && by<SCREEN_H+20.0f) {
                circle(bx,by,7.0f,0xFF22A5D9);
                circle(bx+2.0f,by-1.0f,5.0f,0xFF35D7F0);
                rect(bx-1.0f,by-9.0f,3.0f,3.0f,0xFF4C8A36);
            }
        }
    }

    if (game_state==0) {
        if (pressed & (PSP_CTRL_CROSS|PSP_CTRL_START)) reset_game();
        return;
    }
    if (game_state==3) {
        if (pressed & (PSP_CTRL_CROSS|PSP_CTRL_START)) reset_game();
        return;
    }
    if (pressed & PSP_CTRL_START) {
        game_state=(game_state==1)?2:1;
        return;
    }
    if (game_state==2) return;

    if (pressed & PSP_CTRL_CROSS) {
        if (attached_wall==0) { velocity_x=JUMP_X; }
        else if (attached_wall==1) { velocity_x=-JUMP_X; }
        velocity_y=JUMP_Y;
        attached_wall=-1;
    }

    if (pad.Buttons & PSP_CTRL_LEFT) velocity_x-=0.10f;
    if (pad.Buttons & PSP_CTRL_RIGHT) velocity_x+=0.10f;
    if (velocity_x>4.3f) velocity_x=4.3f;
    if (velocity_x< -4.3f) velocity_x= -4.3f;

    ++animation_tick;
    velocity_y+=GRAVITY;
    player_x+=velocity_x;
    player_y+=velocity_y;

    if (player_x<=29.0f && velocity_x<0.0f) {
        player_x=29.0f; velocity_x=0.0f; velocity_y=0.0f;
        if (attached_wall!=0) ++score;
        attached_wall=0;
    } else if (player_x>=451.0f && velocity_x>0.0f) {
        player_x=451.0f; velocity_x=0.0f; velocity_y=0.0f;
        if (attached_wall!=1) ++score;
        attached_wall=1;
    }

    if (player_y<105.0f) {
        float lift=105.0f-player_y;
        player_y=105.0f;
        camera_y+=lift;
        score=(int)(camera_y/42.0f) + bananas_collected*5;
    }

    /* Collectible bananas in the safe lane beside alternating branches. */
    {
        int i;
        for (i=0; i<14; ++i) {
            float world_y=95.0f+(float)i*150.0f;
            float sy=world_y-camera_y;
            float bx=((i&1)==0)?300.0f:180.0f;
            if (!(banana_mask & (1u<<i)) &&
                sy>player_y-18.0f && sy<player_y+18.0f &&
                player_x>bx-22.0f && player_x<bx+22.0f) {
                banana_mask |= (1u<<i);
                ++bananas_collected;
                score=(int)(camera_y/42.0f)+bananas_collected*5;
            }
        }
    }
    /* Branch obstacles are placed in the scrolling shaft at fixed world heights. */
    {
        int i;
        for (i=0; i<8; ++i) {
            float world_y=150.0f+(float)i*210.0f;
            float sy=world_y-camera_y;
            if (sy>player_y-13.0f && sy<player_y+13.0f) {
                int from_left=(i&1)==0;
                if ((from_left && player_x<205.0f) || (!from_left && player_x>275.0f)) {
                    game_state=3;
                    if (score>best_score) best_score=score;
                }
            }
        }
    }
    if (player_y<25.0f) { player_y=25.0f; velocity_y=0.5f; }
    if (player_y>260.0f) {
        game_state=3;
        if (score>best_score) best_score=score;
    }
}

static void draw_player(void) {
    /* Original cartoon monkey assembled from GU shapes (no external copyrighted art). */
    float swing = (float)((animation_tick / 6) % 2) * 3.0f;
    unsigned int fur=0xFF71452D, dark=0xFF402719, skin=0xFFB98258;
    /* Curled tail */
    circle(player_x-13,player_y+5,8,fur);
    circle(player_x-13,player_y+5,4,0xFF18243A);
    /* Legs and feet */
    rect(player_x-8,player_y+10,6,10,fur);
    rect(player_x+2,player_y+10,6,10,fur);
    rect(player_x-11,player_y+17,9,4,dark);
    rect(player_x+2,player_y+17,9,4,dark);
    /* Body */
    circle(player_x,player_y+2,12,fur);
    circle(player_x,player_y+4,7,skin);
    /* Arms swing while jumping */
    rect(player_x-14,player_y-4-swing,5,14,fur);
    rect(player_x+9,player_y-4+swing,5,14,fur);
    circle(player_x-12,player_y+9-swing,4,skin);
    circle(player_x+12,player_y+9+swing,4,skin);
    /* Head, ears and muzzle */
    circle(player_x-10,player_y-15,6,fur);
    circle(player_x+10,player_y-15,6,fur);
    circle(player_x,player_y-15,12,fur);
    circle(player_x,player_y-11,7,skin);
    circle(player_x-4,player_y-17,2,0xFFFFFFFF);
    circle(player_x+4,player_y-17,2,0xFFFFFFFF);
    circle(player_x-4,player_y-17,1,0xFF101010);
    circle(player_x+4,player_y-17,1,0xFF101010);
    rect(player_x-2,player_y-11,4,2,dark);
}

static void draw_scene(void) {
    sceGuStart(GU_DIRECT, display_list);
    sceGuClearColor(0xFF18243A);
    sceGuClear(GU_COLOR_BUFFER_BIT);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuDisable(GU_TEXTURE_2D);

    rect(0,0,SCREEN_W,SCREEN_H,0xFF18243A);
    /* Subtle background columns */
    rect(76,0,1,SCREEN_H,0xFF22334B);
    rect(240,0,1,SCREEN_H,0xFF22334B);
    rect(404,0,1,SCREEN_H,0xFF22334B);
    rect(0,0,SCREEN_W,4,0xFF526A86);
    rect(0,268,SCREEN_W,4,0xFF526A86);

    /* Deep jungle-cliff shaft: layered rock, brick seams, vines and ledges. */
    rect(0,0,SCREEN_W,SCREEN_H,0xFF49372F);
    rect(0,0,SCREEN_W,SCREEN_H,0xFF49372F);
    rect(0,0,30,SCREEN_H,0xFF75604B);
    rect(450,0,30,SCREEN_H,0xFF75604B);
    rect(30,0,5,SCREEN_H,0xFF9A8060);
    rect(445,0,5,SCREEN_H,0xFF9A8060);
    {
        int y;
        int shift=(int)camera_y;
        for (y=-34; y<SCREEN_H+34; y+=34) {
            int sy=(y-(shift%34)+SCREEN_H+34)%(SCREEN_H+34);
            rect(0,(float)sy,30,2,0xFF594535);
            rect(450,(float)sy,30,2,0xFF594535);
            rect(8,(float)sy+12,13,3,0xFFB18D64);
            rect(458,(float)sy+12,13,3,0xFFB18D64);
        }
        /* Alternating rock ledges and hanging vines move as the monkey climbs. */
        for (y=-86; y<SCREEN_H+86; y+=86) {
            int sy=(y-(shift%86)+SCREEN_H+86)%(SCREEN_H+86);
            if (((y/86)&1)==0) {
                rect(30,(float)sy,22,7,0xFFB08B5D);
                rect(32,(float)sy+7,16,3,0xFF6B523C);
            } else {
                rect(428,(float)sy+28,22,7,0xFFB08B5D);
                rect(432,(float)sy+35,16,3,0xFF6B523C);
            }
        }
        {
            int v=(shift/2)%300;
            rect(82,(float)((20-v+300)%300),3,54,0xFF397C45);
            rect(82,(float)((62-v+300)%300),12,3,0xFF397C45);
            rect(390,(float)((130-v+300)%300),3,39,0xFF397C45);
            rect(381,(float)((159-v+300)%300),12,3,0xFF397C45);
            rect(132,(float)((218-v+300)%300),3,48,0xFF397C45);
            rect(132,(float)((248-v+300)%300),11,3,0xFF397C45);
            rect(342,(float)((178-v+300)%300),3,55,0xFF397C45);
            rect(334,(float)((210-v+300)%300),11,3,0xFF397C45);
        }
        /* Thick fallen branches: alternating sides leave a changing passage. */
        {
            int i;
            for (i=0; i<8; ++i) {
                float sy=150.0f+(float)i*210.0f-camera_y;
                if (sy>-24.0f && sy<SCREEN_H+24.0f) {
                    if ((i&1)==0) {
                        rect(30,sy,170,13,0xFF69432C);
                        rect(30,sy,170,3,0xFFB98258);
                        rect(185,sy-5,15,18,0xFF4B2E20);
                    } else {
                        rect(280,sy,170,13,0xFF69432C);
                        rect(280,sy,170,3,0xFFB98258);
                        rect(280,sy-5,15,18,0xFF4B2E20);
                    }
                }
            }
        }
        /* Small rock shelves make the shaft look like a place, not two flat bars. */
        for (y=48; y<SCREEN_H; y+=86) {
            rect(30,(float)y,18,6,0xFFB08B5D);
            rect(432,(float)y+35,18,6,0xFFB08B5D);
            rect(32,(float)y+6,14,3,0xFF6B523C);
            rect(434,(float)y+41,14,3,0xFF6B523C);
        }
        /* Hanging jungle vines */
        rect(82,0,3,54,0xFF397C45);
        rect(82,42,12,3,0xFF397C45);
        rect(390,0,3,39,0xFF397C45);
        rect(381,29,12,3,0xFF397C45);
        rect(132,188,3,48,0xFF397C45);
        rect(132,218,11,3,0xFF397C45);
        rect(342,148,3,55,0xFF397C45);
        rect(334,180,11,3,0xFF397C45);
    }

    if (game_state==0) {
        /* Title card and animated-style character pose */
        rect(82,55,316,150,0xFF263A55);
        rect(92,65,296,130,0xFF304966);
        /* Monkey mascot on the title screen */
        circle(240,145,8,0xFF71452D);
        circle(226,100,10,0xFF71452D);
        circle(254,100,10,0xFF71452D);
        circle(240,104,20,0xFF71452D);
        circle(240,111,12,0xFFB98258);
        circle(233,99,3,0xFFFFFFFF); circle(247,99,3,0xFFFFFFFF);
        circle(233,99,1.5f,0xFF101010); circle(247,99,1.5f,0xFF101010);
        rect(229,123,22,24,0xFF71452D);
        rect(222,126,7,20,0xFF71452D); rect(251,126,7,20,0xFF71452D);
        rect(230,145,7,18,0xFF402719); rect(243,145,7,18,0xFF402719);
        /* Press X indicator */
        rect(166,178,148,5,0xFF55D68B);
        rect(190,188,100,3,0xFFB7C7D9);
    } else {
        draw_player();
        /* Score meter */
        rect(27,12,112,10,0xFF30445E);
        rect(29,14,(float)((score>20?20:score)*5),6,0xFF55D68B);
        number(score,210,14,3.0f,0xFFFFFFFF);
        number(bananas_collected,390,14,3.0f,0xFFFFD54A);
    }

    if (game_state==2 || game_state==3) {
        rect(105,83,270,108,0xEE101827);
        rect(124,101,232,4,0xFF55D68B);
        rect(124,169,232,4,0xFF55D68B);
        rect(124,101,4,72,0xFF55D68B);
        rect(352,101,4,72,0xFF55D68B);
        number(game_state==2?2:score,205,120,6.0f,0xFFFFFFFF);
        number(best_score,205,148,3.0f,0xFF55D68B);
    }

    sceGuFinish();
    sceGuSync(0,0);
    sceDisplayWaitVblankStart();
    sceGuSwapBuffers();
}

int main(void) {
    SceCtrlData pad;
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);

    sceGuInit();
    sceGuStart(GU_DIRECT,display_list);
    sceGuDrawBuffer(GU_PSM_8888,(void*)0,BUF_W);
    sceGuDispBuffer(SCREEN_W,SCREEN_H,(void*)(FRAME_SIZE*sizeof(unsigned int)),BUF_W);
    sceGuDepthBuffer((void*)(FRAME_SIZE*2*sizeof(unsigned int)),BUF_W);
    sceGuOffset(2048-(SCREEN_W/2),2048-(SCREEN_H/2));
    sceGuViewport(2048,2048,SCREEN_W,SCREEN_H);
    sceGuDepthRange(65535,0);
    sceGuScissor(0,0,SCREEN_W,SCREEN_H);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuFinish();
    sceGuSync(0,0);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);

    game_state=0;
    while (1) {
        sceCtrlReadBufferPositive(&pad,1);
        update_game(pad);
        draw_scene();
    }
    sceGuTerm();
    sceKernelExitGame();
    return 0;
}
