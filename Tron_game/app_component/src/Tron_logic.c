#include <stdlib.h>
#include <unistd.h>
#include "display_ctrl/display_ctrl.h"
#include "xgpio.h"
#include "constants.h"
#include "drawing.h"
#include "sprites.h"
#include "xil_cache.h" 

#define MAX_RASTRO ((GAME_WIDTH * GAME_HEIGHT) / 128)
#define MAX_PLAYERS 6
#define MOTO_ZOOM   2   // fator de escala da moto (32x32 -> 64x64 na tela)

/*
    Fluxo do estágio (conforme pedido):
      MENU        -> espera SW0 == 1 para começar
      PLAYING     -> jogo rodando (jogador + bots)
      STAGE_CLEAR -> todos os bots morreram e o jogador sobreviveu: mostra
                     "STAGE N", espera um tempinho e sobe de dificuldade
      GAME_OVER   -> o jogador morreu: mostra "GAME OVER" e espera SW0
                     (solta e aperta de novo) para voltar ao menu

    A cada 2 estágios aumenta em 1 o número de motos em jogo, até MAX_PLAYERS.
*/
typedef enum {
    STATE_MENU = 0,
    STATE_PLAYING,
    STATE_STAGE_CLEAR,
    STATE_GAME_OVER
} GameState;

typedef struct {
    int x;
    int y;
} Coordinate;

typedef struct Actor_Tron{
 float x, y;
 int x_direction; // 1 direita | -1 Esquerda
 int y_direction; // 1 Baixo | -1 Cima
 float speed;
 char alive;
 char COM;            // 1 = controlado pela IA, 0 = jogador humano
 int is_blue;          // 1 = moto azul (jogador), 0 = moto amarela (bot)
 int explosion_timer;  // >0 enquanto deve desenhar a animação de explosão
 float base_speed;
  int ia_cooldown; 
 Coordinate rastro[MAX_RASTRO];
 int tamanho_rastro;
} Actor_Tron;

static u8   head_backup[2][MAX_PLAYERS][MOTO_PATCH_H][MOTO_PATCH_W][3];
static int  head_backup_x[2][MAX_PLAYERS];
static int  head_backup_y[2][MAX_PLAYERS];
static bool head_backup_valid[2][MAX_PLAYERS];

static void head_backup_reset(void) {
    memset(head_backup_valid, 0, sizeof(head_backup_valid));
}

static void SavePatch(u8 *buf, int x, int y, int w, int h, u8 dst[MOTO_PATCH_H][MOTO_PATCH_W][3]) {
    for (int row = 0; row < h; row++) {
        int sy = y + row;
        if (sy < 0 || sy >= DEMO_HEIGHT) continue;
        for (int col = 0; col < w; col++) {
            int sx = x + col;
            if (sx < 0 || sx >= DEMO_WIDTH) continue;
            int idx = (sy * DEMO_STRIDE) + (sx * 3);
            dst[row][col][0] = buf[idx + 0];
            dst[row][col][1] = buf[idx + 1];
            dst[row][col][2] = buf[idx + 2];
        }
    }
}

static void RestorePatch(u8 *buf, int x, int y, int w, int h, u8 src[MOTO_PATCH_H][MOTO_PATCH_W][3]) {
    for (int row = 0; row < h; row++) {
        int sy = y + row;
        if (sy < 0 || sy >= DEMO_HEIGHT) continue;
        for (int col = 0; col < w; col++) {
            int sx = x + col;
            if (sx < 0 || sx >= DEMO_WIDTH) continue;
            int idx = (sy * DEMO_STRIDE) + (sx * 3);
            buf[idx + 0] = src[row][col][0];
            buf[idx + 1] = src[row][col][1];
            buf[idx + 2] = src[row][col][2];
        }
    }
}


static int8_t grid_owner[GAME_HEIGHT][GAME_WIDTH];
static int grid_committed[MAX_PLAYERS]; // até que ponto do rastro de cada ator já foi gravado no grid
/* Pontos de partida espalhados pela arena (coordenadas de jogo, 0..GAME_WIDTH/HEIGHT) */
#define SPAWN_COUNT 6
typedef struct {
    float x, y;
    int x_dir, y_dir;
} SpawnPoint;

static const SpawnPoint spawn_points[SPAWN_COUNT] = {
    { 120.0f,  120.0f,  1,  0 },
    { 1160.0f, 120.0f, -1,  0 },
    { 120.0f,  904.0f,  1,  0 },
    { 1160.0f, 904.0f, -1,  0 },
    { 640.0f,  120.0f,  0,  1 },
    { 640.0f,  904.0f,  0, -1 },
};

/* Cor do rastro (B,G,R) para jogador (azul) e bots (amarelo) */
static const u8 TRAIL_COLOR_BLUE[3]   = { 230, 90,  20 };
static const u8 TRAIL_COLOR_YELLOW[3] = {   0, 210, 255 };

