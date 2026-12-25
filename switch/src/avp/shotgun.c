/* [Claude 25/12/2026] Shotgun de bomba do marine, pedido do usuario.
 *
 * - Modelo 3D proprio (shotgun_model.h, gerado por sg_model.py) montado em cima da hierarquia
 *   "Grenade Launcher" do marwep: braÃ§os e animacao de bombear sao os do AvP. O corpo entra na
 *   secao "pull", o pump na secao "barrelow" (desliza com a mao esquerda); o tambor some.
 * - Cada quad usa um remendo liso da textura do proprio lanca-granadas (greentx).
 * - Tiro: 8 bagos. Cada bicho conta UM tiro, por mais bagos que leve.
 *   Alien comum morre com 1 tiro, Pretoriano com 3, Predalien com 4, facehugger com 1 (explode).
 *   Qualquer distancia. Outros alvos (rainha, marines, predadores, objetos) levam o dano normal
 *   do cartucho AMMO_SHOTGUN por bago.
 * - Tiro "certeiro" = pelo menos SG_CERTEIRO bagos no mesmo Alien. Se nao for certeiro e ele
 *   morrer: na cabeca sai metade da cabeca; no corpo voa o braco do lado atingido e um pedaco do torax.
 * - Cartucho 3D sai pela janela de ejecao na bombeada (mesma fisica da capsula da pistola).
 * - Som: custom_sounds/shotgun_fire.wav e shotgun_pump.wav (do disco do usuario); sem eles, o do AvP. */

#include "3dc.h"
#include "module.h"
#include "inline.h"
#include "stratdef.h"
#include "gamedef.h"
#include "gameplat.h"
#include "bh_types.h"
#include "inventry.h"
#include "dynblock.h"
#include "dynamics.h"
#include "bh_alien.h"
#include "bh_fhug.h"
#include "bh_debri.h"
#include "bh_ais.h"
#include "weapons.h"
#include "psnd.h"
#include "psndproj.h"
#include "psndplat.h"
#include "particle.h"
#include "los.h"
#include "hmodel.h"
#include <string.h>
#include <math.h>

#include "shotgun_model.h"

#define SG_BAGOS      9                 /* cartucho 00 de verdade: 9 bagos */
#define SG_CERTEIRO   5                 /* bagos no mesmo Alien para ser tiro certeiro */
/* espalhamento: disco de 1,25 m de diametro a 10 m (pedido do usuario: 1 a 1,5 m no alvo).
   raio do disco = tan(3,6 graus) = 0,063 (16.16) */
#define SG_ABERTURA   4130
#define SG_HORIZONTAL 1.6               /* a abertura horizontal e 1,6x a vertical */

extern HMODELCONTROLLER PlayersWeaponHModelController;
extern VECTORCH GunMuzzleDirectionInWS;
extern DISPLAYBLOCK *Player;
extern VIEWDESCRIPTORBLOCK *Global_VDB_Ptr;
extern void HandleWeaponImpact(VECTORCH *positionPtr, STRATEGYBLOCK *sbPtr, enum AMMO_ID AmmoID, VECTORCH *directionPtr, int multiple, SECTION_DATA *section_pointer);
extern DISPLAYBLOCK *MakePistolCasing(VECTORCH *position,MATRIXCH *orient);
extern void MakeBloodExplosion(VECTORCH *originPtr, int creationRadius, VECTORCH *blastPositionPtr, int noOfParticles, enum PARTICLE_ID particleID);
extern void CurrentGameStats_WeaponFired(int slot,int rounds);
extern void avp_diag(const char *fmt, ...);
extern int WeaponFidgetPlaying;

static SHAPEHEADER *sg_body_shape, *sg_pump_shape, *sg_shell_shape;
static int sg_shell_msl = -1;          /* posicao do cartucho na lista de formas do jogo */
extern SHAPEHEADER **mainshapelist;
extern int GetMSLPos(void);
static int sg_ejetar_em = -1;          /* tempo (sequence_timer) da bombeada que solta o cartucho */
static int sg_ejetou = 0;

/* ---------------- montagem das formas ---------------- */

