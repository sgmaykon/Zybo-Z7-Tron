#ifndef CONSTANTS_H
#define CONSTANTS_H
#include "display_ctrl/display_ctrl.h"
#include "xil_types.h"
#include <stdbool.h>

#define DEMO_WIDTH      1920
#define DEMO_HEIGHT     1080
#define DEMO_STRIDE     (DEMO_WIDTH * 3)
#define DEMO_MAX_FRAME  (DEMO_WIDTH * DEMO_HEIGHT * 3)
#define GAME_WIDTH  1280    
#define GAME_HEIGHT 1024

#define GAME_OFFSET_X ((DEMO_WIDTH  - GAME_WIDTH)  / 2)  //
#define GAME_OFFSET_Y ((DEMO_HEIGHT - GAME_HEIGHT) / 2)  //
#define BORDER_PIXELS   20
#define DYNCLK_BASEADDR XPAR_AXI_DYNCLK_0_BASEADDR
#define VDMA_BASEADDR   XPAR_AXI_VDMA_0_BASEADDR
#define VTC_BASEADDR    XPAR_V_TC_OUT_BASEADDR

#define GPIO_INPUTS_DEVICE_ID   XPAR_AXI_GPIO_0_BASEADDR

#define BUTTONS_CHANNEL         1 // Canal 1 do axi_gpio_0 (btns)
#define SWITCHES_CHANNEL        2 // Canal 2 do axi_gpio_0 (sws)
#define BOT_SPEED_MIN_MULT 0.6f   // pior caso: 60% da velocidade base
#define BOT_SPEED_MAX_MULT 1.35f  // melhor caso: 135% da velocidade base
#define BOT_SPEED_ACCEL    0.06f  // quanto a velocidade muda por frame (suaviza)

#define BOT_AGGRESSIVIDADE      0.70f // 0 = só sobrevive, 1 = só persegue o player, ignorando risco relativo
#define BOT_MARGEM_SEGURANCA    45    // espaço livre mínimo (px) pra uma direção ser considerada "segura"
#define BOT_REAVALIA_FRAMES     10    // intervalo entre reavaliações proativas (evita "gaguejar" de direção)
#define BOT_DIST_PREVISAO       110.0f // o quão longe à frente do player o bot mira (ponto de interceptação)
#define IMUNIDADE_PONTOS 20 
#define ZOOM_FACTOR 1
#define MOTO_PATCH_W (MOTO_SPRITE_W * MOTO_ZOOM) // 64
#define MOTO_PATCH_H (MOTO_SPRITE_H * MOTO_ZOOM) // 64

#define CHROMA_KEY_B 0x33
#define CHROMA_KEY_G 0x00
#define CHROMA_KEY_R 0x33


enum{
    KEY_UP = 2,
    KEY_DOWN = 4,
    KEY_LEFT = 8,
    KEY_RIGHT = 1
};


#define ANIM_DURATION 8

/* Usado pelo jogo do Tron (Tron_logic.c) para desenhar o rastro das motos
 * como pequenos blocos quadrados, ao invés de um único pixel (mais visível
 * na resolução de 1920x1080). */
#define TRAIL_SIZE 8

int tron_game(u8 ** pFrames, DisplayCtrl disp);
#endif