float base_speed = 4;
void Destroy_Actor_Tron(Actor_Tron * moto){
    moto->alive = 0;
    moto->explosion_timer = 36; // ~0.6s a 60 FPS de animação de explosão
}

// Acelerar ou desacelear
void update_movement(Actor_Tron* moto) {
    if (!moto->alive) return;

    int antigo_x = (int)moto->x;
    int antigo_y = (int)moto->y;

    moto->x += (moto->x_direction * moto->speed);
    moto->y += (moto->y_direction * moto->speed);

    int novo_x = (int)moto->x;
    int novo_y = (int)moto->y;

    int dx = novo_x - antigo_x;
    int dy = novo_y - antigo_y;
    int steps = (dx != 0) ? abs(dx) : abs(dy);

    // Preenche CADA pixel percorrido neste frame (não só o final).
    // Sem isso, com speed > 1, o rastro fica cheio de buracos e
    // rastros de velocidades diferentes quase nunca coincidem exatamente.
    for (int s = 1; s <= steps; s++) {
        int px = antigo_x + (moto->x_direction * s);
        int py = antigo_y + (moto->y_direction * s);
        if (moto->tamanho_rastro < MAX_RASTRO) {
            moto->rastro[moto->tamanho_rastro].x = px;
            moto->rastro[moto->tamanho_rastro].y = py;
            moto->tamanho_rastro++;
        }
    }
}


void check_collisions(Actor_Tron actors[MAX_PLAYERS], int actor_num, const int prev_len[MAX_PLAYERS]) {
    char actor_deaths[MAX_PLAYERS] = {0};
    char death_count = 0;
    
    // Calcula a metade do tamanho para alinhar perfeitamente com o offset do desenho
    int half_size = TRAIL_SIZE / 2;

    for (int i = 0; i < actor_num; i++) {
        if (!actors[i].alive) continue;

        for (int p = prev_len[i]; p < actors[i].tamanho_rastro && !actor_deaths[i]; p++) {
            int cx = actors[i].rastro[p].x;
            int cy = actors[i].rastro[p].y;

            int margem_parede = 10; 
            if ((cx - half_size < margem_parede) || (cx - half_size + TRAIL_SIZE > GAME_WIDTH - margem_parede) ||
                (cy - half_size < margem_parede) || (cy - half_size + TRAIL_SIZE > GAME_HEIGHT - margem_parede)) {
                actor_deaths[i] = 1; 
                death_count++; 
                break;
            }

            // 2. COLISÃO COM O GRID LÓGICO (Varre a área 8x8 da cabeça da moto)
            bool hit = false;
            for (int dy = -half_size; dy < -half_size + TRAIL_SIZE; dy++) {
                for (int dx = -half_size; dx < -half_size + TRAIL_SIZE; dx++) {
                    int gx = cx + dx;
                    int gy = cy + dy;

                    // Garante que não vamos ler memória fora da matriz do grid
                    if (gx >= 0 && gx < GAME_WIDTH && gy >= 0 && gy < GAME_HEIGHT) {
                        if (grid_owner[gy][gx] != -1) {
                            hit = true;
                            break;
                        }
                    }
                }
                if (hit) break; // Sai do loop de y se já colidiu
            }

            if (hit) {
                actor_deaths[i] = 1; 
                death_count++; 
                break;
            }
        }
    }

    if (death_count > 0) {
        for (int i = 0; i < actor_num; i++) {
            if (actor_deaths[i]) Destroy_Actor_Tron(&actors[i]);
        }
    }
}
static void grid_reset(void) {
    memset(grid_owner, -1, sizeof(grid_owner));
    for (int i = 0; i < MAX_PLAYERS; i++) grid_committed[i] = 0;
}

// "Confirma" no grid os pontos do rastro que já passaram da janela de
// imunidade. Só processa o que é NOVO desde a última chamada — custo
// proporcional aos pixels adicionados neste frame, nunca ao histórico total.
static void grid_commit_trails(Actor_Tron actors[], int actor_num) {
    for (int i = 0; i < actor_num; i++) {
        int commit_until = actors[i].tamanho_rastro - IMUNIDADE_PONTOS;
        if (commit_until < 0) commit_until = 0;

        for (int k = grid_committed[i]; k < commit_until; k++) {
            int x = actors[i].rastro[k].x;
            int y = actors[i].rastro[k].y;
            if (x >= 0 && x < GAME_WIDTH && y >= 0 && y < GAME_HEIGHT) {
                grid_owner[y][x] = (int8_t)i;
            }
        }
        grid_committed[i] = commit_until;
    }
}

