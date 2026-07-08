#ifndef DRAWING_H
#define DRAWING_H
 
#include "xil_types.h"
#include "constants.h"
#include "xil_cache.h"
#include "sprites.h"
#include <stdbool.h>
#include <stdint.h>
 
/* ---- Primitivas genéricas de sprite ---- */
void DrawSprite(u8* frameBufPtr, int screen_x, int screen_y, const u8* sprite,
                int width, int height, int zoom_factor, bool flip_h, bool flip_v);
 
int GetSafeZoom(int sprite_size, int colunas, int linhas);
 
void DrawBoardBorder(u8 * frameBufPtr);
 
/* ---- Motos (Tron) ----
 * Desenha, de forma simples, uma das 10 motos/sprites presentes na folha
 * fileira_motos_data (ver sprites.h), já aplicando chroma-key e zoom.
 * x_game/y_game são coordenadas dentro da arena de jogo (0..GAME_WIDTH/HEIGHT),
 * a função já soma o GAME_OFFSET_X/Y internamente.
 */
void DrawMotoSprite(u8 *frameBufPtr, int x_game, int y_game, MotoSpriteID id, int zoom_factor);
 
/* ---- Primitivas de desenho utilitárias ---- */
void DrawFilledRect(u8 *frameBufPtr, int x, int y, int w, int h, u8 b, u8 g, u8 r);
 
/* ---- Texto bitmap (fonte 5x7) para telas de menu/HUD ----
 * Suporta: A E G M N O P R S T V W, dígitos 0-9 e espaço (maiúsculas apenas).
 */
void DrawChar(u8 *frameBufPtr, int x, int y, char c, int scale, u8 b, u8 g, u8 r);
void DrawText(u8 *frameBufPtr, int x, int y, const char *text, int scale, u8 b, u8 g, u8 r);
void DrawTextCentered(u8 *frameBufPtr, int center_x, int y, const char *text, int scale, u8 b, u8 g, u8 r);
int  TextPixelWidth(const char *text, int scale);
 
#endif