static SHAPEHEADER *sg_monta(const int (*pts)[3], int npts, const short (*quads)[5], int nq, const SHAPEHEADER *modelo, int tex_mao)
{
	SHAPEHEADER *s = (SHAPEHEADER *)AllocateMem(sizeof(SHAPEHEADER));
	int *p, *n, *vn, *items, i, k, tex, tipo, flags;
	SHAPEINSTR *ins;
	double raio = 0;

	if (!s) return NULL;
	memset(s, 0, sizeof(*s));
	tex = modelo->items[0][3] & ClrTxDefn;
	tipo = modelo->items[0][0];
	flags = modelo->items[0][2];

	s->numpoints = npts;
	s->numitems = nq;
	s->shapeflags = modelo->shapeflags;
	s->points = (int **)AllocateMem(sizeof(int *));
	s->points[0] = p = (int *)AllocateMem(sizeof(int) * npts * 3);
	s->sh_vnormals = (int **)AllocateMem(sizeof(int *));
	s->sh_vnormals[0] = vn = (int *)AllocateMem(sizeof(int) * npts * 3);
	s->sh_normals = (int **)AllocateMem(sizeof(int *));
	s->sh_normals[0] = n = (int *)AllocateMem(sizeof(int) * nq * 3);
	s->items = (int **)AllocateMem(sizeof(int *) * nq);
	items = (int *)AllocateMem(sizeof(int) * nq * 9);
	s->sh_textures = (int **)AllocateMem(sizeof(int *) * nq);

	s->shapemaxx = s->shapemaxy = s->shapemaxz = -1000000;
	s->shapeminx = s->shapeminy = s->shapeminz = 1000000;
	for (i = 0; i < npts; i++) {
		double r;
		p[i*3] = pts[i][0]; p[i*3+1] = pts[i][1]; p[i*3+2] = pts[i][2];
		if (pts[i][0] > s->shapemaxx) s->shapemaxx = pts[i][0];
		if (pts[i][0] < s->shapeminx) s->shapeminx = pts[i][0];
		if (pts[i][1] > s->shapemaxy) s->shapemaxy = pts[i][1];
		if (pts[i][1] < s->shapeminy) s->shapeminy = pts[i][1];
		if (pts[i][2] > s->shapemaxz) s->shapemaxz = pts[i][2];
		if (pts[i][2] < s->shapeminz) s->shapeminz = pts[i][2];
		r = sqrt((double)pts[i][0]*pts[i][0] + (double)pts[i][1]*pts[i][1] + (double)pts[i][2]*pts[i][2]);
		if (r > raio) raio = r;
		vn[i*3] = vn[i*3+1] = vn[i*3+2] = 0;
	}
	s->shaperadius = (int)raio + 1;

	for (i = 0; i < nq; i++) {
		const int *a = pts[quads[i][0]], *b = pts[quads[i][1]], *c = pts[quads[i][2]];
		double e1[3], e2[3], nx, ny, nz, l;
		int *it = &items[i*9];
		int u = sg_patch[quads[i][4]].u, v = sg_patch[quads[i][4]].v;
		for (k = 0; k < 3; k++) { e1[k] = b[k] - a[k]; e2[k] = c[k] - a[k]; }
		nx = e1[1]*e2[2] - e1[2]*e2[1]; ny = e1[2]*e2[0] - e1[0]*e2[2]; nz = e1[0]*e2[1] - e1[1]*e2[0];
		l = sqrt(nx*nx + ny*ny + nz*nz); if (l <= 0) l = 1;
		n[i*3] = (int)(nx / l * ONE_FIXED); n[i*3+1] = (int)(ny / l * ONE_FIXED); n[i*3+2] = (int)(nz / l * ONE_FIXED);
		for (k = 0; k < 4; k++) {
			int q = quads[i][k];
			vn[q*3] += n[i*3] >> 2; vn[q*3+1] += n[i*3+1] >> 2; vn[q*3+2] += n[i*3+2] >> 2;
		}
		it[0] = tipo; it[1] = i * 3; it[2] = flags;
		/* remendos marcados "mao" (madeira do pump) usam a textura das maos (marine3) */
		it[3] = (i << 16) | ((sg_patch[quads[i][4]].mao && tex_mao >= 0) ? tex_mao : tex);
		for (k = 0; k < 4; k++) it[4+k] = quads[i][k];
		it[8] = -1;
		s->items[i] = it;
		/* remendo de 4x4 pixels, liso: o quad inteiro fica com a cor dele */
		s->sh_textures[i] = (int *)AllocateMem(sizeof(int) * 8);
		s->sh_textures[i][0] = u;     s->sh_textures[i][1] = v;
		s->sh_textures[i][2] = u + 3; s->sh_textures[i][3] = v;
		s->sh_textures[i][4] = u + 3; s->sh_textures[i][5] = v + 3;
		s->sh_textures[i][6] = u;     s->sh_textures[i][7] = v + 3;
	}
	for (i = 0; i < npts; i++) {   /* normal de vertice normalizada */
		double x = vn[i*3], y = vn[i*3+1], z = vn[i*3+2], l = sqrt(x*x + y*y + z*z);
		if (l <= 0) { vn[i*3+1] = -ONE_FIXED; continue; }
		vn[i*3] = (int)(x / l * ONE_FIXED); vn[i*3+1] = (int)(y / l * ONE_FIXED); vn[i*3+2] = (int)(z / l * ONE_FIXED);
	}

	ins = (SHAPEINSTR *)AllocateMem(sizeof(SHAPEINSTR) * 6);
	ins[0].sh_instr = I_ShapePoints;   ins[0].sh_numitems = npts; ins[0].sh_instr_data = s->points;
	ins[1].sh_instr = I_ShapeNormals;  ins[1].sh_numitems = nq;   ins[1].sh_instr_data = s->sh_normals;
	ins[2].sh_instr = I_ShapeProject;  ins[2].sh_numitems = npts; ins[2].sh_instr_data = s->points;
	ins[3].sh_instr = I_ShapeVNormals; ins[3].sh_numitems = npts; ins[3].sh_instr_data = s->sh_vnormals;
	ins[4].sh_instr = I_ShapeItems;    ins[4].sh_numitems = nq;   ins[4].sh_instr_data = s->items;
	ins[5].sh_instr = I_ShapeEnd;      ins[5].sh_numitems = 0;    ins[5].sh_instr_data = 0;
	s->sh_instruction = ins;
	s->sh_name = "sg_claude";
	return s;
}