// Retorna 1 se a coordenada for perigosa (colisão), 0 se estiver livre
int checar_perigo_posicao(int x, int y, Actor_Tron actors[], int actor_num) {
    (void)actors; (void)actor_num; // não precisamos mais varrer listas
    if (x < 10 || x >= GAME_WIDTH - 10 || y < 10 || y >= GAME_HEIGHT - 10) return 1;
    return (grid_owner[y][x] != -1) ? 1 : 0;
}


static int distancia_livre(int x, int y, int step_x, int step_y, int max_dist,
                           Actor_Tron actors[], int actor_num) {
    const int PASSO = 4;
    for (int d = PASSO; d <= max_dist; d += PASSO) {
        int px = x + step_x * d;
        int py = y + step_y * d;
        if (checar_perigo_posicao(px, py, actors, actor_num)) {
            return d - PASSO;
        }
    }
    return max_dist;
}

// Estima onde o player vai estar daqui a pouco, assumindo que ele mantém
// a direção atual. É o "ponto de interceptação" que os bots tentam cortar.
static void prever_posicao_player(Actor_Tron *player, float dist, float *out_x, float *out_y) {
    *out_x = player->x + player->x_direction * dist;
    *out_y = player->y + player->y_direction * dist;
}

// Combina segurança (espaço livre) com agressividade (aproximação do alvo).
// dir_x/dir_y é a direção candidata; a função projeta onde o bot ficaria
// daqui a alguns frames se for por ali, e compara com o ponto de interceptação.
static float score_direcao(Actor_Tron *bot, int dir_x, int dir_y, int livre,
                           int distancia_olhar, float alvo_x, float alvo_y) {
    float seguranca = (distancia_olhar > 0) ? (float)livre / (float)distancia_olhar : 1.0f;
    if (seguranca > 1.0f) seguranca = 1.0f;

    float novo_x = bot->x + dir_x * 30.0f;
    float novo_y = bot->y + dir_y * 30.0f;

    float dx = alvo_x - novo_x;
    float dy = alvo_y - novo_y;
    float dist_alvo_sq = dx * dx + dy * dy;

    // Quanto menor a distância ao alvo, maior a pontuação de agressão
    // (curva suave, sem sqrt, pra ser barato em bare-metal sem FPU dedicada).
    float agressao = 1.0f / (1.0f + dist_alvo_sq / (300.0f * 300.0f));

    return seguranca * (1.0f - BOT_AGGRESSIVIDADE) + agressao * BOT_AGGRESSIVIDADE;
}

static void update_bot_speed(Actor_Tron* bot, int livre_frente, int distancia_olhar) {
    float min_speed = bot->base_speed * BOT_SPEED_MIN_MULT;
    float max_speed = bot->base_speed * BOT_SPEED_MAX_MULT;

    // Proporção do espaço livre à frente: 0 = parede colada, 1 = via limpa
    float folga = (distancia_olhar > 0) ? (float)livre_frente / (float)distancia_olhar : 1.0f;

    float alvo_speed;
    if (folga > 0.6f)       alvo_speed = max_speed;      // caminho livre -> acelera
    else if (folga < 0.25f) alvo_speed = min_speed;      // apertado -> desacelera p/ manobrar
    else                    alvo_speed = bot->base_speed; // situação normal

    // Transição gradual, não instantânea — evita saltos bruscos que
    // bagunçariam o distancia_olhar (que depende da própria speed) e
    // fariam o bot "gaguejar" de direção de frame a frame.
    if (bot->speed < alvo_speed) {
        bot->speed += BOT_SPEED_ACCEL;
        if (bot->speed > alvo_speed) bot->speed = alvo_speed;
    } else if (bot->speed > alvo_speed) {
        bot->speed -= BOT_SPEED_ACCEL;
        if (bot->speed < alvo_speed) bot->speed = alvo_speed;
    }
}

