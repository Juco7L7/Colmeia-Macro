/* deteccoes2.c — ESBOÇOS das detecções da leva 2. A sessão RECONHECIMENTO
 * implementa de verdade (pode mover pra detecta.c e apagar este arquivo,
 * tirando ele do build.sh). Enquanto isso devolvem 0 = "não vi". */
#include "colmeia.h"

int desconectado(void)      { return 0; }
int noite(void)             { return 0; }
int sprinkler_na_tela(int *x, int *y) { (void)x; (void)y; return 0; }   /* EXECUÇÃO: esboço até a RECONHECIMENTO (nm_LocateSprinkler) */
int algo_aberto(int *x, int *y) { (void)x; (void)y; return 0; }   /* EXECUÇÃO: esboço até a RECONHECIMENTO (checagens do nm_Reset) */
