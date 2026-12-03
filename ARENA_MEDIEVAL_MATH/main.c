/* =====================================================================
   ARENA DOS NÚMEROS - Duelo de Expressões Medievais
   Jogo de cartas de matemática em C + Allegro 5

   Como o jogo funciona (resumo):
   - A cada rodada você recebe 5 cartas NOVAS (as antigas desaparecem).
   - Cada carta é um modelo de expressão com a letra X (ex.: X × 3, log₂(2^X)).
   - Você escolhe uma carta, ROLA O DADO e o número sorteado entra no lugar do X.
   - Você calcula a expressão e digita o resultado. Acertou? A carta funciona:
       GOLPE  = causa dano no inimigo
       ESCUDO = bloqueia o ataque do inimigo neste turno
       POÇÃO  = cura metade do resultado
   - Errou? A carta se perde, mas o jogo mostra a resolução passo a passo.
   - Vença os 7 inimigos para virar o Mestre dos Números!

   IMPORTANTE: salve este arquivo como UTF-8 (sem BOM) para os acentos e
   símbolos (×, ², ₂) aparecerem certinho.
   ===================================================================== */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>

#include <allegro5/allegro.h>
#include <allegro5/allegro_image.h>
#include <allegro5/allegro_font.h>
#include <allegro5/allegro_ttf.h>
#include <allegro5/allegro_primitives.h>
#include <allegro5/allegro_audio.h>
#include <allegro5/allegro_acodec.h>

   /* ------------------------------------------------------------ constantes */
#define LARG         1280
#define ALT          720
#define PI_F         3.14159265f
#define MAX_MAO      5
#define ACOES_MAX    3
#define MENU_Y       350
#define BONUS_X0     330
#define BONUS_Y      250
#define BONUS_PASSO  220
#define S_RAIZ       "\342\210\232"   /* sinal de raiz quadrada em UTF-8 */
#define S_MENOS      "\342\210\222"   /* sinal de menos (−) em UTF-8 */
#define N_INIMIGOS   7
#define MAX_FLUT     16
#define HERO_CX      200
#define ENEMY_CX     1090
/* de onde saem os ataques à distância (mudam se você trocar as imagens do Dragão e do Mago) */
#define BOCA_DRAGAO_X 946.0f
#define BOCA_DRAGAO_Y 192.0f
#define MAO_MAGO_X    1027.0f
#define MAO_MAGO_Y    172.0f
#define MAO_X0       70
#define MAO_PASSO    194
#define MAO_Y        462
#define PAINEL_X     380
#define PAINEL_Y     150
#define FIM_X        1070
#define FIM_Y        520
#define FIM_W        180
#define FIM_H        64
#define OK_X         (PAINEL_X + 380)
#define OK_Y         (PAINEL_Y + 130)
#define OK_W         100
#define OK_H         50

enum { EF_ATAQUE, EF_ESCUDO, EF_CURA, N_EF };
enum { M_SOMA, M_MULT, M_POT, M_LOG, M_EXPR, M_RAIZ, M_DIV, M_PORC, M_NEG, M_FRAC, M_EQ, M_DEC, M_SIS, M_PROB, M_QUAD, N_M };
enum {
    FASE_MENU, FASE_AJUDA, FASE_ESCOLHER, FASE_ROLAR, FASE_RESPONDER, FASE_RESULTADO,
    FASE_INIMIGO, FASE_VIT_BATALHA, FASE_BONUS, FASE_VIT_FINAL, FASE_DERROTA, FASE_STATS, FASE_NOME, FASE_RANKING, FASE_NOME_HEROI
};
enum { P_LAMINA, P_ESCUDO, P_POCAO, P_CORACAO, P_ARMADURA, P_DADO, N_PERKS };   /* cartas bônus */
enum { C_PRIMEIRO, C_MUNDO1, C_REI, C_SEQ10, C_PERFEITO, C_ILESO, C_VELOZ, C_LOG, C_DIFICIL, C_BONUS, C_PONTOS, C_TODAS, N_CONQ };   /* conquistas */

/* Uma carta: efeito (golpe/escudo/poção) + tipo de matemática + números da expressão */
typedef struct { int efeito, tipo, var, a, b, c, base, usada; } Carta;
typedef struct { const char* nome; int vida, amin, amax; const char* arq; } DefInimigo;
/* Níveis de dificuldade: ações por turno, vida do herói e força dos inimigos (em %) */
typedef struct { const char* nome; int acoes, vida, pct; } Dificuldade;
typedef struct { float x, y, t; char s[32]; int r, g, b, ativo; } Flutuante;

static const DefInimigo INIM[N_INIMIGOS] = {
    { "Goblin Aprendiz",       28,  3,  5, "inimigo_goblin.png" },
    { "Esqueleto Guerreiro",   42,  4,  7, "inimigo_esqueleto.png" },
    { "Orc Brutamontes",       55,  6, 10, "inimigo_orc.png" },
    { "Troll de Pedra",        75,  7, 12, "inimigo_troll.png" },
    { "Cavaleiro Negro",      120, 11, 18, "inimigo_cavaleiro.png" },
    { "Mago Sombrio",         140, 13, 21, "inimigo_mago.png" },
    { "Dragão dos Números",   175, 16, 26, "inimigo_dragao.png" }
};
/* som do ataque de cada inimigo: 0 comum, 1 pedra, 2 espada, 3 magia, 4 fogo */
static const int ATQ_SOM[N_INIMIGOS] = { 0, 0, 0, 1, 2, 3, 4 };
/* tempo para responder (só vale no nível Difícil; os outros níveis não têm limite de tempo) */
static const int TEMPO_REL[3] = { 25, 15, 25 };
static const Dificuldade DIF[3] = { { "Fácil", 3, 60, 100 },{ "Normal", 2, 55, 115 },{ "Difícil", 2, 45, 140 } };
static const char* NOME_EF[N_EF] = { "GOLPE", "ESCUDO", "POÇÃO" };
static const char* NOME_TIPO[N_M] = { "da Soma", "do Produto", "da Potência", "do Logaritmo", "da Expressão",
                                      "da Raiz", "da Divisão", "da Porcentagem", "dos Negativos", "da Fração", "da Equação",
                                      "dos Decimais", "do Sistema", "da Probabilidade", "da Função Quadrática" };
/* conquistas */
static const char* CONQ_NOME[N_CONQ] = { "Primeiro Sangue", "Dragão Derrotado", "Mestre dos Números", "Mão Quente", "Matemático Perfeito",
                                         "Sem um Arranhão", "Velocista", "Fera do Log", "Herói Difícil", "Colecionador",
                                         "Chuva de Pontos", "Todas as Contas" };
static const char* CONQ_DESC[N_CONQ] = { "Vença sua primeira batalha", "Derrote o Dragão dos Números", "Complete as 7 batalhas e zere o jogo",
                                         "Acerte 10 contas seguidas", "Vença uma batalha sem errar nenhuma conta",
                                         "Vença uma batalha sem perder vida", "Difícil: acerte com mais de 80% do tempo sobrando",
                                         "Acerte 5 contas de logaritmo numa partida", "Zere o jogo no nível Difícil",
                                         "Pegue 6 cartas bônus numa partida", "Faça 3000 pontos numa partida",
                                         "Acerte os 15 tipos de conta numa partida" };
/* cartas bônus (escolhidas depois de cada batalha) */
static const char* PERK_NOME[N_PERKS] = { "Lâmina Afiada", "Escudo Reforçado", "Poção Poderosa",
                                          "Coração de Ferro", "Armadura Pesada", "Dado Viciado" };
static const char* PERK_L1[N_PERKS] = { "+3 de dano", "+3 de escudo", "poções curam", "+10 de vida", "ataques inimigos", "o dado perde a" };
static const char* PERK_L2[N_PERKS] = { "em todo golpe", "em toda carta", "o valor inteiro", "máxima e cura", "causam -2", "face mais baixa" };
static const int PERK_EF[N_PERKS] = { EF_ATAQUE, EF_ESCUDO, EF_CURA, EF_CURA, EF_ESCUDO, EF_ATAQUE };
static const char* DESC_EF[N_EF] = { "CAUSA DANO", "BLOQUEIA DANO", "CURA ½ DO VALOR" };

/* ------------------------------------------------------ variáveis globais */
static ALLEGRO_DISPLAY* tela = NULL;
static ALLEGRO_EVENT_QUEUE* fila = NULL;
static ALLEGRO_TIMER* relogio = NULL;
static ALLEGRO_BITMAP* buffer = NULL;          /* tela virtual 1280x720 */
static float esc = 1.0f, off_x = 0, off_y = 0; /* escala e margem do buffer na janela */
static float mx = 0, my = 0;                   /* mouse em coordenadas do buffer */
static char pasta_base[512] = "";

static ALLEGRO_BITMAP* img_arena, * img_titulo, * img_logo, * img_painel, * img_painel_g;
static ALLEGRO_BITMAP* img_botao, * img_botao_h, * img_heroi, * img_faixa_v, * img_faixa_d;
static ALLEGRO_BITMAP* img_ic_escudo, * img_ic_espada, * img_gema, * img_gema_v;
static ALLEGRO_BITMAP* img_carta[N_EF], * img_dado[7], * img_inim[N_INIMIGOS];

static ALLEGRO_SAMPLE* s_musica, * s_dado, * s_acerto, * s_erro, * s_golpe, * s_escudo;
static ALLEGRO_SAMPLE* s_cura, * s_inimigo, * s_vitoria, * s_derrota, * s_clique, * s_carta, * s_musica_chefe, * s_bonus;
static ALLEGRO_SAMPLE* s_musica_menu, * s_musica_final, * s_tick, * s_gongo, * s_recorde, * s_pedra, * s_espada, * s_magia, * s_fogo;
static ALLEGRO_SAMPLE_INSTANCE* inst_musica = NULL;   /* música de fundo (instância própria) */
static int musica_tocando = 0, som_on = 1, audio_ok = 0;

/* estado do jogo */
static int rodando = 1;
static int fase = FASE_MENU;
static float fase_t = 0, deal_t = 0, anim_t = 0;
static Carta mao[MAX_MAO];
static int sel = -1, hover = -1;
static int acoes = 0, rodada = 0;
static int dado_valor = 1, dado_vis = 1, rolando = 0;
static float rolar_t = 0, ult_troca = 0;
static char resp[8] = "";
static int resp_len = 0, certo = 0, acertou = 0;
static char res1[96], res2[96], msg_efeito[96];
static int dif = 1, acoes_turno = 2;                 /* nível escolhido no menu (0 fácil, 1 normal, 2 difícil) */
static int vida_heroi = 60, vida_max = 60, escudo = 0, escudo_turno = 0;
static int idx_inim = 0, vida_inim = 0, vida_inim_max = 1, intencao = 0, ataque_forte = 0, ataque_feito = 0, ultimo_dano = 0;
static float tremer_heroi = 0, tremer_inim = 0, flash = 0, lunge_heroi = 0;
static Flutuante flut[MAX_FLUT];

/* dados, bônus, estatísticas e efeitos */
static int n_dados = 1, dado1 = 1, dado2 = 0, dado_vis2 = 1;
static int perk_dano = 0, perk_escudo = 0, perk_cura_total = 0, perk_armadura = 0, perk_dado = 0;
static int bonus_opcao[3] = { 0, 1, 2 }, bonus_hover = -1;
static int stat_tent[N_M], stat_acer[N_M], batalhas_vencidas = 0, novo_recorde = 0;
static long pontos = 0, recorde = 0;
static float efeito_t = 0;
static int efeito_tipo = 0, faixa_atual = 0;          /* faixa: 0 menu, 1 batalha, 2 chefe, 3 chefe final */
static int relampago = 0, tempo_acabou = 0, ultimo_tick = -1, tem_save = 0, volume = 7, som_atq_ok = 0;
static float tempo_resp = 0;
static ALLEGRO_BITMAP* img_asa, * img_arena2, * img_cen[7];   /* img_cen: cenário de cada uma das 7 batalhas do Mundo 1 */

/* tutorial, animação, conquistas e ranking */
static int tut_ativo = 0, tut_passo = 0, tutorial_feito = 0, ult_passo = -1, tutorial_dif_feito = 0;
static float entrada_t = 9.0f;                         /* tempo desde o início da batalha (personagens andando) */
static int conquistas = 0, popup_fila[4], popup_n = 0, picks_bonus = 0;
static float popup_t = 0;
static float aviso_menu_t = 0;
static int seq_acertos = 0, erros_batalha = 0, tent_batalha = 0, dano_batalha = 0;
static char rk_nome[5][12];
static long rk_pts[5];
static int rk_dif[5], rk_rel[5], rk_n = 0, rk_ultima = -1;
static char nome_buf[12] = "";
static int nome_len = 0;
/* nome do herói (escolhido ao clicar em Jogar) */
static char heroi_nome[32] = "Sir Pitágoras";
static int heroi_custom = 0;
static char hbuf[16] = "";
static int hlen = 0;
static ALLEGRO_SAMPLE* s_passo, * s_conquista;

/* ------------------------------------------------------ utilidades gerais */
static ALLEGRO_COLOR COR(int r, int g, int b, float a) {
    return al_map_rgba_f(r / 255.0f * a, g / 255.0f * a, b / 255.0f * a, a);   /* alpha pré-multiplicado */
}

static int dentro(float px, float py, float x, float y, float w, float h) {
    return px >= x && px <= x + w && py >= y && py <= y + h;
}

static int iabs(int v) { return v < 0 ? -v : v; }

static long long ipow(int b, int e) {
    long long r = 1;
    while (e-- > 0) r *= b;
    return r;
}

/* ---------------------------------------------------- arquivos e recursos */
static void acha_pasta_base(void) {
    const char* tent[] = { "", "../", "../../", "../../../", "../../../../" };
    char teste[700];
    int i;
    for (i = 0; i < 5; i++) {                       /* 1) pasta de trabalho atual */
        snprintf(teste, sizeof teste, "%sassets/imagens/bg_arena.png", tent[i]);
        if (al_filename_exists(teste)) { snprintf(pasta_base, sizeof pasta_base, "%s", tent[i]); return; }
    }
    {                                               /* 2) pasta do .exe */
        ALLEGRO_PATH* exe = al_get_standard_path(ALLEGRO_RESOURCES_PATH);
        if (exe) {
            const char* dir = al_path_cstr(exe, '/');
            for (i = 0; i < 5; i++) {
                snprintf(teste, sizeof teste, "%s%sassets/imagens/bg_arena.png", dir, tent[i]);
                if (al_filename_exists(teste)) {
                    snprintf(pasta_base, sizeof pasta_base, "%s%s", dir, tent[i]);
                    break;
                }
            }
            al_destroy_path(exe);
        }
    }
}

static const char* CAM(const char* rel) {
    static char buf[8][720];
    static int k = 0;
    k = (k + 1) % 8;
    snprintf(buf[k], sizeof buf[k], "%s%s", pasta_base, rel);
    return buf[k];
}

static ALLEGRO_BITMAP* carrega_img(const char* nome) {
    char rel[160];
    ALLEGRO_BITMAP* b, * ant;
    snprintf(rel, sizeof rel, "assets/imagens/%s", nome);
    b = al_load_bitmap(CAM(rel));
    if (!b) {                                       /* imagem faltando: quadrado rosa, o jogo continua */
        fprintf(stderr, "Imagem nao encontrada: %s\n", CAM(rel));
        ant = al_get_target_bitmap();
        b = al_create_bitmap(96, 96);
        al_set_target_bitmap(b);
        al_clear_to_color(al_map_rgb(220, 0, 220));
        al_set_target_bitmap(ant);
    }
    return b;
}

static ALLEGRO_SAMPLE* carrega_som(const char* nome) {
    char rel[160];
    ALLEGRO_SAMPLE* s;
    if (!audio_ok) return NULL;
    snprintf(rel, sizeof rel, "assets/sons/%s", nome);
    s = al_load_sample(CAM(rel));
    if (!s) fprintf(stderr, "Som nao encontrado: %s\n", CAM(rel));
    return s;
}

/* fontes: carrega sob demanda e guarda para reaproveitar */
static ALLEGRO_FONT* fonte(int tam) {
    static int tams[64];
    static ALLEGRO_FONT* fs[64];
    static int n = 0;
    int i;
    ALLEGRO_FONT* f;
    for (i = 0; i < n; i++) if (tams[i] == tam) return fs[i];
    f = al_load_ttf_font(CAM("assets/fontes/DejaVuSerif-Bold.ttf"), tam, 0);
    if (!f) f = al_create_builtin_font();
    if (n < 64) { tams[n] = tam; fs[n] = f; n++; }
    return f;
}

static ALLEGRO_FONT* fonte_ajustada(const char* s, int maxw, const int* tams, int n) {
    int i;
    for (i = 0; i < n; i++)
        if (al_get_text_width(fonte(tams[i]), s) <= maxw) return fonte(tams[i]);
    return fonte(tams[n - 1]);
}

static void txt(ALLEGRO_FONT* f, ALLEGRO_COLOR c, float x, float y, int fl, const char* s) {
    al_draw_text(f, c, x, y, fl, s);
}

static void txt_sombra(ALLEGRO_FONT* f, ALLEGRO_COLOR c, float x, float y, int fl, const char* s) {
    al_draw_text(f, COR(20, 10, 5, c.a), x + 2, y + 2, fl, s);
    al_draw_text(f, c, x, y, fl, s);
}

/* texto centralizado que diminui sozinho até caber em maxw */
static void txt_fit(ALLEGRO_COLOR c, float cx, float y, int maxw, int tam, const char* s) {
    ALLEGRO_FONT* f = fonte(tam);
    while (tam > 12 && al_get_text_width(f, s) > maxw) { tam -= 2; f = fonte(tam); }
    al_draw_text(f, c, cx, y, ALLEGRO_ALIGN_CENTER, s);
}

/* ------------------------------------------------------------------ som */
static void tocar(ALLEGRO_SAMPLE* s) {
    if (som_on && audio_ok && s && volume > 0)
        al_play_sample(s, 0.85f * volume / 10.0f, 0.0f, 1.0f, ALLEGRO_PLAYMODE_ONCE, NULL);
}