void update_bot_ia(Actor_Tron* bot, Actor_Tron actors[], int actor_num) {
    if (!bot->alive || !bot->COM) return;

    Actor_Tron *player = &actors[0]; // por convenção, índice 0 é sempre o jogador humano

    int distancia_olhar = (int)(bot->speed * 25);
    if (distancia_olhar < 60) distancia_olhar = 60;

    int livre_frente = distancia_livre((int)bot->x, (int)bot->y,
                                        bot->x_direction, bot->y_direction,
                                        distancia_olhar, actors, actor_num);

    // Ponto que os bots tentam cortar: à frente do player, na direção dele
    float alvo_x, alvo_y;
    prever_posicao_player(player, BOT_DIST_PREVISAO, &alvo_x, &alvo_y);

    int margem_reacao = (int)(bot->speed * 8);
    bool precisa_reagir = (livre_frente < margem_reacao);

    // Reavaliação proativa: só entra em jogo se não há perigo imediato E
    // o cooldown já zerou (evita o bot ficando indeciso, virando toda hora)
    bool pode_reavaliar_proativo = (!precisa_reagir) && (bot->ia_cooldown <= 0);

    if (precisa_reagir || pode_reavaliar_proativo) {

        int dir_a_x = 0, dir_a_y = 0, dir_b_x = 0, dir_b_y = 0;
        if (bot->y_direction != 0) { dir_a_x = 1;  dir_b_x = -1; }
        else                       { dir_a_y = 1;  dir_b_y = -1; }

        int livre_a = distancia_livre((int)bot->x, (int)bot->y, dir_a_x, dir_a_y,
                                       distancia_olhar, actors, actor_num);
        int livre_b = distancia_livre((int)bot->x, (int)bot->y, dir_b_x, dir_b_y,
                                       distancia_olhar, actors, actor_num);

        // --- Filtro de segurança: descarta direções perigosas antes de
        // considerar agressividade. O bot NUNCA vira pra um lado inseguro
        // só pra perseguir o player.
        bool a_segura = livre_a >= BOT_MARGEM_SEGURANCA;
        bool b_segura = livre_b >= BOT_MARGEM_SEGURANCA;

        int escolha_x = bot->x_direction, escolha_y = bot->y_direction; // default: mantém
        bool decidiu = false;

        if (a_segura && b_segura) {
            // Ambas seguras -> escolhe pela pontuação (segurança + agressão)
            float score_a = score_direcao(bot, dir_a_x, dir_a_y, livre_a, distancia_olhar, alvo_x, alvo_y);
            float score_b = score_direcao(bot, dir_b_x, dir_b_y, livre_b, distancia_olhar, alvo_x, alvo_y);

            if (precisa_reagir) {
                // Em reação a perigo, sempre decide (precisa virar pra algum lado)
                if (score_a >= score_b) { escolha_x = dir_a_x; escolha_y = dir_a_y; }
                else                    { escolha_x = dir_b_x; escolha_y = dir_b_y; }
                decidiu = true;
            } else {
                // Proativo: só vira se a manobra realmente compensar,
                // senão o bot fica "tremendo" de direção sem necessidade
                float melhor_score = (score_a >= score_b) ? score_a : score_b;
                float score_manter = score_direcao(bot, bot->x_direction, bot->y_direction,
                                                    livre_frente, distancia_olhar, alvo_x, alvo_y);
                if (melhor_score > score_manter + 0.12f) { // margem mínima de ganho
                    if (score_a >= score_b) { escolha_x = dir_a_x; escolha_y = dir_a_y; }
                    else                    { escolha_x = dir_b_x; escolha_y = dir_b_y; }
                    decidiu = true;
                }
            }
        } else if (precisa_reagir) {
            // Perigo real e só um lado é seguro (ou nenhum) -> sobrevivência first
            if (a_segura)      { escolha_x = dir_a_x; escolha_y = dir_a_y; decidiu = true; }
            else if (b_segura) { escolha_x = dir_b_x; escolha_y = dir_b_y; decidiu = true; }
            else {
                // Ambos ruins: escolhe o menos pior (desespero, igual antes)
                if (livre_a >= livre_b) { escolha_x = dir_a_x; escolha_y = dir_a_y; }
                else                    { escolha_x = dir_b_x; escolha_y = dir_b_y; }
                decidiu = true;
            }
        }

        if (decidiu) {
            bot->x_direction = escolha_x;
            bot->y_direction = escolha_y;
            bot->ia_cooldown = BOT_REAVALIA_FRAMES;
        }
    }

    if (bot->ia_cooldown > 0) bot->ia_cooldown--;

    update_bot_speed(bot, livre_frente, distancia_olhar);
}
/* Reposiciona/reinicializa os "player_count" primeiros atores para o início
 * de um novo estágio. A velocidade dos bots cresce levemente a cada estágio
 * (até um teto), enquanto o jogador mantém velocidade fixa e previsível. */
static void ResetStage(Actor_Tron actors[MAX_PLAYERS], int player_count, int stage) {
    float bot_speed = 3.0f + (float)(stage - 1) * 0.15f;
    if (bot_speed > 6.0f) bot_speed = 6.0f;

    for (int i = 0; i < player_count; i++) {
        int spawn_idx = i % SPAWN_COUNT;
        actors[i].x = spawn_points[spawn_idx].x;
        actors[i].y = spawn_points[spawn_idx].y;
        actors[i].x_direction = spawn_points[spawn_idx].x_dir;
        actors[i].y_direction = spawn_points[spawn_idx].y_dir;
        actors[i].speed = (i == 0) ? 4.0f : bot_speed;
        actors[i].base_speed = actors[i].speed;   // <-- novo: referência
        actors[i].alive = 1;
        actors[i].COM = (i == 0) ? 0 : 1;
        actors[i].is_blue = (i == 0) ? 1 : 0;
        actors[i].explosion_timer = 0;
        actors[i].tamanho_rastro = 0;
    }
    
    // Limpeza das lógicas de colisão e dos backups de tela
    grid_reset();
    head_backup_reset();
}
static MotoSpriteID GetMotoSpriteID(int is_blue, int x_dir, int y_dir) {
    if (y_dir == -1) return is_blue ? MOTO_AZUL_CIMA     : MOTO_AMARELA_CIMA;
    if (y_dir ==  1) return is_blue ? MOTO_AZUL_BAIXO    : MOTO_AMARELA_BAIXO;
    if (x_dir == -1) return is_blue ? MOTO_AZUL_ESQUERDA : MOTO_AMARELA_ESQUERDA;
    return is_blue ? MOTO_AZUL_DIREITA : MOTO_AMARELA_DIREITA; // default = direita
}

