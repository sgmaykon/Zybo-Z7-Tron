#include "drawing.h"
//#include "sprites.h"
#include "constants.h"
#include "xil_types.h"
#include "xil_cache.h"
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
 
int GetSafeZoom(int sprite_size, int colunas, int linhas) {
    int max_zoom_x = GAME_WIDTH  / (colunas * sprite_size);
    int max_zoom_y = GAME_HEIGHT / (linhas  * sprite_size);
    int max_zoom = (max_zoom_x < max_zoom_y) ? max_zoom_x : max_zoom_y;
 
    if (max_zoom < 1) max_zoom = 1; // nunca deixa reduzir a zero
 
    return (ZOOM_FACTOR < max_zoom) ? ZOOM_FACTOR : max_zoom;
}
 
void DrawSprite(u8* frameBufPtr, int screen_x, int screen_y, const u8* sprite,
                int width, int height, int zoom_factor, bool flip_h, bool flip_v) {
    if (sprite == NULL) return;
 
    for (int y = 0; y < height; y++) {
        int src_y = flip_v ? (height - 1 - y) : y; // espelha verticalmente (baixo = cima invertido)
 
        for (int x = 0; x < width; x++) {
            int src_x = flip_h ? (width - 1 - x) : x; // espelha horizontalmente (direita = esquerda invertido)
 
            int src_idx = (src_y * width * 3) + (src_x * 3);
            u8 b = sprite[src_idx + 0];
            u8 g = sprite[src_idx + 1];
            u8 r = sprite[src_idx + 2];
 
            if (b == CHROMA_KEY_B && g == CHROMA_KEY_G && r == CHROMA_KEY_R) {
                continue;
            }
 
            for (int zy = 0; zy < zoom_factor; zy++) {
                int dst_y = screen_y + (y * zoom_factor) + zy;
                if (dst_y < 0 || dst_y >= DEMO_HEIGHT) continue;
 
                for (int zx = 0; zx < zoom_factor; zx++) {
                    int dst_x = screen_x + (x * zoom_factor) + zx;
                    if (dst_x < 0 || dst_x >= DEMO_WIDTH) continue;
 
                    int dst_idx = (dst_y * DEMO_STRIDE) + (dst_x * 3);
                    frameBufPtr[dst_idx + 0] = b;
                    frameBufPtr[dst_idx + 1] = g;
                    frameBufPtr[dst_idx + 2] = r;
                }
            }
        }
    }
}
 
void DrawBoardBorder(u8 *frameBufPtr){
    u32 x_offset = (DEMO_WIDTH - GAME_WIDTH) / 2;
    u32 y_offset = (DEMO_HEIGHT - GAME_HEIGHT) / 2;
 
    for (u32 y = 0; y < GAME_HEIGHT; y++) {
        for (u32 x = 0; x < GAME_WIDTH; x++) {
            u32 y_center = y + y_offset;
            u32 x_center = x + x_offset;
            u32 idx = (y_center * DEMO_STRIDE) + (x_center * 3);
 
            // Condição das bordas
            if (y < BORDER_PIXELS || y >= (GAME_HEIGHT - BORDER_PIXELS) ||
                x < BORDER_PIXELS || x >= (GAME_WIDTH - BORDER_PIXELS)) {
 
                frameBufPtr[idx + 0] = 255; // Azul (Componente B)
                frameBufPtr[idx + 1] = 255; // Verde (Componente G) -> Cria Ciano brilhante
                frameBufPtr[idx + 2] = 0;   // Vermelho (Componente R)
            } else {
                // Fundo escuro do jogo (Estilo grade clássica)
                frameBufPtr[idx + 0] = 20;  // Azul escuro
                frameBufPtr[idx + 1] = 0;
                frameBufPtr[idx + 2] = 0;
            }
        }
    }
}
 
/*
 * Versão simplificada e corrigida do desenho das motos.
 *
 * Bugs do código original que foram corrigidos aqui:
 *   1) Não respeitava chroma-key -> o fundo mágico (0xFF,0x00,0xFF) era
 *      desenhado por cima do jogo, "quadrado" ao redor da moto.
 *   2) Não suportava zoom_factor -> moto sempre saía 1:1, sem poder escalar.
 *   3) Índice de origem calculado corretamente (linha inteira da folha =
 *      MOTO_SPRITE_W * TOTAL_MOTOS pixels, cada moto ocupa uma fatia de
 *      MOTO_SPRITE_W dentro dessa linha).
 *
 * x_game/y_game = canto superior-esquerdo do sprite, em coordenadas de
 * jogo (0..GAME_WIDTH, 0..GAME_HEIGHT). A função já soma o GAME_OFFSET.
 */