static ALLEGRO_SAMPLE* musica_da_faixa(int f) {
    ALLEGRO_SAMPLE* m = (f == 0) ? s_musica_menu : (f == 1 ? s_musica : (f == 2 ? s_musica_chefe : s_musica_final));
    return m ? m : s_musica;
}

static void para_musica(void) {
    if (inst_musica) {
        al_stop_sample_instance(inst_musica);
        al_detach_sample_instance(inst_musica);
        al_destroy_sample_instance(inst_musica);
        inst_musica = NULL;
    }
    musica_tocando = 0;
}

static void toca_musica(void) {
    ALLEGRO_SAMPLE* m = musica_da_faixa(faixa_atual);
    ALLEGRO_SAMPLE_INSTANCE* inst;
    if (!(som_on && audio_ok && m) || musica_tocando) return;
    inst = al_create_sample_instance(m);
    if (!inst) return;
    if (!al_attach_sample_instance_to_mixer(inst, al_get_default_mixer())) { al_destroy_sample_instance(inst); return; }
    al_set_sample_instance_playmode(inst, ALLEGRO_PLAYMODE_LOOP);
    al_set_sample_instance_gain(inst, 0.45f * volume / 10.0f);
    if (!al_play_sample_instance(inst)) { al_detach_sample_instance(inst); al_destroy_sample_instance(inst); return; }
    inst_musica = inst;
    musica_tocando = 1;
}

/* ajusta o volume da música que já está tocando (sem recomeçar) */
static void aplica_volume_musica(void) {
    if (audio_ok && inst_musica) al_set_sample_instance_gain(inst_musica, 0.45f * volume / 10.0f);
}

/* troca entre a música normal (0) e a música de chefe (1) */
static void muda_musica(int faixa) {
    if (faixa == faixa_atual) return;
    if (audio_ok && musica_tocando) para_musica();
    faixa_atual = faixa;
    toca_musica();
}

static void alterna_som(void) {
    som_on = !som_on;
    if (!audio_ok) return;
    if (!som_on) { al_stop_samples(); para_musica(); }
    else toca_musica();
}

/* --------------------------------------------------- matemática das cartas */
/* Valor da carta quando o dado sorteou x */
static int calcula(const Carta* c, int x) {
    switch (c->tipo) {
    case M_SOMA: return c->var ? x + c->a + c->b : x + c->a;
    case M_MULT: return x * c->a;
    case M_POT:  return x * x + c->a;
    case M_LOG:  return c->var ? x + c->a : c->a * x;                 /* log_b(b^x) = x */
    case M_RAIZ: return c->var ? x + c->b : c->a * x;                 /* raiz de x² = x */
    case M_DIV:  return c->var ? x * c->b + c->c : x * c->b;          /* (x·a·b) ÷ a = x·b */
    case M_PORC: return x * (c->a * c->b / 100);                      /* a% de (x·b) */
    case M_NEG:  return c->var ? iabs(c->a - c->b * x) : iabs(x - c->a) * c->b;   /* módulo */
    case M_FRAC: return x * c->c * c->a;                              /* a/b de (x·b·c) */
    case M_EQ:   return x + c->c;                                     /* valor de n na equação */
    case M_DEC:  return c->var ? x * 100 / c->a : x * (c->a * c->b / 100);   /* decimais (a em centésimos) */
    case M_SIS:  return x + c->c;                                     /* valor de m no sistema */
    case M_PROB: return x * c->b;                                     /* chance em % de x entre a */
    case M_QUAD: return c->a * x * x + c->b * x + c->c;               /* f(x) = ax² + bx + c */
    default:     return c->var ? x * (x + c->a) : (x + c->a) * c->b;  /* M_EXPR */
    }
}

/* escreve um decimal dado em centésimos (50 -> "0,5", 150 -> "1,5", 25 -> "0,25") */
static void fmt_dec(int h, char* o, size_t n) {
    if (h % 100 == 0)     snprintf(o, n, "%d", h / 100);
    else if (h % 10 == 0) snprintf(o, n, "%d,%d", h / 100, (h % 100) / 10);
    else                  snprintf(o, n, "%d,%02d", h / 100, h % 100);
}

/* lado direito da equação, sabendo que n = x + s */
static int eq_total(const Carta* c, int x) {
    int nn = x + c->c;
    if (c->var == 0) return c->a * nn + c->b;
    if (c->var == 1) return c->a * nn - c->b;
    return c->a * (nn + c->b);
}

/* subscritos ₂ ₃ ₁₀ escritos em bytes UTF-8, para funcionar em qualquer configuração do compilador */
static const char* sub(int b) {
    return b == 2 ? "\342\202\202" : (b == 3 ? "\342\202\203" : (b == 5 ? "\342\202\205" : "\342\202\201\342\202\200"));
}

/* x < 0  -> mostra o modelo com a letra X;  x >= 0 -> mostra com o número do dado */
static void monta_expr(const Carta* c, int x, char* o, size_t n) {
    char xs[16], arg[48], d1[16];
    long long q = (long long)x * x;
    if (x < 0) snprintf(xs, sizeof xs, "X"); else snprintf(xs, sizeof xs, "%d", x);
    switch (c->tipo) {
    case M_SOMA:
        if (c->var) snprintf(o, n, "%s + %d + %d", xs, c->a, c->b);
        else        snprintf(o, n, "%s + %d", xs, c->a);
        break;
    case M_MULT:
        snprintf(o, n, "%s × %d", xs, c->a);
        break;
    case M_POT:
        if (c->a) snprintf(o, n, "%s² + %d", xs, c->a);
        else      snprintf(o, n, "%s²", xs);
        break;
    case M_LOG:
        if (x < 0) snprintf(arg, sizeof arg, "%d^X", c->base);
        else       snprintf(arg, sizeof arg, "%lld", ipow(c->base, x));
        if (c->var) snprintf(o, n, "log%s(%s) + %d", sub(c->base), arg, c->a);
        else        snprintf(o, n, "%d × log%s(%s)", c->a, sub(c->base), arg);
        break;
    case M_RAIZ:
        if (x < 0) snprintf(arg, sizeof arg, "(X²)"); else snprintf(arg, sizeof arg, "%lld", q);
        if (c->var) snprintf(o, n, S_RAIZ "%s + " S_RAIZ "%d", arg, c->b * c->b);
        else        snprintf(o, n, "%d × " S_RAIZ "%s", c->a, arg);
        break;
    case M_DIV:
        snprintf(arg, sizeof arg, "(%s × %d) ÷ %d", xs, c->a * c->b, c->a);
        if (c->var) snprintf(o, n, "%s + %d", arg, c->c);
        else        snprintf(o, n, "%s", arg);
        break;
    case M_PORC:
        if (x < 0) snprintf(arg, sizeof arg, "(X × %d)", c->b); else snprintf(arg, sizeof arg, "%d", x * c->b);
        snprintf(o, n, "%d%% de %s", c->a, arg);
        break;
    case M_NEG:
        if (c->var) snprintf(o, n, "|%d " S_MENOS " %d × %s|", c->a, c->b, xs);
        else        snprintf(o, n, "|%s " S_MENOS " %d| × %d", xs, c->a, c->b);
        break;
    case M_FRAC:
        if (x < 0) snprintf(arg, sizeof arg, "(X × %d)", c->b * c->c); else snprintf(arg, sizeof arg, "%d", x * c->b * c->c);
        snprintf(o, n, "%d/%d de %s", c->a, c->b, arg);
        break;
    case M_EQ:
        if (x < 0) snprintf(arg, sizeof arg, "?"); else snprintf(arg, sizeof arg, "%d", eq_total(c, x));
        if (c->var == 0)      snprintf(o, n, "%dn + %d = %s", c->a, c->b, arg);
        else if (c->var == 1) snprintf(o, n, "%dn " S_MENOS " %d = %s", c->a, c->b, arg);
        else                  snprintf(o, n, "%d(n + %d) = %s", c->a, c->b, arg);
        break;
    case M_DEC:
        fmt_dec(c->a, d1, sizeof d1);
        if (c->var) {
            if (x < 0) snprintf(o, n, "X ÷ %s", d1); else snprintf(o, n, "%d ÷ %s", x, d1);
        }
        else {
            if (x < 0) snprintf(o, n, "%s × (X × %d)", d1, c->b); else snprintf(o, n, "%s × %d", d1, x * c->b);
        }
        break;
    case M_SIS:
        if (x < 0) snprintf(o, n, "m + n  e  m " S_MENOS " n");
        else       snprintf(o, n, "m + n = %d\nm " S_MENOS " n = %d", x + c->c + c->b, x + c->c - c->b);
        break;
    case M_PROB:
        snprintf(o, n, "%s em %d = ?%%", xs, c->a);
        break;
    case M_QUAD:
        if (x < 0)
            snprintf(o, n, "f(X) = %dX² + %dX + %d", c->a, c->b, c->c);
        else
            snprintf(o, n, "f(%d) = %d(%d)² + %d(%d) + %d", x, c->a, x, c->b, x, c->c);
        break;
    default:
        if (c->var) snprintf(o, n, "%s × (%s + %d)", xs, xs, c->a);
        else        snprintf(o, n, "(%s + %d) × %d", xs, c->a, c->b);
    }
}

/* resolução passo a passo (duas linhas) mostrada depois da resposta */
static void monta_resolucao(const Carta* c, int x, char* l1, char* l2, size_t n) {
    int r = calcula(c, x), dv, nn;
    long long q = (long long)x * x, pw;
    char d1[16];
    l2[0] = '\0';
    switch (c->tipo) {
    case M_SOMA:
        if (c->var) snprintf(l1, n, "%d + %d + %d = %d", x, c->a, c->b, r);
        else        snprintf(l1, n, "%d + %d = %d", x, c->a, r);
        break;
    case M_MULT:
        snprintf(l1, n, "%d × %d = %d", x, c->a, r);
        break;
    case M_POT:
        snprintf(l1, n, "%d² = %d × %d = %d", x, x, x, x * x);
        if (c->a) snprintf(l2, n, "%d + %d = %d", x * x, c->a, r);
        break;
    case M_LOG:
        pw = ipow(c->base, x);
        snprintf(l1, n, "log%s(%lld) = %d, pois %d^%d = %lld", sub(c->base), pw, x, c->base, x, pw);
        if (c->var) snprintf(l2, n, "%d + %d = %d", x, c->a, r);
        else        snprintf(l2, n, "%d × %d = %d", c->a, x, r);
        break;
    case M_RAIZ:
        if (c->var) {
            snprintf(l1, n, S_RAIZ "%lld = %d  e  " S_RAIZ "%d = %d", q, x, c->b * c->b, c->b);
            snprintf(l2, n, "%d + %d = %d", x, c->b, r);
        }
        else {
            snprintf(l1, n, S_RAIZ "%lld = %d, pois %d² = %lld", q, x, x, q);
            snprintf(l2, n, "%d × %d = %d", c->a, x, r);
        }
        break;
    case M_DIV:
        dv = x * c->a * c->b;
        snprintf(l1, n, "%d × %d = %d", x, c->a * c->b, dv);
        if (c->var) snprintf(l2, n, "%d ÷ %d = %d;  %d + %d = %d", dv, c->a, x * c->b, x * c->b, c->c, r);
        else        snprintf(l2, n, "%d ÷ %d = %d", dv, c->a, r);
        break;
    case M_PORC:
        dv = x * c->b;
        snprintf(l1, n, "%d%% = 1/%d, então %d ÷ %d", c->a, 100 / c->a, dv, 100 / c->a);
        snprintf(l2, n, "%d ÷ %d = %d", dv, 100 / c->a, r);
        break;
    case M_NEG:
        if (c->var) {
            dv = c->b * x;
            snprintf(l1, n, "%d × %d = %d", c->b, x, dv);
            if (c->a < dv) snprintf(l2, n, "%d " S_MENOS " %d = " S_MENOS "%d;  |" S_MENOS "%d| = %d", c->a, dv, dv - c->a, dv - c->a, r);
            else           snprintf(l2, n, "%d " S_MENOS " %d = %d;  |%d| = %d", c->a, dv, c->a - dv, c->a - dv, r);
        }
        else {
            if (x < c->a) snprintf(l1, n, "%d " S_MENOS " %d = " S_MENOS "%d;  |" S_MENOS "%d| = %d", x, c->a, c->a - x, c->a - x, c->a - x);
            else          snprintf(l1, n, "%d " S_MENOS " %d = %d;  |%d| = %d", x, c->a, x - c->a, x - c->a, x - c->a);
            snprintf(l2, n, "%d × %d = %d", iabs(x - c->a), c->b, r);
        }
        break;
    case M_FRAC:
        dv = x * c->b * c->c;
        snprintf(l1, n, "1/%d de %d = %d ÷ %d = %d", c->b, dv, dv, c->b, dv / c->b);
        snprintf(l2, n, "%d/%d de %d = %d × %d = %d", c->a, c->b, dv, dv / c->b, c->a, r);
        break;
    case M_EQ:
        dv = eq_total(c, x);
        nn = x + c->c;
        if (c->var == 0) {
            snprintf(l1, n, "%dn + %d = %d;  %dn = %d " S_MENOS " %d = %d", c->a, c->b, dv, c->a, dv, c->b, dv - c->b);
            snprintf(l2, n, "n = %d ÷ %d = %d", dv - c->b, c->a, nn);
        }
        else if (c->var == 1) {
            snprintf(l1, n, "%dn " S_MENOS " %d = %d;  %dn = %d + %d = %d", c->a, c->b, dv, c->a, dv, c->b, dv + c->b);
            snprintf(l2, n, "n = %d ÷ %d = %d", dv + c->b, c->a, nn);
        }
        else {
            snprintf(l1, n, "%d(n + %d) = %d;  n + %d = %d ÷ %d = %d", c->a, c->b, dv, c->b, dv, c->a, dv / c->a);
            snprintf(l2, n, "n = %d " S_MENOS " %d = %d", dv / c->a, c->b, nn);
        }
        break;
    case M_DEC:
        fmt_dec(c->a, d1, sizeof d1);
        if (c->var) {
            snprintf(l1, n, "÷ %s é o mesmo que × %d", d1, 100 / c->a);
            snprintf(l2, n, "%d × %d = %d", x, 100 / c->a, r);
        }
        else {
            snprintf(l1, n, "%d × %d = %d", x, c->b, x * c->b);
            snprintf(l2, n, "%s × %d = %d", d1, x * c->b, r);
        }
        break;
    case M_SIS:
        nn = x + c->c;
        snprintf(l1, n, "somando: 2m = %d + %d = %d", nn + c->b, nn - c->b, 2 * nn);
        snprintf(l2, n, "m = %d ÷ 2 = %d", 2 * nn, nn);
        break;
    case M_PROB:
        snprintf(l1, n, "100 ÷ %d = %d", c->a, c->b);
        snprintf(l2, n, "%d × %d = %d%%", x, c->b, r);
        break;
    case M_QUAD:
        snprintf(l1, n, "%d × %d² + %d × %d + %d", c->a, x, c->b, x, c->c);
        snprintf(l2, n, "%d + %d + %d = %d", c->a * x * x, c->b * x, c->c, r);
        break;
    default:
        snprintf(l1, n, "(%d + %d) = %d", x, c->a, x + c->a);
        if (c->var) snprintf(l2, n, "%d × %d = %d", x, x + c->a, r);
        else        snprintf(l2, n, "%d × %d = %d", x + c->a, c->b, r);
    }
}

static void monta_dica(const Carta* c, char* o, size_t n) {
    switch (c->tipo) {
    case M_SOMA: snprintf(o, n, "Dica: some com calma, um número de cada vez."); break;
    case M_MULT: snprintf(o, n, "Dica: multiplicar é somar várias vezes."); break;
    case M_POT:  snprintf(o, n, "Dica: X² significa X × X."); break;
    case M_LOG:  snprintf(o, n, "Dica: log%s(N) = k significa %d^k = N.", sub(c->base), c->base); break;
    case M_RAIZ: snprintf(o, n, "Dica: " S_RAIZ "N é o número que vezes ele mesmo dá N."); break;
    case M_DIV:  snprintf(o, n, "Dica: dividir é o contrário de multiplicar."); break;
    case M_PORC: snprintf(o, n, "Dica: 10%% = 1/10, 20%% = 1/5, 25%% = 1/4, 50%% = 1/2."); break;
    case M_NEG:  snprintf(o, n, "Dica: |n| é o número sem o sinal: |-3| = 3."); break;
    case M_FRAC: snprintf(o, n, "Dica: n/d de N = (N ÷ d) × n."); break;
    case M_EQ:   snprintf(o, n, "Dica: faça a operação contrária dos dois lados."); break;
    case M_DEC:  snprintf(o, n, "Dica: 0,5 = metade; 0,25 = 1/4; ÷ 0,5 é × 2."); break;
    case M_SIS:  snprintf(o, n, "Dica: some as duas equações: o n desaparece."); break;
    case M_PROB: snprintf(o, n, "Dica: chance %% = favoráveis × 100 ÷ total."); break;
    case M_QUAD: snprintf(o, n, "Dica: substitua X pelo dado; calcule X² primeiro e depois faça as multiplicações e a soma."); break;
    default:     snprintf(o, n, "Dica: resolva primeiro os parênteses."); break;
    }
}

/* ------------------------------------------------------ lógica do jogo */
static void muda_fase(int f) { fase = f; fase_t = 0; }

static void add_flut(float x, float y, const char* s, int r, int g, int b) {
    int i;
    for (i = 0; i < MAX_FLUT; i++)
        if (!flut[i].ativo) {
            flut[i].x = x; flut[i].y = y; flut[i].t = 0;
            snprintf(flut[i].s, sizeof flut[i].s, "%s", s);
            flut[i].r = r; flut[i].g = g; flut[i].b = b; flut[i].ativo = 1;
            return;
        }
}

/* ---------- configurações e progresso: pequenos arquivos de texto ao lado da pasta assets ---------- */
#define SAVE_VERSAO 5

static int le_int(ALLEGRO_FILE* f, int padrao) {
    char b[48];
    if (!al_fgets(f, b, sizeof b)) return padrao;
    return atoi(b);
}

