/* [Claude 18/12/2026] Co-op na campanha (branch claude/switch-coop, so com AVP_COOP_BUILD).
 *
 * As fases do modo historia jogadas em rede local, sempre com a mesma especie para todos
 * (dois Marines, dois Predadores ou dois Aliens). Usa o modo cooperativo do pldnet.c (o host
 * roda a IA e a manda para os outros) com a fase da campanha no lugar dos mapas de co-op. */
#ifndef COOP_CAMPAIGN_H
#define COOP_CAMPAIGN_H

#ifdef __cplusplus
extern "C" {
#endif

enum {
	COOP_MODE_SINGLE = 0, /* campanha sozinho (o jogo original) */
	COOP_MODE_HOST,       /* escolhe a fase e cria a partida */
	COOP_MODE_JOIN        /* procura a partida de alguem com a mesma especie */
};

typedef struct {
	int active;          /* a partida de rede atual e uma fase da campanha */
	int mode;            /* COOP_MODE_* escolhido no menu */
	int species;         /* I_PLAYER_TYPE: 0 Marine, 1 Predador, 2 Alien */
	int episode;         /* fase na lista da especie */
	int difficulty;      /* 0..2 (+ bonus) como AvP.Difficulty */
	int wasHost;         /* a ultima fase em co-op foi hospedada aqui */
	unsigned int nextHostIp; /* cliente: depois da fase, volta a entrar no mesmo host */
} COOP_CAMPAIGN;

extern COOP_CAMPAIGN CoopCampaign;

/* eventos entre os jogadores (pacote proprio do net.c, fora das mensagens do pldnet) */
enum {
	COOP_EV_LEVELDONE = 1  /* alguem concluiu a fase: todos concluem */
};

void CoopCampaign_SetLevelToLoad(void);      /* LevelName, episodio, especie e dificuldade */
void CoopCampaign_ApplyCharacter(void);      /* personagem da rede = especie da campanha */
void CoopCampaign_PrepareHostConfig(void);   /* regras do pldnet para a campanha */
void CoopCampaign_LevelCompletedHere(void);  /* a fase acabou neste aparelho */
void CoopCampaign_OnEvent(int ev, int arg);  /* chegou um evento de outro jogador */
void CoopCampaign_GameFrame(void);           /* uma vez por quadro durante a fase */
const char *CoopCampaign_SpeciesName(int species);

/* do net.c */
void Net_SendCoopEvent(int ev, int arg);
unsigned int Net_CurrentHostIp(void);

#ifdef __cplusplus
}
#endif

#endif