void DrawMotoSprite(u8 *frameBufPtr, int x_game, int y_game, MotoSpriteID id, int zoom_factor) {
    if (zoom_factor < 1) zoom_factor = 1;

    // Calcula os offsets de centralização do espaço 800x600 na tela física
    int x_offset = (int)((DEMO_WIDTH - GAME_WIDTH) / 2);
    int y_offset = (int)((DEMO_HEIGHT - GAME_HEIGHT) / 2);

    // --- NOVA LÓGICA DE CÁLCULO DE PASSO ---
    // Cada bloco pula exatamente 33 pixels para o lado devido à grade invisível
    const u32 PASSO_HORIZONTAL_COM_GRADE = 33; 
    u32 sprite_x_inicial_na_folha = (u32)id * PASSO_HORIZONTAL_COM_GRADE;

    // Stride da folha de sprites original (pixels por linha inteira da folha)
    const u32 sheet_stride_px = MOTO_SPRITE_W * TOTAL_MOTOS; 

    for (int row = 0; row < (int)MOTO_SPRITE_H; row++) {
        // 1. Proteção de borda vertical: Desenhamos apenas as linhas internas
        if (row <= 1 || row >= (int)MOTO_SPRITE_H - 2) continue;

        for (int col = 0; col < (int)MOTO_SPRITE_W; col++) {
            // 1. Proteção de borda horizontal: Desenhamos apenas as colunas internas
            if (col <= 1 || col >= (int)MOTO_SPRITE_W - 2) continue;

            // Calcula a posição exata do pixel dentro da folha sprites.h
            u32 folha_x = sprite_x_inicial_na_folha + (u32)col;
            u32 src_idx = ((u32)row * sheet_stride_px * 3) + (folha_x * 3);

            u8 sprite_b = fileira_motos_data[src_idx + 0];
            u8 sprite_g = fileira_motos_data[src_idx + 1];
            u8 sprite_r = fileira_motos_data[src_idx + 2];

            // 2. Filtro de diagnóstico agressivo (Chroma-key dinâmico)
            // Remove o fundo roxo/rosa da grade
            if ((sprite_r > 0x10) && (sprite_b > 0x10) && (sprite_g < 0x15) && (abs((int)sprite_r - (int)sprite_b) < 15)) {
                continue; 
            }
            // Remove as bordas pretas residuais
            if (sprite_r < 0x15 && sprite_g < 0x15 && sprite_b < 0x15) {
                continue; 
            }

            // --- BLOCO DE RENDERIZAÇÃO COM ZOOM ---
            for (int zy = 0; zy < zoom_factor; zy++) {
                int screen_y = y_game + y_offset + (row * zoom_factor) + zy;
                // O cast para (int) evita o bug de comparação unsigned do C
                if (screen_y < 0 || screen_y >= (int)DEMO_HEIGHT) continue;

                for (int zx = 0; zx < zoom_factor; zx++) {
                    int screen_x = x_game + x_offset + (col * zoom_factor) + zx;
                    if (screen_x < 0 || screen_x >= (int)DEMO_WIDTH) continue;

                    // Calcula o índice de destino no ponteiro do Framebuffer
                    u32 dest_idx = ((u32)screen_y * DEMO_STRIDE) + ((u32)screen_x * 3);
                    
                    frameBufPtr[dest_idx + 0] = sprite_b; // B
                    frameBufPtr[dest_idx + 1] = sprite_g; // G
                    frameBufPtr[dest_idx + 2] = sprite_r; // R
                }
            }
            // --------------------------------------
        }
    }
}
 
/* ---------------------------------------------------------------------- */
/* Primitivas utilitárias                                                  */
/* ---------------------------------------------------------------------- */
 
void DrawFilledRect(u8 *frameBufPtr, int x, int y, int w, int h, u8 b, u8 g, u8 r) {
    int x0 = x, y0 = y, x1 = x + w, y1 = y + h;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > DEMO_WIDTH)  x1 = DEMO_WIDTH;
    if (y1 > DEMO_HEIGHT) y1 = DEMO_HEIGHT;
 
    for (int yy = y0; yy < y1; yy++) {
        u32 row_idx = yy * DEMO_STRIDE;
        for (int xx = x0; xx < x1; xx++) {
            u32 idx = row_idx + (xx * 3);
            frameBufPtr[idx + 0] = b;
            frameBufPtr[idx + 1] = g;
            frameBufPtr[idx + 2] = r;
        }
    }
}
 
/* ---------------------------------------------------------------------- */
/* Fonte bitmap 5x7 (apenas os caracteres usados nas telas do jogo)        */
/* Cada byte representa uma linha do glifo; bit4 = coluna esquerda,        */
/* bit0 = coluna direita (5 bits usados por linha).                        */
/* ---------------------------------------------------------------------- */
 