static void escreve_int(ALLEGRO_FILE* f, int v) {
    char b[48];
    snprintf(b, sizeof b, "%d\n", v);
    al_fputs(f, b);
}

static void carrega_config(void) {
    ALLEGRO_FILE* f = al_fopen(CAM("config.txt"), "r");
    if (!f) return;
    volume = le_int(f, 7); dif = le_int(f, 1); relampago = le_int(f, 0); tutorial_feito = le_int(f, 0);
    tutorial_dif_feito = le_int(f, 0);
    al_fclose(f);
    if (volume < 0 || volume > 10) volume = 7;
    if (dif < 0 || dif > 2) dif = 1;
    relampago = (dif == 2);                              /* tempo para responder: só no Difícil */
    tutorial_feito = tutorial_feito ? 1 : 0;
    tutorial_dif_feito = tutorial_dif_feito ? 1 : 0;
}

static void salva_config(void) {
    ALLEGRO_FILE* f = al_fopen(CAM("config.txt"), "w");
    if (!f) return;
    escreve_int(f, volume); escreve_int(f, dif); escreve_int(f, relampago); escreve_int(f, tutorial_feito); escreve_int(f, tutorial_dif_feito);
    al_fclose(f);
}

static void carrega_heroi(void) {
    char b[48];
    size_t n;
    ALLEGRO_FILE* f = al_fopen(CAM("heroi.txt"), "r");
    if (!f) return;
    if (al_fgets(f, b, sizeof b)) {
        n = strlen(b);
        while (n > 0 && (b[n - 1] == '\n' || b[n - 1] == '\r' || b[n - 1] == ' ')) b[--n] = '\0';
        if (n > 0 && n < sizeof heroi_nome) { snprintf(heroi_nome, sizeof heroi_nome, "%s", b); heroi_custom = 1; }
    }
    al_fclose(f);
}

static void salva_heroi(void) {
    ALLEGRO_FILE* f = al_fopen(CAM("heroi.txt"), "w");
    if (!f) return;
    al_fputs(f, heroi_nome);
    al_fputs(f, "\n");
    al_fclose(f);
}

static void salva_save(void) {
    ALLEGRO_FILE* f = al_fopen(CAM("progresso.txt"), "w");
    int i;
    if (!f) return;
    escreve_int(f, SAVE_VERSAO); escreve_int(f, idx_inim); escreve_int(f, dif); escreve_int(f, relampago);
    escreve_int(f, vida_max); escreve_int(f, perk_dano); escreve_int(f, perk_escudo); escreve_int(f, perk_cura_total);
    escreve_int(f, perk_armadura); escreve_int(f, perk_dado); escreve_int(f, batalhas_vencidas);
    for (i = 0; i < N_M; i++) { escreve_int(f, stat_tent[i]); escreve_int(f, stat_acer[i]); }
    al_fclose(f);
    tem_save = 1;
}

static void apaga_save(void) {
    al_remove_filename(CAM("progresso.txt"));
    tem_save = 0;
}

static void verifica_save(void) {
    /* O menu não oferece mais a opção Continuar. */
    tem_save = 0;
}

static int carrega_save(void) {
    ALLEGRO_FILE* f = al_fopen(CAM("progresso.txt"), "r");
    int i, ok;
    if (!f) return 0;
    ok = (le_int(f, 0) == SAVE_VERSAO);
    if (ok) {
        idx_inim = le_int(f, 0); dif = le_int(f, 1); (void)le_int(f, 0); relampago = (dif == 2);
        vida_max = le_int(f, 60); perk_dano = le_int(f, 0); perk_escudo = le_int(f, 0); perk_cura_total = le_int(f, 0);
        perk_armadura = le_int(f, 0); perk_dado = le_int(f, 0); batalhas_vencidas = le_int(f, 0);
        for (i = 0; i < N_M; i++) { stat_tent[i] = le_int(f, 0); stat_acer[i] = le_int(f, 0); }
    }
    al_fclose(f);
    if (idx_inim < 0 || idx_inim >= N_INIMIGOS || dif < 0 || dif > 2 || perk_dado < 0 || perk_dado > 3) ok = 0;
    if (vida_max < 10 || vida_max > 300) ok = 0;
    return ok;
}

/* ---------- conquistas (guardadas como bits num número) ---------- */
static void carrega_conquistas(void) {
    ALLEGRO_FILE* f = al_fopen(CAM("conquistas.txt"), "r");
    if (!f) return;
    conquistas = le_int(f, 0);
    al_fclose(f);
}

static void salva_conquistas(void) {
    ALLEGRO_FILE* f = al_fopen(CAM("conquistas.txt"), "w");
    if (!f) return;
    escreve_int(f, conquistas);
    al_fclose(f);
}

static void ganha_conquista(int id) {
    if (conquistas & (1 << id)) return;
    conquistas |= (1 << id);
    salva_conquistas();
    if (popup_n < 4) popup_fila[popup_n++] = id;
    if (popup_n == 1) popup_t = 0;
    tocar(s_conquista);
}

/* ---------- ranking com as 5 melhores pontuações ---------- */
static void carrega_ranking(void) {
    ALLEGRO_FILE* f = al_fopen(CAM("ranking.txt"), "r");
    int i, k;
    char b[32];
    rk_n = 0;
    if (!f) return;
    for (i = 0; i < 5; i++) {
        if (!al_fgets(f, b, sizeof b)) break;
        for (k = 0; b[k] && b[k] != '\n' && b[k] != '\r' && k < 11; k++) rk_nome[i][k] = b[k];
        rk_nome[i][k] = '\0';
        rk_pts[i] = le_int(f, 0); rk_dif[i] = le_int(f, 1); rk_rel[i] = le_int(f, 0);
        rk_n++;
    }
    al_fclose(f);
}

static void salva_ranking(void) {
    ALLEGRO_FILE* f = al_fopen(CAM("ranking.txt"), "w");
    char b[32];
    int i;
    if (!f) return;
    for (i = 0; i < rk_n; i++) {
        snprintf(b, sizeof b, "%s\n", rk_nome[i]);
        al_fputs(f, b);
        escreve_int(f, (int)rk_pts[i]); escreve_int(f, rk_dif[i]); escreve_int(f, rk_rel[i]);
    }
    al_fclose(f);
}

/* posição (0 a 4) que a pontuação ocuparia no ranking, ou -1 se não entra */
static int ranking_posicao(long pts) {
    int i;
    if (pts <= 0) return -1;
    for (i = 0; i < rk_n; i++) if (pts > rk_pts[i]) return i;
    return rk_n < 5 ? rk_n : -1;
}

static void ranking_insere(const char* nome, long pts) {
    int pos = ranking_posicao(pts), i;
    if (pos < 0) return;
    if (rk_n < 5) rk_n++;
    for (i = rk_n - 1; i > pos; i--) {
        memcpy(rk_nome[i], rk_nome[i - 1], 12);
        rk_pts[i] = rk_pts[i - 1]; rk_dif[i] = rk_dif[i - 1]; rk_rel[i] = rk_rel[i - 1];
    }
    snprintf(rk_nome[pos], 12, "%s", nome);
    rk_pts[pos] = pts; rk_dif[pos] = dif; rk_rel[pos] = relampago;
    rk_ultima = pos;
    salva_ranking();
}

static void carrega_recorde(void) {
    ALLEGRO_FILE* f = al_fopen(CAM("recorde.txt"), "r");
    char b[32];
    if (!f) return;
    if (al_fgets(f, b, sizeof b)) recorde = atol(b);
    al_fclose(f);
}

static void salva_recorde(void) {
    ALLEGRO_FILE* f = al_fopen(CAM("recorde.txt"), "w");
    char b[32];
    if (!f) return;
    snprintf(b, sizeof b, "%ld\n", recorde);
    al_fputs(f, b);
    al_fclose(f);
}

/* Fim da partida: calcula os pontos e guarda o recorde (arquivo recorde.txt) */
static void fecha_partida(int venceu) {
    static const int mult[3] = { 1, 2, 3 };               /* Fácil, Normal, Difícil */
    int i, acertos = 0;
    for (i = 0; i < N_M; i++) acertos += stat_acer[i];
    pontos = (long)(acertos * 10 + batalhas_vencidas * 100 + (venceu ? 300 : 0)) * mult[dif];
    if (relampago) pontos = pontos * 3 / 2;               /* Difícil (com tempo) vale 50% a mais */
    novo_recorde = 0; rk_ultima = -1;
    if (pontos > recorde) { recorde = pontos; novo_recorde = 1; salva_recorde(); }
    if (pontos >= 3000) ganha_conquista(C_PONTOS);
    apaga_save();                                         /* partida terminou: sem "Continuar" */
}

/* Dado de 6 faces. O bônus "Dado Viciado" tira as faces mais baixas. */
static int rolar_dado(void) {
    return 1 + perk_dado + rand() % (6 - perk_dado);
}

static void gera_carta(Carta* c) {
    static const int bases1[4] = { 2, 3, 5, 10 };
    static const int bases2[3] = { 2, 3, 5 };            /* com 2 dados o X chega a 12: nada de base 10 */
    static const int PORC[13][2] = { { 10,10 },{ 10,20 },{ 10,30 },{ 20,5 },{ 20,10 },{ 20,15 },{ 25,4 },{ 25,8 },
                                     { 25,12 },{ 50,2 },{ 50,4 },{ 50,6 },{ 50,8 } };
    static const int DEC0[12][2] = { { 50,2 },{ 50,4 },{ 50,6 },{ 150,2 },{ 150,4 },{ 250,2 },{ 25,4 },{ 25,8 },{ 20,5 },{ 20,10 },{ 10,10 },{ 10,20 } };
    static const int DEC1[3] = { 50, 25, 20 };
    int r = rand() % 100;
    c->efeito = (r < 55) ? EF_ATAQUE : (r < 80 ? EF_ESCUDO : EF_CURA);
    if (dif == 2) {
        /* No Difícil não aparecem contas básicas: só álgebra, funções, potências,
           logaritmos, frações e sistemas. A função quadrática aparece com frequência. */
        static const int dificeis[] = { M_QUAD, M_QUAD, M_QUAD, M_EQ, M_SIS, M_LOG, M_POT, M_EXPR, M_FRAC };
        c->tipo = dificeis[rand() % (int)(sizeof dificeis / sizeof dificeis[0])];
    }
    else {
        static const int lim[14] = { 7, 14, 21, 29, 37, 44, 51, 58, 65, 72, 79, 86, 93, 100 };
        r = rand() % 100;
        for (c->tipo = 0; c->tipo < 13 && r >= lim[c->tipo]; c->tipo++) {}
    }
    c->var = rand() % 2; c->a = 0; c->b = 0; c->c = 0; c->base = 2; c->usada = 0;
    switch (c->tipo) {
    case M_SOMA: c->a = 3 + rand() % 6; c->b = 1 + rand() % 5; break;
    case M_MULT: c->a = 2 + rand() % 3; break;
    case M_POT:  c->a = rand() % 5; break;
    case M_LOG:  c->a = 2 + rand() % 3; c->base = (n_dados == 2) ? bases2[rand() % 3] : bases1[rand() % 4]; break;
    case M_RAIZ: c->a = 2 + rand() % 3; c->b = 2 + rand() % 4; break;
    case M_DIV:  c->a = 2 + rand() % 4; c->b = 2 + rand() % 3; c->c = 1 + rand() % 4; break;
    case M_PORC: r = rand() % 13; c->a = PORC[r][0]; c->b = PORC[r][1]; break;
    case M_NEG:
        if (c->var) { c->b = 2 + rand() % 3; c->a = 6 + rand() % (n_dados == 2 ? 28 : 16); }
        else { c->a = 2 + rand() % (n_dados == 2 ? 10 : 5); c->b = 2 + rand() % 2; }
        break;
    case M_FRAC: c->b = 2 + rand() % 4; c->a = 1 + rand() % (c->b - 1); c->c = 1; break;
    case M_EQ:   c->var = rand() % 3; c->a = 2 + rand() % 3; c->b = 1 + rand() % 5; c->c = 2 + rand() % 5; break;
    case M_DEC:
        if (c->var) c->a = DEC1[rand() % 3];
        else { r = rand() % 12; c->a = DEC0[r][0]; c->b = DEC0[r][1]; }
        break;
    case M_SIS:  c->b = 1 + rand() % 3; c->c = 3 + rand() % 6; break;
    case M_PROB: r = rand() % 3; c->a = (r == 0) ? 20 : (r == 1 ? 25 : 50); c->b = 100 / c->a; break;
    case M_QUAD: c->a = 2 + rand() % 4; c->b = 1 + rand() % 6; c->c = 1 + rand() % 9; break;
    default:     c->a = 1 + rand() % 3; c->b = 2 + rand() % 2; break;
    }
}

/* primeira rodada do tutorial: cartas fáceis (golpe de soma, escudo de produto, poção de soma) */
static void mao_tutorial(void) {
    Carta* c = &mao[0];
    gera_carta(c); c->efeito = EF_ATAQUE; c->tipo = M_SOMA; c->var = 0; c->a = 3 + rand() % 4;
    c = &mao[1];
    gera_carta(c); c->efeito = EF_ESCUDO; c->tipo = M_MULT; c->a = 2 + rand() % 2;
    c = &mao[2];
    gera_carta(c); c->efeito = EF_CURA; c->tipo = M_SOMA; c->var = 0; c->a = 4 + rand() % 4;
}

/* Começa uma rodada: cartas novas (as antigas somem) e o inimigo "anuncia" o ataque */
static void novo_turno(void) {
    int i, tem_ataque = 0, amin, amax;
    rodada++;
    escudo = 0; acoes = acoes_turno; sel = -1;
    for (i = 0; i < MAX_MAO; i++) {
        gera_carta(&mao[i]);
        if (mao[i].efeito == EF_ATAQUE) tem_ataque = 1;
    }
    if (!tem_ataque) mao[rand() % MAX_MAO].efeito = EF_ATAQUE;      /* sempre tem pelo menos 1 golpe */
    if (tut_ativo && dif != 2 && idx_inim == 0 && rodada == 1) mao_tutorial();
    amin = INIM[idx_inim].amin * DIF[dif].pct / 100;
    amax = INIM[idx_inim].amax * DIF[dif].pct / 100;
    if (amin < 1) amin = 1;
    if (amax < amin) amax = amin;
    intencao = amin + rand() % (amax - amin + 1);
    ataque_forte = (rodada % 3 == 0);
    if (ataque_forte) intencao = intencao * 3 / 2;
    intencao -= perk_armadura;                      /* bônus Armadura Pesada */
    if (intencao < 1) intencao = 1;
    deal_t = 0;
    tocar(s_carta);
    muda_fase(FASE_ESCOLHER);
}

static void inicia_batalha(void) {
    static const int faixas[N_INIMIGOS] = { 1, 1, 1, 1, 2, 2, 3 };   /* música de cada batalha */
    int i;
    for (i = 0; i < MAX_FLUT; i++) flut[i].ativo = 0;
    vida_inim_max = INIM[idx_inim].vida * DIF[dif].pct / 100;
    if (vida_inim_max < 1) vida_inim_max = 1;
    vida_inim = vida_inim_max;
    vida_heroi = vida_max;                          /* descanso na taverna entre as batalhas */
    n_dados = (idx_inim >= 4) ? 2 : 1;              /* do Cavaleiro Negro em diante: 2 dados (vale a soma) */
    muda_musica(faixas[idx_inim]);
    efeito_t = 0; entrada_t = 0; ult_passo = -1;    /* os personagens entram andando */
    erros_batalha = 0; tent_batalha = 0; dano_batalha = 0;
    rodada = 0; tremer_heroi = tremer_inim = flash = lunge_heroi = 0;
    novo_turno();
}

static void novo_jogo(void) {
    int i;
    idx_inim = 0;
    vida_max = DIF[dif].vida;
    acoes_turno = DIF[dif].acoes;
    perk_dano = perk_escudo = perk_cura_total = perk_armadura = perk_dado = 0;
    for (i = 0; i < N_M; i++) stat_tent[i] = stat_acer[i] = 0;
    batalhas_vencidas = 0; pontos = 0; novo_recorde = 0; rk_ultima = -1;
    seq_acertos = 0; picks_bonus = 0;
    /* o tutorial aparece até ser concluído (tecla T liga de novo); no Difícil ele aparece uma vez também (explica o tempo) */
    tut_ativo = (!tutorial_feito || (dif == 2 && !tutorial_dif_feito)); tut_passo = 0;
    inicia_batalha();
}

static void escolhe(int i) {
    if (fase != FASE_ESCOLHER || acoes <= 0 || i < 0 || i >= MAX_MAO || mao[i].usada) return;
    sel = i; rolando = 0;
    tocar(s_clique);
    muda_fase(FASE_ROLAR);
}

static void cancela_carta(void) {
    if (fase == FASE_ROLAR && !rolando) { sel = -1; muda_fase(FASE_ESCOLHER); }
}

static void rola(void) {
    if (fase != FASE_ROLAR || rolando) return;
    rolando = 1; rolar_t = 0; ult_troca = 0;
    dado_vis = 1 + rand() % 6; dado_vis2 = 1 + rand() % 6;
    tocar(s_dado);
}

static void termina_turno(void) {
    if (fase != FASE_ESCOLHER) return;
    sel = -1; ataque_feito = 0; ultimo_dano = 0; escudo_turno = escudo; som_atq_ok = 0;
    muda_fase(FASE_INIMIGO);
}