static int sg_nome_tem(SECTION_DATA *sd, const char *pedaco);

/* Esconde TODA peca do lanca-granadas: so ficam bracos, maos, dedos, o clarao e as duas pecas
   que viraram shotgun (corpo e pump). Pedido do usuario: nada do lanca-granadas visivel. */
static void sg_esconde_resto(SECTION_DATA *sd, SECTION_DATA *corpo, SECTION_DATA *pump)
{
	SECTION_DATA *c;
	if (!sd) return;
	if (sd != corpo && sd != pump && sd->Shape
		&& !sg_nome_tem(sd, "palm") && !sg_nome_tem(sd, "fing") && !sg_nome_tem(sd, "thumb")
		&& !sg_nome_tem(sd, "arm") && !sg_nome_tem(sd, "flash") && !sg_nome_tem(sd, "camera")
		&& !sg_nome_tem(sd, "trig") && !sg_nome_tem(sd, "pump")) {   /* gtrig..., gpump...: pecas das maos */
		sd->flags |= section_data_notreal;
		avp_diag("shotgun: peca do lanca-granadas escondida: %s (%d pontos)",
			(sd->sempai && sd->sempai->Section_Name) ? sd->sempai->Section_Name : "?", sd->Shape->numpoints);
	}
	for (c = sd->First_Child; c; c = c->Next_Sibling)
		sg_esconde_resto(c, corpo, pump);
}

