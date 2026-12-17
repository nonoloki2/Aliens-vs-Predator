/* [Claude 17/12/2026] Versao PC (Windows, MinGW/clang): incluido antes de tudo (-include) so na
 * build do Makefile.win. O jogo segue o caminho "POSIX" do port (o mesmo do Switch), entao aqui so
 * entram as poucas diferencas da biblioteca C do Windows. */
#ifndef AVP_PC_COMPAT_H
#define AVP_PC_COMPAT_H
#include <io.h>
#include <direct.h>
#include <sys/stat.h>
#define mkdir(path, mode) _mkdir(path)
#ifndef S_IRWXU
#define S_IRWXU 0700
/* As funcoes "Windows" que o winapi.c imita para o port (arquivos do jogo) tem nomes iguais as do
 * kernel32.dll de verdade; aqui ganham outro nome para nao colidir na ligacao. */
#define CreateFile        avp_CreateFile
#define CreateFileA       avp_CreateFileA
#define WriteFile         avp_WriteFile
#define ReadFile          avp_ReadFile
#define GetFileSize       avp_GetFileSize
#define CloseHandle       avp_CloseHandle
#define DeleteFile        avp_DeleteFile
#define DeleteFileA       avp_DeleteFileA
#define GetDiskFreeSpace  avp_GetDiskFreeSpace
#define CreateDirectory   avp_CreateDirectory
#define MoveFile          avp_MoveFile
#define MoveFileA         avp_MoveFileA
#define CopyFile          avp_CopyFile
#define GetFileAttributes  avp_GetFileAttributes
#define GetFileAttributesA avp_GetFileAttributesA
#define SetFilePointer    avp_SetFilePointer
#define SetEndOfFile      avp_SetEndOfFile
#define timeGetTime       avp_timeGetTime
#define GetTickCount      avp_GetTickCount
#endif
/* As funcoes "Windows" que o winapi.c imita para o port (arquivos do jogo) tem nomes iguais as do
 * kernel32.dll de verdade; aqui ganham outro nome para nao colidir na ligacao. */
#define CreateFile        avp_CreateFile
#define CreateFileA       avp_CreateFileA
#define WriteFile         avp_WriteFile
#define ReadFile          avp_ReadFile
#define GetFileSize       avp_GetFileSize
#define CloseHandle       avp_CloseHandle
#define DeleteFile        avp_DeleteFile
#define DeleteFileA       avp_DeleteFileA
#define GetDiskFreeSpace  avp_GetDiskFreeSpace
#define CreateDirectory   avp_CreateDirectory
#define MoveFile          avp_MoveFile
#define MoveFileA         avp_MoveFileA
#define CopyFile          avp_CopyFile
#define GetFileAttributes  avp_GetFileAttributes
#define GetFileAttributesA avp_GetFileAttributesA
#define SetFilePointer    avp_SetFilePointer
#define SetEndOfFile      avp_SetEndOfFile
#define timeGetTime       avp_timeGetTime
#define GetTickCount      avp_GetTickCount
#endif
