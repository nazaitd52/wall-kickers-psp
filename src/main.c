#include <math.h>
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspgu.h>
#include <pspgum.h>

PSP_MODULE_INFO("Wall Kickers PSP", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#define SCREEN_W 480
#define SCREEN_H 272
#define BUF_W 512
#define FRAME_SIZE (BUF_W * SCREEN_H)
#define GRAVITY 0.30f
#define JUMP_X 3.7f
#define JUMP_Y -6.0f

typedef struct {
    float x, y, z;
} Vertex;

static unsigned int __attribute__((aligned(16))) list[262144];
static unsigned int __attribute__((aligned(16))) framebuffer[FRAME_SIZE * 2];

static float player_x = 70.0f;
static float player_y = 135.0f;
static float velocity_x = 0.0f;
static float velocity_y = 0.0f;
static int attached_wall = 0; /* 0 = left, 1 = right */
static int score = 0;
static int best_score = 0;
static int game_over = 0;

static void draw_rect(float x, float y, float w, float h, unsigned int color) {
    Vertex *v = (Vertex *)sceGuGetMemory(4 * sizeof(Vertex));
    v[0].x = x;     v[0].y = y;     v[0].z = 0.0f;
    v[1].x = x + w; v[1].y = y;     v[1].z = 0.0f;
    v[2].x = x;     v[2].y = y + h; v[2].z = 0.0f;
    v[3].x = x + w; v[3].y = y + h; v[3].z = 0.0f;
    sceGuColor(color);
    sceGuDrawArray(GU_TRIANGLE_STRIP, GU_VERTEX_32BITF | GU_TRANSFORM_2D,
                   4, 0, v);
}

static void draw_circle(float cx, float cy, float radius, unsigned int color) {
    Vertex *v = (Vertex *)sceGuGetMemory(34 * sizeof(Vertex));
    int i;
    v[0].x = cx; v[0].y = cy; v[0].z = 0.0f;
    for (i = 0; i <= 32; ++i) {
        float a = (float)i * 6.2831853f / 32.0f;
        v[i + 1].x = cx + cosf(a) * radius;
        v[i + 1].y = cy + sinf(a) * radius;
        v[i + 1].z = 0.0f;
    }
    sceGuColor(color);
    sceGuDrawArray(GU_TRIANGLE_FAN, GU_VERTEX_32BITF | GU_TRANSFORM_2D,
                   34, 0, v);
}

static void reset_game(void) {
    player_x = 70.0f;
    player_y = 135.0f;
    velocity_x = 0.0f;
    velocity_y = 0.0f;
    attached_wall = 0;
    score = 0;
    game_over = 0;
}

static void update_game(SceCtrlData pad) {
    static unsigned int previous = 0;
    unsigned int pressed = pad.Buttons & ~previous;
    previous = pad.Buttons;

    if (game_over) {
        if (pressed & (PSP_CTRL_START | PSP_CTRL_CROSS)) reset_game();
        return;
    }

    if (pressed & PSP_CTRL_CROSS) {
        velocity_x = attached_wall == 0 ? JUMP_X : -JUMP_X;
        velocity_y = JUMP_Y;
        attached_wall = -1;
    }

    if (pad.Buttons & PSP_CTRL_LEFT) velocity_x -= 0.12f;
    if (pad.Buttons & PSP_CTRL_RIGHT) velocity_x += 0.12f;

    if (velocity_x > 4.2f) velocity_x = 4.2f;
    if (velocity_x < -4.2f) velocity_x = -4.2f;

    velocity_y += GRAVITY;
    player_x += velocity_x;
    player_y += velocity_y;

    if (player_x < 30.0f && velocity_x < 0.0f) {
        player_x = 30.0f;
        velocity_x = 0.0f;
        velocity_y = 0.0f;
        if (attached_wall != 0) ++score;
        attached_wall = 0;
    } else if (player_x > 450.0f && velocity_x > 0.0f) {
        player_x = 450.0f;
        velocity_x = 0.0f;
        velocity_y = 0.0f;
        if (attached_wall != 1) ++score;
        attached_wall = 1;
    }

    if (player_y < 24.0f) {
        player_y = 24.0f;
        velocity_y = 0.8f;
    }

    if (player_y > 260.0f) {
        game_over = 1;
        if (score > best_score) best_score = score;
    }
}

static void draw_scene(void) {
    sceGuStart(GU_DIRECT, list);
    sceGuClearColor(0xFF18243A);
    sceGuClear(GU_COLOR_BUFFER_BIT);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuDisable(GU_TEXTURE_2D);
    sceGuShadeModel(GU_FLAT);

    /* Background stripes */
    draw_rect(0, 0, SCREEN_W, SCREEN_H, 0xFF18243A);
    draw_rect(0, 0, SCREEN_W, 4, 0xFF425B7A);
    draw_rect(0, 268, SCREEN_W, 4, 0xFF425B7A);

    /* Side walls */
    draw_rect(0, 0, 18, SCREEN_H, 0xFF8799B0);
    draw_rect(462, 0, 18, SCREEN_H, 0xFF8799B0);
    draw_rect(18, 0, 4, SCREEN_H, 0xFFB7C7D9);
    draw_rect(458, 0, 4, SCREEN_H, 0xFFB7C7D9);

    /* Player: simple placeholder character */
    draw_rect(player_x - 8, player_y - 13, 16, 22, 0xFF36C9E8);
    draw_circle(player_x, player_y - 15, 7, 0xFFF1D2A5);
    draw_rect(player_x - 5, player_y + 5, 4, 7, 0xFF24364D);
    draw_rect(player_x + 2, player_y + 5, 4, 7, 0xFF24364D);

    /* Minimal score bars: each block represents one wall touch */
    {
        int i;
        int shown = score > 20 ? 20 : score;
        for (i = 0; i < shown; ++i)
            draw_rect(28.0f + (float)i * 9.0f, 12, 6, 6, 0xFF55D68B);
    }

    if (game_over) {
        draw_rect(105, 90, 270, 90, 0xEE101827);
        draw_rect(125, 112, 230, 4, 0xFF55D68B);
        draw_rect(125, 154, 230, 4, 0xFF55D68B);
        draw_rect(125, 112, 4, 46, 0xFF55D68B);
        draw_rect(351, 112, 4, 46, 0xFF55D68B);
    }

    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuSwapBuffers();
}

int main(void) {
    SceCtrlData pad;

    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);

    sceGuInit();
    sceGuStart(GU_DIRECT, list);
    sceGuDrawBuffer(GU_PSM_8888, (void *)0, BUF_W);
    sceGuDispBuffer(SCREEN_W, SCREEN_H, (void *)(FRAME_SIZE * sizeof(unsigned int)), BUF_W);
    sceGuDepthBuffer((void *)(FRAME_SIZE * 2 * sizeof(unsigned int)), BUF_W);
    sceGuOffset(2048 - (SCREEN_W / 2), 2048 - (SCREEN_H / 2));
    sceGuViewport(2048, 2048, SCREEN_W, SCREEN_H);
    sceGuDepthRange(65535, 0);
    sceGuScissor(0, 0, SCREEN_W, SCREEN_H);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);

    reset_game();
    while (1) {
        sceCtrlReadBufferPositive(&pad, 1);
        update_game(pad);
        draw_scene();
    }

    sceGuTerm();
    sceKernelExitGame();
    return 0;
}