/* chamada pelo jogo depois de montar a hierarquia do HUD (WeaponInitFunction) */
void MarineShotgunInit(PLAYER_WEAPON_DATA *weaponPtr)
{
	SECTION_DATA *corpo = GetThisSectionData(PlayersWeaponHModelController.section_data, "pull");
	SECTION_DATA *pump = GetThisSectionData(PlayersWeaponHModelController.section_data, "barrelow");
	SECTION_DATA *palma = GetThisSectionData(PlayersWeaponHModelController.section_data, "gpump palm");
	int tex_mao = (palma && palma->Shape && palma->Shape->numitems) ? (palma->Shape->items[0][3] & ClrTxDefn) : -1;

	if (!corpo || !pump || !corpo->Shape) {
		avp_diag("shotgun: secoes do lanca-granadas nao encontradas");
		return;
	}
	if (!sg_body_shape) {
		sg_body_shape = sg_monta(sg_body_pts, sizeof(sg_body_pts)/sizeof(sg_body_pts[0]),
			sg_body_quads, sizeof(sg_body_quads)/sizeof(sg_body_quads[0]), corpo->Shape, tex_mao);
		sg_pump_shape = sg_monta(sg_pump_pts, sizeof(sg_pump_pts)/sizeof(sg_pump_pts[0]),
			sg_pump_quads, sizeof(sg_pump_quads)/sizeof(sg_pump_quads[0]), corpo->Shape, tex_mao);
		sg_shell_shape = sg_monta(sg_shell_pts, sizeof(sg_shell_pts)/sizeof(sg_shell_pts[0]),
			sg_shell_quads, sizeof(sg_shell_quads)/sizeof(sg_shell_quads[0]), corpo->Shape, tex_mao);
		avp_diag("shotgun: modelo montado (tex %d, madeira tex %d)", corpo->Shape->items[0][3] & ClrTxDefn, tex_mao);
	}
	/* o jogo pega a forma de um objeto pelo numero (ObShape) a cada quadro: o cartucho precisa
	   estar na lista de formas. A lista e refeita a cada fase, entao confere sempre. */
	if (sg_shell_shape && (sg_shell_msl < 0 || mainshapelist[sg_shell_msl] != sg_shell_shape)) {
		sg_shell_msl = GetMSLPos();
		mainshapelist[sg_shell_msl] = sg_shell_shape;
		avp_diag("shotgun: cartucho na lista de formas (%d)", sg_shell_msl);
	}
	if (sg_body_shape) corpo->Shape = sg_body_shape;
	if (sg_pump_shape) pump->Shape = sg_pump_shape;
	sg_esconde_resto(PlayersWeaponHModelController.section_data, corpo, pump);
	WeaponFidgetPlaying = 0;
}

/* ---------------- tiro ---------------- */

typedef struct {
	STRATEGYBLOCK *sb;
	int bagos;
	int bagos_cabeca;
	VECTORCH ponto;
	SECTION_DATA *secao;
} SG_ALVO;

static int sg_tiros_para_matar(STRATEGYBLOCK *sb, int *vida_cheia)
{
	ALIEN_STATUS_BLOCK *as = (ALIEN_STATUS_BLOCK *)sb->SBdataptr;
	NPC_DATA *npc;
	int n;
	switch (as->Type) {
		case AT_Praetorian: npc = GetThisNpcData(I_NPC_PraetorianGuard); n = 3; break;
		case AT_Predalien:  npc = GetThisNpcData(I_NPC_PredatorAlien);   n = 4; break;
		default:            npc = GetThisNpcData(I_NPC_Alien);           n = 1; break;
	}
	*vida_cheia = npc ? (npc->StartingStats.Health << ONE_FIXED_SHIFT) : sb->SBDamageBlock.Health;
	return n;
}

static int sg_nome_tem(SECTION_DATA *sd, const char *pedaco)
{
	const char *nm;
	char baixo[64];
	int i;
	if (!sd || !sd->sempai || !sd->sempai->Section_Name) return 0;
	nm = sd->sempai->Section_Name;
	for (i = 0; nm[i] && i < 63; i++) baixo[i] = (nm[i] >= 'A' && nm[i] <= 'Z') ? nm[i] + 32 : nm[i];
	baixo[i] = 0;
	return strstr(baixo, pedaco) != NULL;
}

/* procura a primeira secao (em profundidade) cujo nome tem os dois pedacos */
static SECTION_DATA *sg_acha(SECTION_DATA *sd, const char *a, const char *b)
{
	SECTION_DATA *c, *r;
	if (!sd) return NULL;
	if (!(sd->flags & section_data_notreal) && sg_nome_tem(sd, a) && (!b || sg_nome_tem(sd, b))) return sd;
	for (c = sd->First_Child; c; c = c->Next_Sibling)
		if ((r = sg_acha(c, a, b))) return r;
	return NULL;
}