/* O jogador digitou a resposta e apertou ENTER */
/* Resolve a carta: acerto = 1 (resposta certa) ou 0 (errou / acabou o tempo) */
static void resolve(int acerto) {
    Carta* c;
    char s[32];
    int cura, dano, ganho, ci;
    if (fase != FASE_RESPONDER) return;
    c = &mao[sel];
    acertou = acerto;
    stat_tent[c->tipo]++;
    if (acertou) stat_acer[c->tipo]++;
    tent_batalha++;
    if (acertou) {
        seq_acertos++;
        if (seq_acertos >= 10) ganha_conquista(C_SEQ10);
        if (relampago && !tut_ativo && tempo_resp > 0.8f * (float)TEMPO_REL[dif]) ganha_conquista(C_VELOZ);
        if (stat_acer[M_LOG] >= 5) ganha_conquista(C_LOG);
        for (ci = 0; ci < N_M && stat_acer[ci] > 0; ci++) {}
        if (ci == N_M) ganha_conquista(C_TODAS);
    }
    else {
        seq_acertos = 0; erros_batalha++;
    }
    monta_resolucao(c, dado_valor, res1, res2, sizeof res1);
    c->usada = 1;
    acoes--;
    if (acertou) {
        tocar(s_acerto);
        switch (c->efeito) {
        case EF_ATAQUE:
            dano = certo + perk_dano;
            vida_inim -= dano;
            if (vida_inim < 0) vida_inim = 0;
            tremer_inim = 0.45f; flash = 0.7f; lunge_heroi = 0.5f;
            efeito_tipo = 1; efeito_t = 0.5f;
            snprintf(s, sizeof s, "-%d", dano);
            add_flut(ENEMY_CX, 150, s, 255, 90, 70);
            snprintf(msg_efeito, sizeof msg_efeito, "Golpe certeiro! %d de dano!", dano);
            tocar(s_golpe);
            break;
        case EF_ESCUDO:
            ganho = certo + perk_escudo;
            escudo += ganho;
            efeito_tipo = 2; efeito_t = 0.5f;
            snprintf(s, sizeof s, "+%d escudo", ganho);
            add_flut(HERO_CX, 150, s, 140, 190, 255);
            snprintf(msg_efeito, sizeof msg_efeito, "Escudo +%d! Protege neste turno.", ganho);
            tocar(s_escudo);
            break;
        default:
            cura = perk_cura_total ? certo : certo / 2;
            if (cura < 1) cura = 1;
            if (vida_heroi + cura > vida_max) cura = vida_max - vida_heroi;
            vida_heroi += cura;
            efeito_tipo = 3; efeito_t = 0.5f;
            snprintf(s, sizeof s, "+%d vida", cura);
            add_flut(HERO_CX, 150, s, 120, 255, 140);
            if (cura > 0) snprintf(msg_efeito, sizeof msg_efeito, "Poção! Você recuperou %d de vida.", cura);
            else          snprintf(msg_efeito, sizeof msg_efeito, "Poção! Mas sua vida já estava cheia.");
            tocar(s_cura);
        }
    }
    else {
        tocar(tempo_acabou ? s_gongo : s_erro);
        add_flut(HERO_CX, 150, tempo_acabou ? "Tempo!" : "Errou!", 255, 200, 90);
        {
            /* Errar uma conta causa dano em qualquer dificuldade; no Difícil a punição é maior. */
            int penalidade = (dif == 2) ? (5 + idx_inim * 2) : (3 + idx_inim);
            vida_heroi -= penalidade;
            dano_batalha += penalidade;
            if (vida_heroi < 0) vida_heroi = 0;
            snprintf(s, sizeof s, "-%d", penalidade);
            add_flut(HERO_CX, 190, s, 255, 70, 70);
            snprintf(msg_efeito, sizeof msg_efeito, "Erro! Você perdeu %d de vida e a carta.", penalidade);
        }
    }
    muda_fase(FASE_RESULTADO);
}

/* O jogador digitou a resposta e apertou ENTER */
static void confirma(void) {
    if (fase != FASE_RESPONDER || resp_len == 0) return;
    tempo_acabou = 0;
    resolve(atoi(resp) == certo);
}

static void segue_resultado(void) {
    if (fase != FASE_RESULTADO || fase_t < 0.4f) return;
    sel = -1;
    if (vida_heroi <= 0) {
        fecha_partida(0);
        tocar(s_derrota);
        muda_fase(FASE_DERROTA);
        return;
    }
    if (vida_inim <= 0) {
        batalhas_vencidas++;
        ganha_conquista(C_PRIMEIRO);
        if (tent_batalha > 0 && erros_batalha == 0) ganha_conquista(C_PERFEITO);
        if (dano_batalha == 0) ganha_conquista(C_ILESO);
        if (idx_inim == 6) ganha_conquista(C_MUNDO1);
        tocar(s_vitoria);
        if (idx_inim == N_INIMIGOS - 1) {
            ganha_conquista(C_REI);
            if (dif == 2) ganha_conquista(C_DIFICIL);
            fecha_partida(1);
            muda_fase(FASE_VIT_FINAL);
        }
        else {
            muda_fase(FASE_VIT_BATALHA);
        }
    }
    else if (acoes <= 0) {
        muda_fase(FASE_ESCOLHER);
        termina_turno();
    }
    else {
        muda_fase(FASE_ESCOLHER);
    }
}

static void aplica_ataque_inimigo(void) {
    int dano = intencao - escudo;
    int perfurou = 0;
    char s[32];
    if (dano < 0) dano = 0;
    if (dif == 2 && intencao > 0 && escudo > 0 && rand() % 100 < 30) {
        /* Mesmo defendendo, existe 30% de chance de o inimigo atravessar parte do escudo. */
        perfurou = 1;
        dano = intencao / 3;
        if (dano < 1) dano = 1;
    }
    ultimo_dano = dano;
    tremer_heroi = 0.45f;
    if (dano > 0) {
        vida_heroi -= dano;
        dano_batalha += dano;
        if (vida_heroi < 0) vida_heroi = 0;
        flash = 0.9f;
        efeito_tipo = 4; efeito_t = 0.5f;
        snprintf(s, sizeof s, "-%d", dano);
        add_flut(HERO_CX, 150, s, 255, 80, 70);
        tocar(s_inimigo);
    }
    else {
        add_flut(HERO_CX, 150, "Bloqueado!", 140, 200, 255);
        tocar(s_escudo);
    }
    if (perfurou && dano > 0) {
        snprintf(msg_efeito, sizeof msg_efeito, "O ataque atravessou sua defesa!");
    }
    escudo = 0;
}

/* depois da vitória: sorteia 3 cartas bônus para o jogador escolher 1 */
static void abre_bonus(void) {
    int pool[N_PERKS], n = 0, i, j, t;
    if (fase != FASE_VIT_BATALHA) return;
    for (i = 0; i < N_PERKS; i++) {
        if (i == P_POCAO && perk_cura_total) continue;
        if (i == P_DADO && perk_dado >= 3) continue;
        pool[n++] = i;
    }
    for (i = n - 1; i > 0; i--) { j = rand() % (i + 1); t = pool[i]; pool[i] = pool[j]; pool[j] = t; }
    for (i = 0; i < 3; i++) bonus_opcao[i] = pool[i];
    muda_fase(FASE_BONUS);
}

static void escolhe_bonus(int i) {
    if (fase != FASE_BONUS || i < 0 || i > 2) return;
    switch (bonus_opcao[i]) {
    case P_LAMINA:   perk_dano += 3; break;
    case P_ESCUDO:   perk_escudo += 3; break;
    case P_POCAO:    perk_cura_total = 1; break;
    case P_CORACAO:  vida_max += 10; break;
    case P_ARMADURA: perk_armadura += 2; break;
    default:         perk_dado++; break;
    }
    picks_bonus++;
    if (picks_bonus >= 6) ganha_conquista(C_BONUS);
    tocar(s_bonus);
    idx_inim++;
    salva_save();                                   /* checkpoint: dá para continuar depois pelo menu */
    inicia_batalha();
}

static void confirma_nome(void) {
    if (fase != FASE_NOME) return;
    ranking_insere(nome_len > 0 ? nome_buf : "Cavaleiro", pontos);
    tocar(s_recorde);
    muda_fase(FASE_STATS);
}

/* tela "escolha o nome do seu herói" (aparece ao clicar em Jogar / Novo jogo) */
static void abre_nome_heroi(void) {
    const char* q;
    if (dif == 2 && !tutorial_feito) {
        aviso_menu_t = 4.0f;
        tocar(s_clique);
        return;
    }
    hlen = 0; hbuf[0] = '\0';
    if (heroi_custom)                                   /* já vem com o nome da última vez (é só apertar ENTER) */
        for (q = heroi_nome; *q && hlen < 12; q++) { hbuf[hlen++] = *q; hbuf[hlen] = '\0'; }
    muda_fase(FASE_NOME_HEROI);
}

static void confirma_heroi(void) {
    if (fase != FASE_NOME_HEROI) return;
    if (dif == 2 && !tutorial_feito) {
        aviso_menu_t = 4.0f;
        muda_fase(FASE_MENU);
        return;
    }
    if (hlen > 0) { snprintf(heroi_nome, sizeof heroi_nome, "%s", hbuf); heroi_custom = 1; }
    else { snprintf(heroi_nome, sizeof heroi_nome, "Sir Pitágoras"); heroi_custom = 0; }
    salva_heroi();
    tocar(s_clique);
    novo_jogo();
}

static void abre_stats(void) {
    if (fase != FASE_VIT_FINAL && fase != FASE_DERROTA) return;
    muda_musica(0);
    if (ranking_posicao(pontos) >= 0) {                 /* entrou no top 5: pede o nome */
        nome_len = 0; nome_buf[0] = '\0';
        if (heroi_custom) {                             /* já sugere o nome do herói (só letras simples) */
            const char* q;
            for (q = heroi_nome; *q && nome_len < 10; q++)
                if ((unsigned char)*q < 128) { nome_buf[nome_len++] = *q; nome_buf[nome_len] = '\0'; }
        }
        muda_fase(FASE_NOME);
        return;
    }
    if (novo_recorde) tocar(s_recorde);
    muda_fase(FASE_STATS);
}

/* ---------------------------------------------------------- atualização */
static int carta_sob_mouse(void) {
    int i;
    for (i = MAX_MAO - 1; i >= 0; i--) {
        float x = MAO_X0 + i * MAO_PASSO;
        if (!mao[i].usada && dentro(mx, my, x, MAO_Y - 26, 180, 276)) return i;
    }
    return -1;
}

static int bonus_sob_mouse(void) {
    int i;
    for (i = 0; i < 3; i++)
        if (dentro(mx, my, BONUS_X0 + i * BONUS_PASSO, BONUS_Y - 26, 180, 276)) return i;
    return -1;
}

static ALLEGRO_SAMPLE* som_ataque(void) {
    ALLEGRO_SAMPLE* a = s_inimigo;
    switch (ATQ_SOM[idx_inim]) {
    case 1: a = s_pedra; break;
    case 2: a = s_espada; break;
    case 3: a = s_magia; break;
    case 4: a = s_fogo; break;
    default: break;
    }
    return a ? a : s_inimigo;
}

/* dicas do tutorial: texto de cada passo e a fase do jogo em que ele aparece */
static const char* TUT_TXT[7] = {
    "Bem-vindo! Seu objetivo é derrotar os 7 inimigos. Cada carta mostra uma conta com X: primeiro escolha a carta, depois descubra o valor de X.",
    "As cartas têm 3 funções: VERMELHA = GOLPE (tira vida do inimigo); AZUL = ESCUDO (reduz o próximo ataque); VERDE = POÇÃO (recupera sua vida). Clique ou use 1 a 5.",
    "Clique no dado ou aperte ESPAÇO para rolar. O número sorteado substitui o X da conta. Em algumas batalhas você rola 2 dados e soma os resultados.",
    "Resolva a expressão usando o número do dado no lugar de X. Digite somente o resultado e aperte ENTER. Leia os sinais com atenção; o painel pode mostrar uma dica.",
    "Se acertar, a carta aplica seu efeito. Se errar, você perde a carta e vê a resolução correta. Aperte ESPAÇO ou ENTER para fechar a explicação e continuar.",
    "Você tem um número limitado de ações por turno. Cada carta usada gasta 1 ação. Use suas cartas com estratégia; quando terminar ou não quiser gastar mais ações, aperte E.",
    "Agora é a vez do inimigo. O valor acima dele indica quanto pretende causar de dano. Seu escudo reduz esse dano. A cada 3 rodadas o ataque fica 50% mais forte!"
};
static const char* TUT_TXT_DIF =
"No Difícil só aparecem desafios avançados: função quadrática f(x)=ax²+bx+c, equações, sistemas, potências, logaritmos e frações. O dado substitui X. Você tem 12 segundos; errar ou deixar o tempo acabar tira vida. Mesmo com escudo, há 30% de chance de um ataque atravessar parte da defesa!";
static const int TUT_FASE[7] = { FASE_ESCOLHER, FASE_ESCOLHER, FASE_ROLAR, FASE_RESPONDER, FASE_RESULTADO, FASE_ESCOLHER, FASE_INIMIGO };

static void atualiza_tutorial(void) {
    if (!tut_ativo) return;
    switch (tut_passo) {
    case 0:
    case 1: if (fase == FASE_ROLAR) tut_passo = 2; break;
    case 2: if (fase == FASE_RESPONDER) tut_passo = 3; break;
    case 3: if (fase == FASE_RESULTADO) tut_passo = 4; break;
    case 4: if (fase == FASE_ESCOLHER) tut_passo = 5; else if (fase == FASE_INIMIGO) tut_passo = 6; break;
    case 5: if (fase == FASE_INIMIGO) tut_passo = 6; break;
    default:
        if (fase != FASE_INIMIGO) { tut_ativo = 0; tutorial_feito = 1; if (dif == 2) tutorial_dif_feito = 1; salva_config(); }
        break;
    }
}

static void atualiza(float dt) {
    int i, ps;
    fase_t += dt; deal_t += dt; anim_t += dt; entrada_t += dt;
    if (aviso_menu_t > 0) aviso_menu_t -= dt;
    if (tremer_heroi > 0) tremer_heroi -= dt;
    if (tremer_inim > 0) tremer_inim -= dt;
    if (lunge_heroi > 0) lunge_heroi -= dt;
    if (efeito_t > 0) efeito_t -= dt;
    if (flash > 0) flash -= dt * 2.5f;
    for (i = 0; i < MAX_FLUT; i++)
        if (flut[i].ativo) { flut[i].t += dt; if (flut[i].t > 1.5f) flut[i].ativo = 0; }
    if (popup_n > 0) {                                      /* aviso de conquista: some depois de 3,5 s */
        popup_t += dt;
        if (popup_t > 3.5f) { popup_t = 0; popup_n--; memmove(popup_fila, popup_fila + 1, sizeof(int) * popup_n); }
    }
    if (entrada_t < 1.5f && fase >= FASE_ESCOLHER && fase <= FASE_INIMIGO) {    /* passos dos personagens entrando */
        ps = (int)(entrada_t * 9.0f / PI_F);
        if (ps != ult_passo) { ult_passo = ps; tocar(s_passo); }
    }
    atualiza_tutorial();

    hover = (fase == FASE_ESCOLHER) ? carta_sob_mouse() : -1;
    bonus_hover = (fase == FASE_BONUS) ? bonus_sob_mouse() : -1;

    switch (fase) {
    case FASE_ROLAR:
        if (rolando) {
            rolar_t += dt;
            if (rolar_t - ult_troca > 0.07f) { dado_vis = 1 + rand() % 6; dado_vis2 = 1 + rand() % 6; ult_troca = rolar_t; }
            if (rolar_t >= 0.9f) {
                rolando = 0;
                dado1 = rolar_dado();
                dado2 = (n_dados == 2) ? rolar_dado() : 0;
                dado_valor = dado1 + dado2;
                certo = calcula(&mao[sel], dado_valor);
                resp_len = 0; resp[0] = '\0';
                tempo_resp = (float)TEMPO_REL[dif]; ultimo_tick = -1; tempo_acabou = 0;
                tocar(s_clique);
                muda_fase(FASE_RESPONDER);
            }
        }
        break;
    case FASE_RESPONDER:
        if (relampago && !tut_ativo) {                      /* modo Relâmpago: contagem regressiva */
            tempo_resp -= dt;
            if (tempo_resp > 0 && tempo_resp <= 5.0f && (int)tempo_resp != ultimo_tick) {
                ultimo_tick = (int)tempo_resp;
                tocar(s_tick);
            }
            if (tempo_resp <= 0) { tempo_acabou = 1; resolve(0); }
        }
        break;
    case FASE_INIMIGO:
        if (!som_atq_ok && fase_t > 0.35f) {
            som_atq_ok = 1;
            if (ATQ_SOM[idx_inim] != 0) tocar(som_ataque());
        }
        if (!ataque_feito && fase_t > 0.7f) { aplica_ataque_inimigo(); ataque_feito = 1; }
        if (ataque_feito && fase_t > 2.0f) {
            if (vida_heroi <= 0) { fecha_partida(0); tocar(s_derrota); muda_fase(FASE_DERROTA); }
            else novo_turno();
        }
        break;
    default:
        break;
    }
}

/* ------------------------------------------------------------- desenho */
static void barra(float x, float y, float w, float h, int v, int vmax, int r, int g, int b) {
    float p = vmax > 0 ? (float)v / (float)vmax : 0.0f;
    char s[32];
    if (p < 0) p = 0;
    if (p > 1) p = 1;
    al_draw_filled_rounded_rectangle(x - 3, y - 3, x + w + 3, y + h + 3, 7, 7, COR(25, 15, 10, 1));
    al_draw_filled_rounded_rectangle(x, y, x + w, y + h, 5, 5, COR(80, 46, 46, 1));
    if (p > 0) al_draw_filled_rounded_rectangle(x, y, x + w * p, y + h, 5, 5, COR(r, g, b, 1));
    al_draw_rounded_rectangle(x - 3, y - 3, x + w + 3, y + h + 3, 7, 7, COR(214, 170, 70, 1), 2);
    snprintf(s, sizeof s, "%d/%d", v, vmax);
    txt_sombra(fonte(16), COR(255, 255, 255, 1), x + w / 2, y + 1, ALLEGRO_ALIGN_CENTER, s);
}

/* faixa escura discreta e translúcida, com um filete dourado bem fino (fundo dos textos soltos) */
static void placa(float x, float y, float w, float h) {
    al_draw_filled_rounded_rectangle(x, y, x + w, y + h, 8, 8, COR(8, 6, 14, 0.55f));
    al_draw_rounded_rectangle(x + 0.5f, y + 0.5f, x + w - 0.5f, y + h - 0.5f, 8, 8, COR(214, 170, 70, 0.28f), 1);
}