/* Desenha o rastro de todas as motos como pequenos blocos (mais visível que
 * um único pixel na resolução de saída 1920x1080). */
static void DrawActorsTrails(u8 *buf0, u8 *buf1, Actor_Tron actors[], int count,
                              const int prev_len[MAX_PLAYERS]) {
    for (int i = 0; i < count; i++) {
        const u8 *color = actors[i].is_blue ? TRAIL_COLOR_BLUE : TRAIL_COLOR_YELLOW;

        for (int k = prev_len[i]; k < actors[i].tamanho_rastro; k++) {
            int screen_x = actors[i].rastro[k].x + GAME_OFFSET_X - TRAIL_SIZE / 2;
            int screen_y = actors[i].rastro[k].y + GAME_OFFSET_Y - TRAIL_SIZE / 2;
            DrawFilledRect(buf0, screen_x, screen_y, TRAIL_SIZE, TRAIL_SIZE, color[0], color[1], color[2]);
            DrawFilledRect(buf1, screen_x, screen_y, TRAIL_SIZE, TRAIL_SIZE, color[0], color[1], color[2]);
        }
    }
}

/* Desenha a "cabeça" (sprite da moto voltada na direção certa) de cada ator
 * vivo, ou a animação de explosão para quem acabou de morrer. */
static void DrawActorsHeads(u8 *buf, int buf_idx, Actor_Tron actors[], int count, int zoom_factor) {
    int patch_w = MOTO_SPRITE_W * zoom_factor;
    int patch_h = MOTO_SPRITE_H * zoom_factor;

    for (int i = 0; i < count; i++) {
        // Coordenadas de jogo (sem offset — DrawMotoSprite soma o GAME_OFFSET internamente)
        int render_x = (int)actors[i].x - patch_w / 2;
        int render_y = (int)actors[i].y - patch_h / 2;

        // Coordenadas absolutas de tela — usadas só pro backup/restore de pixels
        int screen_x = render_x + GAME_OFFSET_X;
        int screen_y = render_y + GAME_OFFSET_Y;

        // 1. Apaga o "fantasma": restaura o que estava embaixo da última vez
        // que a cabeça foi desenhada NESTE buffer específico.
        if (head_backup_valid[buf_idx][i]) {
            RestorePatch(buf, head_backup_x[buf_idx][i], head_backup_y[buf_idx][i],
                         patch_w, patch_h, head_backup[buf_idx][i]);
        }

        if (actors[i].alive || actors[i].explosion_timer > 0) {
            // 2. Salva o fundo limpo (borda/rastro) de baixo da posição nova
            // ANTES de desenhar a moto por cima.
            SavePatch(buf, screen_x, screen_y, patch_w, patch_h, head_backup[buf_idx][i]);
            head_backup_x[buf_idx][i] = screen_x;
            head_backup_y[buf_idx][i] = screen_y;
            head_backup_valid[buf_idx][i] = true;

            MotoSpriteID id;
            if (actors[i].alive) {
                id = GetMotoSpriteID(actors[i].is_blue, actors[i].x_direction, actors[i].y_direction);
            } else {
                id = ((actors[i].explosion_timer / 6) % 2 == 0) ? MOTO_EXPLOSAO_1 : MOTO_EXPLOSAO_2;
                actors[i].explosion_timer--;
            }
            DrawMotoSprite(buf, render_x, render_y, id, zoom_factor);
        } else {
            head_backup_valid[buf_idx][i] = false; // acabou a explosão, não desenha nem restaura mais
        }
    }
}

static void RestoreActorsHeads(u8 *buf, int buf_idx, Actor_Tron actors[], int count, int zoom_factor) {
    int patch_w = MOTO_SPRITE_W * zoom_factor;
    int patch_h = MOTO_SPRITE_H * zoom_factor;

    for (int i = 0; i < count; i++) {
        if (head_backup_valid[buf_idx][i]) {
            RestorePatch(buf, head_backup_x[buf_idx][i], head_backup_y[buf_idx][i],
                         patch_w, patch_h, head_backup[buf_idx][i]);
        }
    }
}

