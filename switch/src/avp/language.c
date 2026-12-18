/*KJL***************************************
*    Language Internationalization Code    *
***************************************KJL*/
#include "3dc.h"
#include "inline.h"
#include "module.h"
#include "gamedef.h"


#include "langenum.h"
#include "language.h"
#include "huffman.hpp"

// DHM 12 Nov 97: hooks for C++ string handling code:
#include "strtab.hpp"

#define UseLocalAssert Yes
#include "ourasert.h"
#include "avp_menus.h"


#ifdef AVP_DEBUG_VERSION
	#define USE_LANGUAGE_TXT 0
#else
	#define USE_LANGUAGE_TXT 1
#endif

static char EmptyString[]="";

static char *TextStringPtr[MAX_NO_OF_TEXTSTRINGS] = { EmptyString };
static char *TextBufferPtr;

void InitTextStrings(void)
{
	char *filename;
	char *textPtr;
	int i;

	/* language select here! */
	GLOBALASSERT(AvP.Language>=0);
	GLOBALASSERT(AvP.Language<I_MAX_NO_OF_LANGUAGES);
	
#if MARINE_DEMO
	filename = "menglish.txt";
#elif ALIEN_DEMO
	filename = "aenglish.txt";
#elif USE_LANGUAGE_TXT
	filename = "language.txt";
#else
	filename = LanguageFilename[AvP.Language];
#endif
	TextBufferPtr = LoadTextFile(filename);
		
	if (TextBufferPtr == NULL) {
		/* NOTE:
		   if this load fails, then most likely the game is not 
		   installed correctly. 
		   SBF
		  */ 
		fprintf(stderr, "ERROR: unable to load %s language text file\n",
			 filename);
		exit(1);
	}
	
	if (!strncmp (TextBufferPtr, "REBCRIF1", 8))
	{
		textPtr = (char*)HuffmanDecompress((HuffmanPackage*)(TextBufferPtr)); 		
		DeallocateMem(TextBufferPtr);
		TextBufferPtr=textPtr;
	}
	else
	{
		textPtr = TextBufferPtr;
	}

	AddToTable( EmptyString );

	for (i=1; i<MAX_NO_OF_TEXTSTRINGS; i++)
	{	
		/* scan for a quote mark */
		while (*textPtr++ != '"')  {
			if (*textPtr == '@') {
				// should be an error as this language file
				// doesn't match the game.
				return; /* '@' should be EOF */
			}
		}

		/* now pointing to a text string after quote mark*/
		TextStringPtr[i] = textPtr;

		/* scan for a quote mark */
		while (*textPtr != '"')
		{	
			textPtr++;
		}

		/* change quote mark to zero terminator */
		*textPtr = 0;
		textPtr++;

		AddToTable( TextStringPtr[i] );
	}
}

void KillTextStrings(void)
{
	UnloadTextFile(LanguageFilename[AvP.Language],TextBufferPtr);

	UnloadTable();
}

char *GetTextString(enum TEXTSTRING_ID stringID)
{
	// Not good.
	// These strings do not exist in data.
	if (stringID > MIN_NEW_TEXTSTRINGS && stringID < MAX_NEW_TEXTSTRINGS) {
		switch (stringID) {
			case TEXTSTRING_MAINMENU_EXITGAME_HELP_NEW: return "Exit the game.";
			case TEXTSTRING_MAINMENU_CREDITS_NEW: return "Credits";
			case TEXTSTRING_MAINMENU_CREDITS_HELP_NEW: return "View the credits.";
			case TEXTSTRING_SWITCH_GRAPHICSMODE_NEW: return "Graphics Mode";
			case TEXTSTRING_SWITCH_GRAPHICSMODE_HELP_NEW: return "Performance: smoother frame rate. Voodoo 3 3000 Mode: a tribute to the 3dfx Voodoo3 3000, with 2x supersampling and glowing light halos. Heavier on the GPU.";
#if defined(AVP_COOP_BUILD)
			/* [Claude 18/12/2026] co-op na campanha */
			case TEXTSTRING_COOP_SINGLE_NEW: return "Single Player";
			case TEXTSTRING_COOP_SINGLE_HELP_NEW: return "Play the campaign alone, as always.";
			case TEXTSTRING_COOP_HOST_NEW: return "Co-op LAN: Host";
			case TEXTSTRING_COOP_HOST_HELP_NEW: return "Choose a level and wait for a partner on the local network. Everyone plays the same species.";
			case TEXTSTRING_COOP_JOIN_NEW: return "Co-op LAN: Join";
			case TEXTSTRING_COOP_JOIN_HELP_NEW: return "Join a partner's campaign game of this species on the local network.";
#endif
			default: break;
		}
	}

#if defined(AVP_COOP_BUILD)
	/* [Claude 18/12/2026] "Single Player" no menu principal vira "Campaign": a escolha entre
	 * sozinho e co-op vem depois da especie */
	if (stringID == TEXTSTRING_MAINMENU_STARTSINGLEPLAYER) return "Campaign";
	if (stringID == TEXTSTRING_MAINMENU_STARTSINGLEPLAYER_HELP) return "Play the story mode, alone or in co-op over the local network.";
#endif

	LOCALASSERT(stringID<MAX_NO_OF_TEXTSTRINGS);
	if (stringID < MAX_NO_OF_TEXTSTRINGS) {
		return TextStringPtr[stringID];
	}
	return EmptyString;
}