/* tira da forma da secao os poligonos do lado 'lado' (-1 ou +1) do eixo x local, numa copia */
static void sg_corta_metade(SECTION_DATA *sd, int lado)
{
	SHAPEHEADER *o, *s;
	int i, k, m = 0;
	if (!sd || !(o = sd->Shape) || o->numitems <= 1) return;
	s = (SHAPEHEADER *)AllocateMem(sizeof(SHAPEHEADER));
	if (!s) return;
	*s = *o;
	s->items = (int **)AllocateMem(sizeof(int *) * o->numitems);
	for (i = 0; i < o->numitems; i++) {
		int *it = o->items[i], soma = 0, nv = 0;
		for (k = 4; k < 9 && it[k] >= 0; k++) { soma += o->points[0][it[k]*3]; nv++; }
		if (nv && soma * lado > 0) continue;   /* do lado atingido: some */
		s->items[m++] = it;
	}
	if (m == o->numitems || m == 0) return;
	s->numitems = m;
	s->sh_instruction = (SHAPEINSTR *)AllocateMem(sizeof(SHAPEINSTR) * 6);
	memcpy(s->sh_instruction, o->sh_instruction, sizeof(SHAPEINSTR) * 6);
	for (i = 0; i < 6; i++) {
		if (s->sh_instruction[i].sh_instr == I_ShapeItems) {
			s->sh_instruction[i].sh_numitems = m;
			s->sh_instruction[i].sh_instr_data = s->items;
		}
		if (s->sh_instruction[i].sh_instr == I_ShapeEnd) break;
	}
	sd->Shape = s;
}

/* lado do Alien (no espaco dele) em que o ponto caiu: -1 esquerda, +1 direita */
static int sg_lado(STRATEGYBLOCK *sb, VECTORCH *ponto)
{
	VECTORCH d;
	MATRIXCH m;
	if (!sb->DynPtr) return 1;
	d.vx = ponto->vx - sb->DynPtr->Position.vx;
	d.vy = ponto->vy - sb->DynPtr->Position.vy;
	d.vz = ponto->vz - sb->DynPtr->Position.vz;
	m = sb->DynPtr->OrientMat;
	TransposeMatrixCH(&m);
	RotateVector(&d, &m);
	return d.vx < 0 ? -1 : 1;
}

static void sg_estrago(SG_ALVO *a)
{
	ALIEN_STATUS_BLOCK *as = (ALIEN_STATUS_BLOCK *)a->sb->SBdataptr;
	SECTION_DATA *raiz = as->HModelController.section_data;
	int lado = sg_lado(a->sb, &a->ponto);
	if (a->bagos_cabeca * 2 >= a->bagos) {
		SECTION_DATA *cabeca = sg_acha(raiz, "head", NULL);
		sg_corta_metade(cabeca, lado);
		if (cabeca) MakeBloodExplosion(&cabeca->World_Offset, 60, &a->ponto, 60, PARTICLE_ALIEN_BLOOD);
		avp_diag("shotgun: tiro nao certeiro na cabeca (meia cabeca)");
	} else {
		const char *ld = lado < 0 ? "left" : "right";
		SECTION_DATA *braco = sg_acha(raiz, ld, "arm");
		SECTION_DATA *torax = sg_acha(raiz, "chest", NULL);
		if (!braco) braco = sg_acha(raiz, ld, "shoulder");
		if (braco)
			MakeHierarchicalDebris(a->sb, braco, &braco->World_Offset, &braco->SecMat, NULL, 4);
		sg_corta_metade(torax, lado);
		MakeBloodExplosion(torax ? &torax->World_Offset : &a->ponto, 80, &a->ponto, 80, PARTICLE_ALIEN_BLOOD);
		avp_diag("shotgun: tiro nao certeiro no corpo (braco %s %s)", ld, braco ? "voou" : "nao achado");
	}
}

static void sg_atinge_alien(SG_ALVO *a, VECTORCH *dir)
{
	DAMAGE_PROFILE dano = TemplateAmmo[AMMO_SHOTGUN].MaxDamage[AvP.Difficulty];
	int vida_cheia, n = sg_tiros_para_matar(a->sb, &vida_cheia);
	int perda = (vida_cheia + n - 1) / n;

	if (a->sb->SBDamageBlock.Health > perda + (ONE_FIXED >> 4)) {
		/* ainda nao morre: tira a parte certa da vida e espirra acido */
		a->sb->SBDamageBlock.Health -= perda;
		MakeBloodExplosion(&a->ponto, 30, &a->ponto, 25, PARTICLE_ALIEN_BLOOD);
		return;
	}
	/* Ordem: grito, estrago, morte. O estrago TEM que vir antes da morte: ao morrer o Alien vira
	   cadaver e os dados dele (SBdataptr) mudam; mexer depois travava o jogo. O grito sai aqui
	   mesmo, antes do estrago, e a morte nao grita de novo (AlienGritoJaTocou). */
	if (GameSounds[SID_CUSTOM_ALIEN_DEATH].loaded && a->sb->DynPtr) {
		extern int AlienGritoJaTocou;
		Sound_Play(SID_CUSTOM_ALIEN_DEATH, "dh", &a->sb->DynPtr->Position);
		AlienGritoJaTocou = 1;
	}
	if (a->bagos < SG_CERTEIRO) sg_estrago(a);
	/* morte pelo caminho normal do jogo (animacao de morte, estatisticas) */
	a->sb->SBDamageBlock.Health = 1;
	a->sb->SBDamageBlock.Armour = 0;
	HandleWeaponImpact(&a->ponto, a->sb, AMMO_SHOTGUN, dir, ONE_FIXED, a->secao);
	if (a->sb->SBDamageBlock.Health > 0) {   /* se a protecao da secao segurou, garante */
		a->sb->SBDamageBlock.Health = 0;
		CauseDamageToObject(a->sb, &dano, ONE_FIXED, NULL);
	}
	{
		extern int AlienGritoJaTocou;
		AlienGritoJaTocou = 0;   /* se a morte nao passou pelo grito, nao fica sobrando */
	}
}