/* desenha a imagem do botão em 9 fatias: cantos com tamanho fixo, lados e meio esticam */
static void fatias(ALLEGRO_BITMAP* b, float x, float y, float w, float h, ALLEGRO_COLOR tint) {
    float S = (float)al_get_bitmap_width(b);
    float c = S * 56.0f / 192.0f;                       /* canto na imagem original */
    float C = c / 2.0f;                                 /* canto na tela */
    float m = S - 2 * c;
    if (C > w / 2) C = w / 2;
    if (C > h / 2) C = h / 2;
    al_draw_tinted_scaled_bitmap(b, tint, 0, 0, c, c, x, y, C, C, 0);
    al_draw_tinted_scaled_bitmap(b, tint, S - c, 0, c, c, x + w - C, y, C, C, 0);
    al_draw_tinted_scaled_bitmap(b, tint, 0, S - c, c, c, x, y + h - C, C, C, 0);
    al_draw_tinted_scaled_bitmap(b, tint, S - c, S - c, c, c, x + w - C, y + h - C, C, C, 0);
    al_draw_tinted_scaled_bitmap(b, tint, c, 0, m, c, x + C, y, w - 2 * C, C, 0);
    al_draw_tinted_scaled_bitmap(b, tint, c, S - c, m, c, x + C, y + h - C, w - 2 * C, C, 0);
    al_draw_tinted_scaled_bitmap(b, tint, 0, c, c, m, x, y + C, C, h - 2 * C, 0);
    al_draw_tinted_scaled_bitmap(b, tint, S - c, c, c, m, x + w - C, y + C, C, h - 2 * C, 0);
    al_draw_tinted_scaled_bitmap(b, tint, c, c, m, m, x + C, y + C, w - 2 * C, h - 2 * C, 0);
}

static int botao(float x, float y, float w, float h, const char* s) {
    int hov = dentro(mx, my, x, y, w, h);
    fatias(img_botao, x + 2, y + 5, w, h, COR(0, 0, 0, 0.45f));            /* sombra */
    fatias(hov ? img_botao_h : img_botao, x, y - (hov ? 1 : 0), w, h, COR(255, 255, 255, 1));
    txt_sombra(fonte(24), hov ? COR(255, 246, 214, 1) : COR(244, 228, 190, 1), x + w / 2,
        y + h / 2 - 15 - (hov ? 1 : 0), ALLEGRO_ALIGN_CENTER, s);
    return hov;
}

static void desenha_dado(float x, float y, int face, float ang, float escala) {
    al_draw_scaled_rotated_bitmap(img_dado[face], 48, 48, x + 48 * escala, y + 48 * escala, escala, escala, ang, 0);
}

/* desenha o(s) dado(s) do painel; face 0 = "?" (ainda não rolou) */
static void desenha_dados_painel(float px, float y0, int girando, int f1, int f2) {
    float s1 = 0, s2 = 0, a1 = 0, a2 = 0;
    if (girando) {
        s1 = fabsf(sinf(rolar_t * 9)) * 22;  s2 = fabsf(sinf(rolar_t * 9 + 1.3f)) * 22;
        a1 = sinf(rolar_t * 30) * 0.35f;     a2 = sinf(rolar_t * 27 + 1.0f) * 0.35f;
    }
    if (n_dados == 1) {
        desenha_dado(px + 40, y0 - s1, f1, a1, 1.0f);
    }
    else {
        desenha_dado(px + 12, y0 + 12 - s1, f1, a1, 0.69f);
        desenha_dado(px + 86, y0 + 12 - s2, f2, a2, 0.69f);
        txt(fonte(24), COR(70, 40, 20, 1), px + 83, y0 + 24, ALLEGRO_ALIGN_CENTER, "+");
    }
}

static void desenha_carta(const Carta* c, float x, float y, float a, int destaque) {
    /* Rótulos curtos exclusivos das cartas: evitam títulos minúsculos ou quebrados. */
    static const char* assunto_carta[N_M] = {
        "Soma", "Produto", "Potência", "Logaritmo", "Expressão",
        "Raiz", "Divisão", "Porcentagem", "Negativos", "Fração",
        "Equação", "Decimais", "Sistema", "Probabilidade", "Função Quadrática"
    };
    /* Hierarquia tipográfica: título, assunto, conta e efeito com áreas separadas. */
    static const int tam_titulo[] = { 16, 15, 14, 13, 12, 11, 10, 9 };
    static const int tam_assunto[] = { 14, 13, 12, 11, 10, 9 };
    static const int tam_conta[] = { 19, 17, 15, 13, 11, 9, 7, 5 };
    static const int tam_efeito[] = { 15, 13, 11, 9, 7, 5 };
    char e[96];
    ALLEGRO_FONT* f;
    al_draw_tinted_bitmap(img_carta[c->efeito], COR(255, 255, 255, a), x, y, 0);

    /* Área de texto limitada ao interior da moldura da carta. */
    al_set_clipping_rectangle((int)x + 9, (int)y + 5, 162, 240);

    f = fonte_ajustada(NOME_EF[c->efeito], 154, tam_titulo, 8);
    txt(f, COR(255, 240, 205, a), x + 90, y + 5, ALLEGRO_ALIGN_CENTER, NOME_EF[c->efeito]);

    f = fonte_ajustada(NOME_TIPO[c->tipo], 154, tam_assunto, 6);
    txt(f, COR(246, 206, 112, a), x + 90, y + 27, ALLEGRO_ALIGN_CENTER, NOME_TIPO[c->tipo]);

    monta_expr(c, -1, e, sizeof e);
    f = fonte_ajustada(e, 154, tam_conta, 8);
    txt(f, COR(70, 40, 20, a), x + 90,
        y + 142 + (62 - al_get_font_line_height(f)) / 2.0f,
        ALLEGRO_ALIGN_CENTER, e);

    f = fonte_ajustada(DESC_EF[c->efeito], 154, tam_efeito, 6);
    txt(f, COR(255, 240, 205, a), x + 90, y + 216, ALLEGRO_ALIGN_CENTER, DESC_EF[c->efeito]);

    al_set_clipping_rectangle(0, 0, LARG, ALT);

    if (destaque)
        al_draw_rounded_rectangle(x + 1, y + 1, x + 179, y + 249, 12, 12, COR(255, 214, 90, a), 4);
}

static void desenha_mao(void) {
    int i;
    if (fase >= FASE_VIT_BATALHA) return;
    for (i = 0; i < MAX_MAO; i++) {
        Carta* c = &mao[i];
        float x = MAO_X0 + i * MAO_PASSO, y = MAO_Y, a, dy = 0, p, pe;
        int dest = 0;
        if (c->usada && !(i == sel && fase == FASE_RESULTADO)) continue;
        p = (deal_t - i * 0.09f) / 0.30f;                    /* animação: cartas entram deslizando */
        if (p <= 0) continue;
        if (p > 1) p = 1;
        pe = 1 - (1 - p) * (1 - p) * (1 - p);
        x = (LARG + 30) + (x - (LARG + 30)) * pe;
        a = pe;
        if (c->usada) {                                       /* carta usada some subindo */
            a = 1 - fase_t / 0.7f;
            if (a <= 0) continue;
            dy = -fase_t * 70; dest = 1;
        }
        else if (fase == FASE_INIMIGO) {                    /* cartas que sobraram desaparecem */
            a = 1 - fase_t / 0.5f;
            if (a <= 0) continue;
            dy = fase_t * 90;
        }
        else if (fase == FASE_ESCOLHER) {
            if (i == hover) { dy = -26; dest = 1; }
        }
        else if (i == sel) {
            dy = -26; dest = 1;
        }
        else {
            a *= 0.45f;
        }
        if (tut_ativo && tut_passo <= 1 && i == 0 && fase == FASE_ESCOLHER)       /* tutorial: destaca a carta vermelha */
            al_draw_rounded_rectangle(x - 4, y + dy - 4, x + 184, y + dy + 254, 14, 14,
                COR(255, 230, 120, 0.45f + 0.55f * (0.5f + 0.5f * sinf(anim_t * 6))), 5);
        desenha_carta(c, x, y + dy, a, dest);
    }
}

/* efeitos rápidos: corte no inimigo, anel do escudo, brilhos da poção, corte do inimigo no herói */
static void desenha_efeito(void) {
    float p = 1.0f - efeito_t / 0.5f, a = 1.0f - p, cx, cy, L;
    int i;
    if (efeito_tipo == 1) {
        cx = ENEMY_CX; cy = 200; L = 150 * (p < 0.4f ? p / 0.4f : 1.0f);
        al_draw_line(cx - L, cy - L, cx + L, cy + L, COR(255, 250, 220, a), 10 * a + 2);
        al_draw_line(cx + L * 0.8f, cy - L, cx - L * 0.8f, cy + L, COR(255, 210, 120, a), 7 * a + 2);
    }
    else if (efeito_tipo == 2) {
        al_draw_circle(HERO_CX, 210, 60 + p * 90, COR(140, 200, 255, a), 8 * a + 2);
        al_draw_circle(HERO_CX, 210, 40 + p * 60, COR(220, 240, 255, a), 4 * a + 1);
    }
    else if (efeito_tipo == 3) {
        for (i = 0; i < 8; i++)
            al_draw_filled_circle(HERO_CX - 70 + i * 20 + sinf(i * 2.1f) * 14, 330 - p * 200 - (i % 3) * 22,
                6 * a + 1, COR(130, 255, 160, a));
    }
    else if (efeito_tipo == 4) {
        cx = HERO_CX; cy = 200; L = 130 * (p < 0.4f ? p / 0.4f : 1.0f);
        al_draw_line(cx + L, cy - L, cx - L, cy + L, COR(255, 90, 70, a), 10 * a + 2);
    }
}

/* ataques à distância dos chefes: sopro de fogo do Dragão e orbe mágico do Mago */
static void desenha_projetil(float ox, float oy) {
    float u = (fase_t - 0.4f) / 0.7f, q, x, y, x0, y0;
    int i;
    if (fase != FASE_INIMIGO || u <= 0 || u >= 1.3f) return;
    if (idx_inim == 6) {                                   /* sopro de fogo do Dragão */
        for (i = 0; i < 20; i++) {
            q = u - i * 0.03f;
            if (q <= 0 || q >= 1) continue;
            x = BOCA_DRAGAO_X + ox - (BOCA_DRAGAO_X - 270) * q;
            y = BOCA_DRAGAO_Y + oy + (215 - BOCA_DRAGAO_Y) * q + sinf(i * 1.7f + anim_t * 12) * 10 * q;
            al_draw_filled_circle(x, y, 8 + 24 * q, COR(255, 120 + (int)(80 * (1 - q)), 30, 0.85f * (1 - q)));
            al_draw_filled_circle(x, y, 4 + 12 * q, COR(255, 230, 120, 0.7f * (1 - q)));
        }
    }
    else if (idx_inim == 5 && u < 1.0f) {   /* orbes mágicos do Mago Sombrio */
        x0 = MAO_MAGO_X;
        y0 = MAO_MAGO_Y;
        for (i = 5; i >= 0; i--) {
            q = u - i * 0.04f;
            if (q <= 0) continue;
            al_draw_filled_circle(x0 + ox - (x0 - 270) * q, y0 + oy + (215 - y0) * q, 11.0f - i,
                COR(190, 90, 255, 0.55f - i * 0.08f));
        }
        x = x0 + ox - (x0 - 270) * u;
        y = y0 + oy + (215 - y0) * u;
        al_draw_filled_circle(x, y, 20, COR(210, 120, 255, 0.9f));
        al_draw_filled_circle(x, y, 10, COR(255, 255, 255, 0.9f));
    }
}

/* texto centralizado que quebra em várias linhas (por palavras) */
static void txt_par(ALLEGRO_FONT* f, ALLEGRO_COLOR c, float cx, float y, int maxw, int altlinha, const char* s) {
    char linha[256], tent[400];
    const char* p = s;
    int n;
    linha[0] = '\0';
    while (*p) {
        const char* fim = p;
        while (*fim && *fim != ' ') fim++;
        n = (int)(fim - p);
        if (n > 80) n = 80;
        if (linha[0]) snprintf(tent, sizeof tent, "%s %.*s", linha, n, p);
        else          snprintf(tent, sizeof tent, "%.*s", n, p);
        if (linha[0] && al_get_text_width(f, tent) > maxw) {
            al_draw_text(f, c, cx, y, ALLEGRO_ALIGN_CENTER, linha);
            y += altlinha;
            snprintf(linha, sizeof linha, "%.*s", n, p);
        }
        else {
            snprintf(linha, sizeof linha, "%.250s", tent);
        }
        p = fim;
        while (*p == ' ') p++;
    }
    if (linha[0]) al_draw_text(f, c, cx, y, ALLEGRO_ALIGN_CENTER, linha);
}

/* balão do tutorial (aparece só na fase certa de cada passo) */
static void desenha_tutorial(void) {
    /* Caixa e conteúdo centralizados na tela, com largura suficiente para não quebrar de forma apertada. */
    const float w = 650, h = 146, x = (LARG - w) / 2.0f, y = 22;
    const float cx = LARG / 2.0f;
    float pulso = 0.5f + 0.5f * sinf(anim_t * 5);
    if (!tut_ativo || fase != TUT_FASE[tut_passo]) return;
    al_draw_filled_rounded_rectangle(x, y, x + w, y + h, 14, 14, COR(250, 238, 200, 0.98f));
    al_draw_rounded_rectangle(x, y, x + w, y + h, 14, 14, COR(214, 170, 70, 1), 3);
    al_draw_rounded_rectangle(x + 5, y + 5, x + w - 5, y + h - 5, 10, 10, COR(120, 80, 40, 1), 1);
    txt_par(fonte(17), COR(60, 36, 20, 1), cx, y + 20, 600, 23,
        (relampago && tut_passo == 3) ? TUT_TXT_DIF : TUT_TXT[tut_passo]);
    if (tut_passo == 0)
        txt_sombra(fonte(15), COR(255, 236, 170, 0.6f + 0.4f * pulso), cx, y + h + 5, ALLEGRO_ALIGN_CENTER,
            "ESPAÇO ou clique para continuar");
}

/* desenha um personagem com animação "procedural": pivô nos pés, pode inclinar (girar) e respirar (esticar) */
static void desenha_anim(ALLEGRO_BITMAP* b, float x, float y, ALLEGRO_COLOR tint, float dx, float dy, float ang, float sx, float sy) {
    float w = (float)al_get_bitmap_width(b), h = (float)al_get_bitmap_height(b);
    al_draw_tinted_scaled_rotated_bitmap(b, tint, w / 2, h - 10, x + w / 2 + dx, y + h - 10 + dy, sx, sy, ang, 0);
}

static void desenha_personagens(void) {
    float ox, oy, ang, sx, sy, ea = 1.0f, ha = 1.0f, k, ent, andar, passo;
    ALLEGRO_COLOR tint;
    ALLEGRO_BITMAP* im = img_inim[idx_inim];
    int ataca_longe = (idx_inim == 5 || idx_inim == 6);

    al_draw_filled_ellipse(HERO_CX, 372, 105, 14, COR(0, 0, 0, 0.45f));
    al_draw_filled_ellipse(ENEMY_CX, 372, 125, 14, COR(0, 0, 0, 0.45f));
    ent = (entrada_t < 1.5f) ? 1.0f - entrada_t / 1.5f : 0.0f;                     /* 1 -> 0: os dois andam até a posição */
    andar = (entrada_t < 1.5f) ? fabsf(sinf(entrada_t * 9.0f)) : 0.0f;              /* pulinhos dos passos */
    passo = (entrada_t < 1.5f) ? sinf(entrada_t * 9.0f) * 0.05f : 0.0f;             /* balanço do corpo */

    /* herói: anda, respira, avança e se inclina no ataque, treme quando apanha e cai na derrota */
    ox = -340.0f * ent * ent; oy = -12.0f * andar; ang = passo;
    sx = 1.0f - 0.008f * sinf(anim_t * 2.2f); sy = 1.0f + 0.015f * sinf(anim_t * 2.2f);
    if (tremer_heroi > 0) ox += sinf(anim_t * 70) * 10 * (tremer_heroi / 0.45f);
    if (lunge_heroi > 0) { k = sinf((0.5f - lunge_heroi) / 0.5f * PI_F); ox += k * 70; ang += k * 0.22f; }
    tint = (tremer_heroi > 0) ? COR(255, 170, 170, ha) : COR(255, 255, 255, ha);
    if (fase == FASE_DERROTA) {
        ang = fminf(1.2f, fase_t * 2.0f); oy = fminf(20.0f, fase_t * 25.0f);
        ha = 0.5f; tint = COR(255, 255, 255, ha);
    }
    desenha_anim(img_heroi, HERO_CX - al_get_bitmap_width(img_heroi) / 2.0f, 62, tint, ox, oy, ang, sx, sy);

    /* inimigo */
    ox = 400.0f * ent * ent; oy = -12.0f * andar; ang = -passo;
    sx = 1.0f - 0.008f * sinf(anim_t * 1.8f + 1.0f); sy = 1.0f + 0.015f * sinf(anim_t * 1.8f + 1.0f);
    if (idx_inim == 6) oy += sinf(anim_t * 1.8f + 1.0f) * 8.0f;                      /* o dragão paira */
    if (tremer_inim > 0) ox += sinf(anim_t * 70) * 10 * (tremer_inim / 0.45f);
    if (fase == FASE_INIMIGO && fase_t > 0.3f && fase_t < 1.1f) {
        k = sinf((fase_t - 0.3f) / 0.8f * PI_F);
        if (ataca_longe) { ox += k * 22.0f; ang += k * 0.10f; }                      /* chefes à distância recuam um pouco */
        else { ox -= k * 120.0f; ang -= k * 0.25f; }                     /* os outros avançam e se inclinam */
    }
    tint = (tremer_inim > 0) ? COR(255, 170, 170, 1) : COR(255, 255, 255, 1);
    if (vida_inim <= 0) {                                                             /* cai para trás e some */
        ea = (fase == FASE_RESULTADO) ? 1.0f - fase_t / 0.8f : 0.0f;
        if (ea < 0) ea = 0;
        ang += fminf(1.3f, fase_t * 2.5f); oy += fminf(30.0f, fase_t * 40.0f);
        tint = COR(255, 255, 255, ea);
    }
    if (ea > 0) {
        /* (o dragão novo já vem com as asas desenhadas na imagem, então não desenhamos mais a asa separada) */
        desenha_anim(im, ENEMY_CX - al_get_bitmap_width(im) / 2.0f, 62, tint, ox, oy, ang, sx, sy);
    }
    desenha_projetil(ox, oy);
    if (efeito_t > 0) desenha_efeito();
}

