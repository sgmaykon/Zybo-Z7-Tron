#include "display_ctrl/display_ctrl.h"
#include "xil_cache.h"
#include "xparameters.h"
#include <stdio.h>
#include "xgpio.h"     // Voltamos para a biblioteca AXI GPIO correta
#include "xil_printf.h"
#include "drawing.h"
#include "sprites.h" // Inclui o arquivo gerado com os pixels das motos

/* Configurações de Endereço Base */
#define DYNCLK_BASEADDR XPAR_AXI_DYNCLK_0_BASEADDR
#define VDMA_BASEADDR   XPAR_AXI_VDMA_0_BASEADDR
#define VTC_BASEADDR    XPAR_V_TC_OUT_BASEADDR

/* Resolução Nativa do Monitor (HDMI) */
#define DEMO_STRIDE     (DEMO_WIDTH * 3) 
#define DEMO_MAX_FRAME  (DEMO_WIDTH * DEMO_HEIGHT * 3)

#define X_OFFSET ((DEMO_WIDTH - GAME_WIDTH)/2) 
#define Y_OFFSET ((DEMO_HEIGHT - GAME_HEIGHT)/2)


/* Dimensões da Arena de Jogo do Tron */
#define GAME_STRIDE     (GAME_WIDTH * 3)


u8 frameBuf0[DEMO_MAX_FRAME] __attribute__((aligned(0x20)));
u8 frameBuf1[DEMO_MAX_FRAME] __attribute__((aligned(0x20)));
u8 *pFrames[3];

/* 
void draw_moto_sprite(u32 x_game, u32 y_game, MotoSpriteID id) {
    u32 x_offset = (DEMO_WIDTH - GAME_WIDTH) / 2;
    u32 y_offset = (DEMO_HEIGHT - GAME_HEIGHT) / 2;

    // Calcula onde começa o sprite horizontalmente na nossa folha customizada
    u32 sprite_x_inicial_na_folha = id * MOTO_SPRITE_W;

    for (u32 row = 0; row < MOTO_SPRITE_H; row++) {
        for (u32 col = 0; col < MOTO_SPRITE_W; col++) {
            
            // Coordenadas absolutas na tela HDMI (1920x1080)
            u32 screen_x = x_game + col + x_offset;
            u32 screen_y = y_game + row + y_offset;

            // Proteção contra estouro de tela
            if (screen_x >= DEMO_WIDTH || screen_y >= DEMO_HEIGHT) continue;

            // Índice do pixel no buffer de destino (HDMI)
            u32 dest_idx = (screen_y * DEMO_STRIDE) + (screen_x * 3);

            // Índice do pixel no array de origem (sprites.h)
            u32 folha_x = sprite_x_inicial_na_folha + col;
            u32 src_idx = (row * (MOTO_SPRITE_W * TOTAL_MOTOS) * 3) + (folha_x * 3);

            // Copia os bytes de cor BGR diretos da memória
            frameBuf[dest_idx + 0] = fileira_motos_data[src_idx + 0]; // B
            frameBuf[dest_idx + 1] = fileira_motos_data[src_idx + 1]; // G
            frameBuf[dest_idx + 2] = fileira_motos_data[src_idx + 2]; // R
        }
    }
}

*/


int main(void) {
    DisplayCtrl dispCtrl;
    XAxiVdma vdma;
    XAxiVdma_Config *vdmaConfig;
    int Status;

    pFrames[0] = frameBuf0;
    pFrames[1] = frameBuf1;

    // Busca o VDMA pelo Endereço Base
    vdmaConfig = XAxiVdma_LookupConfig(VDMA_BASEADDR);
    if (!vdmaConfig) {
        xil_printf("Erro: VDMA nao encontrado no addr 0x%X\r\n", VDMA_BASEADDR);
        return -1;
    }
    
    Status = XAxiVdma_CfgInitialize(&vdma, vdmaConfig, vdmaConfig->BaseAddress);
    if (Status != XST_SUCCESS) {
        xil_printf("Erro na inicializacao do VDMA\r\n");
        return -1;
    }

    // Inicializa o Display passando o Endereço Base do VTC
    Status = DisplayInitialize(&dispCtrl, &vdma, VTC_BASEADDR, DYNCLK_BASEADDR, pFrames, DEMO_STRIDE);
    if (Status != XST_SUCCESS) {
        xil_printf("Erro na inicializacao do Display\r\n");
        return -1;
    }

    DisplaySetMode(&dispCtrl, &VMODE_1920x1080); 
    DisplayStart(&dispCtrl);

    XGpio GpioInputs; // Instância para o bloco 0
    int Status2;

    // 1. Inicializa o bloco de Entradas (axi_gpio_0) 
    Status2 = XGpio_Initialize(&GpioInputs, GPIO_INPUTS_DEVICE_ID);
    if (Status2 != XST_SUCCESS) {
        xil_printf("Erro ao inicializar axi_gpio_0 (Entradas)!\r\n");
        return XST_FAILURE;
    }

    // 3. Configura as Direções (0 = Saída, 1 = Entrada)
    XGpio_SetDataDirection(&GpioInputs, BUTTONS_CHANNEL, 0xFFFFFFFF);  // Canal 1 como Entrada
    XGpio_SetDataDirection(&GpioInputs, SWITCHES_CHANNEL, 0xFFFFFFFF); // Canal 2 como Entrada

    xil_printf("Configuracao concluida! Monitore o terminal e altere os estados.\r\n");

    xil_printf("Teste HDMI iniciado com sucesso. A tela deve estar vermelha.\r\n");

    // Show menu com escolhas
    // Se botão 1, carrega tron
    // Se botão 2, Xonix 
    int a;
    a = tron_game(pFrames, dispCtrl);

    return a;
}