static void sg_atinge_facehugger(SG_ALVO *a, VECTORCH *dir)
{
	DAMAGE_PROFILE dano = TemplateAmmo[AMMO_SHOTGUN].MaxDamage[AvP.Difficulty];
	VECTORCH pos = a->sb->DynPtr ? a->sb->DynPtr->Position : a->ponto;
	a->sb->SBDamageBlock.Health = 0;
	CauseDamageToObject(a->sb, &dano, ONE_FIXED, NULL);
	MakeBloodExplosion(&pos, 40, &a->ponto, 120, PARTICLE_ALIEN_BLOOD);
	DestroyAnyStrategyBlock(a->sb);   /* explodiu: nao sobra corpo */
}

int FireMarineShotgun(PLAYER_WEAPON_DATA *weaponPtr)
{
	SG_ALVO alvos[SG_BAGOS];
	int nalvos = 0, i, j;
	VECTORCH origem = Global_VDB_Ptr->VDB_World;
	PLAYER_STATUS *ps = (PLAYER_STATUS *)Player->ObStrategyBlock->SBdataptr;

	weaponPtr->PrimaryRoundsRemaining -= ONE_FIXED;
	if (GameSounds[SID_CUSTOM_SHOTGUN].loaded) Sound_Play(SID_CUSTOM_SHOTGUN, "h");
	else Sound_Play(SID_SHOTGUN, "h");

	for (i = 0; i < SG_BAGOS; i++) {
		VECTORCH dir = GunMuzzleDirectionInWS;
		STRATEGYBLOCK *sb;
		{
			/* todos os bagos espalham: ponto sorteado num disco em volta da mira,
			   nos eixos perpendiculares a direcao do tiro */
			double fx = dir.vx / 65536.0, fy = dir.vy / 65536.0, fz = dir.vz / 65536.0;
			double ax = 0, ay = 1, az = 0, rx, ry, rz, ux, uy, uz, l, dx, dy, ab = SG_ABERTURA / 65536.0;
			if (fabs(fy) > 0.9) { ax = 1; ay = 0; }
			rx = ay*fz - az*fy; ry = az*fx - ax*fz; rz = ax*fy - ay*fx;
			l = sqrt(rx*rx + ry*ry + rz*rz); if (l <= 0) l = 1;
			rx /= l; ry /= l; rz /= l;
			ux = fy*rz - fz*ry; uy = fz*rx - fx*rz; uz = fx*ry - fy*rx;
			do {
				dx = (FastRandom() & 65535) / 32768.0 - 1.0;
				dy = (FastRandom() & 65535) / 32768.0 - 1.0;
			} while (dx*dx + dy*dy > 1.0);
			/* [25/12] usuario: abrir mais na horizontal (errou um Alien que estava no alcance).
			   Horizontal 1,6x: elipse de 2 m de largura por 1,25 m de altura a 10 m. */
			dx *= ab * SG_HORIZONTAL; dy *= ab;
			dir.vx = (int)((fx + dx*rx + dy*ux) * 65536.0);
			dir.vy = (int)((fy + dx*ry + dy*uy) * 65536.0);
			dir.vz = (int)((fz + dx*rz + dy*uz) * 65536.0);
			Normalise(&dir);
		}
		FindPolygonInLineOfSight(&dir, &origem, 0, Player);
		if (!LOS_ObjectHitPtr) continue;
		sb = LOS_ObjectHitPtr->ObStrategyBlock;
		if (sb && (sb->I_SBtype == I_BehaviourAlien || sb->I_SBtype == I_BehaviourFaceHugger)) {
			for (j = 0; j < nalvos && alvos[j].sb != sb; j++);
			if (j == nalvos) {
				alvos[j].sb = sb; alvos[j].bagos = 0; alvos[j].bagos_cabeca = 0;
				alvos[j].ponto = LOS_Point; alvos[j].secao = LOS_HModel_Section;
				nalvos++;
			}
			alvos[j].bagos++;
			MakeBloodExplosion(&LOS_Point, 20, &LOS_Point, 12, PARTICLE_ALIEN_BLOOD);   /* acido em cada bago */
			if (sg_nome_tem(LOS_HModel_Section, "head")) alvos[j].bagos_cabeca++;
		} else {
			/* parede, rainha, marine, predador...: dano normal de um bago */
			HandleWeaponImpact(&LOS_Point, sb, AMMO_SHOTGUN, &dir, ONE_FIXED, LOS_HModel_Section);
		}
	}
	for (j = 0; j < nalvos; j++) {
		if (alvos[j].sb->I_SBtype == I_BehaviourFaceHugger) sg_atinge_facehugger(&alvos[j], &GunMuzzleDirectionInWS);
		else sg_atinge_alien(&alvos[j], &GunMuzzleDirectionInWS);
	}
	CurrentGameStats_WeaponFired(ps->SelectedWeaponSlot, 1);
	return 1;
}