static void desenha_hud(void) {
    char s[96], b[160];
    int i, tem = 0;
    snprintf(s, sizeof s, "Batalha %d/%d    Rodada %d    [%s%s]", idx_inim + 1, N_INIMIGOS, rodada, DIF[dif].nome,
        relampago ? " + Tempo" : "");
    txt_sombra(fonte(22), COR(255, 236, 190, 1), 20, 10, 0, s);
    al_draw_filled_rounded_rectangle(LARG - 400, 8, LARG - 6, 34, 8, 8, COR(0, 0, 0, 0.5f));
    txt(fonte(14), COR(235, 215, 175, 0.95f), LARG - 16, 12, ALLEGRO_ALIGN_RIGHT,
        som_on ? "M: som ligado    F11: tela cheia    ESC: menu" : "M: som desligado    F11: tela cheia    ESC: menu");

    snprintf(b, sizeof b, "Bônus: ");                         /* cartas bônus já escolhidas */
    if (perk_dano) { tem = 1; snprintf(b + strlen(b), sizeof b - strlen(b), "dano +%d  ", perk_dano); }
    if (perk_escudo) { tem = 1; snprintf(b + strlen(b), sizeof b - strlen(b), "escudo +%d  ", perk_escudo); }
    if (perk_cura_total) { tem = 1; snprintf(b + strlen(b), sizeof b - strlen(b), "poção total  "); }
    if (perk_armadura) { tem = 1; snprintf(b + strlen(b), sizeof b - strlen(b), "armadura -%d  ", perk_armadura); }
    if (perk_dado) { tem = 1; snprintf(b + strlen(b), sizeof b - strlen(b), "dado mín. %d  ", 1 + perk_dado); }
    if (vida_max > DIF[dif].vida) { tem = 1; snprintf(b + strlen(b), sizeof b - strlen(b), "vida +%d  ", vida_max - DIF[dif].vida); }
    if (tem) {
        al_draw_filled_rounded_rectangle(14, 38, 30 + al_get_text_width(fonte(15), b), 62, 8, 8, COR(0, 0, 0, 0.55f));
        txt(fonte(15), COR(255, 226, 150, 1), 22, 41, 0, b);
    }

    txt_sombra(fonte(24), COR(255, 236, 190, 1), HERO_CX, 376, ALLEGRO_ALIGN_CENTER, heroi_nome);
    barra(HERO_CX - 130, 410, 260, 22, vida_heroi, vida_max, 70, 170, 70);
    if (escudo > 0) {
        al_draw_bitmap(img_ic_escudo, HERO_CX - 130, 438, 0);
        snprintf(s, sizeof s, "Escudo: %d", escudo);
        txt_sombra(fonte(20), COR(160, 205, 255, 1), HERO_CX - 94, 440, 0, s);
    }

    txt_sombra(fonte(24), COR(255, 220, 190, 1), ENEMY_CX, 376, ALLEGRO_ALIGN_CENTER, INIM[idx_inim].nome);
    barra(ENEMY_CX - 130, 410, 260, 22, vida_inim, vida_inim_max, 200, 50, 50);
    if (vida_inim > 0 && fase >= FASE_ESCOLHER && fase <= FASE_INIMIGO) {
        al_draw_bitmap(img_ic_espada, ENEMY_CX - 100, 38, 0);
        if (ataque_forte) {
            snprintf(s, sizeof s, "Ataque forte: %d!", intencao);
            txt_sombra(fonte(26), COR(255, 110, 90, 1), ENEMY_CX - 60, 38, 0, s);
        }
        else {
            snprintf(s, sizeof s, "Ataque: %d", intencao);
            txt_sombra(fonte(22), COR(255, 205, 165, 1), ENEMY_CX - 60, 40, 0, s);
        }
    }
    if (fase >= FASE_ESCOLHER && fase <= FASE_RESULTADO) {      /* ações restantes */
        al_draw_filled_rounded_rectangle(510, 104, 770, 142, 10, 10, COR(0, 0, 0, 0.55f));
        txt_sombra(fonte(22), COR(255, 236, 190, 1), 530, 108, 0, "Ações:");
        for (i = 0; i < acoes_turno; i++)
            al_draw_bitmap(i < acoes ? img_gema : img_gema_v, 630.0f + i * 36, 110, 0);
    }
}

/* expressão grande do painel; se tiver '\n' (sistema de equações) escreve em duas linhas */
static void desenha_expr_painel(const char* e, float cx, float cy, ALLEGRO_COLOR cor) {
    static const int tf[5] = { 42, 36, 32, 26, 22 };
    static const int tf2[4] = { 32, 28, 24, 22 };
    char a[96];
    const char* nl = strchr(e, '\n');
    ALLEGRO_FONT* f;
    if (!nl) {
        f = fonte_ajustada(e, 330, tf, 5);
        txt(f, cor, cx, cy - al_get_font_line_height(f) / 2.0f, ALLEGRO_ALIGN_CENTER, e);
    }
    else {
        snprintf(a, sizeof a, "%.*s", (int)(nl - e), e);
        f = fonte_ajustada(a, 330, tf2, 4);
        txt(f, cor, cx, cy - 36, ALLEGRO_ALIGN_CENTER, a);
        f = fonte_ajustada(nl + 1, 330, tf2, 4);
        txt(f, cor, cx, cy - 2, ALLEGRO_ALIGN_CENTER, nl + 1);
    }
}

static void desenha_painel(void) {
    const float px = PAINEL_X, py = PAINEL_Y, cx = PAINEL_X + 260;
    const ALLEGRO_COLOR marrom = COR(70, 40, 20, 1), claro = COR(112, 72, 40, 1), verm = COR(130, 30, 30, 1);
    char e[96], s[160];
    const Carta* c = (sel >= 0) ? &mao[sel] : NULL;

    if (fase < FASE_ESCOLHER || fase >= FASE_VIT_BATALHA) return;
    al_draw_bitmap(img_painel, px, py, 0);

    switch (fase) {
    case FASE_ESCOLHER:
        txt(fonte(30), marrom, cx, py + 40, ALLEGRO_ALIGN_CENTER, "Escolha uma carta");
        snprintf(s, sizeof s, "Ações restantes neste turno: %d", acoes);
        txt_fit(marrom, cx, py + 92, 440, 22, s);
        txt_fit(claro, cx, py + 134, 440, 18, "Cada carta tem um X: o dado sorteia o valor dele!");
        txt_fit(claro, cx, py + 164, 440, 18, "Clique numa carta (ou tecle 1 a 5)");
        txt_fit(claro, cx, py + 194, 440, 18, "Terminar o turno: botão ou tecla E");
        break;

    case FASE_ROLAR:
        snprintf(s, sizeof s, "%s %s", NOME_EF[c->efeito], NOME_TIPO[c->tipo]);
        txt(fonte(22), marrom, cx, py + 18, ALLEGRO_ALIGN_CENTER, s);
        monta_expr(c, -1, e, sizeof e);
        desenha_expr_painel(e, px + 330, py + 112, verm);
        desenha_dados_painel(px, py + 64, rolando, rolando ? dado_vis : 0, rolando ? dado_vis2 : 0);
        if (rolando) txt_fit(marrom, cx, py + 176, 440, 22, n_dados == 2 ? "Rolando os dados..." : "Rolando o dado...");
        else txt_fit(marrom, cx, py + 176, 440, 22, n_dados == 2 ? "Clique nos dados ou aperte ESPAÇO!" : "Clique no dado ou aperte ESPAÇO!");
        if (!rolando) txt_fit(claro, cx, py + 210, 440, 16, "O número sorteado entra no lugar do X   (ESC cancela)");
        break;

    case FASE_RESPONDER:
        snprintf(s, sizeof s, "%s %s", NOME_EF[c->efeito], NOME_TIPO[c->tipo]);
        txt(fonte(22), marrom, cx, py + 18, ALLEGRO_ALIGN_CENTER, s);
        if (relampago) {                                       /* barra de tempo do Difícil (parada durante o tutorial) */
            float fr = tempo_resp / (float)TEMPO_REL[dif];
            if (fr < 0) fr = 0;
            al_draw_filled_rounded_rectangle(px + 30, py + 46, px + 490, py + 54, 4, 4, COR(120, 90, 60, 0.45f));
            if (fr > 0.02f)
                al_draw_filled_rounded_rectangle(px + 30, py + 46, px + 30 + 460 * fr, py + 54, 4, 4,
                    fr > 0.5f ? COR(60, 170, 70, 1) : (fr > 0.25f ? COR(220, 180, 50, 1) : COR(200, 60, 50, 1)));
            snprintf(s, sizeof s, "%d s", (int)ceilf(tempo_resp));
            txt(fonte(20), fr > 0.25f ? marrom : verm, px + 492, py + 16, ALLEGRO_ALIGN_RIGHT, s);
        }
        desenha_dados_painel(px, py + 56, 0, dado1, dado2);
        if (n_dados == 2) {
            if (c->tipo == M_EQ || c->tipo == M_SIS) snprintf(s, sizeof s, "dados: %d + %d = %d", dado1, dado2, dado_valor);
            else                                     snprintf(s, sizeof s, "X = %d + %d = %d", dado1, dado2, dado_valor);
            txt(fonte(15), marrom, px + 84, py + 140, ALLEGRO_ALIGN_CENTER, s);
        }
        monta_expr(c, dado_valor, e, sizeof e);
        desenha_expr_painel(e, px + 330, py + (strchr(e, '\n') ? 90 : 96), verm);
        if (c->tipo == M_EQ || c->tipo == M_SIS) txt(fonte(26), marrom, px + 172, py + 136, ALLEGRO_ALIGN_CENTER, c->tipo == M_EQ ? "n =" : "m =");
        else                                     txt(fonte(36), marrom, px + 168, py + 130, ALLEGRO_ALIGN_CENTER, "=");
        al_draw_filled_rounded_rectangle(px + 196, py + 128, px + 366, py + 182, 10, 10, COR(255, 250, 235, 1));
        al_draw_rounded_rectangle(px + 196, py + 128, px + 366, py + 182, 10, 10, COR(120, 80, 40, 1), 3);
        snprintf(s, sizeof s, "%s%s", resp, (((int)(anim_t * 2.5f)) % 2 == 0) ? "_" : " ");
        txt(fonte(36), COR(40, 24, 12, 1), px + 281, py + 134, ALLEGRO_ALIGN_CENTER, s);
        botao(OK_X, OK_Y, OK_W, OK_H, "OK");
        txt_fit(marrom, cx, py + 190, 440, 18, "Digite o resultado e aperte ENTER");
        monta_dica(c, s, sizeof s);
        txt_fit(claro, cx, py + 215, 440, 16, s);
        break;

    case FASE_RESULTADO:
        txt_sombra(fonte(40), acertou ? COR(30, 130, 56, 1) : COR(180, 34, 34, 1), cx, py + 14, ALLEGRO_ALIGN_CENTER,
            acertou ? "CORRETO!" : (tempo_acabou ? "TEMPO ESGOTADO!" : "ERROU!"));
        txt_fit(marrom, cx, py + 72, 460, 26, res1);
        if (res2[0]) txt_fit(marrom, cx, py + 104, 460, 26, res2);
        if (!acertou) {
            if (tempo_acabou) snprintf(s, sizeof s, "O tempo acabou! O certo era %d", certo);
            else              snprintf(s, sizeof s, "Você digitou %s, mas o certo era %d", resp, certo);
            txt_fit(verm, cx, py + 142, 460, 20, s);
        }
        txt_fit(acertou ? COR(30, 110, 50, 1) : claro, cx, py + 172, 460, 22, msg_efeito);
        txt_fit(claro, cx, py + 212, 440, 16, "ESPAÇO ou clique para continuar");
        break;

    case FASE_INIMIGO:
        snprintf(s, sizeof s, "%s ataca!", INIM[idx_inim].nome);
        txt_fit(verm, cx, py + 56, 460, 34, s);
        if (!ataque_feito)        snprintf(s, sizeof s, "Ataque %d  contra  Escudo %d", intencao, escudo_turno);
        else if (ultimo_dano > 0) snprintf(s, sizeof s, "Você sofreu %d de dano!", ultimo_dano);
        else                      snprintf(s, sizeof s, "Ataque totalmente bloqueado!");
        txt_fit(marrom, cx, py + 130, 460, 26, s);
        break;
    default:
        break;
    }
}

/* tela de escolha da carta bônus */
static void desenha_bonus(void) {
    static const int tams[4] = { 20, 17, 15, 13 };
    int i;
    al_draw_filled_rectangle(0, 0, LARG, ALT, COR(0, 0, 0, 0.7f));
    al_draw_bitmap(img_faixa_v, 250, 40, 0);
    txt_sombra(fonte(54), COR(255, 236, 170, 1), 640, 68, ALLEGRO_ALIGN_CENTER, "ESCOLHA UM BÔNUS");
    for (i = 0; i < 3; i++) {
        int p = bonus_opcao[i];
        float x = BONUS_X0 + i * BONUS_PASSO, y = BONUS_Y - (i == bonus_hover ? 26 : 0);
        char s[32];
        al_draw_bitmap(img_carta[PERK_EF[p]], x, y, 0);
        txt(fonte(17), COR(255, 240, 205, 1), x + 90, y + 11, ALLEGRO_ALIGN_CENTER, "BÔNUS");
        txt_fit(COR(246, 206, 112, 1), x + 90, y + 31, 146, 13, PERK_NOME[p]);
        txt(fonte_ajustada(PERK_L1[p], 142, tams, 4), COR(70, 40, 20, 1), x + 90, y + 146, ALLEGRO_ALIGN_CENTER, PERK_L1[p]);
        txt(fonte_ajustada(PERK_L2[p], 142, tams, 4), COR(70, 40, 20, 1), x + 90, y + 174, ALLEGRO_ALIGN_CENTER, PERK_L2[p]);
        txt(fonte(13), COR(255, 240, 205, 1), x + 90, y + 215, ALLEGRO_ALIGN_CENTER, "ESCOLHER");
        if (i == bonus_hover) al_draw_rounded_rectangle(x + 1, y + 1, x + 179, y + 249, 12, 12, COR(255, 214, 90, 1), 4);
        snprintf(s, sizeof s, "tecla %d", i + 1);
        txt_sombra(fonte(18), COR(240, 225, 190, 1), x + 90, BONUS_Y + 262, ALLEGRO_ALIGN_CENTER, s);
    }
    txt_sombra(fonte(22), COR(255, 236, 190, 1), 640, 580, ALLEGRO_ALIGN_CENTER,
        "O bônus vale até o fim da partida. Clique numa carta!");
}

/* tela de desempenho: acertos por tipo de conta, pontos e recorde */
static void desenha_stats(void) {
    static const char* curto[N_M] = { "Soma", "Produto", "Potência", "Logaritmo", "Expressão", "Raiz", "Divisão",
                                      "Porcentagem", "Negativos", "Fração", "Equação", "Decimais", "Sistema", "Probabilid." };
    const ALLEGRO_COLOR marrom = COR(70, 40, 20, 1), verm = COR(130, 30, 30, 1);
    char s[160];
    int i, tent = 0, acer = 0, pior = -1, nc = 0;
    float pior_p = 2.0f;
    al_draw_bitmap(img_titulo, 0, 0, 0);
    al_draw_filled_rectangle(0, 0, LARG, ALT, COR(0, 0, 0, 0.45f));
    al_draw_bitmap(img_painel_g, 120, 60, 0);
    txt(fonte(38), verm, 640, 72, ALLEGRO_ALIGN_CENTER, "Seu desempenho");
    for (i = 0; i < N_M; i++) {
        float x0 = (i < 7) ? 160.0f : 650.0f, y = 128 + (i % 7) * 34, p = stat_tent[i] ? (float)stat_acer[i] / (float)stat_tent[i] : 0.0f;
        tent += stat_tent[i]; acer += stat_acer[i];
        txt(fonte(18), marrom, x0, y + 2, 0, curto[i]);
        al_draw_filled_rounded_rectangle(x0 + 140, y + 3, x0 + 330, y + 25, 8, 8, COR(120, 90, 60, 0.45f));
        if (stat_tent[i] > 0) {
            if (p > 0.03f) {
                if (p >= 0.8f) al_draw_filled_rounded_rectangle(x0 + 140, y + 3, x0 + 140 + 190 * p, y + 25, 8, 8, COR(60, 170, 70, 1));
                else if (p >= 0.5f) al_draw_filled_rounded_rectangle(x0 + 140, y + 3, x0 + 140 + 190 * p, y + 25, 8, 8, COR(220, 180, 50, 1));
                else al_draw_filled_rounded_rectangle(x0 + 140, y + 3, x0 + 140 + 190 * p, y + 25, 8, 8, COR(200, 60, 50, 1));
            }
            snprintf(s, sizeof s, "%d/%d (%d%%)", stat_acer[i], stat_tent[i], (int)(p * 100 + 0.5f));
            if (stat_tent[i] >= 2 && p < pior_p) { pior_p = p; pior = i; }
        }
        else {
            snprintf(s, sizeof s, "-");
        }
        txt(fonte(15), marrom, x0 + 338, y + 5, 0, s);
    }
    snprintf(s, sizeof s, "Acertos: %d de %d (%d%%)     Batalhas vencidas: %d de %d",
        acer, tent, tent ? acer * 100 / tent : 0, batalhas_vencidas, N_INIMIGOS);
    txt_fit(marrom, 640, 376, 900, 24, s);
    snprintf(s, sizeof s, "Pontos: %ld%s     Recorde: %ld%s", pontos, relampago ? " (Difícil x1,5)" : "", recorde,
        novo_recorde ? "   NOVO RECORDE!" : "");
    txt_fit(novo_recorde ? COR(30, 130, 56, 1) : marrom, 640, 412, 900, 24, s);
    if (rk_ultima >= 0) {
        snprintf(s, sizeof s, "Você entrou no ranking: %dº lugar!", rk_ultima + 1);
        txt_fit(COR(30, 130, 56, 1), 640, 448, 900, 24, s);
    }
    if (pior >= 0 && pior_p < 0.8f) snprintf(s, sizeof s, "Treine mais: %s (%d%% de acertos)", curto[pior], (int)(pior_p * 100 + 0.5f));
    else if (pior >= 0)             snprintf(s, sizeof s, "Parabéns! Você domina todas as contas que apareceram!");
    else                            snprintf(s, sizeof s, "Jogue mais um pouco para descobrir o que treinar!");
    txt_fit(verm, 640, 484, 900, 24, s);
    for (i = 0; i < N_CONQ; i++) if ((conquistas >> i) & 1) nc++;
    snprintf(s, sizeof s, "Conquistas: %d de %d  (veja todas no menu, tecla P)", nc, N_CONQ);
    txt_fit(marrom, 640, 526, 900, 20, s);
    txt_fit(COR(112, 72, 40, 1), 640, 596, 700, 18, "ESPAÇO ou clique: jogar de novo     ESC: menu");
}

