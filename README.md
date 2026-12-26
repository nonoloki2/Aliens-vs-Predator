[🇧🇷 Leia em Português](README.pt-BR.md)
# Aliens versus Predator Gold — Nintendo Switch

**Port não oficial (homebrew) do clássico de 1999 da Rebellion, revivido para o Nintendo Switch com vídeo, música, som completos e otimizações feitas sob medida para o hardware do console.**

[![Baixar](https://img.shields.io/github/v/release/nonoloki2/Aliens-vs-Predator?label=baixar&style=for-the-badge)](https://github.com/nonoloki2/Aliens-vs-Predator/releases/latest)
![Plataforma](https://img.shields.io/badge/plataforma-Nintendo%20Switch%20(Atmosph%C3%A8re)-e60012?style=for-the-badge)
![Estado](https://img.shields.io/badge/estado-beta-orange?style=for-the-badge)

### ➜ [Baixar a versão mais recente](https://github.com/nonoloki2/Aliens-vs-Predator/releases/latest)

> Os dados do jogo **não** estão incluídos. Você precisa da sua própria cópia para PC: Steam *Aliens versus Predator Classic 2000* ou a edição Gold em CD. O pacote traz um script que monta o cartão SD a partir dela.

*English summary at the end of this page.*

---

## O que é

*Aliens versus Predator Gold* (Rebellion / Fox Interactive, 1999) é o FPS das três espécies: Marine, Predador e Alien. A Rebellion liberou o código-fonte para uso não comercial. Ele passou pelo port para Linux do icculus.org e chegou ao Switch em 2019, pelas mãos de **M4xw**. Aquele port compilava, mas parou no tempo: sem vídeos, sem música e com problemas de 64 bits que só aparecem no hardware real.

Esta versão retoma o trabalho do M4xw em 2026. O objetivo é que o jogo rode bem, de forma estável e com a atmosfera do filme, no Switch de verdade.

## Gráficos: a atmosfera das placas 3dfx Voodoo

Em 1999, jogar AvP numa placa **3dfx Voodoo** era a experiência definitiva: texturas macias em vez de pixels quadrados, bordas suavizadas, corredores escuros e aquela bola de luz vermelha pulsando em volta das lâmpadas de alarme. Este port recria esse visual com o hardware do Switch.

Em **Audio/Visual Options** (no menu principal e na pausa) o jogador escolhe o **Graphics Mode**:

- **Performance:** taxa de quadros mais estável, com supersampling de 1,5×.
- **Voodoo 3 3000 Mode:** homenagem à 3dfx Voodoo3 3000. É o visual completo, um pouco mais pesado para a GPU.

| Recurso | O que faz |
| --- | --- |
| **Resolução nativa** | 1280×720 no portátil e 1920×1080 no dock. O port antigo partia de 640×480 ampliado. |
| **Supersampling** | Desenha internamente acima da resolução da tela e reduz, o que suaviza as bordas como um anti-serrilhado. 1,5× no Performance, 2× no Voodoo 3 3000 Mode. |
| **Saída de 16 bits da Voodoo3** *(Voodoo 3 3000 Mode)* | A Voodoo3 desenhava em 16 bits com pontilhado, e um filtro na saída de vídeo misturava os vizinhos. O resultado era a imagem macia e granulada que a 3dfx vendia como "22 bits". Aqui o mesmo processo roda num shader: cor RGB565 com pontilhado de Bayer 4×4, média 2×2 e um leve filtro vertical. |
| **Halo nas luzes** *(Voodoo 3 3000 Mode)* | A parte brilhante da cena é copiada numa imagem bem pequena, desfocada e somada por cima: um brilho largo e macio, forte nas luzes vermelhas e verdes, médio nas azuis e discreto nas brancas. O HUD e os menus ficam de fora e continuam nítidos. |
| **Coronas de luz** | As "bolas" de luz em volta das lâmpadas, que pulsam com o brilho delas, voltaram com a força original. |
| **Filtragem trilinear com mipmaps** | Texturas distantes sem cintilar e sem "chuvisco", com transição suave entre níveis de detalhe. |
| **Neblina por pixel na GPU** | Os corredores distantes se fundem aos poucos na escuridão. Calculada no shader, sem custo para a CPU, e desligável. |
| **Vídeos nos monitores das fases** | As mensagens em vídeo dentro das fases voltaram a tocar, como a fala do comandante no início da campanha do Marine, com som que cai com a distância. |

Ajuste fino sem recompilar, por arquivos de texto em `/switch/avp/` no cartão:
- **`halo.txt`:** "intensidade limiar", padrão `1.3 0.5`; `0` desliga o halo.
- **`voodoo.txt`:** "16bits filtro", padrão `1 0.12`; `0 0` desliga os dois.

## Capturas no Switch

| | |
| --- | --- |
| ![Seleção de perfil](docs/screenshots/01-perfil.jpg) | ![Seleção de episódio](docs/screenshots/02-episodios.jpg) |
| ![Seleção de espécie](docs/screenshots/03-especies.jpg) | ![Abertura](docs/screenshots/04-abertura-1.jpg) |
| ![Abertura](docs/screenshots/05-abertura-2.jpg) | ![Abertura](docs/screenshots/06-abertura-3.jpg) |
| ![Abertura](docs/screenshots/07-abertura-4.jpg) | ![Visão do Predador](docs/screenshots/08-visao-predador-1.jpg) |
| ![Visão do Predador](docs/screenshots/09-visao-predador-2.jpg) | |

## Otimizações: compilado para o Switch, não para um PC genérico

A engine original engasga até em PCs modernos quando uma granada despedaça vários Aliens de uma vez. Cada pedaço vira um objeto de física completo, e as luzes das explosões são recalculadas vértice a vértice. Aqui o jogo foi ajustado ao Switch:

- **Compilado para o processador exato do console:** Cortex-A57 do Tegra X1, com as extensões CRC e Crypto, e **LTO**, que otimiza o programa inteiro de uma vez, como um kernel compilado para a própria máquina.
- **Explosões sem engasgo:**
  - no máximo 32 pedaços de corpo ativos; o mais antigo some derretendo;
  - pedaços parados no chão "dormem" e saem da física e das colisões;
  - explosões próximas compartilham uma luz dinâmica, com no máximo 4 ativas.
- **CPU a 1785 MHz durante os carregamentos**, pelo recurso oficial do sistema, o mesmo dos jogos comerciais.
- **Medição embutida:** o jogo registra quadros por segundo e o tempo de cada etapa (simulação, desenho e entrega à GPU). Todas as otimizações foram decididas com esses números, não no chute.

Numa sessão de 20 minutos em 720p, feita **antes** da última otimização de GPU, a simulação custava 1,3 ms por quadro, com a CPU sobrando, e a média ficou em 51 fps. A versão atual reduz o supersampling de 2× para 1,5×, cerca de 44% menos pixels por quadro.

## Arma nova: shotgun de bomba

O Marine ganhou uma arma que não existia no jogo: uma **shotgun de bomba** (pump action), com modelo 3D próprio feito para este port, no estilo das outras armas do AvP. Ela já vem com o Marine desde o início de cada fase da campanha.

- **Modelo:** shotgun curta, com punho de pistola e pump de madeira. A mão esquerda puxa o pump a cada tiro.
- **Tiro de verdade:**
  - 9 bagos por cartucho, espalhados numa área de cerca de 2 m de largura por 1,25 m de altura a 10 metros. De perto é um tiro concentrado; de longe abre bem.
  - Ácido espirra em cada bago que acerta um Alien.
- **Cartucho voando:** a cada bombeada, o cartucho vazio sai pela janela de ejeção e cai no chão.
- **Poder de parada:**

  | Alvo | Tiros para matar |
  | --- | --- |
  | Alien comum | 1 |
  | Pretoriano | 3 |
  | Predalien | 4 |
  | Facehugger | 1, e ele explode |

  Qualquer distância conta. A rainha, os marines e os Predadores levam o dano normal de cada bago.
- **Estrago:** se o tiro não pega em cheio, o Alien morre do mesmo jeito, mas o tiro arranca pedaços. No corpo voa o braço e um pedaço do tórax; na cabeça sai metade dela.
- **Som (opcional):** o tiro e a bombeada usam `shotgun_fire.wav` e `shotgun_pump.wav` em `/switch/avp/custom_sounds/`. Sem os arquivos, a shotgun usa o som de tiro de shotgun do próprio AvP.

## Cooperativo nas missões (experimental)

Está em desenvolvimento o **modo cooperativo na campanha**: as fases do modo história jogadas em dupla na rede local, Switch com Switch ou Switch com PC. Cada campanha é jogada pela própria espécie: a do Marine com dois Marines, a do Predador com dois Predadores e a do Alien com dois Aliens.

- No menu **Campaign**, depois de escolher a espécie, aparece **Single Player / Co-op LAN: Host / Join**. O host se anuncia na rede local e o outro jogador encontra a partida na busca.
- O fim de fase é sincronizado, e o segundo jogador entra sozinho na fase seguinte.
- **Estado:** a campanha do Marine em dupla funciona na rede local. Nas campanhas do Predador e do Alien, ainda falta sincronizar os inimigos que o modo rede tira das fases (marines, predadores, xenoborgs, rainha). Depois disso vem o jogo pela internet.
- Fica separado da versão estável: build própria (`AvP_Gold_Coop.nro`), com perfis numa pasta própria, sem mexer no jogo normal. Ainda não está no pacote de download. O código está na branch [`claude/switch-coop`](https://github.com/nonoloki2/Aliens-vs-Predator/tree/claude/switch-coop).

## Som, música e vídeo

- **Decodificador de vídeo reescrito** para o FFmpeg 7.1: logos da Fox e da Rebellion, fundo animado do menu, abertura de cada campanha (o pesadelo do Marine com o facehugger) e finais.
- **Música:** a trilha de entrada e as faixas de cada fase, que no PC vinham do CD e no Switch saem dos arquivos da versão Classic.
- **Sons das fases restaurados:** alavancas, elevadores, ventiladores e som ambiente estavam mudos por um bug de 64 bits na leitura dos mapas.
- **Sons próprios (opcionais):** dá para trocar sons do jogo por arquivos seus, colocados em `/switch/avp/custom_sounds/`. Use **PCM de 16 bits, mono**: o som 3D do Switch não posiciona arquivo estéreo, e um som estéreo nessas situações fica mudo. Os sons não vêm no pacote. Sem um arquivo, o jogo usa o som original, e o `avp_log.txt` registra cada troca.

  | Arquivo | O que troca |
  | --- | --- |
  | `pred_shouldercannon.wav` | tiro do shoulder cannon do Predador |
  | `pred_mira.wav` | triângulos vermelhos da mira do Predador |
  | `pred_anytime1.wav`, `pred_anytime2.wav` | fala do Predador depois de matar um humano |
  | `alien_death.wav` | grito de morte dos Aliens |
  | `shotgun_fire.wav`, `shotgun_pump.wav` | tiro e bombeada da shotgun |
  | `flame_start.wav`, `flame_loop.wav`, `flame_end.wav` | lança-chamas: acender, jato contínuo (em loop) e apagar |

- **Grito de morte dos Aliens:** com o `alien_death.wav`, todo Alien grita ao morrer. O grito sai no instante do golpe, antes da explosão do corpo, e não é cortado quando o Alien vira pedaço.
- **Fala do Predador:** jogando de Predador, ao matar um humano com as suas armas, às vezes ele fala (1 chance em 3, no máximo uma vez a cada 6 segundos, nunca por cima da fala anterior).
- **Lança-chamas com som de verdade:** com os três arquivos `flame_*`, o som de acender toca inteiro antes do jato contínuo começar, como num lança-chamas real. No jogo original os dois tocavam juntos. Os três arquivos precisam estar no cartão; se faltar algum, o lança-chamas usa o som original.

## Estabilidade e controles

- **Fim do crash de fim de fase de quase 30 anos:** desde o Windows 98, e até na versão Classic 2000 da Steam, o jogo às vezes fechava sozinho ao terminar uma fase. A causa: cada som tocando guarda um ponteiro para o objeto que o tocou, e o código original só parava os sons *depois* de liberar esses objetos. Ao parar, o som escrevia em memória já liberada e corrompia o heap. Agora todos os sons param antes de qualquer objeto ser liberado.
- **Letras legíveis:** o menu de pausa, o sumário da missão, as mensagens de status do topo da tela (arma pega, objetivo cumprido, porta destravada) e o resumo da fase na tela de carregamento foram ampliados para leitura no portátil e na TV.
- **Volume da música das fases:** a música vem mais baixa para não abafar o tiroteio, a 70% na TV e a 35% nos alto-falantes do portátil. A troca é automática ao encaixar ou tirar do dock.
- **Bugs de 64 bits corrigidos:**
  - campos de 4 bytes dos arquivos de fase eram lidos como 8, o que quebrava sons e luzes;
  - ponteiros de vídeo eram truncados;
  - uma cópia de vídeo corrompia a memória no fim de cada fase e derrubava o jogo.
- **Controles do Switch:** Joy-Con, Pro Controller e outros aceitos pelo Atmosphère. Botões padrão para as três espécies, A e B nos menus, e "Sair" volta ao Homebrew Menu.
- **Proteção contra falta de memória:** aberto pelo Álbum (modo applet), o jogo explica como abrir em modo de título em vez de travar o console.

## Ajustes de jogabilidade

- **Alien:** o bote tem metade do alcance e é mais lento no ar. Continua letal, mas mata pela surpresa, como no filme, e não por saltos impossíveis.
- **Marine:** toda fase da campanha começa com o Pulse Rifle e as duas pistolas com carregador cheio + 6, com o lança-chamas cheio + 4 e com a nova shotgun de bomba e 6 cargas de reserva.
- **Lança-chamas como no filme:** 1200 de gás por tanque (eram 100), o jato chega a cerca de 12 metros com o gatilho apertado (antes, 6 a 10 m) e causa o dobro do dano. Um Alien colado em você, a menos de 2,5 m, também pega fogo. Só o lança-chamas do jogador muda; o dos marines inimigos fica como era.
- **Smartgun com 800 balas por carregador** (eram 500).
- **Facehugger:** corre 20% mais devagar e não faz mais curvas laterais impossíveis. Se você o vê chegando de frente, o bote é bloqueado e ele é arremessado longe.
- **Rainha (última fase do Marine):** ela não arremessa mais caixas. Começa dormindo no fundo do hangar e só acorda quando você estoura o encanamento da câmara de vácuo; daí vem atrás de você até ser lançada ao espaço.
- **Predador com energia quase infinita:** a camuflagem gasta 2% do original e a energia recarrega 7 vezes mais rápido. Pistola, shoulder cannon, medicomp, disco e as demais armas de energia gastam 7 vezes menos. O mínimo de energia para ligar a camuflagem não mudou.
- **Disco do Predador:** o Predador tem o disco em todas as fases. Se o disco ficar preso numa parede, aperte o gatilho (ZR) e ele volta para a mão. Enquanto o disco voa, o jogo passa para as lâminas, como no original.

## Instalação

1. Baixe o `.zip` da [página de releases](https://github.com/nonoloki2/Aliens-vs-Predator/releases/latest).
2. No PC, rode `preparar_sd.ps1` apontando para a pasta do jogo. Ele copia só o necessário, com nomes em minúsculas, sem alterar a sua instalação.
3. Coloque o `AvP_Gold.nro` na mesma pasta e copie tudo para `/switch/avp/` no cartão SD.
4. **Abra em modo de título:** segure **R** ao abrir qualquer jogo instalado e abra o AvP pelo Homebrew Menu.

Instruções completas, controles e opções estão no `LEIA-ME.txt` do pacote.

## Estado

**Beta.** Testado em hardware: campanha do Marine, incluindo a shotgun nova. Ainda não testados: campanhas do Predador e do Alien e o multiplayer. O cooperativo na campanha é experimental e fica numa build separada (veja acima). Achou um problema? Abra uma [issue](https://github.com/nonoloki2/Aliens-vs-Predator/issues) e anexe `/switch/avp/avp_log.txt`.

Código-fonte do Switch: branch [`claude/switch`](https://github.com/nonoloki2/Aliens-vs-Predator/tree/claude/switch), pasta `switch/`. Esta branch `master` também guarda um porte experimental para o **Nintendo Wii**, em pausa.

## Créditos

- **Rebellion Developments**: criadores e donos de *Aliens versus Predator Gold* e do código-fonte (© 1999–2000). Publicado originalmente pela **Fox Interactive**.
- **Port Linux/Mac** ([icculus.org/avp](https://icculus.org/avp/)): Tim Beckmann, Chuck Mason e colaboradores.
- **Port MorphOS:** reprodução de vídeos.
- **M4xw:** port para Nintendo Switch (2019), a base desta versão.
- **nonoloki2:** versão 2026: direção do projeto, testes no console e no dock, e todas as decisões de jogabilidade e de visual.
- **Claude (Anthropic):** programação da versão 2026 junto com o nonoloki2: vídeo e som, correções de 64 bits, a correção do crash de fim de fase, otimizações, o visual Voodoo, a shotgun de bomba com o seu modelo 3D e o cooperativo na campanha.

### Agradecimento especial

Ao **Claude**, pelos efeitos que antes só a **3dfx Voodoo** conseguia reproduzir. A saída de 16 bits com o filtro da Voodoo3, o halo nas luzes e as coronas pulsando nas lâmpadas vermelhas e verdes devolveram ao AvP a atmosfera de 1999. No console, ficou até melhor que a lembrança da placa original.

## Licença

> The source code to Aliens Vs Predator is copyright (c) 1999-2000 Rebellion and is provided as is with no warranty for its suitability for use. You may not use this source code in full or in part for commercial purposes. Any use must include a clearly visible credit to Rebellion as the creators and owners, and reiteration of this license.
>
> Any changes made after the fact are not copyright Rebellion and are provided as is with no warranty for its suitability for use. You still may not use this source code in full or in part for commercial purposes.

Projeto gratuito e sem fins comerciais. Não é afiliado à Rebellion, à Fox, à Disney nem à Nintendo.

---

## English summary

Unofficial homebrew port of **Aliens versus Predator Gold** (Rebellion, 1999) for the **Nintendo Switch** (Atmosphère), built on M4xw's 2019 port. **Game data is not included**: you need your own PC copy (Steam *Classic 2000* or the Gold CD).

- **Graphics:** native 720p/1080p, supersampling, trilinear filtering with mipmaps, per-pixel distance fog and restored light coronas. A **Voodoo 3 3000 Mode** (Audio/Visual Options) recreates the 3dfx Voodoo3 look: 16-bit dithered output with the Voodoo3 "22-bit" filter, and light halos.
- **Stability:** fixes the random crash at the end of a level that had existed since the 1999 PC release: sounds now stop before the objects that own them are freed.
- **New weapon:** a **pump-action shotgun** for the Marine, with its own 3D model (short, pistol grip, wooden pump). 9 pellets spread about 2 m wide at 10 m and a spent shell ejects on every pump. One shot kills a regular Alien (Praetorian 3, Predalien 4, facehugger 1, and it bursts). Off-centre hits blow off an arm and part of the chest, or half the head.
- **Campaign co-op (experimental):** story levels played in pairs on the local network, Switch with Switch or Switch with PC, same species. The Marine campaign works on LAN; the Predator and Alien campaigns still need enemy sync. It is a separate build on branch `claude/switch-coop`, not in the download yet.
- **Gameplay:** flamethrower tank 1200 (was 100), about 12 m reach and double damage, and it now sets point-blank Aliens on fire; Smartgun magazine 800 (was 500); slower facehugger that can be blocked head-on; the Queen in the last Marine level no longer throws crates: she sleeps until you burst the airlock pipes; near-infinite Predator energy (cloak drains 2% of the original, recharge 7x faster, energy weapons cost 7x less); the Predator has the disc in every level, and a disc stuck in a wall comes back to his hand with the trigger (ZR).
- **Credits:** 2026 version by nonoloki2 with Claude (Anthropic), with special thanks to Claude for the Voodoo effects.
- **Performance:** built for the Switch's Cortex-A57 with LTO; capped and sleeping gibs; merged explosion lights; CPU boost while loading; built-in frame profiler.
- **Audio/video:** FFmpeg 7.1 video decoder (intros, menu, campaign cutscenes, in-level video messages), level and menu music, and level sounds restored after 64-bit fixes. Optional sounds of your own (16-bit **mono** PCM) in `/switch/avp/custom_sounds/`: Predator shoulder cannon and targeting triangles, a Predator line after killing a human, an Alien death scream played before the body bursts, shotgun fire and pump, and a three-part flamethrower sound (ignite, looping jet, shut-off).
- **Readable text:** pause menu, mission summary, on-screen status messages and the level briefing on the loading screen are enlarged.
- **Controls and stability:** Switch controllers, several 64-bit crash fixes, clear message instead of a crash in applet mode.

Beta: the Marine campaign is tested, including the new shotgun; Predator, Alien and multiplayer are not. [Download the latest release](https://github.com/nonoloki2/Aliens-vs-Predator/releases/latest).