static void CommitActorsHeads(u8 *buf, int buf_idx, Actor_Tron actors[], int count, int zoom_factor) {
    int patch_w = MOTO_SPRITE_W * zoom_factor;
    int patch_h = MOTO_SPRITE_H * zoom_factor;

    for (int i = 0; i < count; i++) {
        int render_x = (int)actors[i].x - patch_w / 2;
        int render_y = (int)actors[i].y - patch_h / 2;
        int screen_x = render_x + GAME_OFFSET_X;
        int screen_y = render_y + GAME_OFFSET_Y;

        if (actors[i].alive || actors[i].explosion_timer > 0) {
            // Salva o fundo (já com o rastro novo desenhado) ANTES da cabeça
            SavePatch(buf, screen_x, screen_y, patch_w, patch_h, head_backup[buf_idx][i]);
            head_backup_x[buf_idx][i] = screen_x;
            head_backup_y[buf_idx][i] = screen_y;
            head_backup_valid[buf_idx][i] = true;

            MotoSpriteID id;
            if (actors[i].alive) {
                id = GetMotoSpriteID(actors[i].is_blue, actors[i].x_direction, actors[i].y_direction);
            } else {
                id = ((actors[i].explosion_timer / 6) % 2 == 0) ? MOTO_EXPLOSAO_1 : MOTO_EXPLOSAO_2;
                actors[i].explosion_timer--;
            }
            DrawMotoSprite(buf, render_x, render_y, id, zoom_factor);
        } else {
            head_backup_valid[buf_idx][i] = false;
        }
    }
}

/* Lógica de controle do jogador humano.
 * Impede giro de 180 graus (ex.: indo para direita, apertar esquerda não
 * faz nada), já que isso jogaria a cabeça direto em cima do próprio rastro. */
static void HandlePlayerInput(Actor_Tron *player, u32 buttons) {
    int new_x = player->x_direction;
    int new_y = player->y_direction;

    if (buttons & KEY_UP)         { new_x = 0;  new_y = -1; }
    else if (buttons & KEY_DOWN)  { new_x = 0;  new_y = 1;  }
    else if (buttons & KEY_LEFT)  { new_x = -1; new_y = 0;  }
    else if (buttons & KEY_RIGHT) { new_x = 1;  new_y = 0;  }
    else return;

    bool reversao_x = (new_x != 0) && (new_x == -player->x_direction);
    bool reversao_y = (new_y != 0) && (new_y == -player->y_direction);
    
    if (reversao_x || reversao_y){
        player->speed=base_speed*0.75;
        return;
    }
    if ( (new_x!= 0 && (new_x == player->x_direction)) || (new_y!= 0 && (new_y == player->y_direction))){
        player->speed = base_speed*1.5;
        return;
    }
    player->x_direction = new_x;
    player->y_direction = new_y;
}

/* ---------------------------------------------------------------------- */
/* Telas                                                                   */
/* ---------------------------------------------------------------------- */

static void DrawStartScreen(u8 *buf, unsigned long frame_counter) {
    DrawBoardBorder(buf);
    int cx = GAME_OFFSET_X + GAME_WIDTH / 2;

    DrawTextCentered(buf, cx, GAME_OFFSET_Y + 260, "TRON", 14, 0, 255, 255);

    // "PRESS START" pisca a ~1Hz
    if ((frame_counter / 30) % 2 == 0) {
        DrawTextCentered(buf, cx, GAME_OFFSET_Y + 480, "PRESS START", 6, 255, 255, 255);
    }
    DrawTextCentered(buf, cx, GAME_OFFSET_Y + 580, "SW0", 4, 0, 210, 255);
}

static void DrawStageClearScreen(u8 *buf, int stage) {
    DrawBoardBorder(buf);
    int cx = GAME_OFFSET_X + GAME_WIDTH / 2;

    // Monta "STAGE N" manualmente (sem sprintf, ambiente bare-metal)
    char msg[16] = "STAGE ";
    int n = stage;
    if (n > 99) n = 99;
    int len = 6;
    if (n >= 10) {
        msg[len++] = '0' + (n / 10);
        msg[len++] = '0' + (n % 10);
    } else {
        msg[len++] = '0' + n;
    }
    msg[len] = '\0';

    DrawTextCentered(buf, cx, GAME_OFFSET_Y + 460, msg, 8, 0, 255, 0);
}

static void DrawGameOverScreen(u8 *buf) {
    DrawBoardBorder(buf);
    int cx = GAME_OFFSET_X + GAME_WIDTH / 2;

    DrawTextCentered(buf, cx, GAME_OFFSET_Y + 420, "GAME OVER", 10, 0, 0, 255);
    DrawTextCentered(buf, cx, GAME_OFFSET_Y + 580, "SW0", 4, 0, 210, 255);
}