/* pede o nome para o ranking */
static void desenha_nome(void) {
    char s[96];
    al_draw_bitmap(img_titulo, 0, 0, 0);
    al_draw_filled_rectangle(0, 0, LARG, ALT, COR(0, 0, 0, 0.55f));
    al_draw_bitmap(img_painel, 380, 190, 0);
    txt(fonte(32), COR(110, 30, 30, 1), 640, 206, ALLEGRO_ALIGN_CENTER, "NOVO NO RANKING!");
    snprintf(s, sizeof s, "Você fez %ld pontos (posição %d)", pontos, ranking_posicao(pontos) + 1);
    txt_fit(COR(70, 40, 20, 1), 640, 252, 440, 22, s);
    txt_fit(COR(112, 72, 40, 1), 640, 286, 440, 18, "Digite seu nome (até 10 letras) e aperte ENTER");
    al_draw_filled_rounded_rectangle(480, 318, 800, 370, 10, 10, COR(255, 250, 235, 1));
    al_draw_rounded_rectangle(480, 318, 800, 370, 10, 10, COR(120, 80, 40, 1), 3);
    snprintf(s, sizeof s, "%s%s", nome_buf, (((int)(anim_t * 2.5f)) % 2 == 0) ? "_" : " ");
    txt(fonte(30), COR(40, 24, 12, 1), 640, 324, ALLEGRO_ALIGN_CENTER, s);
    botao(560, 386, 160, 42, "OK");
}

/* pede o nome do herói */
static void desenha_nome_heroi(void) {
    char s[96];
    al_draw_bitmap(img_titulo, 0, 0, 0);
    al_draw_filled_rectangle(0, 0, LARG, ALT, COR(0, 0, 0, 0.55f));
    al_draw_bitmap(img_painel, 380, 190, 0);
    txt(fonte(30), COR(110, 30, 30, 1), 640, 208, ALLEGRO_ALIGN_CENTER, "NOME DO SEU HERÓI");
    txt_fit(COR(70, 40, 20, 1), 640, 256, 440, 20, "Como o cavaleiro vai se chamar?");
    txt_fit(COR(112, 72, 40, 1), 640, 288, 440, 17, "Digite o nome (até 12 letras) e aperte ENTER");
    al_draw_filled_rounded_rectangle(480, 318, 800, 370, 10, 10, COR(255, 250, 235, 1));
    al_draw_rounded_rectangle(480, 318, 800, 370, 10, 10, COR(120, 80, 40, 1), 3);
    snprintf(s, sizeof s, "%s%s", hbuf, (((int)(anim_t * 2.5f)) % 2 == 0) ? "_" : " ");
    txt(fonte(30), COR(40, 24, 12, 1), 640, 324, ALLEGRO_ALIGN_CENTER, s);
    botao(560, 386, 160, 42, "Começar");
    txt_fit(COR(112, 72, 40, 1), 640, 436, 440, 15, "Sem nome: Sir Pitágoras     ESC: voltar");
}

/* ranking dos 5 melhores e lista de conquistas */
static void desenha_ranking(void) {
    const ALLEGRO_COLOR marrom = COR(70, 40, 20, 1), verm = COR(130, 30, 30, 1), claro = COR(112, 72, 40, 1);
    char s[96];
    int i, nc = 0;
    al_draw_bitmap(img_titulo, 0, 0, 0);
    al_draw_filled_rectangle(0, 0, LARG, ALT, COR(0, 0, 0, 0.45f));
    al_draw_bitmap(img_painel_g, 120, 60, 0);
    txt(fonte(38), verm, 640, 68, ALLEGRO_ALIGN_CENTER, "Ranking e Conquistas");
    txt(fonte(15), claro, 1138, 80, ALLEGRO_ALIGN_RIGHT, "ESC ou clique: voltar");
    txt(fonte(22), marrom, 170, 118, 0, "Melhores pontuações");
    for (i = 0; i < 5; i++) {
        float y = 150 + i * 30;
        snprintf(s, sizeof s, "%d.", i + 1);
        txt(fonte(20), marrom, 170, y, 0, s);
        if (i < rk_n) {
            txt(fonte(20), marrom, 205, y, 0, rk_nome[i]);
            snprintf(s, sizeof s, "%ld", rk_pts[i]);
            txt(fonte(20), verm, 520, y, ALLEGRO_ALIGN_RIGHT, s);
            snprintf(s, sizeof s, "%s%s", DIF[rk_dif[i]].nome, rk_rel[i] ? " + Tempo" : "");
            txt(fonte(15), claro, 540, y + 4, 0, s);
        }
        else {
            txt(fonte(20), COR(70, 40, 20, 0.4f), 205, y, 0, "---");
        }
    }
    for (i = 0; i < N_CONQ; i++) if ((conquistas >> i) & 1) nc++;
    snprintf(s, sizeof s, "Conquistas: %d de %d", nc, N_CONQ);
    txt(fonte(22), marrom, 170, 312, 0, s);
    for (i = 0; i < N_CONQ; i++) {
        float x = 160 + (i % 2) * 490, y = 348 + (i / 2) * 46;
        int ok = (conquistas >> i) & 1;
        al_draw_filled_circle(x + 10, y + 14, 9, ok ? COR(214, 170, 70, 1) : COR(150, 130, 100, 0.5f));
        al_draw_circle(x + 10, y + 14, 9, COR(70, 40, 20, 1), 2);
        if (ok) {
            al_draw_line(x + 5, y + 14, x + 9, y + 18, COR(70, 40, 20, 1), 2.5f);
            al_draw_line(x + 9, y + 18, x + 15, y + 9, COR(70, 40, 20, 1), 2.5f);
        }
        txt(fonte(18), ok ? marrom : COR(70, 40, 20, 0.6f), x + 28, y, 0, CONQ_NOME[i]);
        txt(fonte(14), ok ? claro : COR(112, 72, 40, 0.6f), x + 28, y + 22, 0, CONQ_DESC[i]);
    }
}

/* aviso de conquista desbloqueada (aparece por cima de qualquer tela) */
static void desenha_popup(void) {
    float a, y;
    if (popup_n <= 0) return;
    a = popup_t < 0.3f ? popup_t / 0.3f : (popup_t > 3.2f ? (3.5f - popup_t) / 0.3f : 1.0f);
    if (a < 0) a = 0;
    y = 60 - (1 - a) * 24;
    al_draw_filled_rounded_rectangle(420, y, 860, y + 56, 12, 12, COR(40, 24, 12, 0.95f * a));
    al_draw_rounded_rectangle(420, y, 860, y + 56, 12, 12, COR(214, 170, 70, a), 3);
    txt(fonte(14), COR(255, 226, 150, a), 640, y + 5, ALLEGRO_ALIGN_CENTER, "CONQUISTA DESBLOQUEADA!");
    txt(fonte(22), COR(255, 244, 210, a), 640, y + 24, ALLEGRO_ALIGN_CENTER, CONQ_NOME[popup_fila[0]]);
}

static void desenha_fim(void) {
    char s[160];
    const ALLEGRO_COLOR marrom = COR(70, 40, 20, 1), claro = COR(112, 72, 40, 1), verm = COR(130, 30, 30, 1);
    al_draw_filled_rectangle(0, 0, LARG, ALT, COR(0, 0, 0, 0.62f));
    al_draw_bitmap(fase == FASE_DERROTA ? img_faixa_d : img_faixa_v, 250, 90, 0);
    txt_sombra(fonte(64), COR(255, 236, 170, 1), 640, 126, ALLEGRO_ALIGN_CENTER,
        fase == FASE_DERROTA ? "DERROTA" : (fase == FASE_VIT_FINAL ? "VITÓRIA FINAL!" : "VITÓRIA!"));
    al_draw_bitmap(img_painel, PAINEL_X, 290, 0);
    if (fase == FASE_VIT_BATALHA) {
        snprintf(s, sizeof s, "Você derrotou %s!", INIM[idx_inim].nome);
        txt_fit(marrom, 640, 322, 460, 28, s);
        txt_fit(marrom, 640, 364, 460, 20, "Descanso na taverna: sua vida foi restaurada.");
        snprintf(s, sizeof s, "Próximo inimigo: %s", INIM[idx_inim + 1].nome);
        txt_fit(verm, 640, 398, 460, 22, s);
        if (idx_inim + 1 == 4) txt_fit(verm, 640, 434, 460, 17, "Do Cavaleiro em diante você rola 2 dados: vale a soma!");
        txt_fit(claro, 640, 486, 440, 18, "ESPAÇO ou clique: escolher seu bônus");
    }
    else if (fase == FASE_VIT_FINAL) {
        txt_fit(marrom, 640, 330, 460, 28, "Você derrotou todos os inimigos!");
        { char nm[96]; snprintf(nm, sizeof nm, "%s é o Mestre dos Números!", heroi_nome); txt_fit(verm, 640, 384, 460, 24, nm); }
        txt_fit(claro, 640, 484, 440, 18, "ESPAÇO ou clique para ver seu desempenho");
    }
    else {
        { char nm[96]; snprintf(nm, sizeof nm, "%s caiu em batalha...", heroi_nome); txt_fit(marrom, 640, 330, 460, 28, nm); }
        txt_fit(marrom, 640, 384, 460, 20, "Treine mais as contas e tente de novo!");
        txt_fit(claro, 640, 484, 440, 18, "ESPAÇO: ver seu desempenho     ESC: menu");
    }
}

static void desenha_batalha(void) {
    int i;
    char s[32];
    /* Um cenário diferente para cada uma das 7 batalhas */
    al_draw_bitmap(idx_inim >= 0 && img_cen[idx_inim] ? img_cen[idx_inim] : img_arena, 0, 0, 0);
    desenha_personagens();
    desenha_hud();
    desenha_painel();
    desenha_mao();
    if (fase == FASE_ESCOLHER) {
        botao(FIM_X, FIM_Y, FIM_W, FIM_H, "Fim do turno");
        txt(fonte(14), COR(235, 215, 175, 0.9f), FIM_X + FIM_W / 2, FIM_Y + FIM_H + 6, ALLEGRO_ALIGN_CENTER, "(tecla E)");
    }
    for (i = 0; i < MAX_FLUT; i++)
        if (flut[i].ativo) {
            float a = 1 - (flut[i].t / 1.5f) * (flut[i].t / 1.5f);
            snprintf(s, sizeof s, "%s", flut[i].s);
            txt_sombra(fonte(40), COR(flut[i].r, flut[i].g, flut[i].b, a), flut[i].x, flut[i].y - flut[i].t * 60,
                ALLEGRO_ALIGN_CENTER, s);
        }
    desenha_tutorial();
    if (fase == FASE_BONUS) desenha_bonus();
    else if (fase >= FASE_VIT_BATALHA) desenha_fim();
}

/* posição dos botões do menu: 0 jogar, 1 nível, 2 relâmpago, 3 volume -, 4 volume (mostrador), 5 volume +,
   6 como jogar, 7 sair, 9 ranking. A opção Continuar foi removida. */
static void rect_menu(int i, float r[4]) {
    static const float base[10][4] = { { 520,340,240,64 },{ 520,410,240,64 },{ 650,410,240,64 },{ 440,480,64,64 },{ 520,480,240,64 },
                                       { 776,480,64,64 },{ 430,550,200,64 },{ 750,550,200,64 },{ 650,340,240,64 },{ 650,550,200,64 } };
    memcpy(r, base[i], sizeof base[i]);
    if (i == 0) r[0] = 520;
}

static void desenha_menu(void) {
    char s[64];
    float r[4];
    int i;
    al_draw_bitmap(img_titulo, 0, 0, 0);
    {
        float lw = al_get_bitmap_width(img_logo) * 0.56f, lh = al_get_bitmap_height(img_logo) * 0.56f;
        al_draw_scaled_bitmap(img_logo, 0, 0, (float)al_get_bitmap_width(img_logo), (float)al_get_bitmap_height(img_logo),
            (LARG - lw) / 2.0f, 2, lw, lh, 0);
    }
    for (i = 0; i < 10; i++) {
        if (i == 2 || i == 4 || i == 7 || i == 8) continue;
        rect_menu(i, r);
        switch (i) {
        case 0:  snprintf(s, sizeof s, "Jogar"); break;
        case 1:  snprintf(s, sizeof s, "Nível: %s", DIF[dif].nome); break;
        case 2:  snprintf(s, sizeof s, "Relâmpago: %s", relampago ? "Sim" : "Não"); break;
        case 3:  snprintf(s, sizeof s, "-"); break;
        case 5:  snprintf(s, sizeof s, "+"); break;
        case 6:  snprintf(s, sizeof s, "Como jogar"); break;
        case 7:  snprintf(s, sizeof s, "Sair"); break;
        case 9:  snprintf(s, sizeof s, "Ranking"); break;
        default: snprintf(s, sizeof s, "Continuar"); break;
        }
        botao(r[0], r[1], r[2], r[3], s);
    }
    rect_menu(4, r);                                           /* mostrador do volume */
    fatias(img_botao, r[0] + 2, r[1] + 5, r[2], r[3], COR(0, 0, 0, 0.45f));
    fatias(img_botao, r[0], r[1], r[2], r[3], COR(255, 255, 255, 1));
    if (som_on) snprintf(s, sizeof s, "Volume: %d%%", volume * 10);
    else        snprintf(s, sizeof s, "Som desligado");
    txt_sombra(fonte(24), COR(255, 240, 200, 1), r[0] + r[2] / 2, r[1] + r[3] / 2 - 15, ALLEGRO_ALIGN_CENTER, s);
    if (relampago) {
        ALLEGRO_FONT* ft = fonte(16);
        snprintf(s, sizeof s, "Difícil: %d segundos por resposta (inimigos +40%%, pontos x1,5)", TEMPO_REL[dif]);
        placa(640 - al_get_text_width(ft, s) / 2.0f - 18, 619, al_get_text_width(ft, s) + 36, 30);
        txt_sombra(ft, COR(255, 226, 150, 1), 640, 624, ALLEGRO_ALIGN_CENTER, s);
    }
    {
        ALLEGRO_FONT* ft = fonte(15), * fr = fonte(20);
        char s2[64];
        float w, w2 = 0;
        snprintf(s, sizeof s, "Tutorial: %s (tecla T)", (tutorial_feito && (dif != 2 || tutorial_dif_feito)) ? "desligado" : "ligado");
        w = (float)al_get_text_width(ft, s);
        if (recorde > 0) {
            snprintf(s2, sizeof s2, "Recorde: %ld", recorde);
            w2 = (float)al_get_text_width(fr, s2);
        }
        if (w2 > w) w = w2;
        if (recorde > 0) placa(12, 626, w + 36, 62);
        else             placa(12, 654, w + 36, 32);
        txt_sombra(ft, COR(240, 225, 190, 0.95f), 30, recorde > 0 ? 633 : 662, 0, s);
        if (recorde > 0) txt_sombra(fr, COR(255, 226, 150, 1), 30, 654, 0, s2);
    }
    {
        const char* dica = "ENTER jogar   D nível   T tutorial   P ranking   setas volume   H ajuda   M som   F11 tela cheia";
        ALLEGRO_FONT* ft = fonte(15);
        float w = (float)al_get_text_width(ft, dica);
        if (w > 1210) w = 1210;
        placa(640 - w / 2 - 18, 690, w + 36, 28);
        txt_fit(COR(240, 225, 190, 0.95f), 640, 695, 1210, 15, dica);
    }
    if (aviso_menu_t > 0) {
        const char* aviso = "Não é possível jogar no Difícil com o tutorial ligado. Desligue o tutorial para continuar.";
        /* aviso logo abaixo do nome do jogo, no topo do menu */
        placa(210, 270, 860, 58);
        txt_fit(COR(255, 235, 190, 1), 640, 289, 820, 20, aviso);
    }
}

