#ifndef BITONIC_COMMON_H
#define BITONIC_COMMON_H

/*
 * Cała biblioteka wspólna w jednym nagłówku:
 *   bitonic.h  ALGORYTM      (compare_exchange, bitonic_sort_seq, bitonic_merge_split, ...)
 *   verify.h   WERYFIKACJA   (check_cauchy, check_residual, sumy kontrolne)
 *   run.h      RAMA PROGRAMU (argumenty, gen_data, timer_now, raport, CSV)
 * Używany przez seq i proc; nowe wersje mogą dołączać tylko potrzebne moduły.
 */

#include "bitonic.h"
#include "run.h"
#include "verify.h"

#endif /* BITONIC_COMMON_H */