/* ---------------------------------------------------------------------- */
/* Loop principal do jogo                                                  */
/* ---------------------------------------------------------------------- */

int tron_game(u8 ** pFrames, DisplayCtrl disp){

   static Actor_Tron actors[MAX_PLAYERS];
    Actor_Tron *Player = &actors[0];

    GameState state = STATE_MENU;
    int stage = 1;
    int current_stage_max_players = 2; // jogador + 1 bot para começar
    int current_player_number = current_stage_max_players;
    int state_timer = 0;

    XGpio GpioInputs;
    int Status2;
    u32 BotoesLidos;
    u32 SwitchesLidas;
    int back_buffer_idx = 1;
    unsigned long frame_counter = 0;

    Status2 = XGpio_Initialize(&GpioInputs, GPIO_INPUTS_DEVICE_ID);
    if (Status2 != XST_SUCCESS) return XST_FAILURE;

    XGpio_SetDataDirection(&GpioInputs, BUTTONS_CHANNEL, 0xFFFFFFFF);
    XGpio_SetDataDirection(&GpioInputs, SWITCHES_CHANNEL, 0xFFFFFFFF);

    bool botao_solto = true;
    bool switch_solto = false;

    // Inicializa todos os slots (evita lixo de memória nos atores ainda não usados)
    ResetStage(actors, MAX_PLAYERS, stage);
    grid_reset();
    head_backup_reset();
    DrawBoardBorder(pFrames[0]);
    DrawBoardBorder(pFrames[1]);

    while (1) {
        u8* drawBuf = pFrames[back_buffer_idx];

        BotoesLidos   = XGpio_DiscreteRead(&GpioInputs, BUTTONS_CHANNEL);
        SwitchesLidas = XGpio_DiscreteRead(&GpioInputs, SWITCHES_CHANNEL);
        bool sw0_ligado = (SwitchesLidas & 0x1) != 0;

        // --- Debounce simples (edge detection) dos botões e do switch ---
        if (BotoesLidos == 0)  botao_solto  = true;
        if (!sw0_ligado)       switch_solto = true;

        switch (state) {

        case STATE_MENU: {
            // 1. Limpa o buffer atual todo frame para os textos não acumularem e o piscar funcionar
            DrawFilledRect(drawBuf, 0, 0, DEMO_WIDTH, DEMO_HEIGHT, 0, 0, 0);

            DrawStartScreen(drawBuf, frame_counter);

            if (sw0_ligado && switch_solto) {
                switch_solto = false;
                stage = 1;
                current_stage_max_players = 2;
                current_player_number = current_stage_max_players;
                ResetStage(actors, current_player_number, stage);
                
                // 2. O JOGO VAI COMEÇAR! Limpa os dois buffers antes de ir pro STATE_PLAYING
                DrawFilledRect(pFrames[0], 0, 0, DEMO_WIDTH, DEMO_HEIGHT, 0, 0, 0);
                DrawFilledRect(pFrames[1], 0, 0, DEMO_WIDTH, DEMO_HEIGHT, 0, 0, 0);
                DrawBoardBorder(pFrames[0]);
                DrawBoardBorder(pFrames[1]);

                state = STATE_PLAYING;
            }
            break;
        }

    case STATE_PLAYING: {
    if (BotoesLidos != 0 && botao_solto) {
        HandlePlayerInput(Player, BotoesLidos);
        botao_solto = false;
    }

    int prev_len[MAX_PLAYERS];
    for (int i = 0; i < current_player_number; i++) {
        prev_len[i] = actors[i].tamanho_rastro;
    }

    for (int i = 0; i < current_player_number; i++) {
        if (i != 0) update_bot_ia(&actors[i], actors, current_player_number);
        update_movement(&actors[i]);
    }

    grid_commit_trails(actors, current_player_number);
    check_collisions(actors, current_player_number, prev_len);

    // --- NOVA TRATATIVA: APAGAR RASTRO DE QUEM MORREU ---
    for (int i = 0; i < current_player_number; i++) {
        // Se o ator morreu mas ainda possui rastro registrado, limpamos tudo
            if (!actors[i].alive && actors[i].tamanho_rastro > 0) {
    for (int k = 0; k < actors[i].tamanho_rastro; k++) {
        int screen_x = actors[i].rastro[k].x + GAME_OFFSET_X - TRAIL_SIZE / 2;
        int screen_y = actors[i].rastro[k].y + GAME_OFFSET_Y - TRAIL_SIZE / 2;

        // Limpa de ambos os buffers (incluindo uma pequena margem anti-borda de rastro)
        DrawFilledRect(pFrames[0], screen_x, screen_y, TRAIL_SIZE, TRAIL_SIZE, 0, 0, 0);
        DrawFilledRect(pFrames[1], screen_x, screen_y, TRAIL_SIZE, TRAIL_SIZE, 0, 0, 0);

        // Limpa o grid lógico
        int gx = actors[i].rastro[k].x;
        int gy = actors[i].rastro[k].y;
        if (gx >= 0 && gx < GAME_WIDTH && gy >= 0 && gy < GAME_HEIGHT) {
            if (grid_owner[gy][gx] == (int8_t)i) {
                grid_owner[gy][gx] = -1;
            }
        }
    }
    
    // CORREÇÃO DO BUG: Força uma limpeza extra na posição ATUAL exata da moto (onde ela parou ao morrer)
    // Isso elimina os pixels fantasmas gerados entre o último rastro guardado e a renderização da cabeça.
    int cap_x = (int)actors[i].x + GAME_OFFSET_X - TRAIL_SIZE;
    int cap_y = (int)actors[i].y + GAME_OFFSET_Y - TRAIL_SIZE;
    DrawFilledRect(pFrames[0], cap_x, cap_y, TRAIL_SIZE * 2, TRAIL_SIZE * 2, 0, 0, 0);
    DrawFilledRect(pFrames[1], cap_x, cap_y, TRAIL_SIZE * 2, TRAIL_SIZE * 2, 0, 0, 0);

    // Zera os contadores para que o rastro suma permanentemente da lógica
    actors[i].tamanho_rastro = 0;
    grid_committed[i] = 0;
    prev_len[i] = 0;
        }
    }
    // -----------------------------------------------------

    // 1. Restaura o fantasma da cabeça ANTES de pintar rastro novo
    RestoreActorsHeads(drawBuf, back_buffer_idx, actors, current_player_number, MOTO_ZOOM);

    // 2. Agora pinta o rastro novo (apenas dos que ainda estão vivos, graças ao prev_len/tamanho_rastro zerados acima)
    DrawActorsTrails(pFrames[0], pFrames[1], actors, current_player_number, prev_len);

    // 3. Salva o fundo limpo (com rastro já presente) e desenha a cabeça/explosão
    CommitActorsHeads(drawBuf, back_buffer_idx, actors, current_player_number, MOTO_ZOOM);

    // --- Avanço de estágio / fim de jogo ---
    if (!Player->alive) {
        state = STATE_GAME_OVER;
        state_timer = 0;
    } else {
        int bots_vivos = 0;
        for (int i = 1; i < current_player_number; i++) {
            if (actors[i].alive) bots_vivos++;
        }
        if (bots_vivos == 0 && current_player_number > 1) {
            state = STATE_STAGE_CLEAR;
            state_timer = 0;
        }
    }
    break;
}

        case STATE_STAGE_CLEAR: {
            DrawStageClearScreen(drawBuf, stage);
            RestoreActorsHeads(drawBuf, back_buffer_idx, actors, current_player_number, MOTO_ZOOM);
            CommitActorsHeads(drawBuf, back_buffer_idx, actors, current_player_number, MOTO_ZOOM);

            state_timer++;
            if (state_timer > 120) { // ~2s a 60 FPS
                stage++;

                // A cada 2 estágios, aumenta em 1 a qtd de motos, até o máximo
                if ((stage % 2) == 1 && current_stage_max_players < MAX_PLAYERS) {
                    current_stage_max_players++;
                }

                current_player_number = current_stage_max_players;
                ResetStage(actors, current_player_number, stage);
                
                // LIMPANDO OS DOIS BUFFERS PARA O NOVO ESTÁGIO
                DrawFilledRect(pFrames[0], 0, 0, DEMO_WIDTH, DEMO_HEIGHT, 0, 0, 0);
                DrawFilledRect(pFrames[1], 0, 0, DEMO_WIDTH, DEMO_HEIGHT, 0, 0, 0);
                DrawBoardBorder(pFrames[0]);
                DrawBoardBorder(pFrames[1]);

                state = STATE_PLAYING;
            }
            break;
        }

        case STATE_GAME_OVER: {
            DrawGameOverScreen(drawBuf);
            state_timer++;

            // Espera meio segundo antes de aceitar reinício (evita reiniciar instantâneo)
            if (state_timer > 30 && !sw0_ligado && switch_solto) {
                switch_solto = false;
                state = STATE_MENU;
            }
            break;
        }

        } // switch(state)

        Xil_DCacheFlushRange((UINTPTR)drawBuf, DEMO_MAX_FRAME);
        DisplayChangeFrame(&disp, back_buffer_idx);

        // Alterna o buffer oculto para a próxima iteração
        back_buffer_idx = (back_buffer_idx == 0) ? 1 : 0;
        frame_counter++;

        // Trava em ~60 FPS
        usleep(16666);
    }

    return 0;
}