static const u8 FONT_A[7] = {0b01110,0b10001,0b10001,0b11111,0b10001,0b10001,0b10001};
static const u8 FONT_E[7] = {0b11111,0b10000,0b10000,0b11110,0b10000,0b10000,0b11111};
static const u8 FONT_G[7] = {0b01111,0b10000,0b10000,0b10111,0b10001,0b10001,0b01111};
static const u8 FONT_M[7] = {0b10001,0b11011,0b10101,0b10001,0b10001,0b10001,0b10001};
static const u8 FONT_N[7] = {0b10001,0b11001,0b10101,0b10011,0b10001,0b10001,0b10001};
static const u8 FONT_O[7] = {0b01110,0b10001,0b10001,0b10001,0b10001,0b10001,0b01110};
static const u8 FONT_P[7] = {0b11110,0b10001,0b10001,0b11110,0b10000,0b10000,0b10000};
static const u8 FONT_R[7] = {0b11110,0b10001,0b10001,0b11110,0b10100,0b10010,0b10001};
static const u8 FONT_S[7] = {0b01111,0b10000,0b10000,0b01110,0b00001,0b00001,0b11110};
static const u8 FONT_T[7] = {0b11111,0b00100,0b00100,0b00100,0b00100,0b00100,0b00100};
static const u8 FONT_V[7] = {0b10001,0b10001,0b10001,0b10001,0b10001,0b01010,0b00100};
static const u8 FONT_W[7] = {0b10001,0b10001,0b10001,0b10101,0b10101,0b11011,0b10001};
 
static const u8 FONT_0[7] = {0b01110,0b10001,0b10011,0b10101,0b11001,0b10001,0b01110};
static const u8 FONT_1[7] = {0b00100,0b01100,0b00100,0b00100,0b00100,0b00100,0b01110};
static const u8 FONT_2[7] = {0b01110,0b10001,0b00001,0b00010,0b00100,0b01000,0b11111};
static const u8 FONT_3[7] = {0b01110,0b10001,0b00001,0b00110,0b00001,0b10001,0b01110};
static const u8 FONT_4[7] = {0b00010,0b00110,0b01010,0b10010,0b11111,0b00010,0b00010};
static const u8 FONT_5[7] = {0b11111,0b10000,0b10000,0b11110,0b00001,0b10001,0b01110};
static const u8 FONT_6[7] = {0b00110,0b01000,0b10000,0b11110,0b10001,0b10001,0b01110};
static const u8 FONT_7[7] = {0b11111,0b00001,0b00010,0b00100,0b01000,0b01000,0b01000};
static const u8 FONT_8[7] = {0b01110,0b10001,0b10001,0b01110,0b10001,0b10001,0b01110};
static const u8 FONT_9[7] = {0b01110,0b10001,0b10001,0b01111,0b00001,0b00010,0b01100};
 
static const u8 FONT_SPACE[7] = {0,0,0,0,0,0,0};
 
static const u8 *GetGlyph(char c) {
    switch (c) {
        case 'A': return FONT_A;
        case 'E': return FONT_E;
        case 'G': return FONT_G;
        case 'M': return FONT_M;
        case 'N': return FONT_N;
        case 'O': return FONT_O;
        case 'P': return FONT_P;
        case 'R': return FONT_R;
        case 'S': return FONT_S;
        case 'T': return FONT_T;
        case 'V': return FONT_V;
        case 'W': return FONT_W;
        case '0': return FONT_0;
        case '1': return FONT_1;
        case '2': return FONT_2;
        case '3': return FONT_3;
        case '4': return FONT_4;
        case '5': return FONT_5;
        case '6': return FONT_6;
        case '7': return FONT_7;
        case '8': return FONT_8;
        case '9': return FONT_9;
        default:  return FONT_SPACE; // qualquer caractere não suportado vira espaço
    }
}
 
#define FONT_COLS 5
#define FONT_ROWS 7
#define FONT_SPACING 1 // colunas em branco entre caracteres (em "pixels de fonte")
 
void DrawChar(u8 *frameBufPtr, int x, int y, char c, int scale, u8 b, u8 g, u8 r) {
    const u8 *glyph = GetGlyph(c);
 
    for (int row = 0; row < FONT_ROWS; row++) {
        u8 line = glyph[row];
        for (int col = 0; col < FONT_COLS; col++) {
            int bit = (line >> (FONT_COLS - 1 - col)) & 0x1;
            if (bit) {
                DrawFilledRect(frameBufPtr, x + col * scale, y + row * scale, scale, scale, b, g, r);
            }
        }
    }
}
 
void DrawText(u8 *frameBufPtr, int x, int y, const char *text, int scale, u8 b, u8 g, u8 r) {
    int cursor_x = x;
    for (const char *p = text; *p != '\0'; p++) {
        DrawChar(frameBufPtr, cursor_x, y, *p, scale, b, g, r);
        cursor_x += (FONT_COLS + FONT_SPACING) * scale;
    }
}
 
int TextPixelWidth(const char *text, int scale) {
    int len = (int)strlen(text);
    if (len == 0) return 0;
    // N caracteres = N*FONT_COLS + (N-1) espaços entre eles
    return (len * FONT_COLS + (len - 1) * FONT_SPACING) * scale;
}
 
void DrawTextCentered(u8 *frameBufPtr, int center_x, int y, const char *text, int scale, u8 b, u8 g, u8 r) {
    int w = TextPixelWidth(text, scale);
    DrawText(frameBufPtr, center_x - w / 2, y, text, scale, b, g, r);
}