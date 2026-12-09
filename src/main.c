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
    player_x=42.0f; player_y=135.0f;
    velocity_x=velocity_y=0.0f;
    attached_wall=0; score=0; game_state=1;
}

static void update_game(SceCtrlData pad) {
    unsigned int pressed=pad.Buttons & ~previous_buttons;
    previous_buttons=pad.Buttons;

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

    if (player_y<25.0f) { player_y=25.0f; velocity_y=0.5f; }
    if (player_y>260.0f) {
        game_state=3;
        if (score>best_score) best_score=score;
    }
}

static void draw_player(void) {
    /* Simple original placeholder character; replace with sprite animation later. */
    rect(player_x-8, player_y-8, 16, 17, 0xFF32BDE4);
    circle(player_x, player_y-15, 7, 0xFFF2D2A7);
    rect(player_x-6, player_y+8, 5, 6, 0xFF26364D);
    rect(player_x+2, player_y+8, 5, 6, 0xFF26364D);
    rect(player_x-11, player_y-5, 4, 10, 0xFFF2D2A7);
    rect(player_x+7, player_y-5, 4, 10, 0xFFF2D2A7);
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

    /* Climbing walls */
    rect(0,0,19,SCREEN_H,0xFF8799B0);
    rect(461,0,19,SCREEN_H,0xFF8799B0);
    rect(19,0,3,SCREEN_H,0xFFB7C7D9);
    rect(458,0,3,SCREEN_H,0xFFB7C7D9);
    /* Wall grip marks */
    {
        int y;
        for (y=12; y<SCREEN_H; y+=24) {
            rect(5,(float)y,8,3,0xFF657B95);
            rect(467,(float)y,8,3,0xFF657B95);
        }
    }

    if (game_state==0) {
        /* Title card and animated-style character pose */
        rect(82,55,316,150,0xFF263A55);
        rect(92,65,296,130,0xFF304966);
        circle(240,103,19,0xFFF2D2A7);
        rect(225,122,30,35,0xFF32BDE4);
        rect(215,150,16,23,0xFF26364D);
        rect(249,150,16,23,0xFF26364D);
        /* Press X indicator */
        rect(166,178,148,5,0xFF55D68B);
        rect(190,188,100,3,0xFFB7C7D9);
    } else {
        draw_player();
        /* Score meter */
        rect(27,12,112,10,0xFF30445E);
        rect(29,14,(float)((score>20?20:score)*5),6,0xFF55D68B);
        number(score,210,14,3.0f,0xFFFFFFFF);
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
