/* [Claude 17/12/2026] Versao PC (Windows) do port, so na branch claude/switch-coop.
 * Substitui o nxlink.c (exclusivo da libnx): log em avp_log.txt ao lado do executavel e respostas
 * fixas para as perguntas que so fazem sentido no Switch (dock, botoes, impulso de CPU).
 * Serve de segundo jogador nos testes de rede Switch x PC. */
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <time.h>
#include <string.h>

#include "diag.h"

static FILE *diag_file = NULL;
static int diag_quiet = 0;
static clock_t diag_start;

static void diag_open(void)
{
    if (diag_file)
        return;
    diag_start = clock();
    diag_file = fopen("avp_log.txt", "w");
    if (diag_file)
        setvbuf(diag_file, NULL, _IOFBF, 64 * 1024);
}

void avp_diag_set_quiet(int quiet)
{
    diag_quiet = quiet;
    if (diag_file)
        fflush(diag_file);
}

int avp_diag_verbose(void)
{
    return !diag_quiet;
}

void avp_diag(const char *fmt, ...)
{
    va_list ap;
    diag_open();
    if (!diag_file)
        return;
    fprintf(diag_file, "[%8ld ms] ", (long)((clock() - diag_start) * 1000 / CLOCKS_PER_SEC));
    va_start(ap, fmt);
    vfprintf(diag_file, fmt, ap);
    va_end(ap);
    fputc('\n', diag_file);
    fflush(diag_file); /* no PC sempre: o teste fecha o jogo a forca */
}

void avp_diag_out_of_memory(const char *what, size_t bytes)
{
    avp_diag("SEM MEMORIA: %s de %zu bytes falhou", what, bytes);
    exit(EXIT_FAILURE);
}

/* No PC: "dock" = musica a 100% */
int avp_switch_docked(void) { return 1; }

/* No PC os controles vem do SDL (teclado, mouse e joystick) */
unsigned avp_switch_buttons(void) { return 0; }

void avp_switch_cpu_boost(int on) { (void)on; }

/* main.c chama no inicio; no Switch configura o log e o nxlink. No PC o log abre sozinho. */
void setup_nxlink(void)
{
    extern void pc_install_crash_handler(void);
    pc_install_crash_handler();
    avp_diag("AvP Gold PC (branch claude/switch-coop) iniciando");
}

/* Registro de falhas do PC: endereco e pilha (modulo + deslocamento) no avp_log.txt, para
 * traduzir depois com llvm-addr2line. */
#include <windows.h>
static LONG WINAPI pc_crash_handler(EXCEPTION_POINTERS *ep)
{
    void *frames[48];
    USHORT n = 0, i;
    avp_diag("FALHA: excecao 0x%08lx no endereco %p",
             (unsigned long)ep->ExceptionRecord->ExceptionCode, ep->ExceptionRecord->ExceptionAddress);
#if defined(_M_ARM64) || defined(__aarch64__)
    {
        /* pilha da falha: PC, LR e a cadeia de frame pointers (x29) do contexto da excecao */
        CONTEXT *c = ep->ContextRecord;
        DWORD64 fp = c->Fp;
        frames[n++] = (void *)c->Pc;
        frames[n++] = (void *)c->Lr;
        while (fp && n < 48 && !IsBadReadPtr((void *)fp, 16)) {
            DWORD64 next = ((DWORD64 *)fp)[0];
            DWORD64 lr = ((DWORD64 *)fp)[1];
            if (!lr) break;
            frames[n++] = (void *)lr;
            if (next <= fp) break;
            fp = next;
        }
    }
#else
    n = RtlCaptureStackBackTrace(0, 48, frames, NULL);
#endif
    for (i = 0; i < n; i++) {
        HMODULE mod = NULL;
        char name[MAX_PATH] = "?";
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               (LPCSTR)frames[i], &mod) && mod) {
            char *base;
            GetModuleFileNameA(mod, name, sizeof(name));
            base = strrchr(name, '\\');
            avp_diag("  #%02u %s+0x%llx", (unsigned)i, base ? base + 1 : name,
                     (unsigned long long)((char *)frames[i] - (char *)mod));
        } else {
            avp_diag("  #%02u %p", (unsigned)i, frames[i]);
        }
    }
    if (diag_file) fflush(diag_file);
    return EXCEPTION_CONTINUE_SEARCH;
}

void pc_install_crash_handler(void)
{
    SetUnhandledExceptionFilter(pc_crash_handler);
}

/* Saida rapida do PC (registrada com atexit depois do SDL_Quit, entao roda antes dele): grava o
 * log e encerra o processo sem descarregar as DLLs, onde o encerramento travava. Perfis e opcoes
 * ja foram gravados pelo jogo antes de chamar exit(). */
void pc_quick_exit(void)
{
    avp_diag("saida: encerrando (PC)");
    if (diag_file) fflush(diag_file);
    fflush(NULL);
    TerminateProcess(GetCurrentProcess(), 0);
}
