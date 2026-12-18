/* [Claude 18/12/2026] Co-op na campanha: ver coop_campaign.h. So existe no build de co-op. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fixer.h"

#include "3dc.h"
#include "inline.h"
#include "module.h"
#include "stratdef.h"
#include "gamedef.h"
#include "equipmnt.h"
#include "pldnet.h"
#include "avp_envinfo.h"
#include "diag.h"
#include "coop_campaign.h"

COOP_CAMPAIGN CoopCampaign;

extern int MarineEpisodeToPlay;
extern int PredatorEpisodeToPlay;
extern int AlienEpisodeToPlay;
extern int MP_Species;
extern DISPLAYBLOCK *Player;
extern void SetDefaultMultiplayerConfig(void);

static int levelDoneSent;      /* ja avisamos os outros que a fase acabou */
static unsigned int doneAt;    /* teste automatico: quando a tela de estatisticas apareceu */
static int frames;

const char *CoopCampaign_SpeciesName(int species)
{
	switch (species) {
		case I_Marine:   return "Marine";
		case I_Predator: return "Predador";
		case I_Alien:    return "Alien";
	}
	return "?";
}

void CoopCampaign_SetLevelToLoad(void)
{
	switch (CoopCampaign.species) {
		default:
		case I_Marine:
			MarineEpisodeToPlay = CoopCampaign.episode;
			SetLevelToLoadForMarine(CoopCampaign.episode);
			break;
		case I_Predator:
			PredatorEpisodeToPlay = CoopCampaign.episode;
			SetLevelToLoadForPredator(CoopCampaign.episode);
			break;
		case I_Alien:
			AlienEpisodeToPlay = CoopCampaign.episode;
			SetLevelToLoadForAlien(CoopCampaign.episode);
			break;
	}
	AvP.PlayerType = (I_PLAYER_TYPE)CoopCampaign.species;
	AvP.Difficulty = CoopCampaign.difficulty;
	levelDoneSent = 0;
	doneAt = 0;
	frames = 0;
	avp_diag("coop: fase da campanha %s %d, dificuldade %d (%s)", CoopCampaign_SpeciesName(CoopCampaign.species),
	         CoopCampaign.episode, CoopCampaign.difficulty, CoopCampaign.wasHost ? "host" : "cliente");
}

void CoopCampaign_ApplyCharacter(void)
{
	NETGAME_CHARACTERTYPE t;
	switch (CoopCampaign.species) {
		default:
		case I_Marine:   t = NGCT_Marine;   MP_Species = 0; break;
		case I_Predator: t = NGCT_Predator; MP_Species = 1; break;
		case I_Alien:    t = NGCT_Alien;    MP_Species = 2; break;
	}
	netGameData.myCharacterType = t;
	netGameData.myNextCharacterType = t;
	netGameData.myCharacterSubType = NGSCT_General;
	AvP.PlayerType = (I_PLAYER_TYPE)CoopCampaign.species;
}

void CoopCampaign_PrepareHostConfig(void)
{
	SetDefaultMultiplayerConfig();
	netGameData.skirmishMode = FALSE;
	netGameData.gameType = NGT_Coop;
	netGameData.levelNumber = CoopCampaign.episode;
	netGameData.customLevelName[0] = 0;
	netGameData.scoreLimit = 0;          /* sem limite: a fase termina pelo objetivo */
	netGameData.timeLimit = 0;
	netGameData.timeForRespawn = 0;      /* itens pegos nao reaparecem, como na campanha */
	netGameData.pointsForRespawn = 0;
	netGameData.pistolInfiniteAmmo = FALSE;
	netGameData.disableFriendlyFire = TRUE;
	netGameData.fallingDamage = TRUE;
	netGameData.maxLives = 0;
	netGameData.invulnerableTime = 3;
}

static void SetLevelDone(const char *why)
{
	if (!AvP.LevelCompleted) {
		avp_diag("coop: fase concluida (%s)", why);
		AvP.LevelCompleted = 1;
	}
}

void CoopCampaign_LevelCompletedHere(void)
{
	if (!CoopCampaign.active || levelDoneSent) return;
	levelDoneSent = 1;
	avp_diag("coop: concluimos a fase aqui, avisando os outros");
	/* UDP sem confirmacao: manda tres vezes */
	Net_SendCoopEvent(COOP_EV_LEVELDONE, CoopCampaign.episode);
	Net_SendCoopEvent(COOP_EV_LEVELDONE, CoopCampaign.episode);
	Net_SendCoopEvent(COOP_EV_LEVELDONE, CoopCampaign.episode);
}

void CoopCampaign_OnEvent(int ev, int arg)
{
	if (!CoopCampaign.active) return;
	switch (ev) {
		case COOP_EV_LEVELDONE:
			if (arg != CoopCampaign.episode) break;
			levelDoneSent = 1; /* nao precisa devolver o aviso */
			SetLevelDone("outro jogador chegou ao fim");
			break;
	}
}

/* teste automatico (variavel AVP_COOP_TESTE): ver coop_autotest no avp_menus.c */
static int AutotestEndSeconds(void)
{
	const char *s = getenv("AVP_COOP_TESTE_FIM");
	return s ? atoi(s) : 0;
}

void CoopCampaign_GameFrame(void)
{
	if (!CoopCampaign.active) return;
	frames++;

	if (AvP.LevelCompleted)
		CoopCampaign_LevelCompletedHere();

	if (getenv("AVP_COOP_TESTE")) {
		int endSec = AutotestEndSeconds();
		if (endSec > 0 && CoopCampaign.wasHost && !AvP.LevelCompleted && frames > endSec * 30) {
			avp_diag("coop: teste automatico encerra a fase");
			AvP.LevelCompleted = 1;
			CoopCampaign_LevelCompletedHere();
		}
	}
}

/* chamado pelo laco principal enquanto a tela de estatisticas esta aberta */
int CoopCampaign_AutotestLeaveStats(void)
{
	extern unsigned int ns_time_ms(void);
	if (!CoopCampaign.active || !getenv("AVP_COOP_TESTE")) return 0;
	if (!doneAt) doneAt = ns_time_ms();
	return ns_time_ms() - doneAt > 4000;
}