/* ---------------- estados (animacoes do lanca-granadas) ---------------- */

static void sg_solta_cartucho(void)
{
	SECTION_DATA *corpo = GetThisSectionData(PlayersWeaponHModelController.section_data, "pull");
	DISPLAYBLOCK *c;
	VECTORCH pos, janela = {46, -50, 60};
	if (!corpo) return;
	RotateVector(&janela, &corpo->SecMat);
	pos.vx = corpo->World_Offset.vx + janela.vx;
	pos.vy = corpo->World_Offset.vy + janela.vy;
	pos.vz = corpo->World_Offset.vz + janela.vz;
	c = MakePistolCasing(&pos, &corpo->SecMat);
	if (c && sg_shell_msl >= 0 && mainshapelist[sg_shell_msl] == sg_shell_shape) {
		c->ObShape = sg_shell_msl;
		c->ObShapeData = sg_shell_shape;
	}
	avp_diag("shotgun: cartucho %s em %d,%d,%d", c ? "saiu" : "NAO criado", pos.vx, pos.vy, pos.vz);
}

void MarineShotgunRecoil(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr)
{
	if (weaponPtr->StateTimeOutCounter == WEAPONSTATE_INITIALTIMEOUTCOUNT) {
		InitHModelSequence(&PlayersWeaponHModelController, HMSQT_MarineHUD, (int)MHSS_Standard_Fire, (ONE_FIXED*4)/3);
		PlayersWeaponHModelController.Looped = 0;
		sg_ejetou = 0;
		sg_ejetar_em = ONE_FIXED * 45 / 100;   /* a mao puxa o pump perto da metade da animacao */
		avp_diag("shotgun: bombeada comecou");
		return;
	}
	if (!sg_ejetou && PlayersWeaponHModelController.sequence_timer >= sg_ejetar_em) {
		sg_ejetou = 1;
		if (GameSounds[SID_CUSTOM_SHOTGUN_PUMP].loaded) Sound_Play(SID_CUSTOM_SHOTGUN_PUMP, "h");
		sg_solta_cartucho();
	}
}

void MarineShotgunReload(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr)
{
	if (PlayersWeaponHModelController.Sub_Sequence != MHSS_Standard_Reload) {
		InitHModelSequence(&PlayersWeaponHModelController, HMSQT_MarineHUD, (int)MHSS_Standard_Reload, (ONE_FIXED*4)/3);
		PlayersWeaponHModelController.Looped = 0;
	}
}

void MarineShotgunIdle(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr)
{
	if (PlayersWeaponHModelController.Sub_Sequence != MHSS_Stationary)
		InitHModelSequence(&PlayersWeaponHModelController, HMSQT_MarineHUD, (int)MHSS_Stationary, ONE_FIXED);
}
