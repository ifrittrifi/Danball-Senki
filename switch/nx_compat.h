/* PES6-NX — included before every runtime source (-include): the few POSIX names Horizon's newlib
 * lacks, mapped to the nearest thing. Measurement-only uses, nothing the game's behaviour hangs on. */
#ifndef PES6_NX_COMPAT_H
#define PES6_NX_COMPAT_H
#include <time.h>
/* No per-thread CPU clock: thread CPU figures in the reports become wall time. */
#ifndef CLOCK_THREAD_CPUTIME_ID
#define CLOCK_THREAD_CPUTIME_ID CLOCK_MONOTONIC
#endif
#ifndef CLOCK_PROCESS_CPUTIME_ID
#define CLOCK_PROCESS_CPUTIME_ID CLOCK_MONOTONIC
#endif
#endif