static void desenha_ajuda(void) {
    static const int tams[6] = { 20, 19, 18, 17, 16, 15 };
    static const char* linhas[] = {
        "1. Objetivo: vença os 7 inimigos, do Goblin Aprendiz até o Dragão dos Números.",
        "2. No início de cada rodada chegam 5 cartas. Escolha uma clicando nela ou usando as teclas 1, 2, 3, 4 e 5.",
        "3. Vermelha = GOLPE (dano no inimigo). Azul = ESCUDO (protege do próximo ataque). Verde = POÇÃO (recupera vida).",
        "4. Depois de escolher, role o dado clicando nele ou apertando ESPAÇO. O resultado substitui o X da conta.",
        "5. Do Cavaleiro Negro em diante são 2 dados: some os dois valores para descobrir X. Leia os sinais e a ordem das operações.",
        "6. Digite a resposta e aperte ENTER. Acertou: a carta funciona. Errou: perde a carta e aparece a resolução da conta.",
        "7. Cada carta usada gasta 1 ação. Você tem 2 ações por turno (3 no Fácil). Aperte E para encerrar seu turno antes de acabar.",
        "8. O inimigo mostra o dano que pretende causar. Seu ESCUDO diminui esse dano; a cada 3 rodadas o ataque é 50% mais forte.",
        "9. Entre batalhas, escolha 1 bônus para fortalecer golpe, escudo, cura, vida, armadura ou dado.",
        "10. Difícil: função quadrática, equações, sistemas, potências, logaritmos e frações; 12 segundos, erro causa dano e 30% de chance de o ataque atravessar o escudo.",
        "Dicas: log₂(N) = k significa 2ᵏ = N. √25 = 5. 25% de 40 = 10. 0,5 é metade. |−3| = 3.",
        "Vença as 7 batalhas e derrote o Dragão dos Números para se tornar o Mestre dos Números!"
    };
    int i;
    al_draw_bitmap(img_titulo, 0, 0, 0);
    al_draw_filled_rectangle(0, 0, LARG, ALT, COR(0, 0, 0, 0.45f));
    al_draw_bitmap(img_painel_g, 120, 60, 0);
    txt(fonte(44), COR(110, 30, 30, 1), 640, 84, ALLEGRO_ALIGN_CENTER, "COMO JOGAR");
    for (i = 0; i < 12; i++) {
        ALLEGRO_FONT* f = fonte_ajustada(linhas[i], 900, tams, 6);
        txt(f, i >= 10 ? COR(110, 30, 30, 1) : COR(60, 36, 20, 1), 170, 148 + i * 35.0f + (i >= 10 ? 8 : 0), 0, linhas[i]);
    }
    txt(fonte(17), COR(112, 72, 40, 1), 640, 620, ALLEGRO_ALIGN_CENTER, "ENTER, ESC ou clique para voltar");
}

static void desenha(void) {
    al_set_target_bitmap(buffer);
    al_clear_to_color(al_map_rgb(0, 0, 0));
    if (fase == FASE_MENU) desenha_menu();
    else if (fase == FASE_AJUDA) desenha_ajuda();
    else if (fase == FASE_STATS) desenha_stats();
    else if (fase == FASE_NOME) desenha_nome();
    else if (fase == FASE_NOME_HEROI) desenha_nome_heroi();
    else if (fase == FASE_RANKING) desenha_ranking();
    else desenha_batalha();
    if (flash > 0) al_draw_filled_rectangle(0, 0, LARG, ALT, COR(255, 235, 200, flash * 0.35f));
    desenha_popup();
}

/* copia o buffer 1280x720 para a janela, mantendo a proporção */
static void apresenta(void) {
    int dw = al_get_display_width(tela), dh = al_get_display_height(tela);
    float sx = (float)dw / LARG, sy = (float)dh / ALT;
    esc = sx < sy ? sx : sy;
    off_x = (dw - LARG * esc) / 2;
    off_y = (dh - ALT * esc) / 2;
    al_set_target_backbuffer(tela);
    al_clear_to_color(al_map_rgb(0, 0, 0));
    al_draw_scaled_bitmap(buffer, 0, 0, LARG, ALT, off_x, off_y, LARG * esc, ALT * esc, 0);
    al_flip_display();
    al_set_target_bitmap(buffer);
}

/* ------------------------------------------------------------- entrada */
static void ajusta_mouse(int x, int y) {
    mx = (x - off_x) / esc;
    my = (y - off_y) / esc;
}

static void alterna_tela_cheia(void) {
    int ligada = (al_get_display_flags(tela) & ALLEGRO_FULLSCREEN_WINDOW) != 0;
    al_set_display_flag(tela, ALLEGRO_FULLSCREEN_WINDOW, !ligada);
}

static void vai_menu(void) {
    sel = -1; rolando = 0;
    muda_musica(0);
    muda_fase(FASE_MENU);
}

static void muda_dif(void) {
    /* O Difícil continua visível e selecionável; a partida é bloqueada se o tutorial estiver ligado. */
    dif = (dif + 1) % 3;
    relampago = (dif == 2);
    salva_config();
    tocar(s_clique);
}

static void muda_tutorial(void) {
    tutorial_feito = !tutorial_feito;                   /* liga/desliga o tutorial da próxima partida */
    tutorial_dif_feito = tutorial_feito;
    salva_config();
    tocar(s_clique);
}

static void muda_relampago(void) {
    relampago = (dif == 2);
}

static void muda_volume(int delta) {
    volume += delta;
    if (volume < 0) volume = 0;
    if (volume > 10) volume = 10;
    aplica_volume_musica();
    salva_config();
    tocar(s_clique);
}

static void tecla(int k) {
    if (k == ALLEGRO_KEY_F11) { alterna_tela_cheia(); return; }
    if (k == ALLEGRO_KEY_M && fase != FASE_NOME && fase != FASE_NOME_HEROI) { alterna_som(); return; }
    switch (fase) {
    case FASE_MENU:
        if (k == ALLEGRO_KEY_ENTER || k == ALLEGRO_KEY_SPACE) abre_nome_heroi();
        else if (k == ALLEGRO_KEY_H) muda_fase(FASE_AJUDA);
        else if (k == ALLEGRO_KEY_P) muda_fase(FASE_RANKING);
        else if (k == ALLEGRO_KEY_T) muda_tutorial();
        else if (k == ALLEGRO_KEY_D) muda_dif();
        else if (k == ALLEGRO_KEY_LEFT) muda_volume(-1);
        else if (k == ALLEGRO_KEY_RIGHT) muda_volume(1);
        else if (k == ALLEGRO_KEY_ESCAPE) rodando = 0;
        break;
    case FASE_AJUDA:
        if (k == ALLEGRO_KEY_ENTER || k == ALLEGRO_KEY_SPACE || k == ALLEGRO_KEY_ESCAPE) muda_fase(FASE_MENU);
        break;
    case FASE_ESCOLHER:
        if (tut_ativo && tut_passo == 0 && (k == ALLEGRO_KEY_SPACE || k == ALLEGRO_KEY_ENTER)) { tut_passo = 1; tocar(s_clique); }
        else if (k >= ALLEGRO_KEY_1 && k <= ALLEGRO_KEY_5) escolhe(k - ALLEGRO_KEY_1);
        else if (k == ALLEGRO_KEY_E) termina_turno();
        else if (k == ALLEGRO_KEY_ESCAPE) vai_menu();
        break;
    case FASE_ROLAR:
        if (k == ALLEGRO_KEY_SPACE) rola();
        else if (k == ALLEGRO_KEY_ESCAPE) { if (rolando) vai_menu(); else cancela_carta(); }
        break;
    case FASE_RESPONDER:
        if (k == ALLEGRO_KEY_ENTER || k == ALLEGRO_KEY_PAD_ENTER) confirma();
        else if (k == ALLEGRO_KEY_BACKSPACE && resp_len > 0) resp[--resp_len] = '\0';
        else if (k == ALLEGRO_KEY_ESCAPE) vai_menu();
        break;
    case FASE_RESULTADO:
        if (k == ALLEGRO_KEY_SPACE || k == ALLEGRO_KEY_ENTER) segue_resultado();
        else if (k == ALLEGRO_KEY_ESCAPE) vai_menu();
        break;
    case FASE_VIT_BATALHA:
        if (k == ALLEGRO_KEY_SPACE || k == ALLEGRO_KEY_ENTER) abre_bonus();
        else if (k == ALLEGRO_KEY_ESCAPE) vai_menu();
        break;
    case FASE_BONUS:
        if (k >= ALLEGRO_KEY_1 && k <= ALLEGRO_KEY_3) escolhe_bonus(k - ALLEGRO_KEY_1);
        else if (k == ALLEGRO_KEY_ESCAPE) vai_menu();
        break;
    case FASE_VIT_FINAL:
    case FASE_DERROTA:
        if (k == ALLEGRO_KEY_SPACE || k == ALLEGRO_KEY_ENTER) abre_stats();
        else if (k == ALLEGRO_KEY_ESCAPE) vai_menu();
        break;
    case FASE_STATS:
        if (k == ALLEGRO_KEY_SPACE || k == ALLEGRO_KEY_ENTER) novo_jogo();
        else if (k == ALLEGRO_KEY_ESCAPE) vai_menu();
        break;
    case FASE_NOME:
        if (k == ALLEGRO_KEY_ENTER || k == ALLEGRO_KEY_PAD_ENTER || k == ALLEGRO_KEY_ESCAPE) confirma_nome();
        else if (k == ALLEGRO_KEY_BACKSPACE && nome_len > 0) nome_buf[--nome_len] = '\0';
        break;
    case FASE_NOME_HEROI:
        if (k == ALLEGRO_KEY_ENTER || k == ALLEGRO_KEY_PAD_ENTER) confirma_heroi();
        else if (k == ALLEGRO_KEY_ESCAPE) muda_fase(FASE_MENU);
        else if (k == ALLEGRO_KEY_BACKSPACE && hlen > 0) hbuf[--hlen] = '\0';
        break;
    case FASE_RANKING:
        if (k == ALLEGRO_KEY_ENTER || k == ALLEGRO_KEY_SPACE || k == ALLEGRO_KEY_ESCAPE) muda_fase(FASE_MENU);
        break;
    default:
        break;
    }
}

static void digita(int ch) {
    if (fase == FASE_RESPONDER && ch >= '0' && ch <= '9' && resp_len < 5) {
        resp[resp_len++] = (char)ch;
        resp[resp_len] = '\0';
    }
    else if (fase == FASE_NOME_HEROI && hlen < 12 &&
        ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == ' ' || ch == '-' || ch == '_')) {
        hbuf[hlen++] = (char)ch;
        hbuf[hlen] = '\0';
    }
    else if (fase == FASE_NOME && nome_len < 10 &&
        ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == ' ' || ch == '-' || ch == '_')) {
        nome_buf[nome_len++] = (char)ch;
        nome_buf[nome_len] = '\0';
    }
}

static void clique(void) {
    int i;
    switch (fase) {
    case FASE_MENU:
        for (i = 0; i < 10; i++) {
            float r[4];
            if (i == 2 || i == 4 || i == 7 || i == 8) continue;
            rect_menu(i, r);
            if (!dentro(mx, my, r[0], r[1], r[2], r[3])) continue;
            if (i == 0) { tocar(s_clique); abre_nome_heroi(); }
            else if (i == 1) muda_dif();
            else if (i == 2) muda_relampago();
            else if (i == 3) muda_volume(-1);
            else if (i == 5) muda_volume(1);
            else if (i == 6) { tocar(s_clique); muda_fase(FASE_AJUDA); }
            else if (i == 9) { tocar(s_clique); muda_fase(FASE_RANKING); }
            else rodando = 0;
            break;
        }
        break;
    case FASE_AJUDA:
        muda_fase(FASE_MENU);
        break;
    case FASE_ESCOLHER:
        if (tut_ativo && tut_passo == 0) { tut_passo = 1; tocar(s_clique); break; }
        i = carta_sob_mouse();
        if (i >= 0) escolhe(i);
        else if (dentro(mx, my, FIM_X, FIM_Y, FIM_W, FIM_H)) termina_turno();
        break;
    case FASE_ROLAR:
        if (dentro(mx, my, PAINEL_X, PAINEL_Y, 520, 250)) rola();
        break;
    case FASE_RESPONDER:
        if (dentro(mx, my, OK_X, OK_Y, OK_W, OK_H)) confirma();
        break;
    case FASE_RESULTADO:
        segue_resultado();
        break;
    case FASE_VIT_BATALHA:
        abre_bonus();
        break;
    case FASE_BONUS:
        i = bonus_sob_mouse();
        if (i >= 0) escolhe_bonus(i);
        break;
    case FASE_VIT_FINAL:
    case FASE_DERROTA:
        abre_stats();
        break;
    case FASE_STATS:
        novo_jogo();
        break;
    case FASE_NOME:
        if (dentro(mx, my, 560, 386, 160, 42)) confirma_nome();
        break;
    case FASE_NOME_HEROI:
        if (dentro(mx, my, 560, 386, 160, 42)) confirma_heroi();
        break;
    case FASE_RANKING:
        muda_fase(FASE_MENU);
        break;
    default:
        break;
    }
}

/* ---------------------------------------------------- início e fim do jogo */
static void carrega_tudo(void) {
    char nome[32];
    int i;
    img_arena = carrega_img("bg_arena.png");        img_titulo = carrega_img("titulo_fundo.png");
    img_logo = carrega_img("logo.png");             img_painel = carrega_img("painel.png");
    img_painel_g = carrega_img("painel_grande.png"); img_botao = carrega_img("botao.png");
    img_botao_h = carrega_img("botao_hover.png");   img_heroi = carrega_img("heroi.png");
    img_faixa_v = carrega_img("faixa_vitoria.png"); img_faixa_d = carrega_img("faixa_derrota.png");
    img_ic_escudo = carrega_img("ic_escudo.png");   img_ic_espada = carrega_img("ic_espada.png");
    img_gema = carrega_img("gema.png");             img_gema_v = carrega_img("gema_vazia.png");
    img_carta[EF_ATAQUE] = carrega_img("carta_ataque.png");
    img_carta[EF_ESCUDO] = carrega_img("carta_escudo.png");
    img_carta[EF_CURA] = carrega_img("carta_cura.png");
    for (i = 0; i < 7; i++) { snprintf(nome, sizeof nome, "dado_%d.png", i); img_dado[i] = carrega_img(nome); }
    for (i = 0; i < N_INIMIGOS; i++) img_inim[i] = carrega_img(INIM[i].arq);

    s_musica = carrega_som("musica.wav");   s_dado = carrega_som("dado.wav");
    s_acerto = carrega_som("acerto.wav");   s_erro = carrega_som("erro.wav");
    s_golpe = carrega_som("golpe.wav");     s_escudo = carrega_som("escudo.wav");
    s_cura = carrega_som("cura.wav");       s_inimigo = carrega_som("inimigo.wav");
    s_vitoria = carrega_som("vitoria.wav"); s_derrota = carrega_som("derrota.wav");
    s_clique = carrega_som("clique.wav");   s_carta = carrega_som("carta.wav");
    s_musica_chefe = carrega_som("musica_chefe.wav");   s_bonus = carrega_som("bonus.wav");
    s_musica_menu = carrega_som("musica_menu.wav");     s_musica_final = carrega_som("musica_final.wav");
    s_tick = carrega_som("tick.wav");       s_gongo = carrega_som("gongo.wav");     s_recorde = carrega_som("recorde.wav");
    s_pedra = carrega_som("pedra.wav");     s_espada = carrega_som("espada.wav");
    s_magia = carrega_som("magia.wav");     s_fogo = carrega_som("fogo.wav");
    img_asa = carrega_img("dragao_asa.png");
    img_arena2 = carrega_img("bg_arena2.png");
    for (i = 0; i < 7; i++) {
        char nome_cen[32];
        snprintf(nome_cen, sizeof nome_cen, "cenario_%d.png", i + 1);
        img_cen[i] = carrega_img(nome_cen);
    }
    s_passo = carrega_som("passo.wav");
    s_conquista = carrega_som("conquista.wav");
    carrega_conquistas();
    carrega_ranking();
    carrega_config();
    carrega_heroi();
    verifica_save();
    carrega_recorde();
}

static int inicia_allegro(void) {
    if (!al_init()) { fprintf(stderr, "Falha ao iniciar o Allegro.\n"); return 0; }
    al_install_keyboard();
    al_install_mouse();
    al_init_image_addon();
    al_init_font_addon();
    al_init_ttf_addon();
    al_init_primitives_addon();
    if (al_install_audio() && al_init_acodec_addon() && al_reserve_samples(16)) audio_ok = 1;
    else fprintf(stderr, "Aviso: audio indisponivel, o jogo vai rodar sem som.\n");

    acha_pasta_base();
    al_set_new_display_flags(ALLEGRO_WINDOWED | ALLEGRO_RESIZABLE);
    tela = al_create_display(LARG, ALT);
    if (!tela) { fprintf(stderr, "Falha ao criar a janela.\n"); return 0; }
    al_set_window_title(tela, "Arena dos Números - Duelo de Expressões");

    al_set_new_bitmap_flags(ALLEGRO_MIN_LINEAR | ALLEGRO_MAG_LINEAR);
    buffer = al_create_bitmap(LARG, ALT);
    if (!buffer) { fprintf(stderr, "Falha ao criar o buffer.\n"); return 0; }
    al_set_target_bitmap(buffer);

    fila = al_create_event_queue();
    relogio = al_create_timer(1.0 / 60.0);
    al_register_event_source(fila, al_get_display_event_source(tela));
    al_register_event_source(fila, al_get_keyboard_event_source());
    al_register_event_source(fila, al_get_mouse_event_source());
    al_register_event_source(fila, al_get_timer_event_source(relogio));
    carrega_tudo();
    return 1;
}

int main(int argc, char** argv) {
    ALLEGRO_EVENT ev;
    int redesenhar = 0;
    (void)argc; (void)argv;
    srand((unsigned)time(NULL));
    if (!inicia_allegro()) return 1;

    al_start_timer(relogio);
    toca_musica();

    while (rodando) {
        al_wait_for_event(fila, &ev);
        switch (ev.type) {
        case ALLEGRO_EVENT_DISPLAY_CLOSE:
            rodando = 0;
            break;
        case ALLEGRO_EVENT_DISPLAY_RESIZE:
            al_acknowledge_resize(tela);
            break;
        case ALLEGRO_EVENT_TIMER:
            atualiza(1.0f / 60.0f);
            redesenhar = 1;
            break;
        case ALLEGRO_EVENT_MOUSE_AXES:
            ajusta_mouse(ev.mouse.x, ev.mouse.y);
            break;
        case ALLEGRO_EVENT_MOUSE_BUTTON_DOWN:
            ajusta_mouse(ev.mouse.x, ev.mouse.y);
            if (ev.mouse.button == 1) clique();
            break;
        case ALLEGRO_EVENT_KEY_DOWN:
            tecla(ev.keyboard.keycode);
            break;
        case ALLEGRO_EVENT_KEY_CHAR:
            digita(ev.keyboard.unichar);
            break;
        default:
            break;
        }
        if (redesenhar && al_is_event_queue_empty(fila)) {
            desenha();
            apresenta();
            redesenhar = 0;
        }
    }

    if (audio_ok) { para_musica(); al_stop_samples(); }
    al_destroy_timer(relogio);
    al_destroy_event_queue(fila);
    al_destroy_display(tela);
    return 0;
}
